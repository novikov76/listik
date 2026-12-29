<p align="center">
  <img src="docs/cover.png" width="100%" alt="Listik. Hide your icons. See your notes. Two sticky notes on a Windows desktop show a train time and a packing list.">
</p>

<h1 align="center">Listik · Sticky notes for Windows</h1>

<p align="center">
  <strong><a href="https://raw.githubusercontent.com/novikov76/listik/main/downloads/Listik-0.5.0-win64.zip">Download for Windows x64 ↓</a></strong>
  &nbsp; · &nbsp; <a href="CHANGELOG.md">Release notes</a>
  &nbsp; · &nbsp; <a href="#a-visual-tour">Screenshots</a>
  &nbsp; · &nbsp; <a href="README.ru.md">Russian guide</a>
</p>

**One checkbox turns your desktop into a pinboard.** Right-click your Windows desktop and uncheck **View → Show desktop icons**. Your notes appear where you left them. Bring the icons back and the notes step out of the way. Your files stay put, and notes you closed by hand stay closed.

Listik is a **157 KiB** native Windows app written in C. It runs from a folder, works offline and saves your notes as local files. No installer or account required.

![Listik demo. Turning off Show desktop icons reveals two sticky notes. Turning it back on restores the icons.](docs/demo.gif)

[Still comparison](docs/switch.png) · [MIT license](LICENSE) · English · Русский · Deutsch · Español · 简体中文

## Your first note

