# VMR-OSD (v2.0.0)

[English](README_EN.md)

轻量级 Windows 桌面浮层（On-Screen Display）工具，在使用快捷键或宏调整 Voicemeeter 推子与静音状态时实时显示通道名称、滑块位置、dB 增益值与静音状态。

## 功能特性

| 功能 | 说明 |
|------|------|
| 实时电平与 dB 数值 | 调整推子时以 20 Hz 频率实时显示滑块位置、0 dB 刻度线与精确 dB 读数（可开关） |
| 静音状态提示 | 实时显示 `MUTE` / `UNMUTE`，静音时游标自动切换为红色高亮 |
| 无焦点游戏浮层 | 使用 `HWND_TOPMOST` + `SWP_NOACTIVATE` + 双缓冲绘制，不抢占全屏/无边框游戏焦点、无闪烁 |
| 常驻系统托盘 | 支持左键切换显示/隐藏、右键完整配置菜单、单实例防多开，以及 `explorer.exe` 重启自动恢复图标 |
| 动态通道开关 | 按 Voicemeeter 实际版本（Standard / Banana / Potato）动态列出通道并优先显示自定义 Label |
| 丰富托盘选项 | 支持自定义自动隐藏时长、窗口尺寸、屏幕四角位置、窗口透明度、Voicemeeter 前景避让与开机自启 |
| 高 DPI 自适应 | 支持 Per-Monitor DPI v2，在 2K/4K 高分屏下清晰缩放 |

## 支持版本

- Voicemeeter Standard (v1) — 3 Strip, 2 Bus
- Voicemeeter Banana (v2) — 5 Strip, 5 Bus
- Voicemeeter Potato (v3) — 8 Strip, 8 Bus

## 安装与运行

1. 确保已安装 [Voicemeeter](https://voicemeeter.com/)。
2. 从 [GitHub Releases](https://github.com/lj5409/vmr_osd/releases) 下载对应架构的 `vmr_osd.exe`（64 位系统直接使用 `vmr_osd.exe` / `vmr_osd_x64.exe`）。
3. 双击运行，程序将自动常驻系统托盘。

## 使用方法

- **左键点击托盘图标**：切换显示 / 隐藏 OSD 窗口
- **右键点击托盘图标**（或点击可见的 OSD 窗口）：打开设置菜单
  - **Show OSD / Hide OSD**：手动显示或隐藏 OSD
  - **Strip OSD / Bus OSD**：按当前 Voicemeeter 版本逐通道勾选开关
  - **Auto-Hide Delay**：设置无操作自动隐藏时长（`1.5s` / `3s` / `5s` / `10s` / `Never`）
  - **Window Size**：切换窗口尺寸（`Compact 88×240` / `Standard 108×300` / `Large 132×360`，按 DPI 自动缩放）
  - **Position**：切换屏幕显示位置（右下 / 左下 / 右上 / 左上）
  - **Opacity**：调节窗口不透明度（`100%` / `90%` / `80%` / `65%`）
  - **Show dB Value**：开关 dB 数值显示
  - **Hide When Voicemeeter Focused**：当 Voicemeeter 主窗口位于最前时自动避让不弹出 OSD
  - **Start with Windows**：开关随 Windows 开机自启动（写入当前用户 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`）
  - **Exit VMR-OSD**：彻底退出程序

## 配置文件

首次运行时会自动生成 `vmr_osd.ini`（优先保存在程序同目录，若目录不可写则自动回退到 `%APPDATA%\Voicemeeter\vmr_osd.ini`）。完整模板见 `vmr_osd.ini.example`。

## 从源码构建与测试

```bat
compile.bat
```

运行单元测试：

```bash
gcc -O2 -Wall -Wextra -Werror tests/test_vmr_osd.c vmr_osd_core.c -lm -o test_vmr_osd
./test_vmr_osd
```

## 许可证

本项目代码采用 [MIT License](LICENSE) 开源。`VoicemeeterRemote.h` 及 `VoicemeeterRemote.dll` 的使用仍须遵守 VB-Audio Voicemeeter Remote API 许可协议。
