// LucentBar - portable INI configuration, autostart and system transparency helpers
// GPL-3.0-or-later. See LICENSE.md and THIRD_PARTY_NOTICES.md.
#include "config.h"

#include <wchar.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static const wchar_t* const kRunKey   = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* const kRunValue = L"LucentBar";
// Legacy pre-rename identifiers, used only for one-time migration/cleanup.
static const wchar_t* const kLegacyName = L"Translucent" L"Center";
static const wchar_t* const kPersonalizeKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";

static wchar_t g_configPath[MAX_PATH] = {};
static wchar_t g_legacyConfigPath[MAX_PATH] = {};
static bool    g_configPathReady      = false;

const wchar_t* const kAppName     = L"LucentBar";
const wchar_t* const kWindowClass = L"LucentBar.MainWindow";

static void GetModulePath(wchar_t* buf, DWORD chars) {
    DWORD n = GetModuleFileNameW(nullptr, buf, chars);
    if (n == 0 || n >= chars) buf[0] = 0;
}

static void GetModuleDir(wchar_t* buf, DWORD chars) {
    GetModulePath(buf, chars);
    wchar_t* slash = wcsrchr(buf, L'\\');
    if (slash) *slash = 0;
    else buf[0] = 0;
}

static void EnsureDirectory(const wchar_t* dir) {
    wchar_t tmp[MAX_PATH];
    wcsncpy_s(tmp, dir, _TRUNCATE);
    for (wchar_t* p = tmp; *p; ++p) {
        if (*p == L'\\' || *p == L'/') {
            if (p == tmp || (p == tmp + 2 && tmp[1] == L':')) continue;
            wchar_t saved = *p;
            *p = 0;
            CreateDirectoryW(tmp, nullptr);
            *p = saved;
        }
    }
    CreateDirectoryW(tmp, nullptr);
}

static bool FileExists(const wchar_t* path) {
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static void SetFallbackConfigPath() {
    wchar_t appdata[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        wchar_t dir[MAX_PATH];
        swprintf_s(dir, L"%s\\LucentBar", appdata);
        EnsureDirectory(dir);
        swprintf_s(g_configPath, L"%s\\settings.ini", dir);
    }
}

static void InitConfigPath() {
    if (g_configPathReady) return;
    g_configPathReady = true;
    g_legacyConfigPath[0] = 0;

    wchar_t dir[MAX_PATH] = {};
    GetModuleDir(dir, MAX_PATH);
    if (dir[0]) {
        swprintf_s(g_configPath, L"%s\\LucentBar.ini", dir);
        if (!FileExists(g_configPath)) {
            wchar_t oldPortable[MAX_PATH];
            swprintf_s(oldPortable, L"%s\\%s.ini", dir, kLegacyName);
            if (FileExists(oldPortable)) wcscpy_s(g_legacyConfigPath, oldPortable);
        }
    } else {
        SetFallbackConfigPath();
    }

    // If no portable LucentBar.ini yet, look for a pre-rename AppData file or
    // an existing LucentBar AppData fallback; Config_Load migrates it into the
    // portable LucentBar.ini on first start.
    if (!FileExists(g_configPath) && !g_legacyConfigPath[0]) {
        wchar_t appdata[MAX_PATH] = {};
        DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            wchar_t oldApp[MAX_PATH];
            swprintf_s(oldApp, L"%s\\%s\\settings.ini", appdata, kLegacyName);
            if (FileExists(oldApp)) {
                wcscpy_s(g_legacyConfigPath, oldApp);
            } else {
                wchar_t newApp[MAX_PATH];
                swprintf_s(newApp, L"%s\\LucentBar\\settings.ini", appdata);
                if (FileExists(newApp)) wcscpy_s(g_legacyConfigPath, newApp);
            }
        }
    }
}

static int DefaultLanguage() {
    LANGID id = GetUserDefaultUILanguage();
    return ((id & 0x3FF) == 0x04) ? LANG_ZH : LANG_EN;
}

static void Trim(wchar_t* s) {
    wchar_t* p = s;
    while (*p == L' ' || *p == L'\t' || *p == L'\r' || *p == L'\n') ++p;
    if (p != s) wmemmove(s, p, wcslen(p) + 1);
    size_t len = wcslen(s);
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t' || s[len - 1] == L'\r' || s[len - 1] == L'\n')) {
        s[--len] = 0;
    }
}

