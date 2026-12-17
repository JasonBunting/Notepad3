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


// Size and time of a file, all 0 if it doesn't exist
typedef struct _filestamp
{
  DWORD      dwSizeHigh;
  DWORD      dwSizeLow;
  FILETIME   ftWrite;

} FILESTAMP, *LPFILESTAMP;


// Line breaks found in the text
#define EOLS_UNKNOWN 0  // has to be checked again
#define EOLS_NONE    1
#define EOLS_MIXED   2
#define EOLS_SINGLE  3  // + SC_EOL_..., all of this type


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

  // Line endings
  int        iEOLsFound;              // EOLS_..., use Doc_HasMixedEOLs()
  BOOL       bAskEOLs;                // ask if inconsistent, as soon as the tab is active
  BOOL       bKeepEOLs;               // the user wants to leave them inconsistent
  BOOL       bEOLsChosen;             // the user chose iEOLMode for inconsistent ones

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

  // Session
  FILESTAMP  fsFile;                  // as last loaded or saved
  BOOL       bFileDiffers;            // the user kept the text after the file was changed
  BOOL       bSavePointLost;          // restored with changes, can't be undone
  BOOL       bEdited;                 // since the backup was written
  DWORD      dwFirstEdit;
  DWORD      dwLastEdit;
  int        iBackup;                 // number of the backup file, 0 if there's none
  int        iBackupEncoding;         // at the time it was written
  int        iBackupOriginalEncoding;
  FILESTAMP  fsBackup;                // the file stamp the backup goes with

  // Markdown preview (Preview.cpp)
  int        iPreviewMode;            // PREVIEW_SOURCE, PREVIEW_SPLIT or PREVIEW_RENDERED

} DOCUMENT, *LPDOCUMENT;


// Active document, never NULL
extern DOCUMENT *pCurDoc;


#endif


///   End of Document.h   \\\
