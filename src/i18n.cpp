// LucentBar - bilingual string table (Simplified Chinese + English)
// GPL-3.0-or-later. See LICENSE.md and THIRD_PARTY_NOTICES.md.
#include "i18n.h"

// Exactly two UI languages: Simplified Chinese and English.
static const wchar_t* const kStrings[2][STR_COUNT] = {
    // Simplified Chinese
    {
        L"透明任务栏 · 居中图标",                 // SUBTITLE
        L"效果",                                   // EFFECT
        L"清除",                                   // MODE_CLEAR
        L"模糊",                                   // MODE_BLUR
        L"亚克力",                                 // MODE_ACRYLIC
        L"完全透明，仅保留所选色调",               // CLEAR_DESC
        L"保留背景光影的柔和模糊",                 // BLUR_DESC
        L"带细腻颗粒的亚克力质感",                 // ACRYLIC_DESC
        L"颜色",                                   // COLOR
        L"自定义…",                                // CUSTOM
        L"不透明度",                               // OPACITY
        L"居中任务栏图标",                         // CENTER
        L"图标增减时平滑重排并保持居中",           // CENTER_DESC
        L"开机自动启动",                           // AUTOSTART
        L"登录后静默运行在系统托盘",               // AUTOSTART_DESC
        L"低不透明度时自动切换深色任务栏图标",     // DARK_ICONS
        L"不透明度 ≤ 50% 时启用，图标更清晰",      // DARK_ICONS_DESC
        L"实时预览",                               // LIVE_PREVIEW
        L"更改即时生效并自动保存",                 // STATUS
        L"完成",                                   // DONE
        L"恢复默认外观",                           // RESET
        L"设置…",                                  // SETTINGS
        L"退出",                                   // EXIT
        L"Switch to English",                      // SWITCH_LANG (one click)
        L"LucentBar — 透明任务栏与图标居中", // TRAY_TIP
        L"不支持的 Windows 版本",                 // UNSUPPORTED_TITLE
        L"LucentBar 仅支持 Windows 10（版本 2004 及以上）。", // UNSUPPORTED_TEXT
        L"选择任务栏色调",                         // COLOR_TITLE
        L"无法更改开机自启",                       // AUTOSTART_FAILED_TITLE
        L"写入当前用户启动项失败，请检查权限后重试。" // AUTOSTART_FAILED_TEXT
    },
    // English
    {
        L"Translucent taskbar · Centered icons",
        L"Effect",
        L"Clear",
        L"Blur",
        L"Acrylic",
        L"Fully transparent, with an optional tint",
        L"Soft blur that keeps the light behind it",
        L"Acrylic depth with a subtle grain",
        L"Color",
        L"Custom…",
        L"Opacity",
        L"Center taskbar icons",
        L"Reflow smoothly as icons are added or removed",
        L"Start with Windows",
        L"Run quietly in the tray after sign-in",
        L"Auto dark taskbar icons",
        L"On transparent background (opacity ≤ 50%)",
        L"Live preview",
        L"Changes apply live and save automatically",
        L"Done",
        L"Reset appearance",
        L"Settings…",
        L"Exit",
        L"切换为简体中文",
        L"LucentBar — translucent taskbar, centered icons",
        L"Unsupported Windows version",
        L"LucentBar supports Windows 10 (version 2004 or later) only.",
        L"Choose taskbar tint",
        L"Could not change startup setting",
        L"Failed to update the current user's startup entry. Check permissions and try again."
    }
};

const wchar_t* T(StrId id) {
    if (id < 0 || id >= STR_COUNT) return L"";
    int lang = (g_uiLang == LANG_EN) ? LANG_EN : LANG_ZH;
    return kStrings[lang][id];
}

const wchar_t* ModeName(int mode) {
    if (mode == MODE_CLEAR) return T(STR_MODE_CLEAR);
    if (mode == MODE_BLUR) return T(STR_MODE_BLUR);
    return T(STR_MODE_ACRYLIC);
}
