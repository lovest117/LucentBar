# Third-party notices / 第三方声明

LucentBar is a source-level merge of two open-source projects. This file
records their provenance, licenses and attributions. The full GNU GPL v3 text is
in [`LICENSE.md`](LICENSE.md).

LucentBar 是对两个开源项目的源码级合并。本文件记录上游来源、许可证与署名；
GPL v3 全文见 [`LICENSE.md`](LICENSE.md)。

---

## 1. TranslucentTB — base fork / 底座

- Project: TranslucentTB
- Repository: https://github.com/TranslucentTB/TranslucentTB
- Branch / commit used: `release` @ `62276f0d1b43be03ada0ae90063f2cb95a74c2f3`
- License: GNU General Public License v3.0 (GPL-3.0)
- Copyright: TranslucentTB contributors
- Upstream source: https://github.com/TranslucentTB/TranslucentTB/tree/62276f0d1b43be03ada0ae90063f2cb95a74c2f3 (not bundled in this repository; used as a reference during development)

LucentBar is a derivative work of TranslucentTB. It is distributed under
the GNU General Public License v3.0 (see `LICENSE.md`). Concepts and code-level
behaviour ported from TranslucentTB include the window-composition accent
application (`SetWindowCompositionAttribute` modes and `ACCENT_POLICY` layout)
and the per-monitor DPI-aware taskbar rendering approach. The upstream taskbar
attribute worker is the reference for `src/taskbar.cpp:ApplyAccent` /
`RestoreStockAccent`.

## 2. TaskbarX — icon centering / 图标居中

- Project: TaskbarX (formerly FalconX)
- Repository: https://github.com/ChrisAnd1998/TaskbarX
- Version used: 1.7.8.0 (git tag `1.7.8.0` @ `20f319c2f0193f057d0906ec6736f2a3deb1176e`, 2022-10-04)
- License: MIT License
- Copyright (c) 2021 Chris Andriessen
- Upstream source: https://github.com/ChrisAnd1998/TaskbarX/tree/20f319c2f0193f057d0906ec6736f2a3deb1176e (not bundled in this repository; used as a reference during development)

The centering algorithm, animation curve, polling/reflow behaviour and tray-edge
fallback in `src/taskbar.cpp` are a faithful C++ port of the TaskbarX logic
(`TaskbarX/TaskbarCenter.vb` — `Looper`, `PositionCalculator`,
`TrayLoopFix`; `TaskbarX/TaskbarAnimate.vb`; `TaskbarX/MSAA.vb`), adapted from
VB.NET to Win32 C++ with an adaptive MSAA icon-envelope scan. The original MIT
license text follows:

```text
MIT License

Copyright (c) 2021 Chris Andriessen

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

## 3. Source provenance and build notes / 源码来源与构建说明

- `vendor/TranslucentTB/` and `vendor/TaskbarX/` reference checkouts were used
  during development and are not included in this repository; they are not
  compiled into `LucentBar.exe`. Fetch the commits linked above if you want to
  diff the port against upstream.
- `resources/app.ico` is generated at build time by `resources/make_icon.ps1`
  (Windows PowerShell + built-in `System.Drawing`, no third-party dependency)
  when the binary icon is absent, so the public repository can stay text-only.
  The generated icon is a PNG-compressed multi-size ICO; it is not part of the
  runtime and requires no additional download.
- No Microsoft Store, MSIX, auto-update or third-party runtime DLL is bundled.
  The executable links only against Windows system DLLs (`user32`, `gdi32`,
  `advapi32`, `shell32`, `comdlg32`, `dwmapi`, `msimg32`, `oleacc`, `oleaut32`,
  `ole32`, `gdiplus`, `kernel32`) with the static C runtime (`/MT`).