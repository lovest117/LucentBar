// LucentBar - shared declarations
// GPL-3.0-or-later. See LICENSE and THIRD_PARTY_NOTICES.md.
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

enum EffectMode : int {
    MODE_CLEAR   = 0,
    MODE_BLUR    = 1,
    MODE_ACRYLIC = 2
};

enum UiLanguage : int {
    LANG_ZH = 0,
    LANG_EN = 1
};

struct Config {
    int      mode      = MODE_ACRYLIC;
    COLORREF color     = RGB(0x20, 0x24, 0x2B);
    int      opacity   = 72;   // 0..100
    bool     center    = true;
    bool     autostart = true;
    int      lang      = LANG_ZH;
    bool     darkIcons = true; // auto-switch to dark taskbar (light icons) on transparent background
};

// Window / notification constants
constexpr UINT WM_TRAY              = WM_APP + 1;
constexpr UINT WM_APP_SHOW_SETTINGS = WM_APP + 2;

// Menu command ids
enum MenuId : UINT {
    ID_MODE_CLEAR = 1001,
    ID_MODE_BLUR,
    ID_MODE_ACRYLIC,
    ID_TOGGLE_CENTER,
    ID_TOGGLE_AUTOSTART,
    ID_OPEN_SETTINGS,
    ID_TOGGLE_LANG,
    ID_EXIT
};

extern const wchar_t* const kAppName;
extern const wchar_t* const kWindowClass;

// Shared state (owned by the UI thread; worker reads snapshots under the lock)
extern HINSTANCE        g_hInst;
extern HWND             g_hMainWnd;
extern UINT             g_wmTaskbarCreated;
extern Config           g_cfg;
extern CRITICAL_SECTION g_cfgLock;
extern int              g_cfgGen;
extern HANDLE           g_hTaskbarWake;
extern int              g_uiLang;

int  CopyConfig(Config* out);              // returns generation
void PublishConfig(const Config& cfg);      // updates shared cfg, bumps gen, wakes worker

void TrimWorkingSet();
