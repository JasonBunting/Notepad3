/******************************************************************************
*
*
* Notepad3
*
* Session.c
*   Keeps the open tabs and their unsaved text on disk
*
* Based on Notepad2 4.2.25 by Florian Balmer.
* See Readme.txt for more information about the original source code.
*
* See License.txt for details about distribution and modification.
*
*
******************************************************************************/
#define _WIN32_WINNT 0x501
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <stdio.h>
#include "scintilla.h"
#include "notepad3.h"
#include "edit.h"
#include "styles.h"
#include "document.h"
#include "tabs.h"
#include "session.h"
#include "dialogs.h"
#include "helpers.h"
#include "Preview.h"
#include "resource.h"


/******************************************************************************
*
* The session folder has the name of the ini file with the extension .session:
*
*   session.ini      Manifest, lists the tabs. Always replaced as a whole.
*   backup-<n>.txt   Unsaved text of one tab, the exact bytes of the Scintilla
*                    buffer: UTF-8, or the ANSI code page if the encoding is
*                    ANSI. A file is never rewritten, changed text goes to a
*                    new number, so the manifest on disk is valid at any time.
*   session.lock     Held open without sharing by the owner of the session.
*                    Windows closes it if the owner crashes.
*
******************************************************************************/
#define SESSION_VERSION  1
#define SESSION_MANIFEST L"session.ini"
#define SESSION_LOCK     L"session.lock"
#define SESSION_PREFIX   L"backup-"

#define COMMITDELAY      250     // after opening, closing, switching... tabs
#define RETRYDELAY       30000   // after a write error
#define LOCKTIMEOUT      1000    // another instance may be about to exit
#define CCHTABSECTION    4096
#define CCHFOLDER        (MAX_PATH+40)
#define CCHPATH          (CCHFOLDER+MAX_PATH)


extern HINSTANCE g_hInstance;
extern HWND  hwndMain;
extern HWND  hwndEdit;
extern WCHAR szIniFile[MAX_PATH];
extern WCHAR szIniFile2[MAX_PATH];
extern DWORD dwLastIOError;
extern EDITLEXER lexDefault;
extern int   iDefaultCodePage;
extern int   iSrcEncoding;
extern int   iWeakSrcEncoding;
extern int   iFileWatchingMode;
extern BOOL  bResetFileWatching;
extern int   flagNoReuseWindow;
extern int   flagNewFromClipboard;
extern int   flagPasteBoard;


// Notepad3.c
BOOL DocNew();
BOOL DocIsPristine(const DOCUMENT*);
void DocActivate(DOCUMENT*);
void SetAskEOLs(DOCUMENT*);
void DocDestroy(DOCUMENT*);
void InstallFileWatching(DOCUMENT*);
void SetChangePending(DOCUMENT*);


static enum {
  SESSION_NONE,   // not for this window
  SESSION_OFF,    // turned off in the settings
  SESSION_ON
} iState = SESSION_NONE;

static BOOL   bSeparateWindow = FALSE;
static BOOL   bTryAppData = FALSE;
static WCHAR  szFolder[CCHFOLDER] = L"";
static HANDLE hLock = INVALID_HANDLE_VALUE;

static DWORD  dwSaveDelay;
static DWORD  dwLargeFileDelay;
static DWORD  dwLargeFileSize;

static BOOL   bRestoring = TRUE;    // until Session_Restore() is done
static BOOL   bSuspended = FALSE;   // closing, the last state is already written
static BOOL   bTimer = FALSE;
static BOOL   bCommit = FALSE;      // tabs have changed
static DWORD  dwCommit;
static BOOL   bFailed = FALSE;
static DWORD  dwFailed;

static int    iNextBackup = 1;
static LPWSTR lpManifest = NULL;    // as last written
static WCHAR  szNote[1000] = L"";

enum { WRITE_DUE, WRITE_ALL, WRITE_DISCARD };


//=============================================================================
//
//  GetFileStamp() - Size and time of a file, all 0 if it doesn't exist
//
void GetFileStamp(LPCWSTR lpszFile,LPFILESTAMP pStamp)
{
  WIN32_FILE_ATTRIBUTE_DATA fad;

  ZeroMemory(pStamp,sizeof(FILESTAMP));
  if (GetFileAttributesEx(lpszFile,GetFileExInfoStandard,&fad)) {
    pStamp->dwSizeHigh = fad.nFileSizeHigh;
    pStamp->dwSizeLow = fad.nFileSizeLow;
    pStamp->ftWrite = fad.ftLastWriteTime;
  }
}


//=============================================================================
//
//  Files in the session folder
//
static void Session_GetPath(LPWSTR lpszPath,LPCWSTR lpszName)
{
  lstrcpy(lpszPath,szFolder);
  lstrcat(lpszPath,L"\\");
  lstrcat(lpszPath,lpszName);
}

static void Session_GetBackupName(LPWSTR lpszName,int iBackup)
{
  wsprintf(lpszName,SESSION_PREFIX L"%i.txt",iBackup);
}

// Returns 0 if it's not the name of a backup
static int Session_ParseBackupName(LPCWSTR lpszName)
{
  WCHAR tch[32];
  int i;

  if (StrCmpNI(lpszName,SESSION_PREFIX,CSTRLEN(SESSION_PREFIX)) != 0)
    return(0);
  i = StrToInt(lpszName + CSTRLEN(SESSION_PREFIX));
  if (i <= 0)
    return(0);
  Session_GetBackupName(tch,i);
  return(lstrcmpi(tch,lpszName) == 0 ? i : 0);
}

// Highest number of a backup, 0 if there's none
static int Session_FindLastBackup()
{
  WIN32_FIND_DATA fd;
  WCHAR tchPath[CCHPATH];
  HANDLE hFind;
  int iLast = 0;

  Session_GetPath(tchPath,SESSION_PREFIX L"*.txt");
  hFind = FindFirstFile(tchPath,&fd);
  if (hFind != INVALID_HANDLE_VALUE) {
    do {
      int i = Session_ParseBackupName(fd.cFileName);
      iLast = max(iLast,i);
    } while (FindNextFile(hFind,&fd));
    FindClose(hFind);
  }
  return(iLast);
}

static BOOL Session_HasData()
{
  WCHAR tchPath[CCHPATH];
  Session_GetPath(tchPath,SESSION_MANIFEST);
  return(PathFileExists(tchPath) || Session_FindLastBackup() > 0);
}