void Config_Load(Config& cfg) {
    InitConfigPath();
    cfg = Config{};
    cfg.lang = DefaultLanguage();

    const wchar_t* sourcePath = g_configPath;
    bool migrate = false;
    if (!FileExists(g_configPath) && g_legacyConfigPath[0] && FileExists(g_legacyConfigPath)) {
        sourcePath = g_legacyConfigPath;
        migrate = true;
    }

    HANDLE h = CreateFileW(sourcePath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;

    char raw[4096] = {};
    DWORD read = 0;
    BOOL ok = ReadFile(h, raw, sizeof(raw) - 1, &read, nullptr);
    CloseHandle(h);
    if (!ok || read == 0) return;
    raw[read] = 0;

    wchar_t text[4096] = {};
    int wlen = MultiByteToWideChar(CP_UTF8, 0, raw, (int)read, text, 4095);
    if (wlen <= 0) {
        wlen = MultiByteToWideChar(CP_ACP, 0, raw, (int)read, text, 4095);
    }
    if (wlen <= 0) return;
    text[wlen] = 0;

    // Strip UTF-8 BOM if present.
    wchar_t* cursor = text;
    if (*cursor == 0xFEFF) ++cursor;

    while (*cursor) {
        wchar_t* line = cursor;
        wchar_t* nl = wcschr(cursor, L'\n');
        if (nl) { *nl = 0; cursor = nl + 1; }
        else { cursor += wcslen(cursor); }

        Trim(line);
        if (!*line || *line == L'#' || *line == L';') continue;
        wchar_t* eq = wcschr(line, L'=');
        if (!eq) continue;
        *eq = 0;
        wchar_t* key = line;
        wchar_t* val = eq + 1;
        Trim(key); Trim(val);

        if (_wcsicmp(key, L"mode") == 0) {
            if (_wcsicmp(val, L"clear") == 0) cfg.mode = MODE_CLEAR;
            else if (_wcsicmp(val, L"blur") == 0) cfg.mode = MODE_BLUR;
            else if (_wcsicmp(val, L"acrylic") == 0) cfg.mode = MODE_ACRYLIC;
        } else if (_wcsicmp(key, L"color") == 0) {
            wchar_t* end = nullptr;
            unsigned long v = wcstoul(val, &end, 16);
            if (end != val && v <= 0xFFFFFFul) {
                cfg.color = RGB((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
            }
        } else if (_wcsicmp(key, L"opacity") == 0) {
            int v = _wtoi(val);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            cfg.opacity = v;
        } else if (_wcsicmp(key, L"center") == 0) {
            cfg.center = (_wtoi(val) != 0);
        } else if (_wcsicmp(key, L"autostart") == 0) {
            cfg.autostart = (_wtoi(val) != 0);
        } else if (_wcsicmp(key, L"lang") == 0) {
            if (_wcsicmp(val, L"zh") == 0) cfg.lang = LANG_ZH;
            else if (_wcsicmp(val, L"en") == 0) cfg.lang = LANG_EN;
        } else if (_wcsicmp(key, L"dark_icons") == 0) {
            cfg.darkIcons = (_wtoi(val) != 0);
        }
    }

    if (cfg.mode < MODE_CLEAR || cfg.mode > MODE_ACRYLIC) cfg.mode = MODE_ACRYLIC;
    if (cfg.lang != LANG_ZH && cfg.lang != LANG_EN) cfg.lang = DefaultLanguage();
    if (cfg.opacity < 0) cfg.opacity = 0;
    if (cfg.opacity > 100) cfg.opacity = 100;

    // First start after the rename: write the migrated values into LucentBar.ini.
    if (migrate) Config_Save(cfg);
}

static bool WriteConfigFile(const Config& cfg) {
    const wchar_t* mode = (cfg.mode == MODE_CLEAR) ? L"clear" : (cfg.mode == MODE_BLUR ? L"blur" : L"acrylic");
    const wchar_t* lang = (cfg.lang == LANG_EN) ? L"en" : L"zh";
    wchar_t text[512];
    swprintf_s(text, L"mode=%s\r\ncolor=%02X%02X%02X\r\nopacity=%d\r\ncenter=%d\r\nautostart=%d\r\nlang=%s\r\ndark_icons=%d\r\n",
               mode, GetRValue(cfg.color), GetGValue(cfg.color), GetBValue(cfg.color),
               cfg.opacity, cfg.center ? 1 : 0, cfg.autostart ? 1 : 0, lang, cfg.darkIcons ? 1 : 0);

    char utf8[1024];
    int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof(utf8), nullptr, nullptr);
    if (n <= 0) return false;

    wchar_t tmp[MAX_PATH];
    swprintf_s(tmp, L"%s.tmp", g_configPath);
    HANDLE h = CreateFileW(tmp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, utf8, (DWORD)(n - 1), &written, nullptr);
    FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok || written != (DWORD)(n - 1)) {
        DeleteFileW(tmp);
        return false;
    }
    if (!MoveFileExW(tmp, g_configPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp);
        return false;
    }
    return true;
}

bool Config_Save(const Config& cfg) {
    InitConfigPath();
    if (WriteConfigFile(cfg)) return true;

    // Portable folder not writable -> fall back to %APPDATA%.
    wchar_t old[MAX_PATH];
    wcscpy_s(old, g_configPath);
    SetFallbackConfigPath();
    if (g_configPath[0] && wcscmp(old, g_configPath) != 0 && WriteConfigFile(cfg)) {
        return true;
    }
    wcscpy_s(g_configPath, old);
    return false;
}

bool Autostart_IsEnabled() {
    wchar_t buf[1024] = {};
    DWORD size = sizeof(buf);
    LONG err = RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_REG_SZ, nullptr, buf, &size);
    return err == ERROR_SUCCESS && buf[0] != 0;
}

