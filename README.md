# Notepad3

A personal fork of [Notepad2](http://www.flos-freeware.ch) 4.2.25, the light-weight Scintilla-based text editor for Windows by Florian Balmer. It keeps Notepad2's small, single-executable, plain Win32 design and adds the things its author deliberately left out: tabs, unsaved work that survives a crash or restart, and search across every open file.

This project is not affiliated with or endorsed by Florian Balmer. It is also unrelated to the Notepad3 editor published by Rizonesoft, which is a separate fork of the same original.

The application itself is still named Notepad2 in its executable, window title and settings file. Renaming it to Notepad3 throughout is planned.

## What is different from Notepad2 4.2.25

| Feature | Status |
|---|---|
| Builds with current Visual Studio, for Win32 and x64 | Done |
| Tabbed editing | Done |
| Choice of Ctrl+Tab order: tab-strip order or most recently used | Done |
| Unsaved tabs survive crashes and OS restarts | Planned |
| Search across all open tabs, with Find Next and Find All | Planned |
| Rename the application to Notepad3 | Planned |

### Tabs

- Each file opens in its own tab. File > New (Ctrl+N) opens a new tab, and opening a file that is already open switches to its tab.
- Starting the editor again, or opening a file from Explorer, adds a tab to the window that is already running. Alt+N, Alt+0 and the `/n` command-line switch still open a separate window.
- Closing a modified tab asks to save. Closing the window asks for each modified tab.
- A tab whose file changed on disk is marked, and you are asked about it when you switch to that tab.
- Scheme, encoding, line endings and read-only state belong to each tab. View settings such as zoom, line numbers and scheme styles apply to all tabs.

### Shortcuts that changed

| Shortcut | Notepad2 4.2.25 | This fork |
|---|---|---|
| Ctrl+Tab | Insert a literal tab | Next tab |
| Ctrl+Shift+Tab | (none) | Previous tab |
| Ctrl+F4 | Same as New | Close tab |
| Ctrl+N | New file, replacing the current one | New file in a new tab |

Ctrl+W is still word wrap, as in Notepad2.

Settings > Recently Used Tab Order makes Ctrl+Tab move through tabs in the order you last used them, so a quick Ctrl+Tab switches between your two most recent tabs.

The full shortcut list and the original feature documentation are in [Notepad2.txt](Notepad2.txt).

## Building

Requirements: Visual Studio with the "Desktop development with C++" workload and a Windows 10 or later SDK. The project is built and tested with Visual Studio 2026.

Open `Notepad2.sln` in Visual Studio, or from a Developer PowerShell:

```powershell
msbuild Notepad2.sln -p:Configuration=Release -p:Platform=x64
```

Configurations are `Debug` and `Release` for `Win32` and `x64`. Output goes to `build\bin\<Platform>\<Configuration>\Notepad2.exe`.

Release builds link the Visual C++ runtime dynamically, so the executable needs the Visual C++ Redistributable on the machine it runs on.

The original Visual C++ 7.0 project (`Notepad2.vcproj`) and the WDK 7.1 makefile (`wdkbuild/`) are kept for reference. They are not used or tested.

### Code navigation with clangd

MSBuild does not write a compilation database, so a script generates one from `Notepad2.vcxproj`:

```powershell
pwsh tools\gen-compile-commands.ps1
```

This writes `compile_commands.json` to the repository root (ignored by git, since it contains absolute paths). Rerun it after adding or removing source files or changing the project's include directories or definitions. It defaults to `Debug` and `x64`; pass `-Configuration` and `-Platform` to change that.

## Settings file

Like Notepad2, the editor looks for `Notepad2.ini` beside the executable first and falls back to `%APPDATA%\Notepad2.ini`. If you also use the original Notepad2, the two will share that file. To keep them apart, put a `Notepad2.ini` (an empty file is enough) next to this build's executable.

## Credits and license

- **Notepad2** is Copyright © 2004-2011 Florian Balmer and is distributed under a BSD-style license. See [License.txt](License.txt). The original author's notes on the source code are in [Readme.txt](Readme.txt).
- **Scintilla** 2.24, the editing component in `scintilla/`, is Copyright 1998-2003 by Neil Hodgson. See [scintilla/License.txt](scintilla/License.txt).

Both licenses require their copyright notices to be kept with the source and with any binary distribution. Florian Balmer's name may not be used to endorse or promote this fork.
