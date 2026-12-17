# Notepad3 code review

## Follow-up review · December 16, 2026

**Four findings remain open. Treat #2 as a release blocker.** A failed backup replacement can leave unsaved text with no recovery copy. Eight other findings appear addressed by source inspection.

This pass covers the seven fix commits after `f4aa377`, from `c1f14d8` through `fa8c2d9` inclusive. The later startup change in `f9e3a8b` is outside this review. Follow-up line numbers refer to `fa8c2d9`. Use the original finding numbers below when referring to fixes or tests.

| # | Original finding | Status at `fa8c2d9` |
|---|---|---|
| 1 | Elevated save data loss | **Medium · Partial**. Rollback passed fault tests. Abrupt termination remains a risk. |
| 2 | Session backup consistency | **High · Regression reproduced**. Failed replacement can delete the last good backup. |
| 3 | Clipboard replacement deletion | Addressed. Replacement uses one snapshot and rejects missing or empty text. |
| 4 | Redirect approval bypass | Addressed. Each redirect destination is checked before the next request. |
| 5 | Hidden source editing | Addressed for the reported shortcuts. The command handler checks preview focus and mode. |
| 6 | Image memory limits | Addressed. The decoder checks dimensions and the shared decoded image budget. |
| 7 | Zero-length regex repetition | **Medium · Regression reproduced**. A fresh search can skip the match at the caret. |
| 8 | Stale Find All results | Addressed. Resetting a document clears its rows. |
| 9 | Invisible preview selection | Addressed. Layout rebuilds text positions for an active selection. |
| 10 | Empty Markdown table cells | Addressed. Cell boundaries are counted separately from paragraph spacing. |
| 11 | Command-line conversion options | Addressed. Skipping a restored tab preserves options for later files. |
| 12 | Markdown fence matching | **Low · Partial**. Backticks passed. The first-line tilde case failed. |

### #2 · High · A failed backup replacement deletes the last good copy

[Session.c](src/Session.c) lines 567–578, 721 and 756–778 · [Notepad3.c](src/Notepad3.c) lines 1521–1525

When the user keeps unsaved text after an external file change, `Session_DocRebased()` clears `iBackup` before the new backup succeeds. On failure, it schedules a retry. The manifest can commit after 250 ms, before the default three-second backup delay expires. With no backup attached, the manifest records `Modified=0` and cleanup deletes the previous backup. A crash before a successful retry loses the unsaved text.

**Reproduced in an isolated harness**

1. Flush a modified, named document into a fresh session and verify that `backup-1.txt` exists.
2. Create a directory named `backup-2.tmp` in that disposable session folder to force the next backup write to fail.
3. Change the stored file stamp, set `bFileDiffers` and call `Session_DocRebased()`.
4. Wait 260 ms and call `Session_Commit()`. The commit succeeded, `backup-1.txt` disappeared and `session.ini` had no `Backup` entry for the tab. It recorded `Modified=0`.

**Required outcome** — Keep the last committed manifest and its referenced backup recoverable until the replacement succeeds. Never pair the old backup with the new file stamp. Simulate a restart before the retry and verify the unsaved text survives. Then remove the obstruction, retry and verify cleanup runs only after the new manifest commits.

### #1 · Medium · An interruption can still leave the target truncated

[Notepad3.c](src/Notepad3.c) lines 8273–8297 · [Helpers.c](src/Helpers.c) lines 2560–2656 · [Edit.c](src/Edit.c) lines 1697–1707

The in-place save now backs up the old contents and restores them on reported errors. This preserves file identity and hard links. If the process stops after truncation but before `SafeSave_End()`, rollback cannot run. A temporary copy may survive without a way for the editor to identify the target and restore it. This risk was identified by inspection. Abrupt termination was not tested.

**Verified** — The Debug save helper preserved the destination’s original hash with both `NP3_TEST_SAVEFAULT=read` and `NP3_TEST_SAVEFAULT=write`. The helper returned errors 30 and 112 respectively. A normal save returned 0 and matched the input hash.

**Required outcome** — Use a staged replacement where file identity permits it, or make in-place recovery durable and discoverable across restarts. In a disposable test folder, interrupt the writer after truncation and during a partial write. Verify that the original is intact or recoverable on restart without guessing a temporary filename. Retain the existing fault tests.

