// GPL-3.0-or-later. See LICENSE.md and THIRD_PARTY_NOTICES.md.
// LucentBar - native Win32 settings window, tray icon and popup menu.
// Native Win32 window with GDI text and GDI+ anti-aliased shapes (ships with Windows,
// no XAML, no WinUI, no external UI library) to keep a single small exe.

#include "ui.h"
#include "config.h"
#include "i18n.h"
#include "taskbar.h"

#include <commdlg.h>
#include <dwmapi.h>
#include <objbase.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <windowsx.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

namespace {

constexpr int kLogicalW = 440;
constexpr int kLogicalH = 676;
constexpr UINT_PTR kTimerSave = 1;
constexpr UINT_PTR kTimerTray = 2;
constexpr UINT_PTR kTimerTrim = 3;
constexpr UINT_PTR kTimerTheme = 4;

constexpr int HIT_NONE = 0;
constexpr int HIT_MODE0 = 1;
constexpr int HIT_MODE1 = 2;
constexpr int HIT_MODE2 = 3;
constexpr int HIT_SWATCH0 = 10; // 10..17
constexpr int HIT_CUSTOM = 20;
constexpr int HIT_SLIDER = 21;
constexpr int HIT_CENTER = 22;
constexpr int HIT_AUTOSTART = 23;
constexpr int HIT_DARKICONS = 24;
constexpr int HIT_RESET = 25;
constexpr int HIT_DONE = 26;

// Palette
constexpr COLORREF kWindowBg   = RGB(244, 245, 247);
constexpr COLORREF kCardBg     = RGB(255, 255, 255);
constexpr COLORREF kBorder     = RGB(228, 231, 236);
constexpr COLORREF kDivider    = RGB(238, 240, 244);
constexpr COLORREF kText       = RGB(23, 26, 31);
constexpr COLORREF kText2      = RGB(105, 113, 126);
constexpr COLORREF kAccent     = RGB(63, 107, 232);
constexpr COLORREF kAccentHov  = RGB(47, 89, 210);
constexpr COLORREF kAccentSoft = RGB(234, 240, 255);
constexpr COLORREF kSegBg      = RGB(236, 239, 243);
constexpr COLORREF kSegBorder  = RGB(221, 226, 234);
constexpr COLORREF kTrack      = RGB(226, 230, 236);
constexpr COLORREF kSwitchOff  = RGB(202, 209, 219);
constexpr COLORREF kHeaderTop  = RGB(23, 26, 31);
constexpr COLORREF kHeaderBot  = RGB(35, 40, 48);
constexpr COLORREF kHeaderSub  = RGB(174, 182, 194);

const COLORREF kPresets[8] = {
    RGB(0x20, 0x24, 0x2B), // graphite (default)
    RGB(0x00, 0x00, 0x00), // black
    RGB(0x1D, 0x35, 0x57), // navy
    RGB(0x0F, 0x76, 0x6E), // teal
    RGB(0x5B, 0x3E, 0x69), // plum
    RGB(0x7C, 0x4A, 0x2D), // amber brown
    RGB(0xD9, 0xDE, 0xE7), // light gray
    RGB(0xF5, 0xF5, 0xF5)  // white
};

Config g_uiCfg;
int    g_dpi = 96;
bool   g_trayAdded = false;
bool   g_trackingMouse = false;
bool   g_draggingSlider = false;
bool   g_shownOnce = false;
int    g_hover = HIT_NONE;
NOTIFYICONDATAW g_nid = {};

HFONT g_fTitle = nullptr;
HFONT g_fSub = nullptr;
HFONT g_fSection = nullptr;
HFONT g_fBody = nullptr;
HFONT g_fSmall = nullptr;
HFONT g_fButton = nullptr;

inline int S(int v) { return MulDiv(v, g_dpi, 96); }

inline RECT R(int x, int y, int w, int h) {
    RECT r = { S(x), S(y), S(x + w), S(y + h) };
    return r;
}

inline int ClampInt(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline BYTE ClampByte(int v) {
    return static_cast<BYTE>(v < 0 ? 0 : (v > 255 ? 255 : v));
}

COLORREF Blend(COLORREF fg, COLORREF bg, int alpha) {
    int a = ClampInt(alpha, 0, 255);
    int inv = 255 - a;
    return RGB((GetRValue(fg) * a + GetRValue(bg) * inv + 127) / 255,
               (GetGValue(fg) * a + GetGValue(bg) * inv + 127) / 255,
               (GetBValue(fg) * a + GetBValue(bg) * inv + 127) / 255);
}

COLORREF Adjust(COLORREF c, int delta) {
    return RGB(ClampByte(GetRValue(c) + delta), ClampByte(GetGValue(c) + delta), ClampByte(GetBValue(c) + delta));
}

bool SameColor(COLORREF a, COLORREF b) {
    return GetRValue(a) == GetRValue(b) && GetGValue(a) == GetGValue(b) && GetBValue(a) == GetBValue(b);
}

void DeleteFonts() {
    HFONT* fonts[] = { &g_fTitle, &g_fSub, &g_fSection, &g_fBody, &g_fSmall, &g_fButton };
    for (HFONT* f : fonts) {
        if (*f) { DeleteObject(*f); *f = nullptr; }
    }
}

HFONT MakeFont(int px, int weight, const wchar_t* face) {
    return CreateFontW(-S(px), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, face);
}

void CreateFonts() {
    DeleteFonts();
    const wchar_t* face = (g_uiLang == LANG_ZH) ? L"Microsoft YaHei UI" : L"Segoe UI";
    g_fTitle   = MakeFont(19, FW_SEMIBOLD, face);
    g_fSub     = MakeFont(12, FW_NORMAL, face);
    g_fSection = MakeFont(14, FW_SEMIBOLD, face);
    g_fBody    = MakeFont(14, FW_NORMAL, face);
    g_fSmall   = MakeFont(12, FW_NORMAL, face);
    g_fButton  = MakeFont(14, FW_SEMIBOLD, face);
}

// ---------- GDI+ shape helpers (anti-aliased fills and strokes) ----------

ULONG_PTR g_gdiplusToken = 0;

Gdiplus::GraphicsPath* MakeRoundPath(float x, float y, float w, float h, float radius) {
    if (radius < 0.0f) radius = 0.0f;
    float lim = (w < h ? w : h) / 2.0f;
    if (radius > lim) radius = lim;
    float d = radius * 2.0f;
    Gdiplus::GraphicsPath* path = new Gdiplus::GraphicsPath();
    if (d <= 0.01f) {
        path->AddRectangle(Gdiplus::RectF(x, y, w, h));
        return path;
    }
    path->AddArc(x, y, d, d, 180.0f, 90.0f);
    path->AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path->AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path->AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path->CloseFigure();
    return path;
}

void FillSolid(HDC dc, const RECT& r, COLORREF color) {
    HBRUSH br = CreateSolidBrush(color);
    FillRect(dc, &r, br);
    DeleteObject(br);
}

void FillRound(HDC dc, const RECT& r, int radius, COLORREF fill, COLORREF border, int borderPx = 1) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    float w = static_cast<float>(r.right - r.left);
    float h = static_cast<float>(r.bottom - r.top);
    if (w <= 0.0f || h <= 0.0f) return;
    Gdiplus::GraphicsPath* path = MakeRoundPath(static_cast<float>(r.left), static_cast<float>(r.top),
                                                w, h, static_cast<float>(radius));
    Gdiplus::SolidBrush brush(Gdiplus::Color(255, GetRValue(fill), GetGValue(fill), GetBValue(fill)));
    g.FillPath(&brush, path);
    if (border != CLR_INVALID && borderPx > 0) {
        float bw = static_cast<float>(borderPx);
        Gdiplus::GraphicsPath* stroke = MakeRoundPath(static_cast<float>(r.left) + bw / 2.0f,
                                                      static_cast<float>(r.top) + bw / 2.0f,
                                                      w - bw, h - bw,
                                                      static_cast<float>(radius) - bw / 2.0f);
        Gdiplus::Pen pen(Gdiplus::Color(255, GetRValue(border), GetGValue(border), GetBValue(border)), bw);
        g.DrawPath(&pen, stroke);
        delete stroke;
    }
    delete path;
}

void StrokeRound(HDC dc, const RECT& r, int radius, COLORREF border, int borderPx = 1) {
    if (border == CLR_INVALID || borderPx <= 0) return;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    float w = static_cast<float>(r.right - r.left);
    float h = static_cast<float>(r.bottom - r.top);
    if (w <= 0.0f || h <= 0.0f) return;
    float bw = static_cast<float>(borderPx);
    Gdiplus::GraphicsPath* path = MakeRoundPath(static_cast<float>(r.left) + bw / 2.0f,
                                                static_cast<float>(r.top) + bw / 2.0f,
                                                w - bw, h - bw,
                                                static_cast<float>(radius) - bw / 2.0f);
    Gdiplus::Pen pen(Gdiplus::Color(255, GetRValue(border), GetGValue(border), GetBValue(border)), bw);
    g.DrawPath(&pen, path);
    delete path;
}

void FillCircle(HDC dc, int cx, int cy, int radius, COLORREF fill, COLORREF border, int borderPx = 1) {
    if (radius <= 0) return;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    float d = static_cast<float>(radius * 2);
    Gdiplus::SolidBrush brush(Gdiplus::Color(255, GetRValue(fill), GetGValue(fill), GetBValue(fill)));
    g.FillEllipse(&brush, static_cast<float>(cx - radius), static_cast<float>(cy - radius), d, d);
    if (border != CLR_INVALID && borderPx > 0) {
        float bw = static_cast<float>(borderPx);
        float rr = static_cast<float>(radius) - bw / 2.0f;
        if (rr > 0.0f) {
            Gdiplus::Pen pen(Gdiplus::Color(255, GetRValue(border), GetGValue(border), GetBValue(border)), bw);
            g.DrawEllipse(&pen, static_cast<float>(cx) - rr, static_cast<float>(cy) - rr, rr * 2.0f, rr * 2.0f);
        }
    }
}

void VGradient(HDC dc, const RECT& r, COLORREF top, COLORREF bottom) {
    TRIVERTEX v[2];
    v[0].x = r.left;  v[0].y = r.top;
    v[0].Red = static_cast<COLOR16>(GetRValue(top) << 8);
    v[0].Green = static_cast<COLOR16>(GetGValue(top) << 8);
    v[0].Blue = static_cast<COLOR16>(GetBValue(top) << 8);
    v[0].Alpha = 0xFF00;
    v[1].x = r.right; v[1].y = r.bottom;
    v[1].Red = static_cast<COLOR16>(GetRValue(bottom) << 8);
    v[1].Green = static_cast<COLOR16>(GetGValue(bottom) << 8);
    v[1].Blue = static_cast<COLOR16>(GetBValue(bottom) << 8);
    v[1].Alpha = 0xFF00;
    GRADIENT_RECT g = { 0, 1 };
    GradientFill(dc, v, 2, &g, 1, GRADIENT_FILL_RECT_V);
}

void HGradient(HDC dc, const RECT& r, COLORREF left, COLORREF right) {
    TRIVERTEX v[2];
    v[0].x = r.left;  v[0].y = r.top;
    v[0].Red = static_cast<COLOR16>(GetRValue(left) << 8);
    v[0].Green = static_cast<COLOR16>(GetGValue(left) << 8);
    v[0].Blue = static_cast<COLOR16>(GetBValue(left) << 8);
    v[0].Alpha = 0xFF00;
    v[1].x = r.right; v[1].y = r.bottom;
    v[1].Red = static_cast<COLOR16>(GetRValue(right) << 8);
    v[1].Green = static_cast<COLOR16>(GetGValue(right) << 8);
    v[1].Blue = static_cast<COLOR16>(GetBValue(right) << 8);
    v[1].Alpha = 0xFF00;
    GRADIENT_RECT g = { 0, 1 };
    GradientFill(dc, v, 2, &g, 1, GRADIENT_FILL_RECT_H);
}

void DrawStr(HDC dc, const wchar_t* text, RECT r, COLORREF color, HFONT font, UINT flags) {
    if (!text || !*text) return;
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &r, flags | DT_NOPREFIX);
    SelectObject(dc, oldFont);
}

