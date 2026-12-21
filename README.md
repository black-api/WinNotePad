# WinNotePad — C++/Qt rebuild of Windows Notepad

A native reconstruction of Windows Notepad from the
`Microsoft.WindowsNotepad_11.2609.11.0` MSIX package. It is written in C++20
with Qt 6 Widgets and builds on Linux, Windows and macOS.

The UI follows Windows 11 Notepad: tab strip, File/Edit/View menu bar, settings
page, status bar and in-editor find/replace. The window uses the 8 px rounded
frame from `../WinTerminal/converter/build/wt_corner_frame.cpp`.

## Screenshots

Rendered from this build with the extracted icons and string table.

| Light | Dark |
|---|---|
| ![Light](docs/screenshots/light.png) | ![Dark](docs/screenshots/dark.png) |

| Settings (light) | Find / replace |
|---|---|
| ![Settings](docs/screenshots/light-settings.png) | ![Replace](docs/screenshots/replace.png) |

| File menu | About | Go to line |
|---|---|---|
| ![Menu](docs/screenshots/menu.png) | ![About](docs/screenshots/about.png) | ![Go to line](docs/screenshots/go-to-line.png) |

## Requirements

- **CMake 3.16+**
- **C++20 compiler**: GCC 11+, Clang 14+, or MSVC 2022
- **Qt 6.5+** with the **Widgets** and **PrintSupport** modules
- Optional: **Qt Test** for the smoke tests

Everything else (icon font, PNG icons, UI strings) is embedded in the
executable. There is no runtime dependency on the original MSIX package.

## Quick start with Qt Creator

This is the least error-prone route on any desktop:

1. Install the Qt Online Installer and a Qt 6.5+ kit for your compiler.
2. Open `CMakeLists.txt` in Qt Creator.
3. Select the Qt 6 kit, click **Configure**, then **Build** and **Run**.

Qt Creator supplies CMake, Ninja and the correct `CMAKE_PREFIX_PATH`.

## Build on Linux

### Debian / Ubuntu / Kali

```sh
sudo apt update
sudo apt install build-essential cmake qt6-base-dev
```

`qt6-base-dev` includes Widgets, PrintSupport and Qt Test.

### Fedora

```sh
sudo dnf install gcc-c++ cmake qt6-qtbase-devel
```

### Arch / Manjaro

```sh
sudo pacman -S --needed base-devel cmake qt6-base
```

### openSUSE

```sh
sudo zypper install gcc-c++ cmake qt6-base-devel
```

Build and run:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j3
./build/wnotepad
```

The output is `build/wnotepad` (no `.exe` on Linux).

## Build on Windows

Install Qt 6.5+ with the **MSVC 2022 64-bit** kit through the Qt Online
Installer. Either use Qt Creator, or run these commands in the
**“Qt 6.x.x (MSVC 2022 64-bit)”** terminal. Replace the Qt path with your
installed version.

### Visual Studio generator

```powershell
$env:CMAKE_PREFIX_PATH = "C:\Qt\6.8.0\msvc2022_64"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\Release\wnotepad.exe
```

### Ninja single-config

```powershell
$env:CMAKE_PREFIX_PATH = "C:\Qt\6.8.0\msvc2022_64"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
.\build\wnotepad.exe
```

The target is a GUI executable (`WIN32_EXECUTABLE`), so no console window
appears. The Windows resource icon is generated from
`assets/NotepadAppList.ico`.

To run the `.exe` on another PC, deploy the Qt DLLs:

```powershell
C:\Qt\6.8.0\msvc2022_64\bin\windeployqt.exe .\build\Release\wnotepad.exe
```

## Build on macOS

With Homebrew:

```sh
brew install qt cmake
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build -j3
open build/wnotepad.app
```

Qt Creator also works. The macOS icon is generated from
`assets/NotepadAppList.icns`. To make a standalone bundle:

```sh
"$(brew --prefix qt)/bin/macdeployqt" build/wnotepad.app
```

## Run

```sh
./build/wnotepad                       # Linux
.\build\Release\wnotepad.exe           # Windows (Visual Studio generator)
open build/wnotepad.app                # macOS
```

With no arguments it opens one empty **Untitled** tab. Pass files to open them
in tabs:

```sh
./build/wnotepad docs/demo.txt notes.txt
```

Settings and the recent-file list are stored with `QSettings` (Linux:
`~/.config/WinNotePad/Notepad.conf`; Windows/macOS use their normal registry or
plist locations).

## Build the tests (optional)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DWINNOTEPAD_BUILD_TESTS=ON
cmake --build build -j3
ctest --test-dir build --output-on-failure
```

On Linux, CTest runs the test binary with `QT_QPA_PLATFORM=offscreen`
automatically. Direct runs:

