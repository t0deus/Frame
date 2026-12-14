# Frame

[![Скачать](https://img.shields.io/badge/%D0%A1%D0%BA%D0%B0%D1%87%D0%B0%D1%82%D1%8C-1A7F37?style=for-the-badge "Frame.exe для Windows 10/11 x64")](https://github.com/t0deus/Frame-screenshot/releases/latest/download/Frame.exe)
[![English](https://img.shields.io/badge/English-0969DA?style=for-the-badge)](README.en.md)
[![Русский](https://img.shields.io/badge/%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%B8%D0%B9-0969DA?style=for-the-badge)](README.md)

Лёгкая программа для снимков экрана и разметки на Windows 10/11 x64. Скачайте `Frame.exe` и запустите. Программа работает в трее и хранит настройки рядом с EXE.

- **Print Screen** — выделить область.
- **Shift + Print Screen** — скопировать весь монитор под курсором.
- **Ctrl + C** — скопировать выделение.
- **Ctrl + S** — сохранить в PNG, JPEG или BMP.

В редакторе есть кисть, маркер, стрелки, фигуры и текст. В настройках можно сменить горячие клавиши, язык и включить автозапуск. Ссылка на репозиторий находится в настройках на вкладке «Другое».

## Сборка

В PowerShell из папки проекта:

```powershell
python -m pip install --target .tools ziglang==0.13.0
./build.ps1
```

Готовый файл — `build/Frame.exe`.

Да это сделано ИИ
