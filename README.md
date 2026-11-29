# TinyVSR

**English** | [Русский](README.ru.md)

[![Build](https://github.com/qonty27/TinyVSR/actions/workflows/release.yml/badge.svg?branch=main)](https://github.com/qonty27/TinyVSR/actions/workflows/release.yml) [![Release](https://img.shields.io/github/v/release/qonty27/TinyVSR)](https://github.com/qonty27/TinyVSR/releases/latest) [![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE) [![Windows x64](https://img.shields.io/badge/Windows-10%20%2F%2011%20x64-0078D4)](../../releases)

Lightweight native C++ (Win32) tray utility for toggling and configuring **NVIDIA RTX Video Super Resolution** without opening NVIDIA App.

Ported from [Alex-D-Green/VsrSwitcher](https://github.com/Alex-D-Green/VsrSwitcher) with a focus on minimal footprint, single-binary portability, and native Windows 10/11 UI.

![TinyVSR demo](docs/demo.gif)

## Why TinyVSR?

VsrSwitcher demonstrated that RTX VSR can be controlled without restarting the display adapter. TinyVSR keeps that core mechanism and improves packaging and desktop integration:

- **Single portable executable** — no .NET Runtime, VC++ Redistributable, extra DLLs or JSON files alongside the EXE.
- **One persistent tray icon** — a fixed GUID and `NIM_MODIFY` preserve the icon identity when switching between ON and OFF. Windows controls whether it is pinned next to the clock.
- **Native Windows 10/11 UI** — system popup menu, light/dark mode, high-contrast support and per-monitor DPI scaling.
- **Bilingual UI (EN / RU)** — switch languages on the fly from the tray menu; defaults to the Windows UI language.

## Requirements

- **Windows 10 / 11 (x64)**
- **NVIDIA GeForce RTX GPU** supporting RTX Video Super Resolution
- **NVIDIA App** installed — TinyVSR uses NVIDIA App's own `NvCpl.dll`.

Tested on RTX hardware (Windows 11, NVIDIA App).

## Download & Usage

Download from [Releases](../../releases/latest):

- **Installer:** `TinyVSR-Setup-x64.exe` — installs for the current user, without administrator rights, by default to `%LOCALAPPDATA%\Programs\TinyVSR`. Includes English and Russian setup UI, optional Start menu and desktop shortcuts, autostart and addition to the user PATH. Uninstall from Windows Settings.
- **Portable:** `TinyVSR-Portable-x64.exe` — move to a permanent folder before enabling autostart or pinning the icon, then run it.

Close any running instance of TinyVSR (including the portable edition) from the tray before installing, updating or uninstalling. Uninstalling retains your preferences, removes the startup entry if it points to the installed EXE, and removes only the PATH entry added by Setup.

> **Note:** Releases are not Authenticode-signed, so Windows SmartScreen may ask for confirmation. Verify the binary against `SHA256SUMS.txt`, inspect the GitHub Actions build, or compile from source.

### Controls

- **Left-click** the tray icon or press **`Ctrl+Alt+Shift+V`** to toggle VSR on/off (restores your last used quality level).
- **Right-click** for the menu:
  - **Video Super Resolution** — quick toggle
  - **Quality** — `1 - Very low`, `2 - Low`, `3 - Medium`, `4 - High`, or `Auto`
  - **GPU priority (Auto only)** — `Low`, `Medium`, `High`
  - **Show status indicator on video** — toggles NVIDIA's on-video VSR badge
  - **Start with Windows** — per-user HKCU startup entry
  - **Hotkey...** — custom global shortcut (`RegisterHotKey`, no low-level keyboard hooks)
  - **Tray icon settings...** — opens Windows taskbar settings
  - **Language** — `English` / `Русский`
  - **About TinyVSR...** — version, project link and credits
  - **Exit** — closes the tray application

## Command Line

If you select **Add TinyVSR to PATH** during installation, open a new terminal and use `TinyVSR --doctor --json | Out-String` from any folder.

The executable also works as a CLI tool (`--json` outputs a single JSON object for commands that return output). In PowerShell, use a pipe to wait for this GUI-subsystem executable:

```powershell
.\TinyVSR-Portable-x64.exe --status --json | Out-String
.\TinyVSR-Portable-x64.exe --doctor --json | Out-String
.\TinyVSR-Portable-x64.exe --toggle | Out-String
.\TinyVSR-Portable-x64.exe --quality high | Out-String
.\TinyVSR-Portable-x64.exe --indicator toggle | Out-String
Start-Process .\TinyVSR-Portable-x64.exe -ArgumentList '--exit' -Wait
```

Commands: `--status`, `--doctor`, `--toggle`, `--on [level]`, `--off`, `--quality <off|verylow|low|medium|high|auto|0..5>`, `--gpu-util <low|medium|high|0..2>`, `--indicator <on|off|toggle>`, `--exit`, `--help`, `--version`.

Command names and enum values are case-insensitive. For an installed copy, use `TinyVSR.exe` instead of `TinyVSR-Portable-x64.exe` in these commands.

## How It Works & Privacy

- **No telemetry or network requests by TinyVSR itself.** The GitHub link opens in your browser; NVIDIA App and its DLL have their own behavior.
- **No resident `NvCpl.dll` lock.** NVIDIA API calls run in short-lived processes, so the resident tray does not hold the DLL open.
- **Read-only driver registry.** The tray reads `HKLM\SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}\NNNN`, using `RegNotifyChangeKeyValue` and a periodic fallback to stay synchronized.
- **Pre-write safety gate.** TinyVSR checks that the undocumented API rejects invalid ID `0xFFFF` and compares live values with registry values before writing. A mismatch blocks the operation; this cannot guarantee compatibility with every future NVIDIA App version.
- **Stored preferences (user-only):**
  - `HKCU\Software\TinyVSR` — `LastQuality`, `Hotkey`, `Language`
  - `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` — `TinyVSR` when autostart is enabled
  - Windows `StartupApproved\Run` state is consulted and cleared when changing autostart.

## Building from Source

Requires Visual Studio 2022 (MSVC v143 x64, Windows SDK, CMake):

```bat
cmake --preset vs2022-x64
cmake --build --preset release
```

Output: `build/Release/TinyVSR.exe`.

To build the installer, install [Inno Setup 6.3 or newer](https://jrsoftware.org/isinfo.php) on the build machine and run from the repository root:

```powershell
powershell -ExecutionPolicy Bypass -File .\installer\build.ps1
```

Output: `dist/TinyVSR-Setup-x64.exe`. Inno Setup is a build-time dependency only. The installer version comes from the executable; the application version is set in `CMakeLists.txt`.

[GitHub Actions](../../actions) builds both binaries, runs smoke tests and generates `SHA256SUMS.txt`. To verify a download:

```powershell
Get-FileHash .\TinyVSR-Portable-x64.exe -Algorithm SHA256
Get-FileHash .\TinyVSR-Setup-x64.exe -Algorithm SHA256
```

## Changelog

See [CHANGELOG.md](CHANGELOG.md).

## Credits & License

Licensed under the [MIT License](LICENSE).

Ported to native C++ from [**VsrSwitcher**](https://github.com/Alex-D-Green/VsrSwitcher) by **Alex-D-Green**. Huge thanks for researching and documenting NVIDIA App's `NvCpl.dll` entry points, parameter order, and setting IDs (`0x317`, `0x32F`, `0x330`).
