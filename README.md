# Frame

[![Скачать](https://img.shields.io/badge/Скачать-Releases-1A7F37?style=for-the-badge)](https://github.com/t0deus/Frame-screenshot/releases/latest)
[![English](https://img.shields.io/badge/English-0969DA?style=for-the-badge)](README.en.md)
[![Русский](https://img.shields.io/badge/Русский-0969DA?style=for-the-badge)](README.md)

Frame — программа для снимков экрана и разметки. **Размер EXE около 145 КБ.**

**Системные требования:** Windows 10 или 11, 64-разрядная система.

![Frame выделяет область в Paint.NET и отмечает кисть рамкой и стрелкой](assets/frame-demo.gif)

## Что умеет

- Делать снимок выбранной области или всего монитора под курсором.
- Сразу копировать снимок или сохранять его в PNG, JPEG и BMP.
- Добавлять кисть, маркер, линии, стрелки, прямоугольники, эллипсы и текст.
- Работать в системном трее. Горячие клавиши и язык интерфейса можно менять в настройках.

## Сборка

<details>
<summary>Инструкции для разработчиков</summary>

Для сборки нужны Python и PowerShell. Python устанавливает пакет Zig, который предоставляет компилятор. Zig используется только при сборке, для запуска Frame он не нужен.

```powershell
python -m pip install --target .tools ziglang==0.13.0
./build.ps1
```

Готовый файл появится в `build/Frame.exe`.

</details>

## Лицензия

Frame распространяется по лицензии [MIT](LICENSE). Можно использовать, изменять и распространять программу с сохранением уведомления об авторских правах и текста лицензии.

Код написан с помощью ИИ.
