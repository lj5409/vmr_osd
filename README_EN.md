# VMR-OSD (v2.0.0)

[中文文档](README.md)

Lightweight Windows On-Screen Display (OSD) overlay that shows channel name, gain slider, numeric dB readout, and mute status whenever Voicemeeter gains or mutes change via hotkeys or macros.

## Features

| Feature | Description |
|---------|-------------|
| Live Gain & dB Readout | 20 Hz polling with smooth slider, 0 dB tick mark, and toggleable numeric dB value |
| Mute Status Indicator | Clear `MUTE` / `UNMUTE` label with red cursor highlight when muted |
| Non-Activating Game Overlay | Uses `HWND_TOPMOST` + `SWP_NOACTIVATE` + double-buffered GDI rendering so games never lose focus |
| System Tray Resident | Left-click to toggle OSD, full right-click configuration menu, single-instance guard, and automatic `TaskbarCreated` icon recovery |
| Dynamic Channel Toggles | Automatically adapts to Voicemeeter Standard / Banana / Potato and reads custom channel labels |
| Rich Tray Options | Configure auto-hide delay, window size, screen corner, opacity, Voicemeeter foreground suppression, and Start with Windows |
| High-DPI Ready | Per-Monitor DPI v2 aware for crisp scaling on 2K/4K displays |

## Supported Voicemeeter Editions

- Voicemeeter Standard (v1) — 3 Strips, 2 Buses
- Voicemeeter Banana (v2) — 5 Strips, 5 Buses
- Voicemeeter Potato (v3) — 8 Strips, 8 Buses

## Installation

1. Install [Voicemeeter](https://voicemeeter.com/).
2. Download `vmr_osd.exe` from [GitHub Releases](https://github.com/lj5409/vmr_osd/releases).
3. Run `vmr_osd.exe`; it starts minimized in the system tray.

## Usage

- **Left-click tray icon**: Toggle OSD visibility
- **Right-click tray icon** (or click the visible OSD window): Open menu
  - **Show OSD / Hide OSD**: Manually show or hide the overlay
  - **Strip OSD / Bus OSD**: Enable/disable OSD per channel (with custom Voicemeeter labels)
  - **Auto-Hide Delay**: `1.5s` / `3s` / `5s` / `10s` / `Never Auto-Hide`
  - **Window Size**: `Compact (88x240)` / `Standard (108x300)` / `Large (132x360)` (DPI-scaled)
  - **Position**: `Bottom-Right` / `Bottom-Left` / `Top-Right` / `Top-Left`
  - **Opacity**: `100%` / `90%` / `80%` / `65%`
  - **Show dB Value**: Toggle numeric dB display
  - **Hide When Voicemeeter Focused**: Suppress OSD when Voicemeeter is the foreground window
  - **Start with Windows**: Toggle current-user autostart via `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`
  - **Exit VMR-OSD**: Close the application

## Building & Testing

```bat
compile.bat
```

Run unit tests:

```bash
gcc -O2 -Wall -Wextra -Werror tests/test_vmr_osd.c vmr_osd_core.c -lm -o test_vmr_osd
./test_vmr_osd
```

## License

Source code is licensed under the [MIT License](LICENSE). Usage of `VoicemeeterRemote.h` and `VoicemeeterRemote.dll` remains subject to the VB-Audio Voicemeeter Remote API license agreement.