void DrawHLine(HDC dc, int x1, int x2, int y, COLORREF color) {
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ old = SelectObject(dc, pen);
    MoveToEx(dc, x1, y, nullptr);
    LineTo(dc, x2, y);
    SelectObject(dc, old);
    DeleteObject(pen);
}

// ---------- Layout helpers ----------

RECT SegRect() { return R(24, 242, 392, 36); }

// Color row sits on its own control line below the section label/hex:
//   label + hex  y = 308..326
//   swatches + Custom button centred at y = 348 (ring/button span 332..364)
// Keeping the label above the 15 px selection ring avoids overlap at every DPI.
RECT SwatchRect(int i) {
    int cx = S(39 + i * 35);
    int cy = S(348);
    int r = S(15);
    RECT rc = { cx - r, cy - r, cx + r, cy + r };
    return rc;
}

RECT CustomBtnRect() { return R(312, 332, 104, 32); }

RECT SliderHitRect() { return R(22, 386, 396, 32); }

void SliderTrack(int& left, int& right, int& cy, int& halfH) {
    left = S(33);
    right = S(407);
    cy = S(401);
    halfH = S(4);
}

RECT ToggleRowRect(int index) { return R(24, 432 + index * 52, 392, 52); }

RECT SwitchRect(int index) {
    return R(372, 446 + index * 52, 44, 24);
}

