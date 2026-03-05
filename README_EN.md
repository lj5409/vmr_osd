# VMR-OSD

On Screen Display application to show gain levels when adjusting Voicemeeter faders.

## Features

| Feature | Description |
|---------|-------------|
| 🎚️ Real-time Level | Display current gain value (dB) when faders change |
| 🔇 Mute Status | Shows MUTE/UNMUTE state for current channel |
| 📺 System Tray | Minimizes to system tray, right-click menu |
| ⚙️ Per-Channel Config | Enable/disable OSD for each Strip and Bus individually |
| ⏱️ Auto-hide | Automatically hides after 5 seconds of inactivity |
| 🎮 Game Compatible | Supports overlay display in fullscreen games |

## Supported Versions

- Voicemeeter (v1) - 3 Strip, 2 Bus
- Voicemeeter Banana (v2) - 5 Strip, 5 Bus  
- Voicemeeter 8 / Potato (v3) - 8 Strip, 8 Bus

## Installation

1. Ensure [Voicemeeter](https://voicemeeter.com/) is installed
2. Download `vmr_osd.exe` and run it
3. The program will minimize to system tray

## Usage

- **Left-click tray icon**: Show/hide OSD window
- **Right-click tray icon**: Open menu
  - Show VM-OSD: Display OSD
  - Hide VM-OSD: Hide OSD
  - Strip OSD: Toggle OSD for each Strip channel
  - Bus OSD: Toggle OSD for each Bus channel
  - Shut Down: Exit program

- **Adjust faders**: When Voicemeeter is not in foreground, OSD automatically shows current channel gain
- **Mute/Unmute**: OSD displays MUTE or UNMUTE status

## Configuration

Config file location: `vmr_osd.ini` (same directory as exe or `%APPDATA%\Voicemeeter\`)

```ini
[Strip]
Enable0=1  ; Strip 0 OSD toggle
Enable1=1
Enable2=1
...

[Bus]
Enable0=1  ; Bus 0 OSD toggle
Enable1=1
...
```

## Technical Details

- Uses VoicemeeterRemote.dll API to monitor parameter changes
- Detects fader changes via `VBVMR_IsParametersDirty()`
- Only displays when Voicemeeter window is not in foreground (to avoid blocking view)
- 20Hz refresh rate for real-time response

## System Requirements

- Windows 7 or higher
- Voicemeeter / Voicemeeter Banana / Voicemeeter 8

## Build

Requires Visual Studio or MinGW compiler and VoicemeeterRemote.h header file.

## License

For personal use only. VoicemeeterRemote.dll usage is subject to Voicemeeter's license agreement.
