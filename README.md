# VMR-OSD

On Screen Display (OSD) 应用程序，用于在调整 Voicemeeter 推子时显示增益电平。

## 功能

| 功能 | 描述 |
|------|------|
| 🎚️ 实时电平显示 | 调整推子时实时显示当前增益值 (dB) |
| 🔇 静音状态 | 显示当前通道的静音/非静音状态 |
| 📺 系统托盘 | 最小化到系统托盘，右键菜单操作 |
| ⚙️ 独立配置 | 可单独开启/关闭每个 Strip 和 Bus 的 OSD 显示 |
| ⏱️ 自动隐藏 | 5秒无操作后自动隐藏 |
| 🎮 游戏兼容 | 支持在游戏中显示覆盖层 |

## 支持版本

- Voicemeeter (v1) - 3 Strip, 2 Bus
- Voicemeeter Banana (v2) - 5 Strip, 5 Bus  
- Voicemeeter 8 / Potato (v3) - 8 Strip, 8 Bus

## 安装

1. 确保已安装 [Voicemeeter](https://voicemeeter.com/)
2. 下载 `vmr_osd.exe` 并运行
3. 程序将最小化到系统托盘

## 使用方法

- **左键点击托盘图标**: 显示/隐藏 OSD 窗口
- **右键点击托盘图标**: 打开菜单
  - Show VM-OSD: 显示 OSD
  - Hide VM-OSD: 隐藏 OSD
  - Strip OSD: 切换各 Strip 通道的 OSD 显示
  - Bus OSD: 切换各 Bus 通道的 OSD 显示
  - Shut Down: 退出程序

- **调整推子**: 当 Voicemeeter 不在最前时，OSD 会自动弹出显示当前通道的增益值
- **静音/取消静音**: OSD 会显示 MUTE 或 UNMUTE 状态

## 配置

配置文件位置: `vmr_osd.ini` (与 exe 同目录或 `%APPDATA%\Voicemeeter\`)

```ini
[Strip]
Enable0=1  ; Strip 0 OSD 开关
Enable1=1
Enable2=1
...

[Bus]
Enable0=1  ; Bus 0 OSD 开关
Enable1=1
...
```

## 技术原理

- 使用 `VoicemeeterRemote.dll` API 监听参数变化
- 通过 `VBVMR_IsParametersDirty()` 检测推子变动
- 仅在 Voicemeeter 窗口不在最前时显示（避免遮挡）
- 20Hz 刷新率实时响应推子变化

## 系统要求

- Windows 7 或更高版本
- Voicemeeter / Voicemeeter Banana / Voicemeeter 8

## 构建

需要 Visual Studio 或 MinGW 编译器，以及 VoicemeeterRemote.h 头文件。

## 许可证

本项目仅供个人学习交流使用。VoicemeeterRemote.dll 的使用需遵守 Voicemeeter 许可协议。
