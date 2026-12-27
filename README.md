# Frame

[![Releases](https://img.shields.io/badge/Releases-1A7F37?style=for-the-badge)](https://github.com/t0deus/Frame/releases/latest)
[![English](https://img.shields.io/badge/English-0969DA?style=for-the-badge)](README.en.md)
[![Русский](https://img.shields.io/badge/Русский-0969DA?style=for-the-badge)](README.md)

Frame - программа для снимков экрана и разметки.

- **Установка не требуется.** Достаточно `Frame.exe`.
- Frame работает локально. Скриншоты остаются только у вас.
- **Компактный EXE.** Около 140 КБ.

**Системные требования:** Windows 10 или 11, 64-разрядная система.

Запустите `Frame.exe` из папки с правами на запись. Настройки хранятся в `settings.ini` рядом с EXE.

> [!WARNING]
> **Цифровая подпись.** У `Frame.exe` нет цифровой подписи. Windows SmartScreen может показать предупреждение при запуске. Скачивайте программу только из [Releases](https://github.com/t0deus/Frame/releases).

<table>
<tr>
  <td align="center" width="50%">
    <img src="assets/frame-drawing.gif" alt="Выделение области в Paint.NET, обводка текста и две стрелки" width="550">
    <blockquote><sub>Использование Frame — выделение области, кисть и стрелки.</sub></blockquote>
  </td>
  <td align="center" width="50%">
    <img src="assets/frame-censor.gif" alt="Кисть цензурирования размывает текст и цветные линии в Paint.NET" width="550">
    <blockquote><sub>Цензурирование — размытие текста и линий кистью.</sub></blockquote>
  </td>
</tr>
</table>

## Что умеет

- Делать снимок выбранной области или всего монитора под курсором.
- Сразу копировать снимок или сохранять его в PNG, JPEG и BMP.
- Добавлять кисть, маркер, линии, стрелки, прямоугольники, эллипсы и текст.
- Размывать участки снимка кистью «Цензурирование».
- Работать в системном трее. Горячие клавиши и язык интерфейса можно менять в настройках.
- При открытии вкладки «Другое» Frame проверяет обновления на GitHub.

## Горячие клавиши по умолчанию

| Клавиши | Действие |
|---|---|
| Print Screen | Выделить область |
| Shift + Print Screen | Скопировать весь экран монитора под курсором |
| Ctrl + C или Enter | Скопировать выделение |
| Ctrl + S | Сохранить в файл |
| Ctrl + колесо мыши | Изменить толщину кисти и размер текста |
| Ctrl + Z / Ctrl + Y | Отменить / повторить действие |
| Esc | Выйти из режима рисования или закрыть снимок |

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

[Лицензия MIT](LICENSE)

Код написан с помощью ИИ
