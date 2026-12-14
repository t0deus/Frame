# Frame

[![Download Frame.exe](https://img.shields.io/badge/%D0%A1%D0%BA%D0%B0%D1%87%D0%B0%D1%82%D1%8C-1A7F37?style=for-the-badge "Frame.exe for Windows 10/11 x64")](https://github.com/t0deus/Frame-screenshot/releases/latest/download/Frame.exe)
[![English](https://img.shields.io/badge/English-0969DA?style=for-the-badge)](README.en.md)
[![Русский](https://img.shields.io/badge/%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%B8%D0%B9-0969DA?style=for-the-badge)](README.md)

Frame is a lightweight, local screenshot tool for Windows 10/11 x64. Download `Frame.exe`, put it in a folder you can write to, and run it. Frame stays in the system tray and stores its settings in `settings.ini` next to the executable.

Left-click the tray icon to start a capture or right-click it for settings. Running the EXE again opens the active instance’s settings or brings its editor to the foreground. If an enabled capture shortcut is already taken, Frame shows a Windows notification and exits.

| Shortcut | Action |
|---|---|
| Print Screen | Freeze the monitor under the pointer and select an area |
| Shift + Print Screen | Copy the entire monitor under the pointer |
| Arrow keys / Shift + arrow keys | Move the selection by 1 / 10 pixels |
| Ctrl + A | Select the entire monitor |
| Ctrl + C or Enter | Copy the selection |
| Ctrl + S | Save as PNG, JPEG, or BMP |
| Ctrl + Z / Ctrl + Y | Undo / redo an edit |
| Shift while drawing a shape | Draw a square or a circle |
| Esc | Close the palette, leave the drawing tool, or close the capture |

## Editing

Choose the brush, highlighter, line, arrow, rectangle, ellipse, or text tool from the toolbar. Use the color swatch to open the palette and the line icon to change the stroke width. You can draw or place text anywhere on the frozen image. The editor keeps annotations visible when the selection moves. When you save or copy, the result contains the area inside the selection.

Click the displayed dimensions to enter an exact width and height in pixels. Press Tab to switch fields and Enter to apply. Click the text tool and then the image to add a note. Drag the blue handle to move the note. Ctrl + Enter finishes editing the text.

The save dialog remembers the last successful destination. Settings let you change capture shortcuts, the interface language, the default image format and JPEG quality, and whether Frame starts with Windows.

## Building

Run these commands from the repository root in PowerShell. Skip the install command if `.tools/ziglang/zig.exe` is already present.

```powershell
python -m pip install --target .tools ziglang==0.13.0
./build.ps1
./build.ps1 -Tests
```

The regular build produces `build/Frame.exe`. The test build produces `build/check.exe`. Close Frame and run the tests from the `build` folder so the two processes do not compete for the same capture shortcuts.

## Capture limits

Frame uses GDI by default and falls back to DXGI if capture fails or produces a completely black frame. You can enable DXGI for every capture in the settings. Protected surfaces and some full-screen games can still produce a black frame or a capture error. Each capture covers one monitor.
