# Notepad3

A personal fork of [Notepad2](http://www.flos-freeware.ch) 4.2.25, the light-weight Scintilla-based text editor for Windows by Florian Balmer. It keeps Notepad2's small, single-executable, plain Win32 design and adds the things its author deliberately left out: tabs, unsaved work that survives a crash or restart, and search across every open file.

This project is not affiliated with or endorsed by Florian Balmer. It is also unrelated to the Notepad3 editor published by Rizonesoft, which is a separate fork of the same original.

## What is different from Notepad2 4.2.25

| Feature | Status |
|---|---|
| Builds with current Visual Studio, as a 64-bit application | Done |
| Tabbed editing | Done |
| Choice of Ctrl+Tab order: tab-strip order or most recently used | Done |
| Tab right-click menu: Copy Full Path and Reveal in Explorer | Done |
| Reorder tabs by dragging them, or with Ctrl+Alt+PgUp and Ctrl+Alt+PgDn | Done |
| Tabs and unsaved text survive crashes, OS restarts and closing the window | Done |
| Asks how to normalize files with inconsistent line endings | Done |
| Find Next and Find Previous across all open tabs | Done |
| Find All across all open tabs, with a list of results | Done |
| Rename the application to Notepad3, with its own version numbers (from 1.0.0) | Done |
| Larger toolbar icons, following the display scaling | Done |
| Markdown syntax highlighting | Done |
| Menu item to replace Windows Notepad | Done |
| Dark mode for the editor, the main window and the menus | Done |
| Markdown preview beside or instead of the source | Done |
| Save files in protected folders with administrator rights | Done |

### Tabs

- Each file opens in its own tab. File > New (Ctrl+N) opens a new tab, and opening a file that is already open switches to its tab.
- Starting Notepad3 again without a file, such as from the Start menu, brings the open window forward with an empty new tab. An empty untitled tab that is already there is reused, so this never piles up blank tabs.
- File > Open (Ctrl+O) can open several files at once: select them with Ctrl or Shift, and each opens in its own tab. The same goes for the dialog that appears when you drop a folder on the window or choose one in the favorites.
- Starting the editor again, or opening a file from Explorer, adds a tab to the window that is already running. Alt+N, Alt+0 and the `/n` command-line switch still open a separate window.
- Closing a modified tab asks to save. Closing the window doesn't, the tabs are back on the next start (see below).
- A tab whose file changed on disk is marked, and you are asked about it when you switch to that tab.
- Right-click a tab for Copy Full Path, which puts the file's full path on the clipboard, and Reveal in Explorer, which opens the file's folder in File Explorer with the file selected. Both act on the tab you clicked, which doesn't have to be the active one, and are greyed out for a new tab that was never saved.
- Drag a tab left or right to move it. Ctrl+Alt+PgUp and Ctrl+Alt+PgDn (File > Move Tab Left, Move Tab Right) move the active tab one place. The new order is kept with the other tabs across restarts, and Ctrl+Tab and searching all tabs follow it. A tab can't be dragged out of the window.
- Scheme, encoding, line endings, zoom and read-only state belong to each tab. View settings such as line numbers and scheme styles apply to all tabs.

### Open tabs and unsaved text are kept

The open tabs, including the text of the ones you never saved, are written to disk while you work. They are restored on the next start, whether the window was closed, Windows was restarted or the editor was killed.

- Tab order, active tab, caret, scroll position, scheme, encoding and line endings are restored too. The undo history is not.
- Restored text is still unsaved: the tab is shown as modified, and your file on disk is only written when you save.
- If a file was changed or deleted in the meantime and the tab has unsaved changes, the tab is marked and you are asked about it, as for any other file changed on disk.
- Only one window keeps its tabs. Separate windows (Alt+N, Alt+0, `/n`), `/c`, `/b` and `/f0` don't restore or store anything, and ask to save when they are closed. With `ReuseWindow=0` the first window keeps its tabs.
- If the tabs can't be written when you close the window, you are told why and asked to save instead.

Text is written 3 seconds after you stop typing, or at the latest every 30 seconds while you keep typing. A crash can lose what was typed since then.

Settings > Keep Tabs and Unsaved Text turns this off and deletes the stored data. Closing the window then asks for each modified tab.

The data is in a folder next to the settings file, with the same name and the extension `.session`, for example `Notepad3.session` beside `Notepad3.ini`. Without a settings file it's created beside the executable, or in `%APPDATA%` if that folder is write-protected. **The unsaved text is stored there unencrypted.** Damaged session data is never deleted, it's moved to `Notepad3.session.damaged-<date>-<time>`.

These values in the `[Settings2]` section of the settings file can be changed:

| Name | Default | Meaning |
|---|---|---|
| `SaveSession` | 1 | 0 turns the feature off, same as the menu command |
| `SessionSaveDelay` | 3000 | Milliseconds without typing before text is written |
| `SessionLargeFileMB` | 50 | Documents above this size are written less often |
| `SessionLargeFileDelay` | 60000 | Minimum milliseconds between a change and writing it, for those documents |

### Inconsistent line endings

If a file contains more than one kind of line ending, you are asked which one to use: Windows (CR+LF), Unix (LF), Mac (CR), or leave it as it is.

- Each tab is asked about when you first switch to it, so opening several files or restoring tabs never stacks questions. If the file was also changed on disk, that question comes first.
- Converting changes the text only, as one undo step. Your file is written when you save.
- The status bar shows `Mixed` instead of the line ending type while the line endings are inconsistent. Click it to get the question again.
- A file you leave as it is keeps its line endings when you save, for as long as its tab is open, also after a restart. The option "Ensure consistent line endings when saving" (File > Line Endings > Default) doesn't apply to it.
- Read-only files, and files reloaded automatically, only show `Mixed`, as does text that becomes inconsistent while you edit. With the option above, you are asked when you save it.

### Search in all open tabs

Turn on "All open tabs" in the Find dialog (Ctrl+F), and Find Next and Find Previous continue in the other tabs when there are no more matches in the current one. It's off by default.

- Tabs are searched in the order of the tab strip, as if they were one document. A tab without a match is skipped without being shown.
- After the last tab you are asked once whether to restart at the first one, and only if there is something to find there. "Don't wrap around" stops at the last tab instead. Tick "Don't display this message again" in the question and the search restarts without asking, in one tab or in all; Settings > Ask Before Search Wraps Around turns the question back on.
- The option also applies to F3, Shift+F3, Ctrl+F3 and Ctrl+Shift+F3 while the dialog is closed, and to F3 and Shift+F3 inside the dialog. Shift+F3 inside the dialog finds the previous match without extending the selection, which it did in Notepad2. The option is saved with the other settings (`FindAllTabs` in the settings file).
- Select To Next and Select To Previous (F2, Shift+F2) stay in the current tab. In the Replace dialog the option is called "In all open tabs"; there it is used by Find Next, Find Previous and Replace All (see below). Replace and "In Selection" stay in the current tab.

### Replace All in all open tabs

With "In all open tabs" ticked in the Replace dialog (Ctrl+H), Replace All replaces in every open tab. With it unticked, or with only one tab open, Replace All works in the current tab as before.

- You are always asked first. The question says how many occurrences will be replaced in how many tabs and lists the tabs with their counts (the first 20, then how many more). Cancel changes nothing. If nothing is found anywhere, you only get the usual "not found" message.
- Match case, whole word, word start, regular expressions (with `\1` groups, `^` and `$`), transformed backslashes and `^c` (the clipboard) work as for Replace All in one tab. Each tab gets the search and replacement text in its own encoding.
- `^c` reads the clipboard once, so every tab gets the same text, each with its own line endings. If the clipboard holds no text (only an image, say) or empty text, `^c` is refused with a message and nothing is replaced, here as in Replace and Replace All in one tab.
- Each tab's replacements are one undo step in that tab; there is no undo across tabs. Changed tabs are marked modified, and nothing is written to disk until you save. Tabs without a match are not touched.
- No tab is switched to. Tabs keep their encoding and line endings, and inactive tabs keep their caret and scroll position as far as the editor allows.
- Skipped, and named in the question: read-only tabs, tabs whose file changed on disk and still wait for the question about it (switch to them first), and tabs whose encoding can't hold the replacement text, which is never written as `?`. Text to find that a tab's encoding can't hold is simply not found there, as with Find.
- Afterwards a message gives the number of replacements and tabs. It can be turned off with "Don't display this message again", together with the count message of a single tab.
- Rows of an open Find All panel are not updated; they behave as after any other edit.

### Find All

"Find All" in the Find dialog lists every match in a panel below the editor: the tab's file name, the line number and the text of the line, one row per match. With "All open tabs" every tab is searched, in the order of the tab strip, otherwise only the current one. Match case, whole word, word start, regular expressions and transformed backslashes work as for Find Next.

- Searching doesn't switch, scroll or change any tab. Double-click a row or press Enter on it to go to its tab and select the match. Space does the same and leaves the focus in the list, so you can step through the results with the arrow keys and Space.
- The line above the list shows the search text and how many matches were found in how many tabs. A new Find All replaces the previous results. At most 10,000 rows are listed, and the line says so when there were more.
- The results are not updated while you edit. If a row's match isn't where it was found any more, the first match on the same line is selected instead, or, if there is none, the line is shown and the panel says it no longer has a match. Closing a tab removes its rows.
- Long lines are shortened around the match, and the indentation, tabs and control characters aren't shown.
- Close the panel with its × button, or with Esc while the list has the focus. Drag its top edge to change its height, which is kept with the other settings (`FindAllHeight`). The results themselves are not kept.

### Toolbar icon size

Settings > Toolbar Icon Size sets the size of the main toolbar's icons: Small (16 pixels, as in Notepad2), Medium (24), Large (32), Extra Large (42), or Automatic, the default, which follows the display scaling (16 pixels at 100%, 24 at 150%, 32 at 200%, and sizes in between at other scalings). The same menu is on the toolbar's right-click menu. The change takes effect at once, keeps a customized button order, and is kept with the other settings (`ToolbarIconSize`: 0 for Automatic, or 16, 24, 32 or 42).

- The icons are the original 16-pixel artwork scaled up, so Large is an exact doubling and the other sizes are slightly soft.
- Toolbar bitmaps of your own in the `[Toolbar Images]` section are shown at their own size with Automatic, and scaled to the chosen size otherwise.
- The small buttons inside dialogs are not affected.

### Markdown highlighting

Files ending in `.md`, `.markdown`, `.mdown`, `.mkd`, `.mkdn` or `.mdwn` open with the Markdown scheme (also under View > Syntax Scheme, and its colours under Customize Schemes). It colours the markup as you type and changes nothing in the text: all markup characters stay visible. To see the document rendered, use the Markdown preview.

- Coloured: headings `#` to `######`, **strong**, *emphasis*, `inline code`, code blocks fenced with three or more backticks or tildes (a block ends only at a fence of the same character, at least as long as the one that opened it, with nothing after it), the `>` of block quotes, list markers, links and images, horizontal rules and `~~strikeout~~`.
- A heading needs a space after its `#` marks. An underscore inside a word (`snake_case_name`) is not emphasis. Emphasis or inline code left open ends at the next empty line.
- Known gaps: underlined (`===`) headings, tables and inline HTML are not coloured; a list marker indented four or more spaces is not recognised; `~~~` fences need an empty line before them.
- The highlighting comes from Scintilla's Markdown lexer (`scintilla/lexers/LexMarkdown.cxx`) with a few fixes, each marked `[Notepad3]` in that file.

### Dark mode

Settings > Color Mode chooses Light, Dark or Follow Windows, which uses the app mode set in Windows (Settings > Personalization > Colors) and changes along with it. The change takes effect at once in every tab and is kept with the other settings (`ColorMode`: 0 Light, 1 Dark, 2 Follow Windows). Light is the default, and looks exactly as before.

- Dark mode covers the editor, the title bar, the menu bar and the menus, the toolbar, the tab strip, the status bar, the scrollbars and the Find All panel. Dialogs, message boxes and tooltips stay light, and the toolbar icons are the same in both modes.
- Each scheme has a dark colour set of its own: Customize Schemes, Import and Export work on the set of the mode in use. The dark colours are kept in sections of their own in the settings file, named after the scheme with ` (Dark)` added, for example `[Default Text (Dark)]`, and only once you change one; your light colours are never touched by the dark mode.
- A dark value that holds only colours (`fore`, `back`, `alpha`, `eolfilled`) takes the font, size, bold and the other attributes from the light value, so a font chosen once applies in both modes. Default Font in dark mode changes the light value's font. A dark value with a font or other attribute of its own uses it as it is.
- Printing always uses the light colours.
- The dark menu bar and scrollbars use functions Windows 10 and 11 don't document. Where they are missing, those parts stay light.

### Markdown preview

View > Markdown Preview shows a Markdown tab rendered, the way GitHub shows it. Each tab has its own mode:

1. **Source Only**, the default: the editor alone, as before.
2. **Side by Side**: the editor on the left, the rendered document on the right. Drag the divider between them to change the split. The editor keeps the focus until you click in the rendered document.
3. **Rendered Only**: the rendered document alone. It takes the focus and scrolls with the arrow keys, Page Up, Page Down, Home and End.

Ctrl+Shift+F12 (View > Markdown Preview > Next Mode) moves to the next mode. The submenu is available only in tabs using the Markdown scheme; changing a tab to another scheme returns it to Source Only. The toolbar, tab strip, Find All panel and status bar stay where they are in every mode.

- The preview follows your typing, about 0.3 s after you stop. For large documents the wait is longer: twice the time the last render took, up to 3 s, since rendering holds up the editor (about 2 s for a 1 MB document).
- Each tab's mode is kept across restarts with the rest of the session. The divider position (PreviewSplit, percent of the width for the editor, 10 to 90, default 50) and the preview's text size (PreviewZoom, percent, 50 to 300, default 100; Ctrl+mouse wheel over the preview) are settings shared by all tabs.
- It uses GitHub's Markdown: tables, ~~strikeout~~, task lists, footnotes, > [!NOTE] admonitions and plain web addresses as links. HTML in the document is shown; scripts never run. A `` `mermaid `` block is shown as ordinary code.
- The look follows the colour mode, light or dark. To change it, put a stylesheet named Notepad3.css beside the settings file in use; it's applied after the built-in one, and read again on every update. For example .markdown-body { font-size: 18px; }.
- Images are shown from local files, relative to the document's folder (absolute paths in a new, unsaved tab). Images on the web are downloaded only from sites you have approved. For any other site the alt text is shown, and a bar at the top of the preview names the sites; click it to always show images from a site, or to hide the bar for that tab. Approved sites are kept in the settings file as `PreviewImageHosts` in `[Settings2]`, separated by spaces, and can be edited there: an entry includes its subdomains (`github.com` covers `raw.github.com`), and `*` allows every site. Without a settings file an approval lasts until Notepad3 closes. Downloads run in the background, send no cookies, and are kept in memory until Notepad3 closes; an image of up to 16 MB in a format Windows can decode is shown (PNG, JPEG, GIF, BMP, TIFF, ICO; not SVG). Redirects are followed only to approved sites, at most 5 in a row: a redirect to another site stops the download and names that site in the bar, like the others, and redirect loops and redirects from https to http are not followed.
- An image that would take more than 50 MB once decoded (width × height × 4 bytes), or a local image file larger than 50 MB, is not shown: a short note in its place gives the reason and the size, for example "Image too large to show (8000×8000, 244 MB)". Decoded images take at most 192 MB in all; when a document has more, images it doesn't use are dropped first, and the ones that still don't fit are shown as a note until you switch tabs.
- Text in the rendered document can be selected and copied: drag over it (holding the mouse above or below the pane scrolls), double-click a word, Shift+click to extend, Ctrl+A for everything. Ctrl+C, Ctrl+Insert, Edit > Copy and the right-click menu copy it as plain text in reading order: paragraphs and headings separated by a blank line, list items and table rows by a line break, table cells by a tab, code blocks as shown. List bullets and numbers, images and formatting are not copied. While the rendered document has the focus, Copy and Select All apply to it; click in the editor to use them there again. Commands that change the text (Cut, Paste, Undo, Redo, Clear, Replace, and the line, block, insert and conversion commands of the Edit menu) are disabled meanwhile, in the menus, on the toolbar and as shortcuts, and always in Rendered Only, so nothing changes text you can't see. A change to the text clears the selection.
- Clicking a web or mailto: link opens it with the program Windows uses for it; a #heading link scrolls to that heading.
- Clicking a link to a local file, such as `[Hooks](hooks.md)` or `hooks.md#install`, opens the file in a tab, or switches to its tab if it is already open. Paths are relative to the document's folder, so they don't work in a new, unsaved tab. A newly opened Markdown file is shown in the same mode as the document with the link, scrolled to the #heading if there is one. Files are always opened as text and never run. A link to a folder shows the Open dialog there, and a link to a missing file shows an error message. Links of other kinds (`ftp:`, `vscode:`) do nothing.
- The preview never changes the text, encoding or line endings of the document.
- Not included: copying the rendered view with its formatting, finding text in it, scrolling the editor and preview together, Mermaid or other diagrams, syntax colouring in code blocks, SVG images, and printing or exporting the rendered view.
- The Markdown is converted by md4c and laid out by litehtml (see Credits), drawn with Direct2D and DirectWrite; both libraries are built into the executable.

### Saving safely

A save never leaves a file half written.

- The new text is written to a hidden temporary file in the same folder and flushed to disk, then swapped in for the old file in one step. The file keeps its attributes, permissions and creation time. If Notepad3 is ended or the disk fills up while writing, the old file is untouched.
- A file with several names (hard links), a symbolic link, or a file another program holds open in a way that prevents the swap is written in place instead, so all its names keep pointing at it. Its old contents are copied aside first and put back if writing fails. Only if even that fails is the copy kept, and Notepad3 says where it is.

### Saving with administrator rights

When a file can't be saved because the user lacks the rights to write it, for example in `C:\Program Files` or `C:\Windows`, Notepad3 asks whether to save it with administrator rights. On Yes, Windows asks for permission, and the file is saved; the tab, its undo history and the other tabs stay as they are, and Notepad3 keeps running without administrator rights.

- This applies to Save, Save As and Save Copy, also for a new file in a protected folder.
- The text is first written to a temporary file in the user's temp folder, in the document's encoding and line endings. Notepad3 then starts a second copy of itself with administrator rights, `Notepad3.exe /elevatedsave "<temporary file>" "<target>"`, which copies the bytes into the target and exits; it reads no settings and shows no window. The temporary file is deleted afterwards.
- The target is written the same way as any other save, see Saving safely.
- Each such save asks for permission again. Choosing No, or refusing the Windows prompt, leaves the document unsaved without an error message.
- It is not offered for read-only files (they still lead to Save As), or when Notepad3 already runs as administrator.

### Replacing Windows Notepad

Settings > Replace Windows Notepad makes Windows start Notepad3 wherever it would start Notepad; with a Notepad3 window already open, the file opens there as a new tab. The item is checked while this is in effect, and choosing it again turns it off. Both ask for confirmation and for administrator rights.

- It applies to all users of the computer. Windows Notepad itself is not changed.
- It is the registry-based replacement Notepad2 supports with `/z`: the value `Debugger` = `"<path>\Notepad3.exe" /z` under `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\notepad.exe`. Turning it off removes that value.
- Windows starts the program file the item was chosen in. If that file is moved or deleted, Notepad does not start until the setting is turned off or turned on again from the new place, so use a copy in a permanent folder, not a build output folder.
- A replacement set by another program, such as Notepad2, is overwritten when the item is turned on.

### Shortcuts that changed

| Shortcut | Notepad2 4.2.25 | This fork |
|---|---|---|
| Ctrl+Tab | Insert a literal tab | Next tab |
| Ctrl+Shift+Tab | (none) | Previous tab |
| Ctrl+F4 | Same as New | Close tab |
| Ctrl+N | New file, replacing the current one | New file in a new tab |
| Ctrl+Alt+PgUp, Ctrl+Alt+PgDn | (none) | Move the active tab left or right |
| Ctrl+T | Tab Settings | New file in a new tab, the same as Ctrl+N. Tab Settings is in the Settings menu, without a shortcut |

Ctrl+W is still word wrap, as in Notepad2.

Settings > Recently Used Tab Order makes Ctrl+Tab move through tabs in the order you last used them, so a quick Ctrl+Tab switches between your two most recent tabs.

Zoom (Ctrl+mouse wheel, Ctrl++, Ctrl+-) belongs to each tab. A new tab starts with the zoom of the tab it was opened from, and each tab's zoom is kept across restarts with the rest of the session. The status bar shows the active tab's zoom as `Zoom +0`, `Zoom +3` or `Zoom -2`: the points added to the font size. Double-click it to reset the zoom (Ctrl+/).

The full shortcut list and the original feature documentation are in [Notepad3.txt](Notepad3.txt).

## Building

Requirements: Visual Studio with the "Desktop development with C++" workload and a Windows 10 or later SDK. The project is built and tested with Visual Studio 2026.

Open `Notepad3.sln` in Visual Studio, or from a Developer PowerShell:

```powershell
msbuild Notepad3.sln -p:Configuration=Release -p:Platform=x64
```

Configurations are `Debug` and `Release`, for `x64` only; there is no 32-bit build. Output goes to `build\bin\x64\<Configuration>\Notepad3.exe`.

Release builds link the Visual C++ runtime statically, so `Notepad3.exe` is self-contained: it needs only DLLs that are part of Windows, and no Visual C++ Redistributable. Debug builds use the runtime DLLs of the Visual Studio installation.

### Installing on another machine

1. Copy the Release `Notepad3.exe` to a permanent folder you can write to. The settings file and the saved tabs are kept beside it.
2. Start it once; it creates `Notepad3.ini` there. To carry settings over, copy an existing `Notepad3.ini` beside the exe first. Don't copy a `Notepad3.session` folder between machines: its tabs refer to files of the machine it came from.
3. Optionally choose Settings > Replace Windows Notepad from that copy (see above).

## Settings file

The editor looks for `Notepad3.ini` beside the executable first and falls back to `%APPDATA%\Notepad3.ini`. If there is none, it's created on the first start, beside the executable, or in `%APPDATA%` if that folder is write-protected; Notepad2 kept no settings until you saved them once with F7. Start with `/f0` to run without a settings file. It does not read or import `Notepad2.ini`, so it can be used alongside the original Notepad2. To carry your settings over, copy your `Notepad2.ini` and name the copy `Notepad3.ini`.

## Credits and license

- **Notepad2** is Copyright © 2004-2011 Florian Balmer and is distributed under a BSD-style license. See [License.txt](License.txt). The original author's notes on the source code are in [Readme.txt](Readme.txt).
- **Scintilla** 2.24, the editing component in `scintilla/`, is Copyright 1998-2003 by Neil Hodgson. See [scintilla/License.txt](scintilla/License.txt).
- **md4c** 0.6.0, the Markdown parser in md4c/, is Copyright © 2016-2026 Martin Mitáš and is distributed under the MIT license. See [md4c/LICENSE.md](md4c/LICENSE.md).
- **litehtml** 0.10, the HTML and CSS layout engine in litehtml/, is Copyright (c) 2013 Yuri Kobets (tordex) and is distributed under the BSD 3-Clause license. See [litehtml/LICENSE](litehtml/LICENSE). It includes the **gumbo** HTML parser, distributed under the Apache License 2.0. See [litehtml/src/gumbo/LICENSE](litehtml/src/gumbo/LICENSE).

All of these licenses require their copyright notices to be kept with the source and with any binary distribution. Florian Balmer's name may not be used to endorse or promote this fork.

---

This work would not have been undertaken without Claude and GPT-based AI assistance. Could it be done? Likely, but not as quickly and not as likely - personally, I've been programming computers for way too long to be excited enough to do these types of projects in my spare time any longer. As much as I love writing code, I find other things more interesting now, such as playing with synthesizers and programming sequencers. AI-assisted software development makes sense, just as using code generation template assisted programming did back when systems like Ruby on Rails made it more common. The idea that template-based coding would stop there originates from neglecting to extrapolate the available data into the future. If you have philosophical differences with using this type of software.... don't. No one is forcing you to use it. Enjoy your own notepad replacement of choice and forget you saw this. :P Thank you!
