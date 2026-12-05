# TW Capture Toolkit changelog

[臺灣繁體中文](CHANGELOG.md) · **English**

## [1.6.5-public.5] - 2026-12-01

### Added

- The portable package includes a Start menu shortcut script so you can pin the toolkit to the Windows taskbar.
- Added an [illustrated guide in Traditional Chinese (Taiwan)](docs/guide.zh-TW.md) to the repository.

### Changed

- The translucent floating snowflake now appears by default on first launch. Click it to open the tools menu.
- Choosing **Close** from the snowflake’s context menu hides it temporarily. Launch the EXE again to restore it in its previous position. Disabling the floating toolbar in settings still persists.
- Both the portable launcher and the main Windows EXE now use a blue six-point snowflake icon.
- Updated the Traditional Chinese and English READMEs to link to the illustrated guide and the [YouTube introduction](https://youtu.be/-RM0W2QL6fE).

### Usage notes

- If a previous version hid the snowflake after you chose **Close**, turn it back on under **Floating toolbar settings**. Refresh or reopen File Explorer if it still shows the old icon.

## [1.6.5-public.4] - 2026-12-01

### Added

- Released a Windows x64 portable build that defaults to Traditional Chinese (Taiwan), with a portable package, corresponding source code, native dependency sources, and `SHA256SUMS.txt`.
- The portable build includes the desktop snowflake menu, line bending, free polylines, and text and image stamps.
- Integrated offline Windows OCR. Smart paragraph layout can use an optional local model supplied by the user.
- Translation can switch between Google Translate in the browser and local Ollama.

[1.6.5-public.5]: https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/tag/v1.6.5-public.5
[1.6.5-public.4]: https://github.com/Job-HK-Wang/tw-capture-toolkit/releases/tag/v1.6.5-public.4
