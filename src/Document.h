/******************************************************************************
*
*
* Notepad3
*
* Document.h
*   Per-document state
*
* Based on Notepad2 4.2.25 by Florian Balmer.
* See Readme.txt for more information about the original source code.
*
* See License.txt for details about distribution and modification.
*
*
******************************************************************************/
#ifndef _DOCUMENT_H_
#define _DOCUMENT_H_


// Requires windows.h, edit.h (FILEVARS) and styles.h (PEDITLEXER)
typedef struct _document
{
  HWND       hwndEdit;                // Scintilla window of this document
  PEDITLEXER pLexCurrent;             // must never be NULL

  // File
  WCHAR      szCurFile[MAX_PATH+40];  // empty if untitled
  WCHAR      szTitleExcerpt[128];
  BOOL       bModified;
  BOOL       bReadOnly;
  int        iEncoding;
  int        iOriginalEncoding;
  int        iEOLMode;

  // File variables, and the effective settings after applying them.
  // The saved defaults are the global variables with the suffix G.
  FILEVARS   fvCurFile;
  BOOL       fWordWrap;
  BOOL       bTabsAsSpaces;
  BOOL       bTabIndents;
  int        iTabWidth;
  int        iIndentWidth;
  int        iLongLinesLimit;
  int        iWrapCol;                // last column wrap width, 0 if unset

  // File change notification
  int        iFileWatchingMode;       // 0 off, 1 ask, 2 reload
  BOOL       bChangePending;          // changed, but not yet told to the user
  HANDLE     hChangeHandle;
  BOOL       bRunningWatch;
  BOOL       dwChangeNotifyTime;
  WIN32_FIND_DATA fdCurFile;

} DOCUMENT, *LPDOCUMENT;


// Active document, never NULL
extern DOCUMENT *pCurDoc;


#endif


///   End of Document.h   \\\
