#include "sdk_v2.hpp"
#include <windows.h>
#include <filesystem>

namespace fs = std::filesystem;

// ── Dynamic path resolution ───────────────────────────────────────────────────
// Finds the Stormworks shader folder relative to the game's own executable,
// so this works on Windows AND Linux/Proton without a hardcoded path.
static fs::path get_shader_dir() {
    wchar_t game_path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, game_path, MAX_PATH);
    // game exe is at: .../Stormworks/stormworks64.exe
    // shaders are at: .../Stormworks/rom/graphics/shaders/
    return fs::path(game_path).parent_path() / L"rom" / L"graphics" / L"shaders";
}

static fs::path target_file()   { return get_shader_dir() / L"bloom_filter.glslf"; }
static fs::path vanilla_backup(){ return get_shader_dir() / L"VanillaOriginalbloom_filter.glslf"; }
static fs::path modded_backup() { return get_shader_dir() / L"ModdedOriginalbloom_filter.glslf"; }

// ── Copy bundled shader from assets/ next to the DLL (first run only) ─────────
static void ensure_modded_file_present() {
    const fs::path dest = modded_backup();
    if (fs::exists(dest)) return;

    // Find this DLL's own directory at runtime
    wchar_t dll_path[MAX_PATH] = {};
    HMODULE hm = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&ensure_modded_file_present), &hm);
    GetModuleFileNameW(hm, dll_path, MAX_PATH);

    fs::path src = fs::path(dll_path).parent_path() / L"assets" / L"bloom_filter.glslf";
    if (!fs::exists(src)) return;

    std::error_code ec;
    fs::copy_file(src, dest, fs::copy_options::overwrite_existing, ec);
}

// ── Safe atomic rename ────────────────────────────────────────────────────────
static bool safe_rename(const fs::path& from, const fs::path& to) {
    std::error_code ec;
    if (!MoveFileExW(from.c_str(), to.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);
        if (ec) return false;
        fs::remove(from, ec);
    }
    return true;
}

// ── Shader swap logic ─────────────────────────────────────────────────────────
static void apply_swap(bool enable_mod) {
    const fs::path active  = target_file();
    const fs::path vanilla = vanilla_backup();
    const fs::path modded  = modded_backup();

    if (enable_mod) {
        if (!fs::exists(modded)) return;
        if (fs::exists(active)) safe_rename(active, vanilla);
        safe_rename(modded, active);
    } else {
        if (!fs::exists(vanilla)) return;
        if (fs::exists(active)) safe_rename(active, modded);
        safe_rename(vanilla, active);
    }
}

// ── SWML lifecycle ────────────────────────────────────────────────────────────
namespace {

void on_settings_changed(const swml_event* /*event*/, void* /*ctx*/) {
    bool enabled = swml2::boolean(L"bluebloomfix", L"enabled", true);
    apply_swap(enabled);
}

void on_mods_ready(const swml_event* /*event*/, void* /*ctx*/) {
    ensure_modded_file_present();
    bool enabled = swml2::boolean(L"bluebloomfix", L"enabled", true);
    apply_swap(enabled);
}

bool setup() {
    swml_handle h1 = 0, h2 = 0;
    bool ok = true;
    ok &= (swml2::on("swml.mods.ready",               on_mods_ready,       nullptr, h1) == SWML_OK);
    ok &= (swml2::on("bluebloomfix.settings.changed", on_settings_changed, nullptr, h2) == SWML_OK);
    return ok;
}

ModSetup registration{setup};

} // namespace