```sh
QT_QPA_PLATFORM=offscreen ./build/wnotepadTests     # Linux
.\build\Release\wnotepadTests.exe                   # Windows (VS generator)
.\build\wnotepadTests.exe                           # Windows (Ninja)
./build/wnotepadTests                               # macOS
```

On Windows with the Visual Studio generator, run CTest with the configuration:

```powershell
ctest --test-dir build -C Release --output-on-failure
```

## Install (optional)

```sh
cmake --install build --prefix "$HOME/.local"          # Linux
cmake --install build --config Release --prefix "$HOME\Apps\WinNotePad"  # Windows
cmake --install build --prefix "$HOME/Applications"    # macOS
```

The install rule is defined in `CMakeLists.txt`; it installs the application
only, not the optional test target.

## Troubleshooting

- **`Could not find a package configuration file for Qt6`**
  Set `CMAKE_PREFIX_PATH` to the Qt kit directory, for example
  `-DCMAKE_PREFIX_PATH=C:\Qt\6.8.0\msvc2022_64` or
  `-DCMAKE_PREFIX_PATH="$(brew --prefix qt)"`.
- **`Qt6PrintSupport` is missing**
  Install the Qt PrintSupport component. On Debian/Ubuntu it is included in
  `qt6-base-dev`; with the Qt Installer make sure the Qt Base module is fully
  installed.
- **Windows: the `.exe` will not start on another PC**
  Run `windeployqt.exe` as shown above; the target machine also needs the
  Visual C++ runtime.
- **macOS: `dyld` cannot find Qt libraries**
  Run `macdeployqt`.
- **`Could not connect to display` / Qt platform plugin error**
  Run from a desktop session. Headless builds can still run the tests with
  `QT_QPA_PLATFORM=offscreen` on Linux.
- **`wnotepad: command not found`**
  The binary is not installed system-wide by default. Run
  `./build/wnotepad` or install it and add the install prefix to `PATH`.
- **Rounded corners look square**
  The frameless window uses a `QRegion` mask plus transparent corners. Some
  minimal Wayland compositors do not honor window masks; the top/bottom
  painted corners still use transparent pixels. X11 and mainstream desktops
  work as expected.

## Implemented

- Frameless 8 px rounded window with transparent corners and a 1 px subtle
  border; native `startSystemMove`/`startSystemResize` with a manual fallback.
- Tabs with the extracted Notepad app icon, active-tab card, close buttons,
  `+` button, custom caption buttons, Ctrl+N / Ctrl+T / Ctrl+W / Ctrl+Tab,
  right-click tab menu (close / close others / close to the right), and
  middle-click close.
- File / Edit / View menu bar in the Windows 11 Notepad arrangement, with the
  settings gear at the right.
- File: new tab/window, open, save, save as, save all, page setup, print,
  recent files + clear list, close tab/window, exit.
- Edit: undo/redo, cut/copy/paste/delete, select all, time/date, find, find
  next/previous, replace, go to line, Font.
- View: zoom in/out/restore, word wrap, status bar.
- Fast `QPlainTextEdit` editor with multi-level undo, Windows Notepad tab stops,
  line/column and character counts, and per-tab zoom.
- In-editor find/replace card with match case, wrap around, replace and
  replace all.
- Settings page with system/light/dark theme, font family/style/size preview,
  word wrap and About. Settings/recent files persist through `QSettings`.
- Encoding support: UTF-8, UTF-8 with BOM, UTF-16 LE/BE, ANSI fallback, with
  BOM detection; CRLF/LF/CR detection and preservation; atomic saves with
  `QSaveFile`.
- Unsaved-change prompts, About and Go-to-line `ContentDialog`s, and printing
  through Qt PrintSupport.

## Not implemented

The MSIX also contains resources for AI writing tools, Markdown formatted
view, spell check, account/avatar, first-run experience and Store downloads.
These require Windows services, accounts, local models or a rich Markdown
editor; they are omitted rather than stubbed. Windows shell integration
(`ms-notepad` protocol, file associations, Explorer COM extension, MSIX
identity) is also outside a plain desktop build.

## Layout, colors and provenance

Exact WinUI theme brush literals and numeric XBF layout values are not present
as plain strings in the package. The rounded corner geometry and border
treatment come from the reference helper; colors and pixel metrics are marked
visual approximations of Windows 11 Notepad. See `docs/EXTRACTION.md` for the
full provenance, extracted actions/icons, shortcut unknowns and verification
results.

## Project layout

```
CMakeLists.txt
resources.qrc
assets/                     extracted icon font, PNG icons, .ico/.icns
data/notepad_en.json        extracted EN-US UI strings
src/                        C++20 / Qt Widgets sources
tests/smoke_test.cpp        optional Qt Test suite
tools/pri_dump.py           PRI parser used for extraction
docs/                       provenance, demo file, screenshots
```