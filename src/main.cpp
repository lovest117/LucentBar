// LucentBar - entry point and application lifecycle
// GPL-3.0-or-later. Built as a derivative of TranslucentTB (GPL-3.0) with
// icon-centering logic merged from TaskbarX 1.7.8.0 (MIT).

#include "common.h"
#include "config.h"
#include "i18n.h"
#include "taskbar.h"
#include "ui.h"

#include <wchar.h>

HINSTANCE        g_hInst = nullptr;
HWND             g_hMainWnd = nullptr;
UINT             g_wmTaskbarCreated = 0;
Config           g_cfg;
CRITICAL_SECTION g_cfgLock;
int              g_cfgGen = 0;
HANDLE           g_hTaskbarWake = nullptr;
int              g_uiLang = LANG_ZH;

int CopyConfig(Config* out) {
    EnterCriticalSection(&g_cfgLock);
    *out = g_cfg;
    int gen = g_cfgGen;
    LeaveCriticalSection(&g_cfgLock);
    return gen;
}

void PublishConfig(const Config& cfg) {
    EnterCriticalSection(&g_cfgLock);
    g_cfg = cfg;
    ++g_cfgGen;
    LeaveCriticalSection(&g_cfgLock);
    if (g_hTaskbarWake) SetEvent(g_hTaskbarWake);
}

void TrimWorkingSet() {
    SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
}

namespace {

struct OsVersionInfo {
    DWORD dwOSVersionInfoSize;
    DWORD dwMajorVersion;
    DWORD dwMinorVersion;
    DWORD dwBuildNumber;
    DWORD dwPlatformId;
    WCHAR szCSDVersion[128];
};

// Windows 10 only: 2004 (19041) through 22H2 (19045). Windows 11 (22000+)
// and legacy builds are intentionally unsupported (their branches are removed).
bool IsSupportedWindows() {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return false;
    using RtlGetVersionFn = LONG(WINAPI*)(OsVersionInfo*);
    auto fn = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"));
    if (!fn) return false;
    OsVersionInfo info = {};
    info.dwOSVersionInfoSize = sizeof(info);
    if (fn(&info) != 0) return false;
    return info.dwMajorVersion == 10 && info.dwBuildNumber >= 19041 && info.dwBuildNumber < 22000;
}

bool HasArgument(const wchar_t* cmdLine, const wchar_t* arg) {
    if (!cmdLine || !arg) return false;
    size_t argLen = wcslen(arg);
    const wchar_t* p = cmdLine;
    while ((p = wcsstr(p, arg)) != nullptr) {
        bool leftOk = (p == cmdLine) || (p[-1] == L' ' || p[-1] == L'\t');
        wchar_t next = p[argLen];
        bool rightOk = (next == 0 || next == L' ' || next == L'\t');
        if (leftOk && rightOk) return true;
        p += argLen;
    }
    return false;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR lpCmdLine, int) {
    // Manifest also declares PerMonitorV2; call here as a belt-and-braces so
    // MSAA coordinates and window rects are always in physical pixels.
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    g_hInst = hInstance;
    g_uiLang = ((GetUserDefaultUILanguage() & 0x3FF) == 0x04) ? LANG_ZH : LANG_EN;

    if (!IsSupportedWindows()) {
        MessageBoxW(nullptr, T(STR_UNSUPPORTED_TEXT), T(STR_UNSUPPORTED_TITLE),
                    MB_OK | MB_ICONWARNING);
        return 1;
    }

    InitializeCriticalSection(&g_cfgLock);

    Config cfg;
    Config_Load(cfg);
    g_uiLang = cfg.lang;
    g_cfg = cfg;

    bool launchedByAutostart = HasArgument(lpCmdLine, L"--autostart");

    HANDLE instanceMutex = CreateMutexW(nullptr, TRUE, L"Local\\LucentBar.SingleInstance");
    if (instanceMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (!launchedByAutostart) {
            HWND existing = FindWindowW(kWindowClass, nullptr);
            if (existing) PostMessageW(existing, WM_APP_SHOW_SETTINGS, 0, 0);
        }
        CloseHandle(instanceMutex);
        DeleteCriticalSection(&g_cfgLock);
        return 0;
    }

    // Keep the autostart entry pointing at this exe (self-heals if moved);
    // disable cleanly when the user turned the option off.
    Autostart_Sync(cfg.autostart);
    if (cfg.autostart) {
        cfg.autostart = Autostart_IsEnabled();
    }

    // WCA taskbar accents do nothing on Windows 10 while system transparency
    // effects are off. Enable them for the lifetime of the app and restore the
    // user's original value on a clean exit.
    bool transparencyOwned = false;
    if (!SystemTransparencyGet()) {
        if (SystemTransparencySet(true)) {
            transparencyOwned = true;
            Sleep(220); // let DWM apply the setting before the first accent
        }
    }

    // Auto dark taskbar icons on transparent background: recover any pending
    // value left by an abnormal exit, then track the external system theme.
    Theme_Init();

    g_wmTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    g_hTaskbarWake = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    if (!Ui_CreateMainWindow(hInstance)) {
        Theme_Shutdown();
        if (transparencyOwned) SystemTransparencySet(false);
        if (g_hTaskbarWake) CloseHandle(g_hTaskbarWake);
        if (instanceMutex) { ReleaseMutex(instanceMutex); CloseHandle(instanceMutex); }
        DeleteCriticalSection(&g_cfgLock);
        return 1;
    }

    Ui_SetConfig(cfg);
    Taskbar_Start();
    if (Theme_Update(cfg)) Taskbar_NotifySystemChanged();

    if (!launchedByAutostart) {
        Ui_ShowSettings();
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    // Save latest published config (covers shutdown paths that bypass Ui_Shutdown).
    Config latest;
    CopyConfig(&latest);
    Config_Save(latest);

    Ui_Shutdown();
    Taskbar_Stop();
    Theme_Shutdown();
    if (transparencyOwned && SystemTransparencyGet()) {
        SystemTransparencySet(false);
    }

    if (g_hTaskbarWake) { CloseHandle(g_hTaskbarWake); g_hTaskbarWake = nullptr; }
    if (instanceMutex) { ReleaseMutex(instanceMutex); CloseHandle(instanceMutex); }
    DeleteCriticalSection(&g_cfgLock);
    return static_cast<int>(msg.wParam);
}