RECT ResetRect() { return R(24, 626, 140, 34); }
RECT DoneRect()  { return R(336, 626, 80, 34); }

bool IsInteractiveHit(int hit) {
    return hit != HIT_NONE;
}

int HitTest(POINT pt) {
    RECT seg = SegRect();
    if (PtInRect(&seg, pt)) {
        int each = (seg.right - seg.left) / 3;
        int idx = (pt.x - seg.left) / (each > 0 ? each : 1);
        idx = ClampInt(idx, 0, 2);
        return HIT_MODE0 + idx;
    }
    for (int i = 0; i < 8; ++i) {
        RECT rc = SwatchRect(i);
        if (PtInRect(&rc, pt)) return HIT_SWATCH0 + i;
    }
    RECT custom = CustomBtnRect();
    if (PtInRect(&custom, pt)) return HIT_CUSTOM;
    RECT slider = SliderHitRect();
    if (PtInRect(&slider, pt)) return HIT_SLIDER;
    RECT row0 = ToggleRowRect(0);
    if (PtInRect(&row0, pt)) return HIT_CENTER;
    RECT row1 = ToggleRowRect(1);
    if (PtInRect(&row1, pt)) return HIT_AUTOSTART;
    RECT row2 = ToggleRowRect(2);
    if (PtInRect(&row2, pt)) return HIT_DARKICONS;
    RECT reset = ResetRect();
    if (PtInRect(&reset, pt)) return HIT_RESET;
    RECT done = DoneRect();
    if (PtInRect(&done, pt)) return HIT_DONE;
    return HIT_NONE;
}

// ---------- Configuration change plumbing ----------

void UpdateTrayTip() {
    if (!g_trayAdded) return;
    swprintf_s(g_nid.szTip, L"%s · %s", T(STR_TRAY_TIP), ModeName(g_uiCfg.mode));
    g_nid.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
}

void SaveNow() {
    if (g_hMainWnd) KillTimer(g_hMainWnd, kTimerSave);
    Config_Save(g_uiCfg);
    if (g_hMainWnd && !IsWindowVisible(g_hMainWnd)) TrimWorkingSet();
}

void ScheduleSave() {
    if (!g_hMainWnd) return;
    KillTimer(g_hMainWnd, kTimerSave);
    SetTimer(g_hMainWnd, kTimerSave, 400, nullptr);
}

void CommitChange(bool repaint = true) {
    PublishConfig(g_uiCfg);
    Taskbar_NotifyConfigChanged();
    if (Theme_Update(g_uiCfg)) Taskbar_NotifySystemChanged();
    UpdateTrayTip();
    ScheduleSave();
    if (repaint && g_hMainWnd && IsWindowVisible(g_hMainWnd)) {
        InvalidateRect(g_hMainWnd, nullptr, FALSE);
    }
}

void SetMode(int mode) {
    if (g_uiCfg.mode == mode) return;
    g_uiCfg.mode = mode;
    CommitChange();
}

void SetColor(COLORREF color) {
    if (SameColor(g_uiCfg.color, color)) return;
    g_uiCfg.color = color;
    CommitChange();
}

void SetOpacityFromX(int x) {
    int left, right, cy, halfH;
    SliderTrack(left, right, cy, halfH);
    int clamped = ClampInt(x, left, right);
    int pct = right > left ? MulDiv(clamped - left, 100, right - left) : 0;
    if (pct != g_uiCfg.opacity) {
        g_uiCfg.opacity = pct;
        CommitChange();
    }
}