static void BuildAutostartCommand(wchar_t* out, size_t chars) {
    wchar_t exe[MAX_PATH] = {};
    GetModulePath(exe, MAX_PATH);
    swprintf_s(out, chars, L"\"%s\" --autostart", exe);
}

static bool RunValueExists(const wchar_t* valueName) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    DWORD size = 0;
    LONG err = RegQueryValueExW(key, valueName, nullptr, nullptr, nullptr, &size);
    RegCloseKey(key);
    return err == ERROR_SUCCESS;
}

bool Autostart_Set(bool enabled) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE | KEY_QUERY_VALUE,
                        nullptr, &key, nullptr) != ERROR_SUCCESS) {
        return false;
    }
    bool ok = false;
    if (enabled) {
        wchar_t cmd[MAX_PATH + 32];
        BuildAutostartCommand(cmd, _countof(cmd));
        DWORD bytes = (DWORD)((wcslen(cmd) + 1) * sizeof(wchar_t));
        ok = RegSetValueExW(key, kRunValue, 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd), bytes) == ERROR_SUCCESS;
    } else {
        LONG err = RegDeleteValueW(key, kRunValue);
        ok = (err == ERROR_SUCCESS || err == ERROR_FILE_NOT_FOUND);
    }
    // Remove any pre-rename Run value so only LucentBar remains.
    LONG legacyErr = RegDeleteValueW(key, kLegacyName);
    if (ok && legacyErr != ERROR_SUCCESS && legacyErr != ERROR_FILE_NOT_FOUND) ok = false;
    RegCloseKey(key);
    return ok;
}

void Autostart_Sync(bool enabled) {
    if (!enabled) {
        Autostart_Set(false);
        return;
    }
    wchar_t current[1024] = {};
    DWORD size = sizeof(current);
    LONG err = RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_REG_SZ, nullptr, current, &size);
    wchar_t expected[MAX_PATH + 32];
    BuildAutostartCommand(expected, _countof(expected));
    if (err != ERROR_SUCCESS || wcscmp(current, expected) != 0 || RunValueExists(kLegacyName)) {
        Autostart_Set(true);
    }
}

bool SystemTransparencyGet() {
    DWORD value = 1, size = sizeof(value), type = 0;
    LONG err = RegGetValueW(HKEY_CURRENT_USER, kPersonalizeKey, L"EnableTransparency", RRF_RT_REG_DWORD,
                            &type, &value, &size);
    if (err != ERROR_SUCCESS) return true; // Windows default is enabled.
    return value != 0;
}

