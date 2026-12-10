# RainMem

[![release](https://img.shields.io/github/v/release/sanmudashen/RainMem)](https://github.com/sanmudashen/RainMem/releases/latest)
[![license](https://img.shields.io/github/license/sanmudashen/RainMem)](LICENSE)

Windows 托盘常驻内存清理工具，功能对标 Mem Reduct，界面按 **RainDock** 的液态玻璃（Liquid Glass）Win11 皮肤 1:1 复刻。

**下载**：[Releases](https://github.com/sanmudashen/RainMem/releases/latest) 里的 `RainMem.exe`（单文件免安装）或 `RainMemSetup.exe`（安装包：快捷方式 + 卸载项 + 可选自启）；也可以 `git clone` 后用 `build.ps1` 自己编。

![主界面](docs/main-window.png)

![主菜单](docs/menu.png)

- 产物：`dist\RainMem.exe`（单文件，静态 CRT，约 460 KB，无需运行库）
- 技术栈：C++20 / MSVC / CMake + Ninja / WinRT Composition（DesktopWindowTarget）+ Direct2D / DirectWrite

## 用起来

双击 exe 后常驻托盘。托盘图标是一圈从 12 点顺时针的弧形进度，**弧长 = 物理内存占用百分比**，**颜色 = 三档阈值**：<75% 蓝 `#0A84FF`、75–88% 琥珀 `#FF9500`、≥88% 红 `#FF3B30`。图标每跨 5% 才重绘一次，鼠标停上去的 tooltip 才是每秒更新的精确值。

程序图标（任务栏、资源管理器、以及 RainDock 菜单栏里的「后台应用」图标）是另一套：**深蓝玻璃圆角底座 + 蓝色进度环 + 顶部反光/描边**，和 RainDock 菜单栏里其他后台应用的 squircle 图标同一套视觉语言。图标由 `tools\make-icon.ps1` 生成（9 个尺寸，PNG-ICO），改完重新跑一遍再编译即可：

```
pwsh tools\make-icon.ps1 -Variant A -Out res\app.ico
```

![RainDock 菜单栏里的图标](docs/icon-in-bar.png)

> RainDock 按 exe 路径缓存后台图标，换完图标要重启一次 RainDock 才会刷新。

- **左键单击**：弹出菜单
- **左键双击**：打开主界面
- **右键**：弹出同一份菜单
- **Ctrl+Alt+M**：完整清理（全局热键）

## 主界面

托盘双击、菜单里的「打开主界面」、或者 `RainMem.exe --window`（已经有实例在跑时会唤出那一份，不会再起第二个）都能打开。440×562dip 的单块玻璃卡片，跟菜单同一套 `CompositionHost` + 液态玻璃外壳：

- 顶部是物理内存占用（大字百分比 + 已用/总计 GB + 阈值色进度条 + 备用列表/系统缓存读数），每秒随托盘数据刷新
- 「立即清理物理内存」主按钮，下面三枚分项胶囊：清理工作集 / 清理系统缓存 / 清空备用列表
- 设置四行：定时清理、阈值清理（每行都是「标签 + 步进器 + 开关」：`−` / `+` 一次改 5，数字区点一下可以直接敲键盘输入，回车或失焦提交、Esc 取消，范围分别 clamp 在 1–1440 分钟和 50–95%）、开机自启（开关直接改计划任务）、以管理员身份重启（已是管理员时显示只读状态）
- 自动清理拆成**两个维度，各管各的、可以同时开**：定时到点清一次；阈值是占用越线就清，中途飙高照样处理，不用等下一轮定时
- 非管理员时，需要权限的两枚胶囊会带上 `*` 并变暗，所以不会点下去什么都不发生还装作清干净了
- 头部空白处拖动窗口；`Esc`、`✕`、`–` 都只是收回托盘，进程继续在托盘里待着
- 从主界面触发的动作一律回到 `App` 执行，主界面只负责显示状态和派发 id（500–507、530/531），清理线程、配置落盘、提权逻辑都没另起一套

菜单自下而上压在光标上方展开，逐项含义：

| 项 | 说明 |
| --- | --- |
| 物理内存 3.5dip 进度条 | 顶部 Meter 行，显示百分比与 已用/总量 GB，颜色与托盘图标同阈值 |
| 打开主界面 | 唤出玻璃主界面（双击托盘同效） |
| 清理物理内存 | 全部四项（工作集 + 修改页 + 备用列表 + 文件缓存） |
| 以管理员身份重启 | UAC 提权重启（清空备用列表需要它；已是管理员时不显示） |
| 内存详情 | 打开配置目录 |
| 退出 RainMem | 退出 |

**权限与提权**（这版是真会提权的，不是嘴上说说）：

- 双击启动时默认自动抬权重启一次（`autoElevate`，UAC 只弹这一次）。用户在 UAC 上点「否」就降级跑，不反复弹。
- 开机自启**不再写 HKCU Run 键**，改成计划任务 `RainMem`：登录触发 + 延迟 20 秒 + `HighestAvailable`，登录即以管理员权限启动、不弹 UAC；任务里关掉了「用电池就不启动」「3 天超时杀掉」这些默认坑，超时设为无限。
- 菜单只留高频动作：清理物理内存、打开主界面、内存详情、退出；分项清理（工作集 / 系统缓存 / 备用列表）、定时清理、阈值清理、开机自启全部收进主界面，菜单不再重复一遍。分项清理在主界面里按权限置灰并标「需管理员」，自动清理无管理员权限时跳过并气泡提醒一次，都不给假动作。
- 「以管理员身份重启」仍在（非提权时才出现），用于手动切换。

非管理员态长这样，做不到的项直接灰掉并标「需管理员」：

![非管理员菜单](docs/menu-no-admin.png)

## 菜单为什么长这样

尺寸与配色全部对齐 RainDock 的 Win11 皮肤（`src/ui/ContextMenuWindow.cpp`）：

- 圆角 8dip、行高 32dip、内边距 4dip、勾选列 16dip、文字 12dip "Microsoft YaHei UI"、次级说明 11dip
- 悬停是整行 4dip 圆角胶囊（深色白 10% / 浅色黑 7.5%），勾选打勾与子菜单箭头手绘线条
- 玻璃：`DWMWA_USE_HOSTBACKDROPBRUSH` + `CreateHostBackdropBrush` 过一层 28dip 高斯模糊 + 1.94 饱和度（WinRT 自定义效果链），色调深色 `{20,24,34,118}` / 浅色 `{246,250,255,142}`
- 阴影：D2D 命令列表画圆角矩形 → `CLSID_D2D1Shadow`，模糊 4.5×dpi，透明度深色 0.50 / 浅色 0.24，Y 偏移 2dpi
- 主菜单与子菜单是**同一个窗口里的两块玻璃面板**（不是两个 HWND），所以子菜单不会抢父菜单的激活状态，也不会出现「点一下父菜单先关掉」的经典毛病
- 子菜单展开的 300ms 内不因指针换行而关闭，避免面板变宽/贴边夹取时来回闪

## 配置文件

- 配置：`%APPDATA%\RainMem\config.json`
  - `intervalOn`：定时清理开关，步进器改值时自动打开
  - `intervalMinutes`：定时清理间隔（1–1440 分钟，主界面步进器 5 一档；菜单仍给 5/15/30/60/120 快捷项）
  - `thresholdClean`：占用阈值清理开关，true/false（主界面步进器改值时自动打开；阈值 50–95%）
  - `threshold`：阈值百分比（50–95，菜单里是 70/75/80/85/90）
  - `autostart`：开机自启（对应计划任务 RainMem）
  - `autoElevate`：启动时自动提权（默认 true）
  - 老配置里的 `autoMode`（0–5 单选）读进来自动折算成上面两项，不会丢设置
- 日志：`%LOCALAPPDATA%\RainMem\raimmem.log`

## 命令行

```
RainMem.exe                 正常启动（会自动提权）
RainMem.exe --elevated      已提权实例，跳过再次提权与单实例互斥
RainMem.exe --autostart     计划任务用的参数
RainMem.exe --install-autostart / --remove-autostart
                            提权小工：只建/删计划任务，干完退出
RainMem.exe --window        启动后直接打开主界面；已有实例在跑则唤出那一份
RainMem.exe --selftest      提权跑一次完整清理并把每步结果写日志，用于验收权限链路
```

单实例是两层锁：提权实例占 `Local\RainMemElevatedMutex`，普通实例启动前先探这把锁，避免「提权实例 + 普通实例」两个托盘图标。带 `--window` 又撞上单实例时，后来那个进程会在 `%APPDATA%\RainMem` 丢一个 `show.request` 文件就退出，托盘里的实例 600ms 轮询到就自己把主界面拉出来——用文件不用窗口消息，是因为普通权限进程 `PostMessage` 到提权窗口会被 UIPI 直接拦掉。

## 安装包

`RainMemSetup.exe`（约 900 KB）是自绘安装器，界面按 macOS 安装器的规矩来：跟随系统深/浅色、左上三个交通灯圆点、圆角 12 的整块卡片、蓝 `#007AFF` 主按钮、底部右对齐按钮组。没有套 Inno Setup / NSIS 模板，安装器跟主程序共用同一套 `CompositionHost` + Direct2D 渲染，所以体积才 900 KB。

![安装器欢迎页](docs/setup-welcome.png)

![安装器安装中](docs/setup-progress.png)

![安装器完成页](docs/setup-done.png)

- 安装位置默认 `%LOCALAPPDATA%\Programs\RainMem`（per-user，不弹 UAC），「更改…」可换目录
- 三个勾选项：创建桌面快捷方式 / 开机自动启动（走计划任务 `RainMem`，登录即提权、不弹 UAC）/ 安装完成后运行
- 装完写 `HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\RainMem`，「设置 → 应用」和开始菜单右键都能卸载
- 卸载清快捷方式、卸载键、计划任务，然后 `cmd /c timeout /t 2 & rd /s /q` 延迟删目录（自己删不掉自己）
- 装到落点的那份副本也叫 `RainMemSetup.exe`，卸载靠 `RainMemSetup.exe --uninstall`；被占用时安装器会退回欢迎页并提示先退出正在跑的 RainMem
- 安装器本身也写 `%LOCALAPPDATA%\RainMem\raimmem.log`，跟主程序同一个日志文件

深色主题：

![安装器深色](docs/setup-dark.png)

截图脚本 `tools\capture-setup.ps1` 会用 `RAINMEM_SETUP_THEME` 强制主题、`PostMessage` 点「安装」、分阶段抓图，用来回归视觉。


## 自己构建

需要 VS Build Tools（MSVC x64 + Windows SDK）与 CMake / Ninja：

```powershell
git clone https://github.com/sanmudashen/RainMem.git
cd RainMem
.\build.ps1          # vcvars64 → cmake -G Ninja → build\Release → dist\RainMem.exe + dist\RainMemSetup.exe
```

源码结构：

```
src/main.cpp              单实例、OleInitialize/init_apartment、启动提升
src/app/App.cpp           消息窗口、托盘回调、菜单构建、异步清理线程、自动清理
src/app/Config.cpp        JSON 配置 + 计划任务自启（XML 建任务）
src/app/Theme.cpp         暗/亮主题、AppsUseLightTheme/EnableTransparency 探测
src/core/Log.cpp          按天写日志
src/mem/MemInfo.cpp       占用采集 + NtSetSystemInformation / SetSystemFileCacheSize 清理
src/render/*              Composition 宿主、D3D11/D2D 设备、模糊 backdrop、玻璃外壳
src/shell/TrayIcon.cpp    4x 超采样环形图标（随占用变色）
src/ui/MenuWindow.cpp     多面板玻璃菜单（Meter 行 / 勾选 / 子菜单 / 键盘导航）
src/ui/MainWindow.cpp     主界面（单块玻璃卡片 / 占用大字 / 三枚胶囊 / 设置行 / 阴影）
installer/SetupApp.cpp    安装器（自绘 macOS 风格 UI + 安装/卸载逻辑 + WIC 解图标 + 主题探测）
installer/setup.rc.in     安装器资源模板（把 RainMem.exe 与 app.ico 以 RCDATA 打进去）
tools/make-icon.ps1       程序图标生成器（玻璃底座 + 进度环，A/B/C 三套备选）
tools/capture-setup.ps1  安装器分阶段截图脚本
```

## 与 Mem Reduct 的差异

- 只做内存，不含 CPU/温度/页面文件；无系统服务，全部用户态
- 清理走同一套内核接口（`SystemMemoryListInformation=80` + `SetSystemFileCacheSize`），效果一致
- 菜单是自绘玻璃面板，不是 Win32 `TrackPopupMenu`；支持 Esc / ↑↓ / ←→ / Enter 键盘操作
- 自启用计划任务而不是 Run 键，登录即提权；做不到的项直接灰掉，不静默失败
## License

[MIT](LICENSE) © 2026 sanmudashen
