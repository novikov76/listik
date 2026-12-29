# Release notes

## Listik 0.4.0 beta

[Download the Windows x64 ZIP](https://raw.githubusercontent.com/novikov76/listik/main/downloads/Listik-0.4.0-win64.zip) · [Illustrated guide](README.md) · [Russian guide](README.ru.md)

**Hide your desktop icons to see your notes.** Show the icons again to put the notes away. Listik remembers which sheets you closed by hand.

- Switch between English, Russian and **Follow Windows** under **Ctrl+Alt+M → Listik settings → Language**. The change applies without restarting.
- Add **New → Note** to the desktop context menu. A temporary editor lets you capture a thought while icons are visible.
- Keep notes on the desktop or switch to floating windows. Customize fonts, paper color, ink, opacity and corners.
- Drag a corner to resize a note. Listik updates the paper and its dimensions together to avoid black areas during rapid resizing.
- Notes save locally as RTF with UTF-8 text copies. Portable storage is optional.

### Getting started

Extract the ZIP and open `Listik.exe`. Right-click the desktop and uncheck **View → Show desktop icons**. Use **Ctrl+Alt+N** for a new sheet and **Ctrl+Alt+M** for the menu.

If upgrading, disable the optional Windows menu and sign-in shortcuts before you move the executable. Quit the old version from the tray first. Your default data folder is `%LOCALAPPDATA%\Listik`.

### Build details

The 132 KiB executable is unsigned. The 122 automated checks passed on Windows 11 x64. Mixed-DPI monitors and Windows 10 need further testing.

| File | SHA-256 |
| --- | --- |
| `Listik-0.4.0-win64.zip` | `c1ee56abcea4160e57672644b21f6f8ce654b2556f13eb93dc4663dd84c12b7f` |
| `Listik.exe` | `9bec497f53e04040615be1948240ef2d4aaf48a86acf67203a21c31fe4bf44ff` |
