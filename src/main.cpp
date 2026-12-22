#include "sdk_v2.hpp"
#include "sdk_v4.hpp"
#include <windows.h>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

// ── Paths ─────────────────────────────────────────────────────────────────────
static fs::path game_dir() {
    wchar_t p[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    return fs::path(p).parent_path();
}

static fs::path dll_dir() {
    wchar_t p[MAX_PATH] = {};
    HMODULE hm = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                       GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&dll_dir), &hm);
    GetModuleFileNameW(hm, p, MAX_PATH);
    return fs::path(p).parent_path();
}

static fs::path shader_dir()            { return game_dir() / L"rom" / L"graphics" / L"shaders"; }
static fs::path target_file()           { return shader_dir() / L"bloom_filter.glslf"; }
static fs::path vanilla_backup()        { return shader_dir() / L"Vanillabloom_filter.glslf"; }
static fs::path modded_backup()         { return shader_dir() / L"ModdedOriginalbloom_filter.glslf"; }
static fs::path legacy_vanilla_backup() { return shader_dir() / L"VanillaOriginalbloom_filter.glslf"; }
static fs::path asset_file()            { return dll_dir() / L"assets" / L"bloom_filter.glslf"; }

// ── Settings (settings.schema.json) ───────────────────────────────────────────
static bool is_mod_enabled() {
    std::string json;
    if (swml4::get("enabled", json) == SWML_OK && json.find("false") != std::string::npos)
        return false;
    return true;   // default: enabled
}

// ── File helpers ──────────────────────────────────────────────────────────────
static bool move_file(const fs::path& from, const fs::path& to) {
    return MoveFileExW(from.c_str(), to.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

// Rename a backup created by an older build to the current name.
static void migrate_legacy_backup() {
    if (fs::exists(legacy_vanilla_backup()) && !fs::exists(vanilla_backup()))
        move_file(legacy_vanilla_backup(), vanilla_backup());
}

// First run: copy the bundled shader into the game's shader folder.
static void ensure_modded_file_present() {
    if (fs::exists(modded_backup()) || fs::exists(vanilla_backup())) return;
    if (!fs::exists(asset_file())) return;

    std::error_code ec;
    fs::copy_file(asset_file(), modded_backup(), fs::copy_options::overwrite_existing, ec);
}

// ── The swap ──────────────────────────────────────────────────────────────────
static void apply_swap(bool enable) {
    if (enable) {
        if (!fs::exists(modded_backup())) return;   // already active
        if (fs::exists(target_file()) && !move_file(target_file(), vanilla_backup())) return;
        move_file(modded_backup(), target_file());
    } else {
        if (!fs::exists(vanilla_backup())) return;  // vanilla already active
        if (fs::exists(target_file()) && !move_file(target_file(), modded_backup())) return;
        move_file(vanilla_backup(), target_file());
    }
}

static void run() {
    migrate_legacy_backup();
    ensure_modded_file_present();
    apply_swap(is_mod_enabled());
}

// ── SWML lifecycle ────────────────────────────────────────────────────────────
namespace {

swml_handle g_settings_listener = 0;

void on_settings_changed(const swml_event*, void*) { run(); }

bool setup() {
    run();   // swap before the game loads its shaders
    swml2::on("bluebloomfix.settings.changed", on_settings_changed, nullptr, g_settings_listener);
    return true;
}

ModSetup registration{setup};

} // namespace