### #7 · Medium · A fresh regex search skips a match at the caret

[Edit.c](src/Edit.c) lines 5419–5443, 5555–5563, 5645–5649 and 5718–5722

`EditFindFrom()` treats an empty selection at a zero-length match as evidence that the user already found it. An ordinary caret has the same selection shape. The helper is shared by single-tab and cross-tab searches.

**Reproduced** — With the literal text `abc\ndef` (one LF between the words), place the caret at offset 0 and start a fresh regex search for `^`. Scintilla returned 0 from the original position. The helper advanced the start to 1, so the search returned 4.

**Required outcome** — Advance only when repeating a previously returned empty match. Track the document, position, pattern and search options, and invalidate that state on edits or manual caret movement. Verify the first search returns 0 and the second returns 4. Repeat in reverse and across tabs, with wrapping on and off.

### #12 · Low · A tilde fence on the first line is styled as strikeout

[LexMarkdown.cxx](scintilla/lexers/LexMarkdown.cxx) lines 240–247, 319–333, 363–373 and 511–514

**Reproduced** — Start the document with the first fence below, with no preceding blank line.

````text
~~~~
~~~
in
~~~~
out
````

The Scintilla harness returned strikeout style 16 for both `in` and `out`. The equivalent backtick case returned code-block style 21 for `in` and default style 0 for `out`, as expected.

**Required outcome** — Recognize a valid tilde opener in the initial lexer state before inline strikeout processing. Verify both fence characters at offset zero, after a blank line and after incremental edits. Retain ordinary inline strikeout behavior.

### Verification scope

The isolated x64 Debug build and `git diff --check f4aa377 fa8c2d9` passed. The save helper ran against disposable files. Temporary harnesses exercised session recovery, regex positioning and Scintilla highlighting. The other eight assessments are based on source inspection. Full GUI regression testing remains outstanding.

---

## Original review · Notepad3 v1.0.2

