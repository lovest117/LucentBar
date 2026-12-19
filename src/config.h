// LucentBar - portable INI configuration, autostart and system transparency helpers
// GPL-3.0-or-later. See LICENSE.md and THIRD_PARTY_NOTICES.md.
#pragma once
#include "common.h"

// Portable settings: LucentBar.ini beside the exe (falls back to
// %APPDATA%\LucentBar\settings.ini when the exe folder is read-only).
void Config_Load(Config& cfg);
bool Config_Save(const Config& cfg);

// HKCU\...\Run entry. No elevation required.
bool Autostart_IsEnabled();
bool Autostart_Set(bool enabled);
void Autostart_Sync(bool enabled);

// WCA accent effects are a no-op on Windows 10 when "Transparency effects"
// is disabled in Personalization. The app temporarily enables it while running.
bool SystemTransparencyGet();
bool SystemTransparencySet(bool enabled);

// Auto dark taskbar icons on a transparent background.
// Temporarily forces HKCU\...\Themes\Personalize\SystemUsesLightTheme to 0
// while darkIcons is on and opacity <= 50%, and restores the most recent
// externally chosen value afterwards. Only SystemUsesLightTheme is touched.
void Theme_Init();                        // startup crash-recovery + external value + watcher
bool Theme_Update(const Config& cfg);     // returns true if the registry value was written
void Theme_OnSystemSettingChange();       // external WM_SETTINGCHANGE(ImmersiveColorSet) hint
void Theme_Shutdown();                    // restore external value, clear marker, close watcher
