#include "resolver.hpp"
#include "fix.hpp"

#ifndef MOD_VERSION
#define MOD_VERSION "dev"
#endif

using TickFn = void (*)(void* engine, float delta, bool idle);
static TickFn g_tick = nullptr;
static wchar_t g_dir[MAX_PATH];

static void Tick(void* engine, float delta, bool idle) {
    g_tick(engine, delta, idle);
    fix::Update(engine);
}

static std::set<std::string> ReadList(const wchar_t* ini, const wchar_t* key, const std::set<std::string>& def, const wchar_t* section = L"Interface") {
    wchar_t buf[2048];
    GetPrivateProfileStringW(section, key, L"?", buf, 2048, ini);
    if (!wcscmp(buf, L"?")) return def;
    std::set<std::string> out; std::string cur;
    for (wchar_t* p = buf;; ++p) {
        if (*p == L',' || !*p) { if (!cur.empty()) out.insert(cur); cur.clear(); if (!*p) break; }
        else if (*p != L' ' && *p != L'\t') cur += char(*p);
    }
    return out;
}

static DWORD WINAPI Start(void*) {
    std::wstring dir = g_dir, ini = dir + L"RomeoUltrawide.ini";
    auto flag = [&](const wchar_t* s, const wchar_t* k, int d) -> unsigned { return GetPrivateProfileIntW(s, k, d, ini.c_str()); };
    using fix::cfg;
    cfg.enabled = flag(L"General", L"Enabled", 1);
    cfg.cameras = flag(L"Camera", L"Enabled", 1);
    cfg.interface_ = flag(L"Interface", L"Enabled", 1);
    cfg.logWidgets = flag(L"General", L"LogWidgets", 0);
    cfg.scanPerFrame = flag(L"General", L"ScanPerFrame", 65536);
    cfg.fullWidth = ReadList(ini.c_str(), L"FullWidth", cfg.fullWidth);
    cfg.backgrounds = flag(L"Interface", L"Backgrounds", 1);
    cfg.backgroundNames = ReadList(ini.c_str(), L"BackgroundNames", cfg.backgroundNames);
    cfg.hudShift = float(std::min(flag(L"HUD", L"Edges", 100), 100u)) / 100.0f;
    cfg.hudKeep = ReadList(ini.c_str(), L"Keep", cfg.hudKeep, L"HUD");
    cfg.videoZoom = float(std::clamp(flag(L"Video", L"MaxZoom", 100), 100u, 400u)) / 100.0f;
    cfg.ignore = ReadList(ini.c_str(), L"Ignore", {});

    fix::logFile = _wfopen((dir + L"RomeoUltrawide.log").c_str(), L"w");
    fix::Log("Romeo Ultrawide " MOD_VERSION);
    if (!cfg.enabled) { fix::Log("Disabled in RomeoUltrawide.ini"); return 0; }
    if (GetModuleHandleW(L"SUWSF.asi")) fix::Log("WARNING: SUWSF.asi is also loaded. Remove it, the two fixes overlap.");
    if (GetModuleHandleW(L"RIADMW_SomeUIFixes.asi")) fix::Log("WARNING: RIADMW_SomeUIFixes.asi is also loaded. Remove it, it targets game version 1.4.2.");

    auto* base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    std::string error;
    if (!resolver::Run(base, ue::G, error)) { fix::Log("ERROR: %s. The fix stays off.", error.c_str()); return 0; }
    fix::Log("Tick +%llX, objects +%llX, names +%llX, ProcessEvent #%d",
             (unsigned long long)((uint8_t*)ue::G.tick - base), (unsigned long long)((uint8_t*)ue::G.objects - base),
             (unsigned long long)(ue::G.namePool - base), ue::G.processEventIndex);

    g_tick = reinterpret_cast<TickFn>(ue::G.tick);
    for (void** slot : ue::G.tickSlots) {
        DWORD old;
        if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) { fix::Log("ERROR: could not hook the engine tick"); return 0; }
        InterlockedExchangePointer(slot, reinterpret_cast<void*>(&Tick));
        VirtualProtect(slot, sizeof(void*), old, &old);
    }
    return 0;
}

BOOL APIENTRY DllMain(HMODULE mod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(mod);
        GetModuleFileNameW(mod, g_dir, MAX_PATH);
        if (wchar_t* s = wcsrchr(g_dir, L'\\')) s[1] = 0;
        if (HANDLE t = CreateThread(nullptr, 0, Start, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return TRUE;
}