Reviewed December 16, 2026 · [Snapshot f4aa377](https://github.com/JasonBunting/Notepad3/tree/f4aa3774504a45ac8d401742f5d8e77559a78a8f)

**12 findings across 32 commits** · 4 high, 6 medium, 2 low

The first priorities are protecting saved files, keeping recovery snapshots consistent, preventing unintended bulk deletions and honoring image host approvals.

## Scope and evidence

This review covers the changes present at `f4aa377` from `3db832a3` onward, including that first commit. The baseline is its parent, `af73a78`. The repository owner identified this range as Claude’s work. Inherited Notepad2 code and unchanged third-party code, including md4c and litehtml, are excluded. Local Scintilla changes and application integration code are included.

The original review used static source inspection. The checks below were proposed at that time. The follow-up above records which tests subsequently ran. Original source links point to `f4aa377`. Commit IDs identify the feature associated with each finding.

## High priority

### 1. Elevated save can truncate the original file

`901efc7` · [Notepad3.c 8196-8221](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Notepad3.c#L8196-L8221)

ElevatedSave_Copy truncates the destination before the first read of the staged file. A read failure, short write, full disk, or interrupted helper can leave the original empty or partially written. The helper reports the error but cannot recover the previous contents.

**Suggested fix** — Stage the complete new file beside the target, verify and flush it, then replace the original while preserving its permissions and attributes. If safe replacement is unavailable, leave the original intact and report the failure.

**Regression check** — Use a disposable destination with known contents. Simulate a failed source read and a short destination write separately. Confirm the original bytes survive each failure and the tab remains modified.

### 2. Session recovery can pair an old backup with a new file timestamp

`577168d` · [Notepad3.c 7308-7313](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Notepad3.c#L7308-L7313) · [Session.c 648-663](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Session.c#L648-L663) · [Session.c 735-758](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Session.c#L735-L758) · [Session.c 1059-1066](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Session.c#L1059-L1066)

A successful save updates the disk timestamp but leaves the previous backup attached until a session write clears it. If editing resumes before that write, the manifest can record the new timestamp alongside the old backup. After a crash, recovery can show text older than the saved file without detecting a conflict. Saving that recovered text can overwrite the newer file.

**Suggested fix** — Detach the old backup on a successful save or reload. Keep its file until the new manifest commits. Only associate a backup with the disk version it was based on.

**Regression check** — Let version A reach the session backup. Edit and save B, then type C within the 250 ms commit delay. Inspect the next manifest before the text backup runs. Simulate recovery from that snapshot and confirm A cannot silently supersede B.

### 3. Clipboard Replace All can delete matches across tabs

`e037f7e` · [Edit.c 6256-6261](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Edit.c#L6256-L6261) · [Edit.c 6299-6311](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Edit.c#L6299-L6311) · [Edit.c 6351-6361](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Edit.c#L6351-L6361)

With `^c`, the code checks one clipboard snapshot for encoding compatibility, discards the converted text, then reads the clipboard again for each tab. A failed read becomes an empty replacement. The confirmation shows counts, so the user can approve deletions without realizing the clipboard was unavailable. Different tabs can also receive different text if the clipboard changes.

**Suggested fix** — Read the clipboard once. Abort with a clear message if the read fails or no text is available. Convert that snapshot to each tab’s encoding and line endings for both counting and replacement.

**Regression check** — With two disposable tabs, try `^c` while the clipboard contains only an image. Verify neither tab changes. With text available, verify every tab receives the same snapshot with its own line endings.

### 4. Web image redirects can contact unapproved sites

`c8da27e` · [Preview.cpp 738-749](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L738-L749) · [Preview.cpp 789-806](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L789-L806)

The preview checks the initial image host against the approval list. The request disables cookies and authentication but retains [WinHTTP’s default redirect policy](https://learn.microsoft.com/en-us/windows/win32/winhttp/option-flags#winhttp_option_redirect_policy), which allows redirects between HTTPS hosts. A request can therefore reach another site before the user approves it.

**Suggested fix** — Disable automatic redirects. Resolve and validate each redirect destination before contacting it, limit the number of redirects, and show unapproved hosts in the existing approval bar.

**Regression check** — Use a mock HTTP transport with an approved host redirecting to an unapproved host. Verify the second request waits for approval and a redirect loop terminates.

## Medium priority

### 5. Preview editing shortcuts can change hidden source

`7d0354b` · [Notepad3.c 482-485](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Notepad3.c#L482-L485) · [Notepad3.c 2292-2305](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Notepad3.c#L2292-L2305) · [Notepad3.c 3016-3063](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Notepad3.c#L3016-L3063) · [Preview.cpp 2529-2565](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L2529-L2565)

The preview handles Copy and Select All, but the main accelerator table still routes Cut, Paste and Undo to the source editor. In Rendered Only mode, these commands can change text at a caret or selection the user cannot see.

**Suggested fix** — Route editing commands according to focus. Disable commands that modify source while the preview has focus, or reveal and focus the source before allowing the edit. Apply the same rule to menus, toolbar buttons and shortcuts.

**Regression check** — Select source text, switch to Rendered Only and try Ctrl+X, Ctrl+V and Ctrl+Z separately. Verify no hidden edit occurs. Repeat with the preview focused in Side by Side mode.

### 6. Image memory can exceed the cache budget in one tab

`c8da27e` · [Preview.cpp 635-636](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L635-L636) · [Preview.cpp 816-858](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L816-L858) · [Preview.cpp 912-927](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L912-L927) · [Preview.cpp 1256-1263](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L1256-L1263)

The 16 MiB download limit measures compressed data. Decoding can use much more memory. The code adds decoded sizes to the cache total after allocation and checks the 192 MiB budget only when switching displayed documents. A single open preview can exceed that budget indefinitely.

**Suggested fix** — Check frame dimensions and estimated decoded size before allocation. Enforce the budget as images arrive, evict unused images and defer oversized images when space is unavailable.

**Regression check** — Preview a document containing many distinct images whose combined decoded size exceeds 192 MiB. Stay on that tab and check that decoded cache usage stays bounded without repeated downloads.

### 7. Cross-tab regex searches can repeat a zero-length match

`6081e79` · [Edit.c 5439-5457](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Edit.c#L5439-L5457) · [Edit.c 5491-5518](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Edit.c#L5491-L5518)

Find Next resumes from the selection end and Find Previous from its start. After a zero-length match such as `^`, both positions are identical. Repeated searches can return the same match and never reach another tab. The Find All enumerator already handles forward progress.

**Suggested fix** — Track the previous empty match and advance one document character in the search direction when repeating it. At a boundary, continue to the next eligible tab and respect the wrap setting.

**Regression check** — Search for `^` in two multiline tabs. Repeat F3 and Shift+F3 with wrapping enabled and disabled. Check that distinct matches are visited in order, including at document boundaries.

### 8. Closing the last tab leaves stale Find All results

`cd982b9` · [Notepad3.c 7055-7061](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Notepad3.c#L7055-L7061) · [Notepad3.c 7223-7234](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Notepad3.c#L7223-L7234) · [FindAll.c 460-479](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/FindAll.c#L460-L479)

Closing a normal tab calls FindAll_DocClosed through DocDestroy. Closing the last tab resets the existing document instead. Rows can survive and point at unrelated content when the empty tab is reused.

**Suggested fix** — Remove the document’s result rows before resetting the last tab. Share this cleanup with the normal close path.

**Regression check** — Run Find All in the only tab, close it with Ctrl+F4 and open another file. Confirm the old rows disappear immediately and cannot navigate into the new file.

### 9. Resizing or zooming hides an active preview selection

`c494ea2` · [Preview.cpp 1184-1191](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L1184-L1191) · [Preview.cpp 1689-1725](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L1689-L1725) · [Preview.cpp 1805-1809](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L1805-L1809) · [Preview.cpp 2030-2037](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L2030-L2037)

Relayout clears cached text positions but retains the selection endpoints. PaintSelection returns while those positions are invalid. The highlight disappears even though Copy can still copy the selected text.

**Suggested fix** — Rebuild the text positions with SelEnsureRuns after layout when a selection exists, before painting or copying. Preserve the selected range if the text is unchanged.

**Regression check** — Select rendered text, resize the window, drag the divider and change preview zoom. Confirm the highlight follows the same text and Copy returns that text after each step.

### 10. Copying Markdown tables loses empty cells

`c494ea2` · [Preview.cpp 1551-1584](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L1551-L1584) · [Preview.cpp 1658-1668](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Preview.cpp#L1658-L1668)

The copy code keeps only the strongest pending separator. Consecutive tab separators collapse when a cell has no text. A row containing `Jason`, an empty cell and `Bunting` can become `Jason\tBunting` instead of `Jason\t\tBunting`, shifting the last value into the middle column.

**Suggested fix** — Track cell boundaries independently from paragraph spacing. Preserve leading, consecutive and trailing empty cells.

**Regression check** — Copy a rendered table with blank first, middle and last cells. Paste into a spreadsheet and verify every value remains in its original column.

## Low priority

### 11. Restored tabs can cancel conversion options for later files

`577168d` · [Notepad3.c 737-764](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Notepad3.c#L737-L764) · [Notepad3.c 801-819](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/src/Notepad3.c#L801-L819)

When a command-line argument names an already restored tab, startup clears the global encoding and line-ending flags. Later files in the same invocation lose the requested conversions.

**Suggested fix** — Keep the requested options for the entire invocation. Decide separately for each file whether it is eligible for conversion.

**Regression check** — With `existing.txt` in the saved session and `new.txt` outside it, launch `Notepad3.exe /UTF8 /LF existing.txt new.txt`. Verify the restored tab is unchanged and the newly opened file receives both options. Repeat in reverse order.

### 12. Markdown highlighting closes long code fences too early

`afeb786` · [LexMarkdown.cxx 102-126](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/scintilla/lexers/LexMarkdown.cxx#L102-L126) · [LexMarkdown.cxx 201-229](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/scintilla/lexers/LexMarkdown.cxx#L201-L229) · [LexMarkdown.cxx 302-313](https://github.com/JasonBunting/Notepad3/blob/f4aa3774504a45ac8d401742f5d8e77559a78a8f/scintilla/lexers/LexMarkdown.cxx#L302-L313)

The modified Scintilla lexer remembers the opening fence character but loses its length. A line of three backticks can close a block opened with four, causing the remaining code to be highlighted as ordinary Markdown.

**Suggested fix** — Store the opening character and length in the line state. Require a closing fence of the same character, at least as long as the opener, with only whitespace after it.

**Regression check** — Open a four-backtick block containing a three-backtick example. Confirm highlighting continues until the four-backtick closing line. Edit inside the block to exercise incremental highlighting and repeat with tildes.