bool SystemTransparencySet(bool enabled) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kPersonalizeKey, 0, nullptr, 0, KEY_SET_VALUE,
                        nullptr, &key, nullptr) != ERROR_SUCCESS) {
        return false;
    }
    DWORD value = enabled ? 1 : 0;
    LONG err = RegSetValueExW(key, L"EnableTransparency", 0, REG_DWORD,
                              reinterpret_cast<const BYTE*>(&value), sizeof(value));
    RegCloseKey(key);
    if (err != ERROR_SUCCESS) return false;

    // Non-blocking broadcast: Explorer/DWM pick up the personalization change
    // on their own message loop. SendMessageTimeout(HWND_BROADCAST) can stall
    // 2-3 seconds on a busy desktop and make startup/exit feel hung.
    SendNotifyMessageW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                       reinterpret_cast<LPARAM>(L"ImmersiveColorSet"));
    return true;
}

// ---------------------------------------------------------------------------
// Auto dark taskbar icons on a transparent background.
//
// Root cause: on a light Windows theme (SystemUsesLightTheme=1) the Start
// button, Task View and monochrome tray icons are dark. With a nearly
// transparent taskbar over a dark wallpaper those dark glyphs become hard to
// see. While the option is on and opacity <= 50% we temporarily force
// SystemUsesLightTheme=0 (dark taskbar, light glyphs). AppsUseLightTheme is
// never touched.
//
// External-value tracking: the user has an external night-mode mechanism that
// also changes SystemUsesLightTheme. A registry watcher (RegNotifyChangeKeyValue)
// + polling detects external writes, including a same-value 1 -> 0 write while
// we are forcing 0. The last external value is always restored on release or
// exit. A small marker file beside the INI records the pending external value
// so a killed process (leaving 0 behind) is repaired on next startup.
// ---------------------------------------------------------------------------

namespace {

constexpr int kThemeTransparentOpacity = 50; // inclusive: <= 50% is "transparent background"
const wchar_t* const kThemeValueName = L"SystemUsesLightTheme";

bool   g_themeInited   = false;
bool   g_themeBusy     = false;  // guards re-entrancy through our own broadcast
bool   g_themeOwnBroadcast = false;
ULONGLONG g_themeSuppressHintUntil = 0; // ignore our own broadcast echoes from the shell
int    g_themeExternal = 1;      // last known non-us ("external") value; Windows default is 1
bool   g_themeOverride = false;  // we wrote 0 on behalf of the option and have not restored yet
HKEY   g_themeWatchKey = nullptr;
HANDLE g_themeWatchEvent = nullptr;

bool BuildThemeMarkerPath(wchar_t* out, size_t chars) {
    InitConfigPath();
    if (!g_configPath[0]) return false;
    wchar_t dir[MAX_PATH];
    wcsncpy_s(dir, g_configPath, _TRUNCATE);
    wchar_t* slash = wcsrchr(dir, L'\\');
    if (slash) *(slash + 1) = 0;
    else dir[0] = 0;
    return swprintf_s(out, chars, L"%sLucentBar.theme", dir) > 0;
}

int ReadSystemUsesLightTheme() {
    DWORD value = 1, size = sizeof(value), type = 0;
    LONG err = RegGetValueW(HKEY_CURRENT_USER, kPersonalizeKey, kThemeValueName, RRF_RT_REG_DWORD,
                            &type, &value, &size);
    if (err != ERROR_SUCCESS) return 1; // Windows default is light.
    return value != 0 ? 1 : 0;
}

bool WriteThemeMarker(int externalLight) {
    wchar_t path[MAX_PATH];
    if (!BuildThemeMarkerPath(path, _countof(path))) return false;
    wchar_t tmp[MAX_PATH];
    if (swprintf_s(tmp, L"%s.tmp", path) <= 0) return false;

    char text[64];
    int n = sprintf_s(text, sizeof(text), "pending=1\r\nexternal=%d\r\n", externalLight);
    if (n <= 0) return false;

    HANDLE h = CreateFileW(tmp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, text, static_cast<DWORD>(n), &written, nullptr);
    FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok || written != static_cast<DWORD>(n)) {
        DeleteFileW(tmp);
        return false;
    }
    if (!MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp);
        return false;
    }
    return true;
}

