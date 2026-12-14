# Notepad3 roadmap

What is done is listed in the status table in [README.md](README.md). This file holds what is not done yet: ideas, deferred work, and things that were considered and decided against, so they don't have to be worked out again.

## Ideas, not scheduled

1. **Section folding.** Normal code folding, plus user-defined fold markers for plain text files: arbitrary tokens that mark sections purely for organising notes.
2. **JSON formatting.** Reformat (pretty-print) a JSON document. It must not change the file's encoding or line endings.

## Deferred

1. **Mermaid diagrams in the Markdown preview.** Left out for now; a browser covers the occasional diagram. A possible route without a browser engine is described in [mermaid rendering idea.md](mermaid%20rendering%20idea.md): a Rust Mermaid renderer linked as a static library, with its drawing commands replayed on Direct2D. It needs a size and fidelity trial first.
2. **Undocking a tab into its own window**, with its own taskbar and Alt+Tab entry. If it is done, it should be seamless: one process with several top-level windows, the tab's editor moved across with its undo history and unsaved-text protection intact. That means reworking the single-window design (the main window, the current editor, toolbar, status bar and preview are all single global instances). A separate process per window, or taskbar-only proxy entries, were considered and rejected as not seamless. Reordering tabs within the strip is done and does not depend on this; dragging a tab out of the strip does nothing for now.
3. **Rendering the Markdown preview on a background thread.** A very large document (around 1 MB) pauses the editor for about two seconds on each re-render. Only worth doing if that becomes a nuisance.

## Known limitations, accepted

1. Markdown highlighting does not colour tables, underlined (Setext) headings or inline HTML.
2. Session restore brings back the text but not the undo history.
3. Dialogs stay light in dark mode.
4. Shift+F3 with the focus in the Find dialog does not continue into other tabs.

## Decided against

1. **Upgrading Scintilla** (from 2.24 to 5.x). The current rendering is fine; reconsider only if a wanted feature needs it.
2. **32-bit builds.** The project builds x64 only.
3. **Ctrl+W as close tab.** It stays word wrap, as in Notepad2; Ctrl+F4 closes a tab.
4. **Markdown editing shortcuts or tidying.** Markdown support means highlighting and the preview.
5. **Falling back to `%APPDATA%`** when a settings file beside the executable is not writable.
6. **Ctrl+Shift+PgUp/PgDn to move tabs**, as in browsers. Those keys stay Select to Previous/Next Paragraph, as in Notepad2; tabs move with Ctrl+Alt+PgUp/PgDn.
