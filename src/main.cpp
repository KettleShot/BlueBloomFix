#include "sdk_v2.hpp"
#include "sdk_v4.hpp"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <cstdio>

namespace fs = std::filesystem;

// ═══════════════════════════════════════════════════════════════════════════════
// LOGGING — comment out the line below to turn off debug logging
// ═══════════════════════════════════════════════════════════════════════════════
//#define BLOOM_LOGGING_ENABLED

#ifdef BLOOM_LOGGING_ENABLED
static fs::path log_path() {
    wchar_t p[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    return fs::path(p).parent_path() / L"bluebloomfix.log";
}
static void log_msg(const std::string& msg) {
    SYSTEMTIME t; GetLocalTime(&t);
    char ts[32];
    std::snprintf(ts, sizeof(ts), "%02d:%02d:%02d.%03d ",
                  t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    std::ofstream ofs(log_path(), std::ios::app);
    if (ofs.is_open()) ofs << ts << msg << "\n";
}
static std::string yn(bool b) { return b ? "YES" : "no"; }
static std::string sz(const fs::path& p) {
    std::error_code ec;
    auto s = fs::file_size(p, ec);
    return ec ? "-" : std::to_string(s) + " bytes";
}
static void log_file_state(const char* tag, const fs::path& p) {
    log_msg(std::string("    ") + tag + " exists=" + yn(fs::exists(p)) +
            " size=" + sz(p) + "  " + p.string());
}
#else
static void log_msg(const std::string&) {}
static void log_file_state(const char*, const fs::path&) {}
#endif
// ═══════════════════════════════════════════════════════════════════════════════
// END LOGGING
// ═══════════════════════════════════════════════════════════════════════════════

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
static fs::path shader_dir()     { return game_dir() / L"rom" / L"graphics" / L"shaders"; }
static fs::path target_file()    { return shader_dir() / L"bloom_filter.glslf"; }
static fs::path vanilla_backup() { return shader_dir() / L"Vanillabloom_filter.glslf"; }
// Name used by earlier builds; migrated once so an existing backup isn't lost.
static fs::path legacy_vanilla_backup() { return shader_dir() / L"VanillaOriginalbloom_filter.glslf"; }
static fs::path modded_backup()  { return shader_dir() / L"ModdedOriginalbloom_filter.glslf"; }
static fs::path asset_file()     { return dll_dir() / L"assets" / L"bloom_filter.glslf"; }

// ── Settings (settings.schema.json → swml4::get) ──────────────────────────────
// swml4::get(const char* key, std::string& out_json) — returns the value as JSON text.
static bool is_mod_enabled() {
    std::string json;
    swml_result r = swml4::get("enabled", json);
    log_msg("[settings] swml4::get(\"enabled\") result=" + std::to_string(static_cast<int>(r)) +
            " json='" + json + "'");
    if (r == SWML_OK) {
        if (json.find("false") != std::string::npos) return false;
        if (json.find("true")  != std::string::npos) return true;
    }
    log_msg("[settings] Could not read setting, defaulting to enabled.");
    return true;
}

// ── File helpers ──────────────────────────────────────────────────────────────
static bool move_file(const fs::path& from, const fs::path& to) {
    if (MoveFileExW(from.c_str(), to.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        log_msg("[move] OK  " + from.filename().string() + " -> " + to.filename().string());
        return true;
    }
    log_msg("[move] MoveFileExW FAILED (Win32 error " + std::to_string(GetLastError()) +
            ") " + from.filename().string() + " -> " + to.filename().string());
    return false;
}

// ── Rename a backup made by an older build to the current name ───────────────
static bool move_file(const fs::path& from, const fs::path& to);
static void migrate_legacy_backup() {
    if (!fs::exists(legacy_vanilla_backup())) return;
    if (fs::exists(vanilla_backup())) {
        log_msg("[migrate] Both old and new vanilla backups exist; leaving both untouched.");
        return;
    }
    log_msg("[migrate] Found old backup name, renaming to Vanillabloom_filter.glslf");
    move_file(legacy_vanilla_backup(), vanilla_backup());
}

// ── First run: copy bundled shader into the game folder ───────────────────────
static void ensure_modded_file_present() {
    if (fs::exists(modded_backup())) {
        log_msg("[ensure] Modded copy already in shaders folder, skipping.");
        return;
    }
    // If the mod is already active, the modded shader is live as bloom_filter.glslf
    if (fs::exists(vanilla_backup())) {
        log_msg("[ensure] Vanilla backup exists, so the mod is already active. Skipping copy.");
        return;
    }
    const fs::path src = asset_file();
    if (!fs::exists(src)) {
        log_msg("[ensure] ERROR: asset not found. Contents of DLL folder:");
        std::error_code ec;
        for (auto& e : fs::recursive_directory_iterator(dll_dir(), ec))
            log_msg("    " + e.path().string());
        return;
    }
    std::error_code ec;
    fs::copy_file(src, modded_backup(), fs::copy_options::overwrite_existing, ec);
    log_msg(ec ? "[ensure] ERROR copying asset: " + ec.message()
               : "[ensure] Copied asset -> ModdedOriginalbloom_filter.glslf");
}

// ── The swap ──────────────────────────────────────────────────────────────────
static void apply_swap(bool enable) {
    log_msg(std::string("[swap] Requested state: ") + (enable ? "MODDED" : "VANILLA"));
    log_file_state("active ", target_file());
    log_file_state("vanilla", vanilla_backup());
    log_file_state("modded ", modded_backup());

    if (enable) {
        if (!fs::exists(modded_backup())) {
            log_msg("[swap] Nothing to do: no modded copy waiting (already active, or asset missing).");
            return;
        }
        if (fs::exists(target_file()) && !move_file(target_file(), vanilla_backup())) return;
        move_file(modded_backup(), target_file());
    } else {
        if (!fs::exists(vanilla_backup())) {
            log_msg("[swap] Nothing to do: no vanilla backup (vanilla already active).");
            return;
        }
        if (fs::exists(target_file()) && !move_file(target_file(), modded_backup())) return;
        move_file(vanilla_backup(), target_file());
    }

    log_msg("[swap] Final state:");
    log_file_state("active ", target_file());
    log_file_state("vanilla", vanilla_backup());
    log_file_state("modded ", modded_backup());
}

static void run(const char* reason) {
    log_msg(std::string("[run] Triggered by: ") + reason);
    migrate_legacy_backup();
    ensure_modded_file_present();
    apply_swap(is_mod_enabled());
}

// ── SWML lifecycle ────────────────────────────────────────────────────────────
namespace {

swml_handle g_settings_listener = 0;   // kept alive for the mod's lifetime
swml_handle g_ready_listener    = 0;

void on_settings_changed(const swml_event*, void*) { run("bluebloomfix.settings.changed"); }
void on_mods_ready(const swml_event*, void*)        { log_msg("[event] swml.mods.ready fired."); }

bool setup() {
    log_msg("================ bluebloomfix starting ================");
    log_msg(std::string("[setup] BUILD STAMP: ") + __DATE__ + " " + __TIME__);
    log_msg("[setup] Game dir:   " + game_dir().string());
    log_msg("[setup] DLL dir:    " + dll_dir().string());
    log_msg("[setup] Shader dir: " + shader_dir().string());
    log_msg("[setup] Asset:      " + asset_file().string() + "  exists=" + yn(fs::exists(asset_file())));

    // Do the work right now, before the game loads its shaders.
    run("setup()");

    swml_result r1 = swml2::on("bluebloomfix.settings.changed", on_settings_changed, nullptr, g_settings_listener);
    swml_result r2 = swml2::on("swml.mods.ready", on_mods_ready, nullptr, g_ready_listener);
    log_msg("[setup] Subscribe settings.changed result=" + std::to_string(static_cast<int>(r1)) +
            "  mods.ready result=" + std::to_string(static_cast<int>(r2)));

    log_msg("[setup] Done.");
    return true;   // never block game start over a failed subscription
}

ModSetup registration{setup};

} // namespace
