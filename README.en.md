# Frame

[![Download Frame.exe](https://img.shields.io/badge/%D0%A1%D0%BA%D0%B0%D1%87%D0%B0%D1%82%D1%8C-1A7F37?style=for-the-badge "Frame.exe for Windows 10/11 x64")](https://github.com/t0deus/Frame-screenshot/releases/latest/download/Frame.exe)
[![English](https://img.shields.io/badge/English-0969DA?style=for-the-badge)](README.en.md)
[![Русский](https://img.shields.io/badge/%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%B8%D0%B9-0969DA?style=for-the-badge)](README.md)

A lightweight screenshot and annotation tool for Windows 10/11 x64. Download and run `Frame.exe`. It runs in the system tray and stores settings next to the EXE.

- **Print Screen** — select an area.
- **Shift + Print Screen** — copy the entire monitor under the pointer.
- **Ctrl + C** — copy the selection.
- **Ctrl + S** — save as PNG, JPEG, or BMP.

The editor includes a brush, highlighter, arrows, shapes, and text. In Settings, you can change shortcuts, switch languages, and enable startup with Windows. The Other tab in Settings links to the GitHub repository.

## Build

From the project folder in PowerShell:

```powershell
python -m pip install --target .tools ziglang==0.13.0
./build.ps1
```

The build creates `build/Frame.exe`.

Yes, this was made with AI.