bool SetAutostartChecked(bool enabled) {
    if (!Autostart_Set(enabled)) {
        MessageBoxW(g_hMainWnd, T(STR_AUTOSTART_FAILED_TEXT), T(STR_AUTOSTART_FAILED_TITLE),
                    MB_OK | MB_ICONWARNING);
        return false;
    }
    g_uiCfg.autostart = enabled;
    CommitChange();
    return true;
}

void ToggleCenter() {
    g_uiCfg.center = !g_uiCfg.center;
    CommitChange();
}

void ToggleDarkIcons() {
    g_uiCfg.darkIcons = !g_uiCfg.darkIcons;
    CommitChange();
}

void ResetAppearance() {
    g_uiCfg.mode = MODE_ACRYLIC;
    g_uiCfg.color = kPresets[0];
    g_uiCfg.opacity = 72;
    CommitChange();
}

void ToggleLanguage() {
    g_uiCfg.lang = (g_uiCfg.lang == LANG_ZH) ? LANG_EN : LANG_ZH;
    g_uiLang = g_uiCfg.lang;
    CreateFonts();
    CommitChange();
}

void OpenColorDialog() {
    COLORREF customs[16] = {};
    CHOOSECOLORW cc = {};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = g_hMainWnd;
    cc.lpCustColors = customs;
    cc.rgbResult = g_uiCfg.color;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) {
        SetColor(cc.rgbResult);
    }
}

// ---------- Tray ----------

bool TrayAdd() {
    if (!g_hMainWnd) return false;
    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_hMainWnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(1));
    swprintf_s(g_nid.szTip, L"%s · %s", T(STR_TRAY_TIP), ModeName(g_uiCfg.mode));

    BOOL ok = Shell_NotifyIconW(NIM_ADD, &g_nid);
    if (ok) {
        g_trayAdded = true;
        KillTimer(g_hMainWnd, kTimerTray);
    } else {
        g_trayAdded = false;
        SetTimer(g_hMainWnd, kTimerTray, 1000, nullptr);
    }
    return ok != FALSE;
}

void TrayRemove() {
    if (g_hMainWnd) KillTimer(g_hMainWnd, kTimerTray);
    if (g_trayAdded) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        g_trayAdded = false;
    }
}