1. [Download the ZIP](https://raw.githubusercontent.com/novikov76/listik/main/downloads/Listik-0.5.0-win64.zip), extract it to a folder you want to keep and run `Listik.exe`.
2. Choose a language and click **Write my first note**. If your icons are visible, Listik opens a quick editor. Write a reminder and press **Ctrl+W** to finish. Right-click the desktop and uncheck **View → Show desktop icons** to see it again.
3. Drag the top edge to move it. Pull the bottom-right corner to resize it. Open another note with **Ctrl+Alt+N**.
4. To get back a closed note, press **Ctrl+Alt+M**, choose **Notes** and pick its first line.

> **0.5.0 beta** · The Windows executable is unsigned. [SHA-256 checksums and release notes](CHANGELOG.md) · [Build from source](#build-and-test)

**First launch** · Choose **Maybe later** to leave Listik in the tray. Right-click its tray icon to open the menu. Existing notes or saved preferences skip the welcome screen.

<img src="docs/welcome.png" alt="The welcome screen with the language picker, keyboard shortcuts and first note button" width="510">

## Switch languages

Press **Ctrl+Alt+M → Listik settings → Language**. Choose **English**, **Русский**, **Deutsch**, **Español**, **简体中文** or **Follow Windows**, then click **Save**. Menus, tooltips and open sheets switch languages immediately. Your notes keep their original text and formatting.

Follow Windows uses the Windows display language when supported and English otherwise. Chinese uses simplified characters.

## A visual tour

### Write, highlight and cross things off

Hover over a sheet to reveal the toolbar. Highlight a departure time in blue, put a heading in bold or strike through something you packed. Move away and the controls disappear. You can also keep them visible in settings.

![Two sample notes with a bold heading, blue train times, italic text and the three ink colors](docs/editor.png)

| Action | Shortcut |
| --- | --- |
| New note · Open the menu | **Ctrl+Alt+N** · **Ctrl+Alt+M** |
| Bold · Italic · Underline | **Ctrl+B** · **Ctrl+I** · **Ctrl+U** |
| Strikethrough | **Ctrl+Shift+X** |
| Bullets · Numbered list | **Ctrl+Shift+L** · **Ctrl+Shift+7** |
| Save now · Hide this note | **Ctrl+S** · **Ctrl+W** |

### Capture a thought from File Explorer

Open **Ctrl+Alt+M → Add Note to Windows menu** and confirm once. Right-click a blank spot on the desktop and choose **New → Note**. This starts Listik if needed. No extra document appears on your desktop.

When icons are visible in the default mode, the Explorer command opens a temporary editor. Click **✓** or press **Ctrl+W** to finish. Your new note appears the next time you hide the icons. Closing an empty editor keeps it hidden. The regular **Ctrl+Alt+N** shortcut queues one new sheet until you hide your icons.

![Quick editor with the check mark in the upper right, next to the right-click text editing menu](docs/quick.png)

### Give each note its own look

Pick from six paper colors, three ink colors and five fonts. The gear changes one note. Use **Ctrl+Alt+M → Listik settings** for shared defaults. Choose 9–36 pt text, adjust the corners and set opacity from 45% to 100%.

![A blue note next to the light menu with the six paper colors, pin, duplicate, hide and trash commands](docs/paper.png)

| Shared defaults | One note |
| :---: | :---: |
| ![Settings for display mode, new notes, ink, toolbar and appearance](docs/settings.png) | ![Appearance settings for one lavender note with Georgia at 15 pt](docs/custom.png) |

### Decide where notes belong

| Display mode | What happens |
| --- | --- |
| **Replace desktop icons** | Notes appear only while icons are hidden. This is the default. |
| **Always on desktop** | Notes stay behind application windows, even when icons are visible. |
| **Floating windows** | Notes behave like separate windows. Choose **… → Always on top** to pin one on top. |

### Find the note you need

Right-click the tray icon or press **Ctrl+Alt+M**. **New** opens the creation menu. **Notes** lists notes by first line and color. Closed sheets are marked **Hidden**. Choose **Show all**, **Hide all** or **Open notes folder**.

| Create a note from the Listik menu | Reopen a hidden note |
| :---: | :---: |
| ![Listik's own creation menu and a yellow note](docs/listik.png) | ![Notes menu with three colored entries including a hidden note](docs/library.png) |

*The examples use the app's own renderer with sample text on an illustrated desktop. The animation illustrates the Windows checkbox and the default mode.*

## Your files

Listik saves about half a second after you pause typing. Paste inserts plain text. Open `%LOCALAPPDATA%\Listik\notes` to see each note's three files.

| File | Contents |
| --- | --- |
| `.rtf` | Formatted text that Listik reads when it opens |
| `.txt` | Searchable UTF-8 copy, refreshed on save |
| `.ini` | Position, size, appearance and hidden state |

- **Portable storage** — Create an empty `portable.txt` next to the executable before starting it. Notes will live under `data` in that folder. Existing notes stay in their previous location.
- **Backup and recovery** — Quit with **Quit Listik** and copy the data folder. To undo a deletion, move the three matching files from `trash` to `notes` while the app is closed.
- **Moving or updating** — Turn off **Start at sign-in** and the Explorer menu entry if enabled. Quit the old version, move or replace the executable, then turn your options back on. Both options are off by default.

## Build and test

On Windows x64, put Zig 0.14.1 on `PATH` or set `ZIG` to the full path of `zig.exe`. Run this from Command Prompt in the repository root.

```bat
build.bat test
```

The test suite includes the welcome screen, all five translations, switching languages, reloading the saved preference and checking that note text and selections survive a switch. UI translations live in [src/strings.inc](src/strings.inc).

The build produces `build\Listik.exe`. Tests use isolated data and a simulated desktop. Look for `report.txt` and sample renders in `build\test-*`. Run `build.bat` alone to skip the tests. The alternative CMake project for MSVC is unverified.

Listik listens for changes to the Explorer desktop icon list. It leaves the Windows icon setting under your control. Desktop mode depends on Explorer's window hierarchy. If notes fail to appear, try **Floating windows**.

Tested on Windows 11 x64 with two monitors at 100% scaling. Windows 10, mixed scaling, Win+D and forced Explorer restarts still need hands-on testing.

## Help improve Listik

Tried it on a different setup? [Open an issue](https://github.com/novikov76/listik/issues/new/choose) with your Windows build, monitor scaling and the steps you took. Please use sample notes in screenshots.

If Listik earns a spot on your desktop, give it a star on GitHub. [See the roadmap](docs/roadmap.md).