bool ReadThemeMarker(int* externalLight) {
    if (externalLight) *externalLight = 1;
    wchar_t path[MAX_PATH];
    if (!BuildThemeMarkerPath(path, _countof(path))) return false;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    char raw[127] = {};
    DWORD read = 0;
    BOOL ok = ReadFile(h, raw, sizeof(raw) - 1, &read, nullptr);
    CloseHandle(h);
    if (!ok || read == 0) return false;
    raw[read] = 0;
    if (!strstr(raw, "pending=1")) return false;
    const char* ext = strstr(raw, "external=");
    if (ext && externalLight) {
        ext += 9;
        while (*ext == ' ' || *ext == '\t') ++ext;
        *externalLight = (*ext == '0') ? 0 : 1;
    }
    return true;
}

void ClearThemeMarker() {
    wchar_t path[MAX_PATH];
    if (BuildThemeMarkerPath(path, _countof(path))) DeleteFileW(path);
}

void CloseThemeWatcher() {
    if (g_themeWatchKey) { RegCloseKey(g_themeWatchKey); g_themeWatchKey = nullptr; }
    if (g_themeWatchEvent) { CloseHandle(g_themeWatchEvent); g_themeWatchEvent = nullptr; }
}

bool OpenThemeWatcher() {
    CloseThemeWatcher();
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kPersonalizeKey, 0, KEY_NOTIFY, &key) != ERROR_SUCCESS) return false;
    HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!ev) { RegCloseKey(key); return false; }
    if (RegNotifyChangeKeyValue(key, FALSE, REG_NOTIFY_CHANGE_LAST_SET, ev, TRUE) != ERROR_SUCCESS) {
        CloseHandle(ev);
        RegCloseKey(key);
        return false;
    }
    g_themeWatchKey = key;
    g_themeWatchEvent = ev;
    return true;
}

void RearmThemeWatcher() {
    if (g_themeWatchKey && g_themeWatchEvent) {
        RegNotifyChangeKeyValue(g_themeWatchKey, FALSE, REG_NOTIFY_CHANGE_LAST_SET, g_themeWatchEvent, TRUE);
    }
}

void BroadcastThemeChanged() {
    DWORD_PTR result = 0;
    g_themeOwnBroadcast = true;
    // The shell may echo WM_SETTINGCHANGE back after our broadcast; ignore
    // theme-change hints for a short window so the echo is not mistaken for a
    // user/night-mode theme switch.
    g_themeSuppressHintUntil = GetTickCount64() + 2500;
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                        reinterpret_cast<LPARAM>(L"ImmersiveColorSet"),
                        SMTO_ABORTIFHUNG, 1000, &result);
    g_themeSuppressHintUntil = GetTickCount64() + 2500;
    g_themeOwnBroadcast = false;
}

// Writes only SystemUsesLightTheme. The watcher is disarmed around our own
// write so its notification is never mistaken for an external change.
bool WriteSystemUsesLightTheme(int value) {
    CloseThemeWatcher();
    HKEY key = nullptr;
    bool ok = false;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kPersonalizeKey, 0, nullptr, 0, KEY_SET_VALUE,
                        nullptr, &key, nullptr) == ERROR_SUCCESS) {
        DWORD v = value ? 1 : 0;
        ok = RegSetValueExW(key, kThemeValueName, 0, REG_DWORD,
                            reinterpret_cast<const BYTE*>(&v), sizeof(v)) == ERROR_SUCCESS;
        RegCloseKey(key);
    }
    if (ok) BroadcastThemeChanged();
    OpenThemeWatcher();
    return ok;
}

} // namespace

void Theme_Init() {
    if (g_themeInited) return;
    g_themeInited = true;
    g_themeBusy = false;
    g_themeOwnBroadcast = false;
    g_themeOverride = false;

    int pendingExternal = 1;
    bool pending = ReadThemeMarker(&pendingExternal);
    int actual = ReadSystemUsesLightTheme();
    if (pending) {
        // Previous run was killed while forcing 0: repair to the external value
        // recorded in the marker before sampling the external state again.
        if (actual != pendingExternal) {
            WriteSystemUsesLightTheme(pendingExternal);
            actual = ReadSystemUsesLightTheme();
        }
        ClearThemeMarker();
    }
    g_themeExternal = actual;
    OpenThemeWatcher();
}

