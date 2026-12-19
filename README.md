# LucentBar

**A tiny, polished taskbar utility for Windows 10** — Clear / Blur / Acrylic taskbar transparency, centered taskbar icons with smooth animation, and automatic dark taskbar icons at low opacity (≤ 50%). One portable exe, native Win32 / C++17, Chinese & English UI.

> 中文说明见下。本仓库提供完整源码、资源与文档，不包含预编译 exe 和截图；按下方「构建」即可生成单文件 `LucentBar.exe`。

## 项目是什么

LucentBar 是一个面向 Windows 10 的轻量任务栏美化工具，解决两个日常痛点：

- 原生任务栏太黑/太不透明，想让它变得更通透、更有个性；
- 原生任务栏图标靠左，想居中排布，同时保留平滑动画和稳定的窗口增减重排。

项目以 [TranslucentTB](https://github.com/TranslucentTB/TranslucentTB)（GPL-3.0，C++）为底座 fork，并把 [TaskbarX](https://github.com/ChrisAnd1998/TaskbarX) 1.7.8.0（MIT）的图标居中算法忠实移植为 C++，重新实现为一个无安装、无运行时依赖、原生 Win32 的绿色单文件程序。

## 功能特性

- **三种透明模式**：Clear（清除）/ Blur（模糊）/ Acrylic（亚克力），颜色与不透明度可调，亚克力带细腻噪点质感；设置窗内实时预览。
- **图标居中 + 平滑动画**：任务栏图标按 300 ms cubic ease-in-out 平滑滑动到屏幕中央；图标增减、窗口开关、Explorer 重启后自动重新测量并保持居中。
- **低不透明度自动深色任务栏图标**（`dark_icons`，默认开启）：当不透明度 ≤ 50%（含 50%）且系统原本为浅色任务栏时，临时将 `SystemUsesLightTheme` 设为 0 并广播刷新，让开始按钮、任务视图和托盘单色图标变白可读；不透明度升高、关闭选项或退出时恢复。尊重外部夜间模式自动切换（记录并恢复最近外部值），不修改 `AppsUseLightTheme`；异常退出残留由下次启动自愈。
- **简洁的原生设置窗**：逻辑尺寸 440×676，随 DPI 缩放；模式分段按钮、8 个预设色与自定义取色、不透明度滑块、居中 / 开机自启 / 自动深色图标三个开关、恢复默认外观、完成。形状与预览用 GDI+ 抗锯齿绘制，文字用 GDI ClearType。
- **托盘菜单**：左键单击打开设置；右键菜单可切换三种模式、居中、开机自启、打开设置、切换语言、退出。
- **中英双语**：简体中文 / English 一键切换并持久化。
- **绿色单 exe + 开机自启**：约 234 KiB，静态 CRT，仅依赖 Windows 系统 DLL（含系统自带 `gdiplus.dll`）；自启写入当前用户 `Run` 键并使用 `--autostart` 静默驻留托盘。
- **体积与内存**：实测最终构建 239,616 字节（约 234 KiB；仓库通过脚本生成紧凑图标，构建体积略小，均远低于 2 MB）；实测隐藏稳态 Working Set 约 2–3.7 MB、Private 约 3.6–3.7 MB，空闲 CPU 约单核 0.6%（Win10 19044 / 2560×1440 @125% 环境实测）。
- **稳定性**：Explorer 重启后重新挂载、DPI/分辨率变化响应、任务栏重建、图标增减重排、启动时序容错、单实例互斥；系统「透明效果」设置在运行期间守护并在退出时恢复。

## 系统要求

| 项目 | 要求 |
| --- | --- |
| 系统 | Windows 10 19041–19045（x64） |
| 架构 | x64 |
| 显示器 | 单显示器，底部水平任务栏 |
| 显示缩放 | 100%–200%+（Per-Monitor DPI Aware V2） |
| 运行时依赖 | 无 .NET、无 VC 运行库、无 Microsoft Store/MSIX；仅使用 Windows 系统 DLL |
| 不支持 | Windows 11、早于 19041 的 Windows 10、多显示器、竖排/顶部任务栏 |

Windows 11 与旧版本会在启动时提示并由程序直接退出。

## 截图

当前公开仓库仅包含源码与文本文档，未附二进制截图和预编译程序；本地构建并运行 `LucentBar.exe` 即可查看设置窗与托盘菜单。界面尺寸、DPI 缩放与布局验收记录见 `docs/ACCEPTANCE.md`。

## 安装与使用

1. 按下方「构建」生成 `LucentBar.exe`（或获取你信任的构建产物）。
2. 将 `LucentBar.exe` 放到任意可写目录，双击运行。
3. 首次启动会打开设置窗，并默认开启开机自启；可在设置窗或托盘菜单里关闭。
4. 在设置窗中调整模式、颜色、不透明度、居中、自启与自动深色图标，改动即时生效并自动保存；点「完成」或关闭按钮会隐藏到托盘。
5. **托盘图标**：左键单击 = 打开设置；右键 = 菜单（模式三选 / 居中 / 开机自启 / 设置 / 语言切换 / 退出）。
6. **静默启动**：`LucentBar.exe --autostart` 不显示设置窗，直接驻留托盘；开机自启项使用该参数。

### 卸载与清理

1. 托盘菜单 → 「退出」，让程序正常恢复任务栏图标位置、系统透明开关和深色图标覆盖。
2. 如不想保留开机自启：在设置窗/托盘菜单关闭「开机自动启动」，或手动删除注册表值 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` 下的 `LucentBar`。
3. 删除 `LucentBar.exe`、同目录的 `LucentBar.ini`，以及可能存在的 `LucentBar.theme`；若使用过回退路径，再删除 `%APPDATA%\LucentBar\settings.ini`（或整个 `%APPDATA%\LucentBar` 目录）。
4. 如果程序被强制结束且恰好处于深色图标覆盖中，下次启动会自动恢复；也可以手动把 `HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize\SystemUsesLightTheme` 设回 1，并删除 `LucentBar.theme`。

## 配置说明

配置文件为 exe 同目录的便携 `LucentBar.ini`；若目录不可写，回退到 `%APPDATA%\LucentBar\settings.ini`。配置采用临时文件 + 原子替换写入，改动有 400 ms 防抖。未知键会被忽略，越界值会被钳制或回退默认值。

| 设置项 | INI 键 | 默认值 | 取值与说明 |
| --- | --- | --- | --- |
| 任务栏效果 | `mode` | `acrylic` | `clear` / `blur` / `acrylic` |
| 主题颜色 | `color` | `20242B` | `RRGGBB` 十六进制；界面提供 8 个预设色 + 自定义取色 |
| 不透明度 | `opacity` | `72` | `0`–`100`；数值越高越不透明 |
| 图标居中 | `center` | `1` | `0` / `1` |
| 开机自启 | `autostart` | `1` | `0` / `1`；对应 `HKCU\...\Run\LucentBar = "<exe 路径>" --autostart` |
| 界面语言 | `lang` | 中文系统为 `zh`，其他为 `en` | `zh` / `en` |
| 自动深色任务栏图标 | `dark_icons` | `1` | `0` / `1`；开启且 `opacity ≤ 50` 时触发；旧配置缺少该项时按 `1` 处理 |

示例：

```ini
mode=acrylic
color=20242B
opacity=72
center=1
autostart=1
lang=zh
dark_icons=1
```

补充说明：

- **配置迁移**：若同目录存在旧命名版本的 INI（或 `%APPDATA%` 下旧版 `settings.ini`），首次启动会读取旧配置并自动生成 `LucentBar.ini`，同时把旧自启键值替换为新的 `LucentBar` 值；旧配置值逐项保留。
- **开机自启**：程序每次启动会校对 `Run` 值名 `LucentBar` 与当前 exe 绝对路径，移动 exe 后会自动修正；旧命名键值会被清理。
- **系统透明效果**：依赖 `HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize\EnableTransparency`。若启动时为 0，程序会在运行期间临时置 1 并在退出时恢复为 0；若原本为 1 则退出时保持 1。
- **深色图标状态机**：只临时写 `SystemUsesLightTheme`，绝不写 `AppsUseLightTheme`。触发条件为 `dark_icons=1` 且 `opacity ≤ 50` 且当前外部值为 1；覆盖前先写 `LucentBar.theme`（`pending=1 / external=<最近外部值>`），正常退出、关闭选项、升高不透明度或外部切到 0 时恢复并删除标记。程序识别外部切换的方式包括注册表值变化通知、250 ms 轮询与外部 `WM_SETTINGCHANGE("ImmersiveColorSet")` 广播，并忽略自身广播的异步回声（2.5 s 抑制窗口）。

## 构建

要求：

- Windows 10/11 x64 开发环境；
- Visual Studio Build Tools（MSVC x64 工具链）与 Windows SDK（实测 MSVC Build Tools 2026 + Windows SDK 10.0.26100）。

在仓库根目录打开命令提示符或 PowerShell：

```bat
build.bat
```

脚本会通过 `vswhere` 定位 Visual Studio Build Tools，调用 `vcvars64.bat`，编译资源与 5 个 C++ 源文件，以静态 CRT（`/MT`）和 LTCG 链接，在根目录生成 `LucentBar.exe`。

- 为保持仓库文本化，`resources/app.ico` 不在仓库中；`build.bat` 会在其不存在时调用 `resources/make_icon.ps1`（Windows PowerShell + 系统自带 `System.Drawing`，无第三方依赖）生成 PNG 压缩的多尺寸 ICO，再继续编译。
- 链接的库均为 Windows 系统库：`user32 gdi32 advapi32 shell32 comdlg32 dwmapi msimg32 gdiplus oleacc oleaut32 ole32 uuid`。
- 请先退出正在运行的程序再重新构建。

## 目录结构

```text
LucentBar/
├─ README.md                  项目说明（本文件）
├─ LICENSE.md                 GNU GPL v3 许可全文
├─ THIRD_PARTY_NOTICES.md     上游来源、署名与 TaskbarX MIT 许可
├─ build.bat                  release 构建脚本（生成单文件 LucentBar.exe）
├─ .gitignore
├─ src/
│  ├─ common.h                配置结构、消息/菜单 ID、共享状态
│  ├─ config.h / config.cpp   INI 读写与迁移、开机自启、透明设置、深色图标状态机
│  ├─ i18n.h / i18n.cpp       中/英双语文案
│  ├─ taskbar.h / taskbar.cpp 透明 accent、图标测量、居中公式与动画线程
│  ├─ ui.h / ui.cpp           原生 Win32 设置窗、托盘图标与菜单
│  └─ main.cpp                DPI、版本检查、单实例、启动/退出清理
├─ resources/
│  ├─ app.rc                  图标、清单与 VERSIONINFO
│  ├─ app.manifest            Per-Monitor V2 清单
│  ├─ resource.h
│  └─ make_icon.ps1           构建时生成 app.ico 的脚本（无第三方依赖）
└─ docs/
   ├─ ARCHITECTURE.md         架构、上游对照与平台实现说明
   ├─ TEST_PLAN.md            验收与测试方案
   └─ ACCEPTANCE.md           验收记录、实测数据与已知边界
```

运行后会生成 `LucentBar.ini`（配置）与 `LucentBar.theme`（仅在深色图标覆盖期间存在的恢复标记），它们不会被提交到仓库。

## 已知限制

- 仅支持 **Windows 10 19041–19045 x64**、**单显示器**、**底部水平任务栏**；不支持 Windows 11 或多显示器/竖排任务栏。
- 透明效果依赖系统「透明效果」设置；程序只在运行期间临时启用并在退出时恢复，不改动其他系统设置。
- 深色图标只改 `SystemUsesLightTheme`，不改 `AppsUseLightTheme`。若外部在程序已覆盖为 0 时再次写入相同值 0 且**不广播** `ImmersiveColorSet`，注册表通知不会触发，程序无法感知这次「外部选择 0」；真实夜间模式工具/系统设置通常会广播。详见 `docs/ACCEPTANCE.md`。
- 深色图标切换使用同步 `SendMessageTimeout` 广播，桌面有响应缓慢的顶层窗口时可能耗时更久；实测带主题恢复的干净退出约 2.3–3.0 秒，无主题恢复约 0.3 秒。
- 强制结束进程不会执行退出恢复：透明效果与深色图标覆盖可能短暂残留；下次启动会按 `LucentBar.theme` 自愈深色图标状态，透明效果在下次正常退出时恢复。
- 设置窗可见时 Working Set 包含共享系统 DLL 页与绘制缓存，会高于隐藏稳态；常驻隐藏口径 ≤ 10 MB。
- DPI 缩放通过进程内 `WM_DPICHANGED` 装置验证 100%/125%/150% × 中英文布局；真实系统缩放切换、自定义颜色对话框的自动化交互与重启电脑自启未列入本轮自动化验证。
- 最新构建（2026-12-19 19:29）回归了三模式、居中、设置窗三行布局、深色图标阈值与外部值尊重、自启迁移和干净退出；Explorer 重启与分辨率切换沿用上一轮已验证实现，未在最新构建重跑。

## 许可与致谢

- 本项目是 [TranslucentTB](https://github.com/TranslucentTB/TranslucentTB)（GPL-3.0，`release` @ `62276f0d1b43be03ada0ae90063f2cb95a74c2f3`）的衍生作品，整体以 **GNU GPL v3** 发布，完整许可见 [`LICENSE.md`](LICENSE.md)，版权署名为 `LucentBar contributors`。
- 图标居中逻辑移植自 [TaskbarX](https://github.com/ChrisAnd1998/TaskbarX) 1.7.8.0（MIT，@ `20f319c2f0193f057d0906ec6736f2a3deb1176e`，Copyright (c) 2021 Chris Andriessen）；MIT 许可全文、上游来源与详细对照见 [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)。
- 感谢 TranslucentTB 与 TaskbarX 的上游作者和贡献者，以及所有开源社区的工具与文档。