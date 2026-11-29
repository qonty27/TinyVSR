# Changelog

All notable changes to TinyVSR are documented here.

## [1.0.0] - 2026-11-29

First public release.

### Added

- Native C++ Win32 tray utility for NVIDIA RTX Video Super Resolution, with on/off toggle, quality presets, GPU priority and on-video indicator control.
- Custom global hotkey with availability checking, default reset and disable options.
- English and Russian UI, light and dark themes, high-contrast support and per-monitor DPI scaling.
- CLI with JSON output and NVIDIA API compatibility diagnostics.
- Portable x64 executable and per-user bilingual installer with optional Start menu and desktop shortcuts, autostart and user PATH integration.
- GitHub Actions builds, CLI and installer smoke tests, and SHA-256 checksums.
- English and Russian documentation, animated demo and bug report form.

### Reliability

- One persistent tray icon with Explorer restart recovery and deduplicated icon updates.
- Native tray popup menu follows the Windows application theme, with a system fallback on older builds.
- Serialized short-lived NVIDIA API workers, compatibility checks before writes and readback validation.
- Strict hotkey parsing, rejection of common Ctrl-only application shortcuts, and case-insensitive CLI keywords.
- Clean tray shutdown and separation of modal dialogs from popup menu state.
- Installer requires the tray to be closed before installation, updates or uninstall; safe cleanup of installer-owned PATH entries.
- Centralized application version and consistent C++ formatting.

### Notes

- Requires Windows 10/11 x64, a supported GeForce RTX GPU and NVIDIA App.
- NVIDIA's internal API is undocumented; future NVIDIA App updates may require compatibility fixes.
- Release binaries are not Authenticode-signed.