// An external WM_SETTINGCHANGE(ImmersiveColorSet) broadcast (night-mode tool,
// Settings app, etc.). RegNotifyChangeKeyValue does not signal a write of the
// same value, so an external 1 -> 0 while we already force 0 is only visible as
// this broadcast. Treat it as the external theme choice and release our claim;
// the next Theme_Update re-forces 0 if the option and opacity still want it.
void Theme_OnSystemSettingChange() {
    if (!g_themeInited || g_themeOwnBroadcast || g_themeBusy) return;
    if (GetTickCount64() < g_themeSuppressHintUntil) return; // our own broadcast echo
    int actual = ReadSystemUsesLightTheme();
    if (g_themeOverride) {
        g_themeExternal = actual;
        ClearThemeMarker();
        g_themeOverride = false;
        return;
    }
    if (actual != g_themeExternal) g_themeExternal = actual;
}

bool Theme_Update(const Config& cfg) {
    if (!g_themeInited || g_themeBusy) return false;
    g_themeBusy = true;
    bool wrote = false;

    // 1) Registry notifications from real value changes (external 0 -> 1 while
    //    we force 0, or any change while the override is inactive). A
    //    notification whose actual value is still 0 while we hold the override
    //    is our own forced value (or a same-value write); it must not be
    //    mistaken for an external 0 or the override/marker would be dropped.
    if (g_themeWatchEvent && WaitForSingleObject(g_themeWatchEvent, 0) == WAIT_OBJECT_0) {
        int observed = ReadSystemUsesLightTheme();
        if (!g_themeOverride || observed != 0) g_themeExternal = observed;
        RearmThemeWatcher();
    }

    // 2) Poll fallback for missed notifications or external changes while the
    //    watcher could not be armed.
    int actual = ReadSystemUsesLightTheme();
    if (!g_themeOverride) {
        if (actual != g_themeExternal) g_themeExternal = actual;
    } else if (actual != 0) {
        // Someone changed the value back to 1 (external took over).
        g_themeExternal = actual;
        g_themeOverride = false;
        ClearThemeMarker();
    }

    // 3) Decide whether the override should be active.
    bool wantDark = cfg.darkIcons && cfg.opacity <= kThemeTransparentOpacity && g_themeExternal == 1;
    if (wantDark) {
        if (!g_themeOverride || actual != 0) {
            WriteThemeMarker(1);
            if (WriteSystemUsesLightTheme(0)) {
                g_themeOverride = true;
                wrote = true;
            } else {
                ClearThemeMarker();
            }
        }
    } else if (g_themeOverride) {
        if (actual != g_themeExternal) {
            if (WriteSystemUsesLightTheme(g_themeExternal)) {
                wrote = true;
                ClearThemeMarker();
                g_themeOverride = false;
            }
        } else {
            ClearThemeMarker();
            g_themeOverride = false;
        }
    }
    g_themeBusy = false;
    return wrote;
}

void Theme_Shutdown() {
    if (!g_themeInited) return;
    g_themeInited = false;

    // Process one last external notification so an external dark mode switch
    // right before exit is not overwritten with a stale value. While we hold
    // the override, an observed 0 is our own forced value, not an external
    // choice: keep the recorded external value so exit restores it.
    if (g_themeWatchEvent && WaitForSingleObject(g_themeWatchEvent, 0) == WAIT_OBJECT_0) {
        int observed = ReadSystemUsesLightTheme();
        if (!g_themeOverride || observed != 0) g_themeExternal = observed;
    }
    int actual = ReadSystemUsesLightTheme();
    if (g_themeOverride) {
        if (actual != g_themeExternal) {
            g_themeBusy = true;
            if (WriteSystemUsesLightTheme(g_themeExternal)) ClearThemeMarker();
            g_themeBusy = false;
        } else {
            ClearThemeMarker();
        }
        g_themeOverride = false;
    }
    CloseThemeWatcher();
}
