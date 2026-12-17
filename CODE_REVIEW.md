# Notepad3 code review — open follow-ups

**Two issues remain. Neither blocks release.** Verified against v1.0.3 (`d602fff`) on December 16, 2026 using an isolated x64 Debug build and targeted native tests. The numbers match the [original review](https://github.com/JasonBunting/Notepad3/blob/a7d9d15/CODE_REVIEW.md).

## #1 · Medium · Recover interrupted in-place saves

[Helpers.c](src/Helpers.c) · `SafeSave_BeginInPlace`, `SafeSave_EndInPlace`, `SafeSave_CanStage` and `SafeSave_EndStaged`

When a file must keep its identity or replacement fails, the editor can fall back to writing in place. It copies the original contents to a temporary file and truncates the target. If the process stops mid-write, rollback never runs. The editor has no durable record linking the temporary copy to the damaged file.

**Reproduced with a hard link.** After terminating the paused save helper, both names pointed to the same 32,768-byte partial write. A temporary file contained all 110,000 original bytes, confirmed by hash. Symbolic links and refused file replacements can use the same fallback, but those cases were not tested.

**Suggested fix.** Before truncating, flush the backup and persist enough information to identify the target and its backup after a restart. Offer recovery without overwriting subsequent changes. Preserve hard-link identity and remove recovery data only after a successful save or confirmed recovery.

**Regression checks**

1. In a disposable directory, create a nonempty target, a second hard link to it and a distinct input file larger than 64 KiB. Record the original hash.
2. Run the Debug helper with `NP3_TEST_SAVEFAULT=hang` and `Notepad3.exe /elevatedsave "<input>" "<target>"`. End only the paused test process, then clear the environment variable.
3. Restart the editor. Verify it can identify and recover the original without asking the user to locate a temporary file. Check the hash through both names and confirm they still refer to one file.
4. Repeat for a symbolic link and a target held open without delete sharing. For the latter, interrupt the fallback copy itself. The current `hang` hook pauses during staging, before the swap is attempted.

## #7 · Low · Reset an empty regex match after manual caret movement

[Edit.c](src/Edit.c) · `EditNoteFound`, `EditFindFrom` and `EditFindForget`

[Notepad3.c](src/Notepad3.c) · `MsgNotify` handling of `SCN_MODIFIED` and `SCN_UPDATEUI`

The editor remembers the last zero-length match so repeated searches can advance. Text edits clear that record. Moving the caret away and back leaves it intact, so the next search skips the position the user deliberately chose.

**Reproduced with the search harness.** Use two lines containing `abc` and `def`, separated by a single LF. Enable regular expressions, disable wrapping and search for `^`.

| Action | Expected offset | Observed offset |
|---|---:|---:|
| Start at 0 and find next | 0 | 0 |
| Find next again | 4 | 4 |
| Find previous | 0 | 0 |
| Move to 2, return to 0, then find next | 0 | 4 |

**Suggested fix.** Clear the remembered match when the caret leaves it or the selection changes. Preserve the record when the search itself places the caret on the match.

**Regression checks.** Repeat the sequence above using keyboard and mouse movement. After returning to 0, the first search should find 0 and the next should advance to 4. Check the reverse direction with `$` at line ends, then repeat across tabs with wrapping enabled and disabled.
