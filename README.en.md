# Frame

[![Releases](https://img.shields.io/badge/Releases-1A7F37?style=for-the-badge)](https://github.com/t0deus/Frame/releases/latest)
[![English](https://img.shields.io/badge/English-0969DA?style=for-the-badge)](README.en.md)
[![Русский](https://img.shields.io/badge/Русский-0969DA?style=for-the-badge)](README.md)

Frame is a screenshot and annotation tool.

- **No installation required.** Just run `Frame.exe`.
- **Frame runs locally.** Your screenshots are never uploaded.
- **Small executable.** About 140 KB.

**Requirements:** Windows 10 or 11, 64-bit.

Run `Frame.exe` from a folder you can write to. Frame stores settings in `settings.ini` next to the EXE.

> [!WARNING]
> **Digital signature.** `Frame.exe` is not digitally signed, so Windows SmartScreen may show a warning when you run it. Download Frame only from this repository’s [Releases](https://github.com/t0deus/Frame/releases).

<table>
<tr>
  <td align="center" width="50%">
    <img src="assets/frame-drawing.gif" alt="Selecting an area in Paint.NET, circling text and drawing two arrows" width="550">
    <blockquote><sub>Using Frame — select an area, draw and add arrows.</sub></blockquote>
  </td>
  <td align="center" width="50%">
    <img src="assets/frame-censor.gif" alt="The mosaic brush blurs text and colored lines in Paint.NET" width="550">
    <blockquote><sub>Using the mosaic brush — blur text and lines.</sub></blockquote>
  </td>
</tr>
</table>

## Features

- Capture a selected area or the monitor under the pointer.
- Copy captures right away or save them as PNG, JPEG, or BMP.
- Annotate with a brush, highlighter, lines, arrows, rectangles, ellipses, and text.
- Blur parts of a screenshot with the Censor tool.
- Keep Frame in the system tray. Change shortcuts and interface language in Settings.
- Frame checks GitHub for updates when you open the Other tab.

## Default shortcuts

| Shortcut | Action |
|---|---|
| Print Screen | Select an area |
| Shift + Print Screen | Copy the entire screen under the pointer |
| Ctrl + C or Enter | Copy the selection |
| Ctrl + S | Save to a file |
| Ctrl + mouse wheel | Adjust brush width and text size |
| Ctrl + Z / Ctrl + Y | Undo / redo |
| Esc | Leave drawing mode or close the capture |

## Build

<details>
<summary>Instructions for developers</summary>

Building requires Python and PowerShell. Python installs the Zig package, which provides the compiler. Zig is only needed to build Frame, not to run it.

```powershell
python -m pip install --target .tools ziglang==0.13.0
./build.ps1
```

The executable is created at `build/Frame.exe`.

</details>

[MIT License](LICENSE)

Code written with AI.