void ShowTrayMenu() {
    if (!g_hMainWnd) return;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    AppendMenuW(menu, MF_STRING | (g_uiCfg.mode == MODE_CLEAR ? MF_CHECKED : 0), ID_MODE_CLEAR, T(STR_MODE_CLEAR));
    AppendMenuW(menu, MF_STRING | (g_uiCfg.mode == MODE_BLUR ? MF_CHECKED : 0), ID_MODE_BLUR, T(STR_MODE_BLUR));
    AppendMenuW(menu, MF_STRING | (g_uiCfg.mode == MODE_ACRYLIC ? MF_CHECKED : 0), ID_MODE_ACRYLIC, T(STR_MODE_ACRYLIC));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (g_uiCfg.center ? MF_CHECKED : 0), ID_TOGGLE_CENTER, T(STR_CENTER));
    AppendMenuW(menu, MF_STRING | (g_uiCfg.autostart ? MF_CHECKED : 0), ID_TOGGLE_AUTOSTART, T(STR_AUTOSTART));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_OPEN_SETTINGS, T(STR_SETTINGS));
    AppendMenuW(menu, MF_STRING, ID_TOGGLE_LANG, T(STR_SWITCH_LANG));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_EXIT, T(STR_EXIT));
    SetMenuDefaultItem(menu, ID_OPEN_SETTINGS, FALSE);

    POINT pt = {};
    GetCursorPos(&pt);

    // Standard tray popup protocol: foreground first, then TrackPopupMenu,
    // then a dummy WM_NULL so the menu dismisses correctly.
    SetForegroundWindow(g_hMainWnd);
    TrackPopupMenuEx(menu, TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_BOTTOMALIGN, pt.x, pt.y, g_hMainWnd, nullptr);
    PostMessageW(g_hMainWnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

// ---------- Painting ----------

void PaintPreview(HDC dc, const RECT& card) {
    const COLORREF wl = RGB(29, 92, 98);
    const COLORREF wr = RGB(168, 110, 80);
    const int radius = S(12);

    // Render the preview into an offscreen bitmap at its final window
    // coordinates, then composite it through an anti-aliased rounded path.
    // (A GDI clipping region would leave stair-stepped corners.)
    const int bw = card.right;
    const int bh = card.bottom;
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, bw, bh);
    if (mem && bmp) {
        HGDIOBJ oldBmp = SelectObject(mem, bmp);

        // Simulated backdrop: dusk gradient with a soft sun.
        RECT backdrop = { card.left, card.top, card.right, card.bottom };
        HGradient(mem, backdrop, wl, wr);
        {
            int cx = card.right - S(74);
            int cy = card.top + S(28);
            int rr = S(26);
            COLORREF sun = Blend(RGB(255, 222, 181), RGB(168, 110, 80), 90);
            FillCircle(mem, cx, cy, rr, sun, CLR_INVALID);
        }
        // A translucent-looking band low in the backdrop for depth.
        {
            RECT dune = { card.left, card.bottom - S(44), card.right, card.bottom };
            HGradient(mem, dune, Blend(RGB(15, 54, 58), wl, 90), Blend(RGB(85, 48, 36), wr, 70));
        }

        int stripH = S(28);
        RECT strip = { card.left, card.bottom - stripH, card.right, card.bottom };
        int alpha = (ClampInt(g_uiCfg.opacity, 0, 100) * 255 + 50) / 100;
        COLORREF tint = g_uiCfg.color;
        COLORREF avg = Blend(wl, wr, 128);
        COLORREF base = Blend(tint, avg, alpha);

        if (g_uiCfg.mode == MODE_CLEAR) {
            // No blur: the backdrop gradient is visible through the tint.
            COLORREF lcol = Blend(tint, wl, alpha);
            COLORREF rcol = Blend(tint, wr, alpha);
            HGradient(mem, strip, lcol, rcol);
        } else {
            // Blur / Acrylic: backdrop detail is smoothed to its average tone.
            COLORREF topCol = Adjust(base, 12);
            COLORREF botCol = Adjust(base, -10);
            VGradient(mem, strip, topCol, botCol);
            if (g_uiCfg.mode == MODE_ACRYLIC) {
                COLORREF grain = Adjust(base, 26);
                int stepY = S(7), stepX = S(11);
                int row = 0;
                for (int y = strip.top + S(4); y < strip.bottom - S(2); y += stepY, ++row) {
                    for (int x = strip.left + ((row & 1) ? S(5) : S(10)); x < strip.right - S(2); x += stepX) {
                        SetPixel(mem, x, y, grain);
                        SetPixel(mem, x + 1, y, Adjust(base, 16));
                    }
                }
            }
        }

        if (g_uiCfg.mode != MODE_CLEAR || alpha > 0) {
            COLORREF line = Adjust(base, 38);
            DrawHLine(mem, strip.left, strip.right, strip.top, line);
        }

        int midY = (strip.top + strip.bottom) / 2;

        // Start glyph (four small squares), subtle and aligned with real taskbar.
        {
            int sq = S(3), gap = S(2), bx = card.left + S(16), by = midY - (sq + gap / 2);
            for (int iy = 0; iy < 2; ++iy) {
                for (int ix = 0; ix < 2; ++ix) {
                    RECT r = { bx + ix * (sq + gap), by + iy * (sq + gap), bx + ix * (sq + gap) + sq, by + iy * (sq + gap) + sq };
                    FillSolid(mem, r, RGB(238, 243, 252));
                }
            }
        }

        // Centered app icons.
        {
            const int count = 5;
            int sz = S(14), gap = S(9);
            int total = count * sz + (count - 1) * gap;
            int x0 = (card.left + card.right) / 2 - total / 2;
            int y0 = midY - sz / 2;
            const COLORREF cols[5] = {
                RGB(240, 245, 255), RGB(109, 156, 255), RGB(240, 245, 255),
                RGB(246, 194, 121), RGB(240, 245, 255)
            };
            for (int i = 0; i < count; ++i) {
                RECT r = { x0 + i * (sz + gap), y0, x0 + i * (sz + gap) + sz, y0 + sz };
                FillRound(mem, r, S(3), cols[i], CLR_INVALID);
                RECT hi = { r.left + S(2), r.top + S(2), r.right - S(2), r.top + S(4) };
                FillSolid(mem, hi, Blend(RGB(255, 255, 255), cols[i], 90));
            }
        }

        // Tray dots at right.
        {
            int cy = midY;
            for (int i = 0; i < 3; ++i) {
                int cx = card.right - S(18) - (2 - i) * S(9);
                FillCircle(mem, cx, cy, S(2), RGB(228, 235, 247), CLR_INVALID);
            }
        }

        // "Live preview" chip.
        {
            const wchar_t* label = T(STR_LIVE_PREVIEW);
            HGDIOBJ oldFont = SelectObject(mem, g_fSmall);
            SIZE textSize = {};
            GetTextExtentPoint32W(mem, label, static_cast<int>(wcslen(label)), &textSize);
            SelectObject(mem, oldFont);
            RECT chip = { card.left + S(10), card.top + S(10), card.left + S(10) + textSize.cx + S(16), card.top + S(10) + S(21) };
            FillRound(mem, chip, S(6), RGB(18, 22, 28), CLR_INVALID);
            RECT tr = chip;
            DrawStr(mem, label, tr, RGB(240, 244, 250), g_fSmall, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        SelectObject(mem, oldBmp);
        {
            Gdiplus::Bitmap tex(bmp, nullptr);
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::TextureBrush brush(&tex, Gdiplus::WrapModeClamp);
            Gdiplus::GraphicsPath* path = MakeRoundPath(
                static_cast<float>(card.left), static_cast<float>(card.top),
                static_cast<float>(card.right - card.left), static_cast<float>(card.bottom - card.top),
                static_cast<float>(radius));
            g.FillPath(&brush, path);
            delete path;
        }
    }
    if (bmp) DeleteObject(bmp);
    if (mem) DeleteDC(mem);

    // Rounded border on top (anti-aliased).
    StrokeRound(dc, card, radius, RGB(214, 219, 227), 1);
}

void PaintSegmented(HDC dc) {
    RECT total = SegRect();
    FillRound(dc, total, S(9), kSegBg, CLR_INVALID);

    int each = (total.right - total.left) / 3;
    const StrId labels[3] = { STR_MODE_CLEAR, STR_MODE_BLUR, STR_MODE_ACRYLIC };
    for (int i = 0; i < 3; ++i) {
        RECT r = { total.left + i * each, total.top, total.left + (i + 1) * each, total.bottom };
        if (i == 2) r.right = total.right;
        bool selected = (g_uiCfg.mode == i);
        int hit = HIT_MODE0 + i;

        if (selected) {
            RECT inner = r;
            InflateRect(&inner, -S(2), -S(2));
            FillRound(dc, inner, S(8), RGB(255, 255, 255), kSegBorder, 1);
        } else if (g_hover == hit) {
            RECT inner = r;
            InflateRect(&inner, -S(2), -S(2));
            FillRound(dc, inner, S(8), RGB(244, 247, 251), CLR_INVALID);
        }

        DrawStr(dc, T(labels[i]), r, selected ? kText : kText2, selected ? g_fButton : g_fBody,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

void PaintSwitch(HDC dc, const RECT& sw, bool on, bool hovered) {
    int radius = (sw.bottom - sw.top) / 2;
    COLORREF fill = on ? (hovered ? kAccentHov : kAccent) : (hovered ? RGB(180, 189, 202) : kSwitchOff);
    FillRound(dc, sw, radius, fill, CLR_INVALID);
    int knobR = radius - S(3);
    int knobX = on ? (sw.right - radius) : (sw.left + radius);
    int knobY = (sw.top + sw.bottom) / 2;
    FillCircle(dc, knobX, knobY + S(1), knobR, RGB(205, 211, 221), CLR_INVALID); // subtle shadow
    FillCircle(dc, knobX, knobY, knobR, RGB(255, 255, 255), CLR_INVALID);
}

void PaintUi(HDC dc, const RECT& client) {
    int w = client.right;
    FillSolid(dc, client, kWindowBg);

    // Header
    RECT header = { 0, 0, w, S(84) };
    VGradient(dc, header, kHeaderTop, kHeaderBot);

    RECT logo = R(24, 26, 32, 32);
    FillRound(dc, logo, S(9), RGB(45, 52, 64), RGB(74, 85, 102), 1);
    {
        int lx = logo.left + (logo.right - logo.left) / 2;
        int ly = logo.top + (logo.bottom - logo.top) / 2;
        FillCircle(dc, lx - S(6), ly, S(2), RGB(236, 241, 250), CLR_INVALID);
        FillCircle(dc, lx, ly, S(2), RGB(126, 168, 255), CLR_INVALID);
        FillCircle(dc, lx + S(6), ly, S(2), RGB(236, 241, 250), CLR_INVALID);
    }
    DrawStr(dc, kAppName, R(66, 20, 350, 26), RGB(248, 250, 252), g_fTitle,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    DrawStr(dc, T(STR_SUBTITLE), R(66, 45, 350, 20), kHeaderSub, g_fSub,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // Preview card
    PaintPreview(dc, R(24, 98, 392, 112));

    // Effect
    DrawStr(dc, T(STR_EFFECT), R(26, 222, 200, 18), kText, g_fSection,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    PaintSegmented(dc);
    const StrId descs[3] = { STR_MODE_CLEAR_DESC, STR_MODE_BLUR_DESC, STR_MODE_ACRYLIC_DESC };
    DrawStr(dc, T(descs[ClampInt(g_uiCfg.mode, 0, 2)]), R(28, 283, 388, 18), kText2, g_fSmall,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // Color: section label + hex on the label line, swatches/custom on the row below.
    DrawStr(dc, T(STR_COLOR), R(26, 308, 120, 18), kText, g_fSection,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    {
        wchar_t hex[16];
        swprintf_s(hex, L"#%02X%02X%02X", GetRValue(g_uiCfg.color), GetGValue(g_uiCfg.color), GetBValue(g_uiCfg.color));
        DrawStr(dc, hex, R(280, 308, 136, 18), kText2, g_fSmall,
                DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
    for (int i = 0; i < 8; ++i) {
        RECT rc = SwatchRect(i);
        int cx = (rc.left + rc.right) / 2;
        int cy = (rc.top + rc.bottom) / 2;
        int r = S(11);
        bool selected = SameColor(g_uiCfg.color, kPresets[i]);
        bool hovered = (g_hover == HIT_SWATCH0 + i);
        if (selected) {
            FillCircle(dc, cx, cy, r + S(4), kWindowBg, kAccent, S(2));
        } else if (hovered) {
            FillCircle(dc, cx, cy, r + S(3), kWindowBg, RGB(150, 170, 210), S(1));
        }
        COLORREF border = (GetRValue(kPresets[i]) > 220 && GetGValue(kPresets[i]) > 220) ? RGB(200, 205, 213) : RGB(190, 197, 208);
        FillCircle(dc, cx, cy, r, kPresets[i], border, 1);
    }

    // Custom color button
    {
        RECT b = CustomBtnRect();
        bool hov = (g_hover == HIT_CUSTOM);
        FillRound(dc, b, S(8), hov ? kAccentSoft : RGB(255, 255, 255), hov ? RGB(180, 198, 238) : RGB(219, 224, 232), 1);
        DrawStr(dc, T(STR_CUSTOM), b, hov ? kAccent : kText, g_fBody, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // Opacity
    DrawStr(dc, T(STR_OPACITY), R(26, 370, 140, 18), kText, g_fSection,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    {
        wchar_t pct[8];
        swprintf_s(pct, L"%d%%", g_uiCfg.opacity);
        DrawStr(dc, pct, R(330, 370, 86, 18), kText2, g_fSmall,
                DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
    {
        int left, right, cy, halfH;
        SliderTrack(left, right, cy, halfH);
        RECT track = { left, cy - halfH, right, cy + halfH };
        FillRound(dc, track, halfH, kTrack, CLR_INVALID);
        int knobX = left + MulDiv(right - left, ClampInt(g_uiCfg.opacity, 0, 100), 100);
        if (knobX > left + halfH) {
            RECT fill = { left, cy - halfH, knobX, cy + halfH };
            FillRound(dc, fill, halfH, kAccent, CLR_INVALID);
        }
        int knobR = S(9);
        bool active = g_draggingSlider || g_hover == HIT_SLIDER;
        if (active) FillCircle(dc, knobX, cy, knobR + S(4), kAccentSoft, CLR_INVALID);
        FillCircle(dc, knobX, cy + S(1), knobR, RGB(210, 216, 226), CLR_INVALID);
        FillCircle(dc, knobX, cy, knobR, RGB(255, 255, 255), active ? kAccent : RGB(191, 200, 214), active ? S(2) : 1);
    }

    // Toggle card (three rows: center, autostart, auto dark icons)
    RECT card = R(24, 432, 392, 156);
    FillRound(dc, card, S(12), kCardBg, kBorder, 1);
    DrawHLine(dc, S(40), S(416), S(484), kDivider);
    DrawHLine(dc, S(40), S(416), S(536), kDivider);

    {
        const int rowHits[3] = { HIT_CENTER, HIT_AUTOSTART, HIT_DARKICONS };
        const StrId rowLabels[3] = { STR_CENTER, STR_AUTOSTART, STR_DARK_ICONS };
        const StrId rowDescs[3] = { STR_CENTER_DESC, STR_AUTOSTART_DESC, STR_DARK_ICONS_DESC };
        const bool rowValues[3] = { g_uiCfg.center, g_uiCfg.autostart, g_uiCfg.darkIcons };
        for (int i = 0; i < 3; ++i) {
            if (g_hover == rowHits[i]) {
                RECT r = ToggleRowRect(i); InflateRect(&r, -S(4), -S(3));
                FillRound(dc, r, S(8), RGB(247, 249, 252), CLR_INVALID);
            }
            DrawStr(dc, T(rowLabels[i]), R(40, 438 + i * 52, 310, 20), kText, g_fBody,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            DrawStr(dc, T(rowDescs[i]), R(40, 458 + i * 52, 310, 18), kText2, g_fSmall,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            PaintSwitch(dc, SwitchRect(i), rowValues[i], g_hover == rowHits[i]);
        }
    }

    // Status
    DrawStr(dc, T(STR_STATUS), R(24, 600, 392, 16), kText2, g_fSmall,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // Reset text button
    {
        RECT b = ResetRect();
        bool hov = (g_hover == HIT_RESET);
        if (hov) FillRound(dc, b, S(8), RGB(236, 240, 246), CLR_INVALID);
        DrawStr(dc, T(STR_RESET), b, hov ? kAccent : kText2, g_fButton, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // Done button
    {
        RECT b = DoneRect();
        bool hov = (g_hover == HIT_DONE);
        FillRound(dc, b, S(9), hov ? kAccentHov : kAccent, CLR_INVALID);
        DrawStr(dc, T(STR_DONE), b, RGB(255, 255, 255), g_fButton, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

void PaintWindow(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
    if (mem && bmp) {
        HGDIOBJ old = SelectObject(mem, bmp);
        RECT client = { 0, 0, w, h };
        PaintUi(mem, client);
        BitBlt(dc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
    }
    if (bmp) DeleteObject(bmp);
    if (mem) DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

// ---------- Window behavior ----------

void ApplyDarkTitleBar(HWND hwnd) {
    BOOL dark = TRUE;
    // Attribute 20 is DWMWA_USE_IMMERSIVE_DARK_MODE on Windows 10 2004+.
    DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
}

void HideSettings() {
    if (!g_hMainWnd) return;
    SaveNow();
    ShowWindow(g_hMainWnd, SW_HIDE);
    TrimWorkingSet();
}

void CenterWindowOnWorkArea(HWND hwnd) {
    RECT wr = {};
    if (!GetWindowRect(hwnd, &wr)) return;
    RECT wa = {};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0)) return;
    int w = wr.right - wr.left;
    int h = wr.bottom - wr.top;
    int x = wa.left + (wa.right - wa.left - w) / 2;
    int y = wa.top + (wa.bottom - wa.top - h) / 2;
    if (x < wa.left) x = wa.left;
    if (y < wa.top) y = wa.top;
    SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void HandleCommand(UINT id) {
    switch (id) {
    case ID_MODE_CLEAR: SetMode(MODE_CLEAR); break;
    case ID_MODE_BLUR: SetMode(MODE_BLUR); break;
    case ID_MODE_ACRYLIC: SetMode(MODE_ACRYLIC); break;
    case ID_TOGGLE_CENTER: ToggleCenter(); break;
    case ID_TOGGLE_AUTOSTART: SetAutostartChecked(!g_uiCfg.autostart); break;
    case ID_OPEN_SETTINGS: Ui_ShowSettings(); break;
    case ID_TOGGLE_LANG: ToggleLanguage(); break;
    case ID_EXIT:
        if (g_hMainWnd) {
            Ui_Shutdown();
            DestroyWindow(g_hMainWnd);
        }
        break;
    default: break;
    }
}

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    // Broadcast registered by Explorer: re-add tray icon and re-apply everything.
    if (g_wmTaskbarCreated && msg == g_wmTaskbarCreated) {
        g_trayAdded = false;
        TrayAdd();
        Taskbar_NotifySystemChanged();
        return 0;
    }

    switch (msg) {
    case WM_CREATE:
        g_hMainWnd = hwnd;
        g_dpi = GetDpiForWindow(hwnd);
        if (g_dpi <= 0) g_dpi = 96;
        CreateFonts();
        ApplyDarkTitleBar(hwnd);
        TrayAdd();
        SetTimer(hwnd, kTimerTrim, 1800, nullptr);
        SetTimer(hwnd, kTimerTheme, 250, nullptr);
        return 0;

    case WM_PAINT:
        PaintWindow(hwnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_TRAY:
        if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
            Ui_ShowSettings();
        } else if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
            ShowTrayMenu();
        }
        return 0;

    case WM_COMMAND:
        HandleCommand(LOWORD(wParam));
        return 0;

    case WM_APP_SHOW_SETTINGS:
        Ui_ShowSettings();
        return 0;

    case WM_TIMER:
        if (wParam == kTimerSave) {
            SaveNow();
        } else if (wParam == kTimerTray) {
            TrayAdd();
        } else if (wParam == kTimerTrim) {
            KillTimer(hwnd, kTimerTrim);
            if (!IsWindowVisible(hwnd)) TrimWorkingSet();
        } else if (wParam == kTimerTheme) {
            if (Theme_Update(g_uiCfg)) Taskbar_NotifySystemChanged();
        }
        return 0;

    case WM_MOUSEMOVE: {
        POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        if (g_draggingSlider) {
            SetOpacityFromX(pt.x);
        } else {
            int hit = HitTest(pt);
            if (hit != g_hover) {
                g_hover = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (!g_trackingMouse) {
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                g_trackingMouse = true;
            }
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        g_trackingMouse = false;
        if (g_hover != HIT_NONE && !g_draggingSlider) {
            g_hover = HIT_NONE;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;

    case WM_LBUTTONDOWN: {
        POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        int hit = HitTest(pt);
        if (hit == HIT_SLIDER) {
            g_draggingSlider = true;
            g_hover = HIT_SLIDER;
            SetCapture(hwnd);
            SetOpacityFromX(pt.x);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (hit >= HIT_SWATCH0 && hit < HIT_SWATCH0 + 8) {
            SetColor(kPresets[hit - HIT_SWATCH0]);
            return 0;
        }
        if (hit == HIT_CUSTOM) {
            OpenColorDialog();
            return 0;
        }
        if (hit == HIT_MODE0) { SetMode(MODE_CLEAR); return 0; }
        if (hit == HIT_MODE1) { SetMode(MODE_BLUR); return 0; }
        if (hit == HIT_MODE2) { SetMode(MODE_ACRYLIC); return 0; }
        if (hit == HIT_CENTER) { ToggleCenter(); return 0; }
        if (hit == HIT_AUTOSTART) { SetAutostartChecked(!g_uiCfg.autostart); return 0; }
        if (hit == HIT_DARKICONS) { ToggleDarkIcons(); return 0; }
        if (hit == HIT_RESET) { ResetAppearance(); return 0; }
        if (hit == HIT_DONE) { HideSettings(); return 0; }
        return 0;
    }

    case WM_LBUTTONUP:
        if (g_draggingSlider) {
            g_draggingSlider = false;
            if (GetCapture() == hwnd) ReleaseCapture();
            SaveNow();
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            g_hover = HitTest(pt);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;

    case WM_CAPTURECHANGED:
        g_draggingSlider = false;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            POINT pt = {};
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            if (IsInteractiveHit(HitTest(pt))) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
        }
        break;

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            HideSettings();
            return 0;
        }
        break;

    case WM_CLOSE:
        HideSettings();
        return 0;

    case WM_QUERYENDSESSION:
        SaveNow();
        return TRUE;

    case WM_ENDSESSION:
        if (wParam) SaveNow();
        return 0;

    case WM_DPICHANGED: {
        g_dpi = HIWORD(wParam);
        if (g_dpi <= 0) g_dpi = 96;
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        if (suggested) {
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                         suggested->right - suggested->left, suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        CreateFonts();
        InvalidateRect(hwnd, nullptr, TRUE);
        return 0;
    }

    case WM_DISPLAYCHANGE:
        Taskbar_NotifySystemChanged();
        return 0;

    case WM_SETTINGCHANGE:
        if (lParam) {
            const wchar_t* area = reinterpret_cast<const wchar_t*>(lParam);
            if (wcscmp(area, L"ImmersiveColorSet") == 0) {
                Theme_OnSystemSettingChange();
                if (Theme_Update(g_uiCfg)) Taskbar_NotifySystemChanged();
            }
        }
        Taskbar_NotifySystemChanged();
        return 0;

    case WM_DESTROY:
        TrayRemove();
        DeleteFonts();
        if (g_hMainWnd == hwnd) g_hMainWnd = nullptr;
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

bool Ui_CreateMainWindow(HINSTANCE hInst) {
    if (!g_gdiplusToken) {
        Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&g_gdiplusToken, &input, nullptr) != Gdiplus::Ok) {
            g_gdiplusToken = 0;
            return false;
        }
    }
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) {
        DWORD err = GetLastError();
        if (err != ERROR_CLASS_ALREADY_EXISTS) return false;
    }

    g_dpi = GetDpiForSystem();
    if (g_dpi <= 0) g_dpi = 96;

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT wr = { 0, 0, S(kLogicalW), S(kLogicalH) };
    AdjustWindowRectEx(&wr, style, FALSE, 0);
    int ww = wr.right - wr.left;
    int wh = wr.bottom - wr.top;

    HWND hwnd = CreateWindowExW(0, kWindowClass, kAppName, style,
                                CW_USEDEFAULT, CW_USEDEFAULT, ww, wh,
                                nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return false;
    g_hMainWnd = hwnd;
    return true;
}

void Ui_SetConfig(const Config& cfg) {
    g_uiCfg = cfg;
    g_uiLang = cfg.lang;
    PublishConfig(g_uiCfg);
}

void Ui_ShowSettings() {
    if (!g_hMainWnd) return;
    if (!IsWindowVisible(g_hMainWnd)) {
        if (!g_shownOnce) {
            CenterWindowOnWorkArea(g_hMainWnd);
            g_shownOnce = true;
        }
        ShowWindow(g_hMainWnd, SW_SHOWNORMAL);
        InvalidateRect(g_hMainWnd, nullptr, FALSE);
    }
    SetForegroundWindow(g_hMainWnd);
    SetFocus(g_hMainWnd);
}

void Ui_Shutdown() {
    SaveNow();
    TrayRemove();
}