// Deletes backups that don't belong to a tab, and temporary files
static void Session_CleanUp(BOOL bAll)
{
  WIN32_FIND_DATA fd;
  WCHAR tchPath[CCHPATH];
  HANDLE hFind;
  int i;

  Session_GetPath(tchPath,L"*");
  hFind = FindFirstFile(tchPath,&fd);
  if (hFind == INVALID_HANDLE_VALUE)
    return;

  do {
    int iBackup = Session_ParseBackupName(fd.cFileName);
    BOOL bDelete = (iBackup > 0 || lstrcmpi(PathFindExtension(fd.cFileName),L".tmp") == 0);
    if (iBackup > 0 && !bAll) {
      for (i = 0; i < Doc_GetCount(); i++) {
        if (Doc_Get(i)->iBackup == iBackup)
          bDelete = FALSE;
      }
    }
    if (bDelete) {
      Session_GetPath(tchPath,fd.cFileName);
      DeleteFile(tchPath);
    }
  } while (FindNextFile(hFind,&fd));
  FindClose(hFind);
}

// The file either keeps its old contents or gets all of the new ones
static BOOL Session_WriteFile(LPCWSTR lpszName,const char *lpData,DWORD cbData)
{
  WCHAR tchFile[CCHPATH];
  WCHAR tchTemp[CCHPATH];
  HANDLE hFile;
  BOOL bSuccess = TRUE;
  int i;

  Session_GetPath(tchFile,lpszName);
  lstrcpy(tchTemp,tchFile);
  lstrcpy(PathFindExtension(tchTemp),L".tmp");

  hFile = CreateFile(tchTemp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  if (hFile == INVALID_HANDLE_VALUE) {
    dwLastIOError = GetLastError();
    return(FALSE);
  }

  while (cbData > 0 && bSuccess) {
    DWORD cb = min(cbData,16*1024*1024);
    DWORD cbWritten = 0;
    bSuccess = WriteFile(hFile,lpData,cb,&cbWritten,NULL);
    if (!bSuccess)
      dwLastIOError = GetLastError();
    else if (cbWritten != cb) {
      bSuccess = FALSE;
      dwLastIOError = ERROR_DISK_FULL;
    }
    lpData += cb;
    cbData -= cb;
  }

  if (bSuccess && !FlushFileBuffers(hFile)) {
    dwLastIOError = GetLastError();
    bSuccess = FALSE;
  }
  CloseHandle(hFile);

  // Virus scanners and the like may have the file open for a moment
  if (bSuccess) {
    for (i = 0; i < 5; i++) {
      bSuccess = MoveFileEx(tchTemp,tchFile,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
      if (bSuccess)
        break;
      dwLastIOError = GetLastError();
      if (dwLastIOError != ERROR_SHARING_VIOLATION && dwLastIOError != ERROR_ACCESS_DENIED)
        break;
      Sleep(20);
    }
  }

  if (!bSuccess)
    DeleteFile(tchTemp);
  return(bSuccess);
}


//=============================================================================
//
//  Ownership
//
static void Session_Release()
{
  if (hLock != INVALID_HANDLE_VALUE)
    CloseHandle(hLock);
  hLock = INVALID_HANDLE_VALUE;
}

// Returns ERROR_SUCCESS, ERROR_SHARING_VIOLATION if there's another owner, or
// the reason why the folder can't be used
static DWORD Session_AcquireFolder(BOOL bWait)
{
  WCHAR tchLock[CCHPATH];
  DWORD dwStart = GetTickCount();
  DWORD dwError;

  if (!PathIsDirectory(szFolder)) {
    dwError = SHCreateDirectoryEx(NULL,szFolder,NULL);
    if (dwError != ERROR_SUCCESS && !PathIsDirectory(szFolder))
      return(dwError);
  }

  Session_GetPath(tchLock,SESSION_LOCK);
  while (TRUE) {
    hLock = CreateFile(tchLock,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (hLock != INVALID_HANDLE_VALUE) {
      iNextBackup = Session_FindLastBackup() + 1;
      return(ERROR_SUCCESS);
    }
    dwError = GetLastError();
    if (dwError != ERROR_SHARING_VIOLATION || !bWait || GetTickCount() - dwStart > LOCKTIMEOUT)
      return(dwError);
    Sleep(50);
  }
}

static DWORD Session_Acquire(BOOL bWait)
{
  DWORD dwError = Session_AcquireFolder(bWait);

  // No ini file, and the program directory is write-protected
  if (dwError != ERROR_SUCCESS && dwError != ERROR_SHARING_VIOLATION && bTryAppData) {
    WCHAR tchAppData[MAX_PATH];
    if (S_OK == SHGetFolderPath(NULL,CSIDL_APPDATA,NULL,SHGFP_TYPE_CURRENT,tchAppData)) {
      WCHAR tchName[CCHFOLDER];
      lstrcpy(tchName,PathFindFileName(szFolder));
      PathAppend(tchAppData,tchName);
      lstrcpy(szFolder,tchAppData);
      bTryAppData = FALSE;
      dwError = Session_AcquireFolder(bWait);
    }
  }
  return(dwError);
}

static void Session_MarkWindow()
{
  SetProp(hwndMain,PROP_NOTEPAD3_TABS,(HANDLE)(INT_PTR)Session_GetWindowKind());
}

// Moves the folder out of the way and starts with an empty one. Nothing is
// deleted from it. lpszNewFolder receives where it is.
static BOOL Session_SetAside(LPWSTR lpszNewFolder)
{
  WCHAR tchLock[CCHPATH];
  SYSTEMTIME st;

  GetLocalTime(&st);
  wsprintf(lpszNewFolder,L"%s.damaged-%04i%02i%02i-%02i%02i%02i",szFolder,
    st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond);

  // The folder can't be moved while a file in it is open
  Session_Release();
  Session_GetPath(tchLock,SESSION_LOCK);
  DeleteFile(tchLock);

  if (!MoveFile(szFolder,lpszNewFolder)) {
    dwLastIOError = GetLastError();
    return(FALSE);
  }

  // If this fails, it's tried again with the next snapshot
  Session_AcquireFolder(FALSE);
  return(TRUE);
}

static void Session_AddNote(UINT uId,LPCWSTR lpszParam)
{
  WCHAR tchFormat[256];
  WCHAR tch[1024];

  GetString(uId,tchFormat,COUNTOF(tchFormat));
  wnsprintf(tch,COUNTOF(tch),tchFormat,lpszParam);
  if (lstrlen(szNote))
    StrCatBuff(szNote,L"\n\n",COUNTOF(szNote));
  StrCatBuff(szNote,tch,COUNTOF(szNote));
}


//=============================================================================
//
//  Session_Init() - Finds out if this instance can have a session, and where
//
//  bSeparate: the command line asks for a separate window
//  bIniArg:   the command line specifies the ini file
//
void Session_Init(BOOL bSeparate,BOOL bIniArg)
{
  LPCWSTR lpszIni = lstrlen(szIniFile) ? szIniFile : szIniFile2;

  bSeparateWindow = (bSeparate || flagNewFromClipboard || flagPasteBoard);
  if (bSeparateWindow || lstrlen(lpszIni) == 0)
    return;

  lstrcpy(szFolder,lpszIni);
  PathRemoveExtension(szFolder);
  lstrcat(szFolder,L".session");
  bTryAppData = (lstrlen(szIniFile) == 0 && !bIniArg);

  dwSaveDelay = IniGetInt(L"Settings2",L"SessionSaveDelay",3000);
  dwSaveDelay = min(max(dwSaveDelay,100),3600000);
  dwLargeFileDelay = IniGetInt(L"Settings2",L"SessionLargeFileDelay",60000);
  dwLargeFileDelay = min(max(dwLargeFileDelay,dwSaveDelay),3600000);
  dwLargeFileSize = IniGetInt(L"Settings2",L"SessionLargeFileMB",50);
  dwLargeFileSize = min(dwLargeFileSize,2047) * 1024 * 1024;

  iState = IniGetInt(L"Settings2",L"SaveSession",1) ? SESSION_ON : SESSION_OFF;
}

BOOL Session_CanOwn()
{
  return(iState == SESSION_ON);
}

int Session_GetWindowKind()
{
  if (bSeparateWindow)
    return(WINDOW_SEPARATE);
  return(iState == SESSION_ON && hLock != INVALID_HANDLE_VALUE ? WINDOW_SESSION : WINDOW_NORMAL);
}

BOOL Session_IsActive()
{
  return(iState == SESSION_ON);
}

BOOL Session_IsOff()
{
  return(iState == SESSION_OFF);
}


//=============================================================================
//
//  When to write
//
static BOOL Session_NeedsBackup(const DOCUMENT *pDoc)
{
  if (Doc_IsModified(pDoc))
    return(TRUE);

  // The text isn't what's in the file, even though it was not edited
  if (lstrlen(pDoc->szCurFile))
    return(pDoc->bChangePending || pDoc->bFileDiffers);

  return(SendMessage(pDoc->hwndEdit,SCI_GETLENGTH,0,0) > 0);
}

// The backup was written against another version of the file
static BOOL Session_IsRebased(const DOCUMENT *pDoc)
{
  return(memcmp(&pDoc->fsBackup,&pDoc->fsFile,sizeof(FILESTAMP)) != 0);
}

// The text isn't what's in the backup, or only in another code page, or the
// backup belongs to an older version of the file
static BOOL Session_IsStale(const DOCUMENT *pDoc)
{
  return(!pDoc->iBackup || pDoc->bEdited || Session_IsRebased(pDoc) ||
         (pDoc->iEncoding == CPI_DEFAULT) != (pDoc->iBackupEncoding == CPI_DEFAULT));
}

// Milliseconds until the text has to be written, INFINITE if it doesn't
static DWORD Session_GetDocDelay(DOCUMENT *pDoc,DWORD dwNow)
{
  DWORD dwIdle, dwAge, dwMin, dwMax;

  if (!Session_NeedsBackup(pDoc) || !Session_IsStale(pDoc))
    return(INFINITE);

  if (!pDoc->bEdited) {
    pDoc->bEdited = TRUE;
    pDoc->dwFirstEdit = pDoc->dwLastEdit = dwNow;
  }

  dwIdle = dwNow - pDoc->dwLastEdit;
  dwAge = dwNow - pDoc->dwFirstEdit;

  dwMin = 0;
  if ((DWORD)SendMessage(pDoc->hwndEdit,SCI_GETLENGTH,0,0) > dwLargeFileSize)
    dwMin = dwLargeFileDelay;

  // Wait for a pause, but not forever
  dwMax = dwMin + 10*dwSaveDelay;
  if (dwAge >= dwMax)
    return(0);
  dwMin = (dwAge < dwMin) ? dwMin - dwAge : 0;
  dwIdle = (dwIdle < dwSaveDelay) ? dwSaveDelay - dwIdle : 0;
  return(min(max(dwMin,dwIdle),dwMax - dwAge));
}

static DWORD Session_GetNextDelay()
{
  DWORD dwNow = GetTickCount();
  DWORD dwNext = INFINITE;
  int i;

  if (bCommit)
    dwNext = (dwNow - dwCommit < COMMITDELAY) ? COMMITDELAY - (dwNow - dwCommit) : 0;
  for (i = 0; i < Doc_GetCount(); i++) {
    DWORD dw = Session_GetDocDelay(Doc_Get(i),dwNow);
    dwNext = min(dwNext,dw);
  }
  return(dwNext);
}

static void CALLBACK Session_TimerProc(HWND hwnd,UINT uMsg,UINT_PTR idEvent,DWORD dwTime);

static void Session_StartTimer(DWORD dwDelay)
{
  if (iState == SESSION_ON && !bSuspended && !bRestoring) {
    SetTimer(hwndMain,ID_SESSIONTIMER,max(dwDelay,10),Session_TimerProc);
    bTimer = TRUE;
  }
}

static void CALLBACK Session_TimerProc(HWND hwnd,UINT uMsg,UINT_PTR idEvent,DWORD dwTime)
{
  DWORD dwNext;

  KillTimer(hwnd,ID_SESSIONTIMER);
  bTimer = FALSE;

  if (iState != SESSION_ON || bSuspended || bRestoring)
    return;

  if (bFailed && GetTickCount() - dwFailed < RETRYDELAY)
    dwNext = RETRYDELAY - (GetTickCount() - dwFailed);
  else {
    dwNext = Session_GetNextDelay();
    if (dwNext == 0)
      dwNext = Session_Commit() ? Session_GetNextDelay() : RETRYDELAY;
  }

  if (dwNext != INFINITE)
    Session_StartTimer(dwNext);
}

void Session_Changed()
{
  bCommit = TRUE;
  dwCommit = GetTickCount();
  Session_StartTimer(COMMITDELAY);
}

void Session_DocEdited(DOCUMENT *pDoc)
{
  if (pDoc) {
    pDoc->dwLastEdit = GetTickCount();
    if (!pDoc->bEdited)
      pDoc->dwFirstEdit = pDoc->dwLastEdit;
    pDoc->bEdited = TRUE;
    if (!bTimer)
      Session_StartTimer(dwSaveDelay);
  }
}


//=============================================================================
//
//  Writing
//
static BOOL Session_WriteBackup(DOCUMENT *pDoc);

// A backup is always listed with the file stamp it was written against
// (fsBackup), never with a newer one. After the stamp has changed (the file
// was saved or reloaded, or the user kept the text over a newer file):
// - text that matches the file needs no backup, the old one is detached and
//   its file deleted after the next manifest has been written
// - other text gets a new backup at once. Until that succeeds, the old backup
//   stays listed with its old stamp, so after a crash recovery offers it as
//   a version that conflicts with the file, rather than losing it.
void Session_DocRebased(DOCUMENT *pDoc)
{
  if (!pDoc)
    return;
  if (!Session_NeedsBackup(pDoc)) {
    pDoc->iBackup = 0;
    pDoc->bEdited = FALSE;
  }
  else if (iState == SESSION_ON && !bSuspended && !bRestoring) {
    if (!Session_WriteBackup(pDoc))
      Session_DocEdited(pDoc);   // retried by the timer
  }
  Session_Changed();
}

static BOOL Session_WriteBackup(DOCUMENT *pDoc)
{
  WCHAR tchName[32];
  DWORD cbText = (DWORD)SendMessage(pDoc->hwndEdit,SCI_GETLENGTH,0,0);
  const char *lpText = (const char*)SendMessage(pDoc->hwndEdit,SCI_GETCHARACTERPOINTER,0,0);

  Session_GetBackupName(tchName,iNextBackup);
  if (!Session_WriteFile(tchName,lpText,cbText))
    return(FALSE);

  pDoc->iBackup = iNextBackup++;
  pDoc->iBackupEncoding = pDoc->iEncoding;
  pDoc->iBackupOriginalEncoding = pDoc->iOriginalEncoding;
  pDoc->fsBackup = pDoc->fsFile;
  pDoc->bEdited = FALSE;
  return(TRUE);
}

static LPWSTR Session_AddString(LPWSTR p,LPCWSTR lpszName,LPCWSTR lpszValue)
{
  lstrcpy(p,lpszName);
  lstrcat(p,L"=");
  p = StrEnd(p);
  for (; *lpszValue; lpszValue++)
    *p++ = (*lpszValue < L' ') ? L' ' : *lpszValue;
  lstrcpy(p,L"\r\n");
  return(p + 2);
}

static LPWSTR Session_AddInt(LPWSTR p,LPCWSTR lpszName,int i)
{
  WCHAR tch[32];
  wsprintf(tch,L"%i",i);
  return(Session_AddString(p,lpszName,tch));
}

// Text that was not written yet isn't mentioned. A modified file is listed
// without its changes, and an untitled tab not at all.
static BOOL Session_IsListed(const DOCUMENT *pDoc)
{
  return(lstrlen(pDoc->szCurFile) || pDoc->iBackup || !Session_NeedsBackup(pDoc));
}

static LPWSTR Session_BuildManifest()
{
  LPWSTR lpText, p;
  int *piIndex;
  int cDocs = Doc_GetCount();
  int cTabs = 0;
  int iActive;
  int i, j;

  lpText = LocalAlloc(LPTR,(cDocs * 1200 + 1024) * sizeof(WCHAR));
  piIndex = LocalAlloc(LPTR,(cDocs + 1) * sizeof(int));
  if (!lpText || !piIndex) {
    LocalFree(lpText);
    LocalFree(piIndex);
    dwLastIOError = ERROR_NOT_ENOUGH_MEMORY;
    return(NULL);
  }

  for (i = 0; i < cDocs; i++)
    piIndex[i] = Session_IsListed(Doc_Get(i)) ? cTabs++ : -1;

  lstrcpy(lpText,L"\xFEFF[Session]\r\n");
  p = StrEnd(lpText);
  p = Session_AddInt(p,L"Version",SESSION_VERSION);
  p = Session_AddInt(p,L"Tabs",cTabs);

  // Not always the first one of the history, which is updated only after
  // walking through it with Ctrl+Tab
  iActive = piIndex[Doc_GetIndex(pCurDoc)];
  for (i = 0; i < cDocs && iActive == -1; i++)
    iActive = piIndex[Doc_GetIndex(Doc_GetRecent(i))];
  p = Session_AddInt(p,L"Active",iActive);

  lstrcpy(p,L"Recent=");
  p = StrEnd(p);
  for (i = 0; i < cDocs; i++) {
    j = piIndex[Doc_GetIndex(Doc_GetRecent(i))];
    if (j != -1)
      p += wsprintf(p,(*(p-1) == L'=') ? L"%i" : L",%i",j);
  }
  lstrcpy(p,L"\r\n");
  p += 2;

  for (i = 0; i < cDocs; i++) {

    DOCUMENT *pDoc = Doc_Get(i);
    HWND hwnd = pDoc->hwndEdit;
    BOOL bBackup = (pDoc->iBackup != 0);
    int iEncoding = pDoc->iEncoding;
    int iOriginalEncoding = pDoc->iOriginalEncoding;
    // A backup goes with the stamp it was written against
    FILESTAMP fs = bBackup ? pDoc->fsBackup : pDoc->fsFile;
    int iTopLine = (int)SendMessage(hwnd,SCI_GETFIRSTVISIBLELINE,0,0);
    int iDocTopLine = (int)SendMessage(hwnd,SCI_DOCLINEFROMVISIBLE,iTopLine,0);
    WCHAR tch[64];

    if (piIndex[i] == -1)
      continue;

    // The encoding has to match the text in the backup
    if (bBackup && Session_IsStale(pDoc)) {
      iEncoding = pDoc->iBackupEncoding;
      iOriginalEncoding = pDoc->iBackupOriginalEncoding;
    }
    // Only the file will be there
    else if (!bBackup) {
      if (iOriginalEncoding != -1)
        iEncoding = iOriginalEncoding;
      // Not known anymore, without a matching stamp it will be detected
      else
        ZeroMemory(&fs,sizeof(FILESTAMP));
      iOriginalEncoding = iEncoding;
    }

    p += wsprintf(p,L"[Tab%i]\r\n",piIndex[i]);
    p = Session_AddString(p,L"File",pDoc->szCurFile);
    if (lstrlen(pDoc->szTitleExcerpt))
      p = Session_AddString(p,L"TitleExcerpt",pDoc->szTitleExcerpt);
    p = Session_AddInt(p,L"Encoding",iEncoding);
    p = Session_AddInt(p,L"OriginalEncoding",iOriginalEncoding);
    p = Session_AddInt(p,L"EOLMode",pDoc->iEOLMode);
    if (pDoc->bKeepEOLs)
      p = Session_AddInt(p,L"KeepEOLs",1);
    p = Session_AddString(p,L"Scheme",pDoc->pLexCurrent->pszName);
    p = Session_AddInt(p,L"ReadOnly",pDoc->bReadOnly ? 1 : 0);
    p = Session_AddInt(p,L"Caret",(int)SendMessage(hwnd,SCI_GETCURRENTPOS,0,0));
    p = Session_AddInt(p,L"Anchor",(int)SendMessage(hwnd,SCI_GETANCHOR,0,0));
    p = Session_AddInt(p,L"TopLine",iDocTopLine);
    p = Session_AddInt(p,L"TopLineWrap",
          iTopLine - (int)SendMessage(hwnd,SCI_VISIBLEFROMDOCLINE,iDocTopLine,0));
    p = Session_AddInt(p,L"XOffset",(int)SendMessage(hwnd,SCI_GETXOFFSET,0,0));
    p = Session_AddInt(p,L"Zoom",(int)SendMessage(hwnd,SCI_GETZOOM,0,0));
    if (pDoc->iPreviewMode)
      p = Session_AddInt(p,L"Preview",pDoc->iPreviewMode);
    if (lstrlen(pDoc->szCurFile)) {
      wsprintf(tch,L"%08X%08X",fs.dwSizeHigh,fs.dwSizeLow);
      p = Session_AddString(p,L"FileSize",tch);
      wsprintf(tch,L"%08X%08X",fs.ftWrite.dwHighDateTime,fs.ftWrite.dwLowDateTime);
      p = Session_AddString(p,L"FileTime",tch);
    }
    // A backup of an older version differs from the file in any case
    p = Session_AddInt(p,L"Modified",(bBackup && (pDoc->bModified || Session_IsRebased(pDoc))) ? 1 : 0);
    if (bBackup) {
      Session_GetBackupName(tch,pDoc->iBackup);
      p = Session_AddString(p,L"Backup",tch);
    }
  }

  // Missing if the manifest was cut off
  lstrcpy(p,L"[End]\r\n");
  Session_AddInt(StrEnd(p),L"Tabs",cTabs);

  LocalFree(piIndex);
  return(lpText);
}

static BOOL Session_Write(int iMode)
{
  LPWSTR lpText;
  DWORD dwNow = GetTickCount();
  BOOL bSuccess = TRUE;
  int i;

  if (iState != SESSION_ON || bRestoring)
    return(FALSE);

  // The folder was not accessible before
  if (hLock == INVALID_HANDLE_VALUE) {
    WCHAR tchAside[CCHPATH];
    dwLastIOError = Session_Acquire(FALSE);
    if (hLock != INVALID_HANDLE_VALUE && Session_HasData())
      Session_SetAside(tchAside);
    bSuccess = (hLock != INVALID_HANDLE_VALUE);
    Session_MarkWindow();
  }

  // Backups first, the manifest on disk doesn't refer to the new ones yet
  for (i = 0; i < Doc_GetCount() && bSuccess; i++) {
    DOCUMENT *pDoc = Doc_Get(i);
    if (iMode == WRITE_DISCARD || !Session_NeedsBackup(pDoc)) {
      pDoc->iBackup = 0;
      pDoc->bEdited = FALSE;
    }
    else if (iMode == WRITE_ALL ? Session_IsStale(pDoc) : Session_GetDocDelay(pDoc,dwNow) == 0)
      bSuccess = Session_WriteBackup(pDoc);
  }

  if (bSuccess) {
    lpText = Session_BuildManifest();
    if (!lpText)
      bSuccess = FALSE;
    else if (lpManifest && StrCmpW(lpText,lpManifest) == 0)
      LocalFree(lpText);
    else {
      bSuccess = Session_WriteFile(SESSION_MANIFEST,(const char*)lpText,lstrlen(lpText)*sizeof(WCHAR));
      if (bSuccess) {
        LocalFree(lpManifest);
        lpManifest = lpText;
        Session_CleanUp(FALSE);
      }
      else
        LocalFree(lpText);
    }
  }

  bFailed = !bSuccess;
  bCommit = bFailed;
  dwFailed = dwNow;
  return(bSuccess);
}

BOOL Session_Commit()
{
  return(bSuspended ? FALSE : Session_Write(WRITE_DUE));
}

BOOL Session_Flush()
{
  return(bSuspended ? FALSE : Session_Write(WRITE_ALL));
}

void Session_WarnFailed()
{
  MsgBox(MBWARN,IDS_SESSION_WRITEERR,szFolder);
}


//=============================================================================
//
//  Session_DeleteData()
//
static void Session_DeleteData(BOOL bFolder)
{
  WCHAR tchPath[CCHPATH];
  int i;

  if (hLock == INVALID_HANDLE_VALUE)
    return;

  // Manifest first, it must not refer to backups that are gone
  Session_GetPath(tchPath,SESSION_MANIFEST);
  DeleteFile(tchPath);
  Session_CleanUp(TRUE);
  for (i = 0; i < Doc_GetCount(); i++)
    Doc_Get(i)->iBackup = 0;
  LocalFree(lpManifest);
  lpManifest = NULL;

  if (bFolder) {
    Session_Release();
    Session_GetPath(tchPath,SESSION_LOCK);
    DeleteFile(tchPath);
    RemoveDirectory(szFolder);
  }
}


//=============================================================================
//
//  Session_Enable() - Called if the setting is changed
//
void Session_Enable(BOOL bEnable)
{
  if (iState == SESSION_NONE)
    return;

  if (lstrlen(szIniFile))
    IniSetInt(L"Settings2",L"SaveSession",bEnable ? 1 : 0);

  if (bEnable) {
    DWORD dwError = Session_Acquire(TRUE);
    if (dwError == ERROR_SHARING_VIOLATION)
      iState = SESSION_NONE;
    else {
      WCHAR tchAside[CCHPATH];
      iState = SESSION_ON;
      if (dwError == ERROR_SUCCESS && Session_HasData() && Session_SetAside(tchAside)) {
        Session_AddNote(IDS_SESSION_KEPT,tchAside);
        PostMessage(hwndMain,WM_SESSIONNOTE,0,0);
      }
      if (!Session_Flush())
        Session_StartTimer(RETRYDELAY);
    }
  }
  else {
    Session_DeleteData(TRUE);
    iState = SESSION_OFF;
  }
  Session_MarkWindow();
}


//=============================================================================
//
//  Closing the window
//
void Session_Discard()
{
  if (iState == SESSION_ON) {
    if (!Session_Write(WRITE_DISCARD))
      Session_DeleteData(FALSE);
    bSuspended = TRUE;
  }
}

void Session_Resume()
{
  bSuspended = FALSE;
  Session_Changed();
}

void Session_Close()
{
  bSuspended = TRUE;
  KillTimer(hwndMain,ID_SESSIONTIMER);
  Session_Release();
}


//=============================================================================
//
//  Restoring
//
static void Session_ParseHex(LPCWSTR lpszHex,DWORD *pdwHigh,DWORD *pdwLow)
{
  if (swscanf_s(lpszHex,L"%8x%8x",pdwHigh,pdwLow) != 2)
    *pdwHigh = *pdwLow = 0;
}

// Returns FALSE if the file is missing or can't be read, and sets
// *pbUnreadable in the second case
static BOOL Session_ReadBackup(int iBackup,char **plpData,DWORD *pcbData,BOOL *pbUnreadable)
{
  WCHAR tchName[32];
  WCHAR tchFile[CCHPATH];
  LARGE_INTEGER liSize;
  HANDLE hFile;
  BOOL bSuccess;

  Session_GetBackupName(tchName,iBackup);
  Session_GetPath(tchFile,tchName);

  hFile = CreateFile(tchFile,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  if (hFile == INVALID_HANDLE_VALUE) {
    if (GetLastError() != ERROR_FILE_NOT_FOUND)
      *pbUnreadable = TRUE;
    return(FALSE);
  }

  *plpData = NULL;
  bSuccess = (GetFileSizeEx(hFile,&liSize) && liSize.QuadPart < 0x7FFFFFF0 &&
              (*plpData = GlobalAlloc(GPTR,(SIZE_T)liSize.QuadPart + 2)) != NULL &&
              ReadFile(hFile,*plpData,(DWORD)liSize.QuadPart,pcbData,NULL) &&
              *pcbData == (DWORD)liSize.QuadPart);
  CloseHandle(hFile);

  if (!bSuccess) {
    if (*plpData)
      GlobalFree(*plpData);
    *pbUnreadable = TRUE;
  }
  return(bSuccess);
}

// Loads a file without any prompts, and without adding it to the recent files
static BOOL Session_LoadFile(LPCWSTR lpszFile,int iEncoding,BOOL bSameFile)
{
  BOOL bUnicodeErr = FALSE, bFileTooBig = FALSE, bSuccess;
  DWORD dwAttributes = GetFileAttributes(lpszFile);
  FILESTAMP fs;

  if (dwAttributes == INVALID_FILE_ATTRIBUTES || (dwAttributes & FILE_ATTRIBUTE_DIRECTORY))
    return(FALSE);

  // A byte order mark is always detected, and it's not removed if the encoding
  // is specified
  GetFileStamp(lpszFile,&fs);
  iSrcEncoding = -1;
  iWeakSrcEncoding = -1;
  if (bSameFile && iEncoding != CPI_UNICODEBOM && iEncoding != CPI_UNICODEBEBOM && iEncoding != CPI_UTF8SIGN)
    iSrcEncoding = iEncoding;
  else
    iWeakSrcEncoding = iEncoding;

  bNoLoadWarning = TRUE;
  bSuccess = EditLoadFile(hwndEdit,lpszFile,FALSE,&pCurDoc->iEncoding,&pCurDoc->iEOLMode,&bUnicodeErr,&bFileTooBig);
  bNoLoadWarning = FALSE;
  iSrcEncoding = -1;
  iWeakSrcEncoding = -1;

  // There's nothing to detect in an empty file
  if (bSuccess && bSameFile && fs.dwSizeLow == 0 && fs.dwSizeHigh == 0) {
    pCurDoc->iEncoding = iEncoding;
    SendMessage(hwndEdit,SCI_SETCODEPAGE,(iEncoding == CPI_DEFAULT) ? iDefaultCodePage : SC_CP_UTF8,0);
  }
  return(bSuccess);
}

// Restores one tab into the active document, which is a new one. Returns FALSE
// if there's nothing to show, and clears *pbComplete if something was lost.
static BOOL Session_RestoreTab(LPCWSTR lpSection,BOOL *pbComplete,BOOL *pbUnreadable)
{
  DOCUMENT *pDoc = pCurDoc;
  WCHAR tchFile[MAX_PATH+40];
  WCHAR tch[MAX_PATH];
  FILESTAMP fsSaved, fsNow;
  char *lpData = NULL;
  DWORD cbData = 0;
  BOOL bSameFile = TRUE;
  BOOL bBackup = FALSE;
  int iEncoding, iEOLMode, iBackup, iTopLine;

  IniSectionGetString(lpSection,L"File",L"",tchFile,COUNTOF(tchFile));
  IniSectionGetString(lpSection,L"Backup",L"",tch,COUNTOF(tch));
  iBackup = Session_ParseBackupName(tch);

  // Only the text of CPI_DEFAULT isn't UTF-8
  iEncoding = IniSectionGetInt(lpSection,L"Encoding",CPI_DEFAULT);
  if (iEncoding != CPI_DEFAULT && !Encoding_IsValid(iEncoding))
    iEncoding = CPI_UTF8;

  iEOLMode = IniSectionGetInt(lpSection,L"EOLMode",SC_EOL_CRLF);
  iEOLMode = max(min(iEOLMode,SC_EOL_LF),SC_EOL_CRLF);

  ZeroMemory(&fsSaved,sizeof(fsSaved));
  ZeroMemory(&fsNow,sizeof(fsNow));
  if (lstrlen(tchFile)) {
    IniSectionGetString(lpSection,L"FileSize",L"",tch,COUNTOF(tch));
    Session_ParseHex(tch,&fsSaved.dwSizeHigh,&fsSaved.dwSizeLow);
    IniSectionGetString(lpSection,L"FileTime",L"",tch,COUNTOF(tch));
    Session_ParseHex(tch,&fsSaved.ftWrite.dwHighDateTime,&fsSaved.ftWrite.dwLowDateTime);
    GetFileStamp(tchFile,&fsNow);
    bSameFile = (memcmp(&fsSaved,&fsNow,sizeof(FILESTAMP)) == 0);
  }

  if (iBackup) {
    bBackup = Session_ReadBackup(iBackup,&lpData,&cbData,pbUnreadable);
    if (!bBackup)
      *pbComplete = FALSE;
  }

  if (!bBackup && lstrlen(tchFile)) {
    if (!Session_LoadFile(tchFile,iEncoding,bSameFile)) {
      *pbComplete = FALSE;
      return(FALSE);
    }
    pDoc->iOriginalEncoding = pDoc->iEncoding;
    if (bSameFile)
      pDoc->iEOLMode = iEOLMode;
  }

  // Untitled, and its text is gone
  else if (!bBackup && iBackup)
    return(FALSE);

  else {
    pDoc->iEncoding = iEncoding;
    pDoc->iOriginalEncoding = IniSectionGetInt(lpSection,L"OriginalEncoding",iEncoding);
    pDoc->iEOLMode = iEOLMode;
    SendMessage(hwndEdit,SCI_SETCODEPAGE,(iEncoding == CPI_DEFAULT) ? iDefaultCodePage : SC_CP_UTF8,0);
    if (bBackup) {
      FileVars_Init(lpData,cbData,&pDoc->fvCurFile);
      EditSetNewText(hwndEdit,lpData,cbData);
      GlobalFree(lpData);
    }
  }

  lstrcpy(pDoc->szCurFile,tchFile);
  SetDlgItemText(hwndMain,IDC_FILENAME,tchFile);
  IniSectionGetString(lpSection,L"TitleExcerpt",L"",pDoc->szTitleExcerpt,COUNTOF(pDoc->szTitleExcerpt));
  SendMessage(hwndEdit,SCI_SETEOLMODE,pDoc->iEOLMode,0);

  pDoc->bKeepEOLs = IniSectionGetInt(lpSection,L"KeepEOLs",0) ? TRUE : FALSE;
  if (!pDoc->bKeepEOLs)
    SetAskEOLs(pDoc);

  IniSectionGetString(lpSection,L"Scheme",L"",tch,COUNTOF(tch));
  // A tab that was plain text follows its file name again, the scheme for it
  // may be newer than the session
  if ((lstrlen(tchFile) && lstrcmpi(tch,lexDefault.pszName) == 0) ||
      !Style_SetLexerFromSection(hwndEdit,tch))
    Style_SetLexerFromFile(hwndEdit,tchFile);

  // Each tab has its own zoom, set before the scroll position is restored
  SendMessage(hwndEdit,SCI_SETZOOM,max(min(IniSectionGetInt(lpSection,L"Zoom",0),20),-10),0);
  UpdateLineNumberWidth();

  // Markdown preview mode, used only while the scheme is Markdown
  pDoc->iPreviewMode = max(min(IniSectionGetInt(lpSection,L"Preview",PREVIEW_SOURCE),PREVIEW_MODES-1),PREVIEW_SOURCE);

  // The undo history is gone, and with it the state without changes
  pDoc->bModified = pDoc->bSavePointLost =
    (bBackup && IniSectionGetInt(lpSection,L"Modified",0));

  if (lstrlen(tchFile)) {
    DWORD dwAttributes = GetFileAttributes(tchFile);
    if (dwAttributes != INVALID_FILE_ATTRIBUTES)
      pDoc->bReadOnly = (dwAttributes & FILE_ATTRIBUTE_READONLY) ? TRUE : FALSE;
    else
      pDoc->bReadOnly = IniSectionGetInt(lpSection,L"ReadOnly",0) ? TRUE : FALSE;

    pDoc->fsFile = bBackup ? fsSaved : fsNow;
    pDoc->bFileDiffers = (bBackup && !Doc_IsModified(pDoc));
    InstallFileWatching(pDoc);

    // There are two versions now, let the user choose
    if (bBackup && !bSameFile)
      SetChangePending(pDoc);
  }

  if (bBackup) {
    pDoc->iBackup = iBackup;
    pDoc->iBackupEncoding = pDoc->iEncoding;
    pDoc->iBackupOriginalEncoding = pDoc->iOriginalEncoding;
    pDoc->fsBackup = pDoc->fsFile;
  }
  pDoc->bEdited = FALSE;

  // SCI_ENSUREVISIBLE also wraps all lines, if necessary
  SendMessage(hwndEdit,SCI_SETSEL,
    max(IniSectionGetInt(lpSection,L"Anchor",0),0),max(IniSectionGetInt(lpSection,L"Caret",0),0));
  EditFixPositions(hwndEdit);
  iTopLine = max(IniSectionGetInt(lpSection,L"TopLine",0),0);
  SendMessage(hwndEdit,SCI_ENSUREVISIBLE,iTopLine,0);
  iTopLine = (int)SendMessage(hwndEdit,SCI_VISIBLEFROMDOCLINE,iTopLine,0) +
    IniSectionGetInt(lpSection,L"TopLineWrap",0);
  SendMessage(hwndEdit,SCI_LINESCROLL,0,
    iTopLine - (int)SendMessage(hwndEdit,SCI_GETFIRSTVISIBLELINE,0,0));
  SendMessage(hwndEdit,SCI_SETXOFFSET,max(IniSectionGetInt(lpSection,L"XOffset",0),0),0);
  SendMessage(hwndEdit,SCI_CHOOSECARETX,0,0);

  UpdateWindowTitle();
  return(TRUE);
}

// Returns the number of tabs, -1 if the manifest is damaged
static int Session_CheckManifest(LPCWSTR lpszFile,LPWSTR lpSection)
{
  WCHAR tch[MAX_PATH];
  int cTabs, i;

  if (GetPrivateProfileInt(L"Session",L"Version",0,lpszFile) != SESSION_VERSION)
    return(-1);
  cTabs = (int)GetPrivateProfileInt(L"Session",L"Tabs",-1,lpszFile);
  if (cTabs < 0 || (int)GetPrivateProfileInt(L"End",L"Tabs",-1,lpszFile) != cTabs)
    return(-1);

  for (i = 0; i < cTabs; i++) {
    wsprintf(tch,L"Tab%i",i);
    GetPrivateProfileSection(tch,lpSection,CCHTABSECTION,lpszFile);
    if (IniSectionGetInt(lpSection,L"Encoding",-1) < 0)
      return(-1);
    if (IniSectionGetString(lpSection,L"Backup",L"",tch,COUNTOF(tch)) && !Session_ParseBackupName(tch))
      return(-1);
  }
  return(cTabs);
}

// Returns FALSE if the session can't be used
static BOOL Session_Load()
{
  WCHAR tchManifest[CCHPATH];
  WCHAR tchAside[CCHPATH];
  WCHAR tchMissing[512] = L"";
  WCHAR tch[MAX_PATH+40];
  LPWSTR lpSection, lpRecent, p;
  DOCUMENT **ppTabs = NULL;
  DOCUMENT *pActive = NULL;
  BOOL bUnreadable = FALSE;
  BOOL bUsed = TRUE;
  BOOL bFirst = TRUE;
  int cTabs, i;

  if (!Session_HasData())
    return(TRUE);

  Session_GetPath(tchManifest,SESSION_MANIFEST);
  lpSection = LocalAlloc(LPTR,CCHTABSECTION*sizeof(WCHAR));
  if (!lpSection)
    return(FALSE);

  cTabs = Session_CheckManifest(tchManifest,lpSection);
  if (cTabs >= 0)
    ppTabs = LocalAlloc(LPTR,(cTabs+1)*sizeof(DOCUMENT*));

  if (!ppTabs) {
    LocalFree(lpSection);
    if (!Session_SetAside(tchAside)) {
      Session_AddNote(IDS_SESSION_UNUSABLE,szFolder);
      return(FALSE);
    }
    Session_AddNote(IDS_SESSION_DAMAGED,tchAside);
    return(TRUE);
  }

  for (i = 0; i < cTabs; i++) {

    BOOL bComplete = TRUE;

    wsprintf(tch,L"Tab%i",i);
    GetPrivateProfileSection(tch,lpSection,CCHTABSECTION,tchManifest);

    // The document is still unused if it's the first one, or if the previous
    // tab could not be restored
    if (bFirst || !bUsed || DocNew()) {
      bFirst = FALSE;
      bUsed = Session_RestoreTab(lpSection,&bComplete,&bUnreadable);
      if (bUsed)
        ppTabs[i] = pCurDoc;
    }
    else {
      bComplete = FALSE;
      bUnreadable = TRUE;
    }

    if (!bComplete) {
      if (!IniSectionGetString(lpSection,L"File",L"",tch,COUNTOF(tch)))
        GetString(IDS_UNTITLED,tch,COUNTOF(tch));
      if (lstrlen(tchMissing) + lstrlen(tch) < COUNTOF(tchMissing) - 8) {
        lstrcat(tchMissing,L"\n");
        lstrcat(tchMissing,tch);
      }
      else if (StrCmpN(StrEnd(tchMissing)-4,L"\n...",4) != 0)
        lstrcat(tchMissing,L"\n...");
    }
  }

  // Activation history, starting with the oldest one
  if (lpRecent = LocalAlloc(LPTR,(cTabs*12+16)*sizeof(WCHAR))) {
    GetPrivateProfileString(L"Session",L"Recent",L"",lpRecent,cTabs*12+16,tchManifest);
    while (lstrlen(lpRecent)) {
      p = StrRChr(lpRecent,NULL,L',');
      i = StrToInt(p ? p+1 : lpRecent);
      if (i >= 0 && i < cTabs && ppTabs[i]) {
        pActive = ppTabs[i];
        Doc_SetRecent(pActive);
      }
      if (p)
        *p = 0;
      else
        *lpRecent = 0;
    }
    LocalFree(lpRecent);
  }
  i = (int)GetPrivateProfileInt(L"Session",L"Active",-1,tchManifest);
  if (i >= 0 && i < cTabs && ppTabs[i])
    pActive = ppTabs[i];

  // Nothing came of the last tab
  if (!bUsed && Doc_GetCount() > 1) {
    DOCUMENT *pDoc = pCurDoc;
    if (!pActive)
      pActive = Doc_Get(0);
    DocActivate(pActive);
    DocDestroy(pDoc);
  }
  else if (pActive)
    DocActivate(pActive);

  LocalFree(ppTabs);
  LocalFree(lpSection);

  if (lstrlen(tchMissing))
    Session_AddNote(IDS_SESSION_INCOMPLETE,tchMissing);

  // Don't delete a backup only because it can't be read now
  if (bUnreadable) {
    if (!Session_SetAside(tchAside)) {
      Session_AddNote(IDS_SESSION_UNUSABLE,szFolder);
      return(FALSE);
    }
    for (i = 0; i < Doc_GetCount(); i++)
      Doc_Get(i)->iBackup = 0;
    Session_AddNote(IDS_SESSION_KEPT,tchAside);
  }
  return(TRUE);
}


//=============================================================================
//
//  Session_Restore() - Returns TRUE if there are restored tabs
//
BOOL Session_Restore()
{
  DWORD dwError;
  BOOL bUsable;
  int i;

  // Turned off by editing the ini file, but there may be unsaved text left
  if (iState == SESSION_NONE || (iState == SESSION_OFF && !Session_HasData())) {
    bRestoring = FALSE;
    return(FALSE);
  }

  // With ReuseWindow=0 it's normal that another window owns the session
  dwError = Session_Acquire(!flagNoReuseWindow);
  if (dwError == ERROR_SHARING_VIOLATION) {
    iState = SESSION_NONE;
    bRestoring = FALSE;
    return(FALSE);
  }

  if (dwError == ERROR_SUCCESS) {
    SendWMSize(hwndMain);
    bUsable = Session_Load();
  }
  else {
    bUsable = !Session_HasData();
    if (!bUsable)
      Session_AddNote(IDS_SESSION_UNUSABLE,szFolder);
  }
  bRestoring = FALSE;

  if (lstrlen(szNote))
    PostMessage(hwndMain,WM_SESSIONNOTE,0,0);

  // Don't touch what is in the folder
  if (!bUsable) {
    Session_Release();
    iState = SESSION_NONE;
    for (i = 0; i < Doc_GetCount(); i++)
      Doc_Get(i)->iBackup = 0;
  }
  else if (iState == SESSION_OFF)
    Session_DeleteData(TRUE);

  Session_MarkWindow();
  Session_Changed();
  Preview_DocSwitched();
  return(Doc_GetCount() > 1 || !DocIsPristine(pCurDoc));
}

void Session_ShowNote()
{
  if (lstrlen(szNote)) {
    WCHAR tch[COUNTOF(szNote)];
    lstrcpy(tch,szNote);
    lstrcpy(szNote,L"");
    MsgBox(MBWARN,IDS_SESSION_NOTE,tch);
  }
}


///   End of Session.c   \\\
