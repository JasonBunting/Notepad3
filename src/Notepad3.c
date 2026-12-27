/******************************************************************************
*
*
* Notepad3
*
* Notepad3.c
*   Main application window functionality
*
* Based on Notepad2 4.2.25 by Florian Balmer.
* See Readme.txt for more information about the original source code.
*
* See License.txt for details about distribution and modification.
*
*                                              (c) Florian Balmer 1996-2011
*                                                  florian.balmer@gmail.com
*                                               http://www.flos-freeware.ch
*
*
******************************************************************************/
#define _WIN32_WINNT 0x501
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <commdlg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "scintilla.h"
#include "scilexer.h"
#include "notepad3.h"
#include "edit.h"
#include "styles.h"
#include "document.h"
#include "tabs.h"
#include "findall.h"
#include "session.h"
#include "dialogs.h"
#include "helpers.h"
#include "DarkMode.h"
#include "Preview.h"
#include "OpenDlg.h"
#include "resource.h"



/******************************************************************************
*
* Local and global Variables for Notepad3.c
*
*/
HWND      hwndStatus;
HWND      hwndToolbar;
HWND      hwndReBar;
HWND      hwndEdit;
HWND      hwndEditFrame;
HWND      hwndMain;
HWND      hwndNextCBChain = NULL;
HWND      hDlgFindReplace = NULL;

#define NUMTOOLBITMAPS  23
#define NUMINITIALTOOLS 24

TBBUTTON  tbbMainWnd[] = { {0,IDT_FILE_NEW,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {1,IDT_FILE_OPEN,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {2,IDT_FILE_BROWSE,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {3,IDT_FILE_SAVE,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {0,0,0,TBSTYLE_SEP,0,0},
                           {4,IDT_EDIT_UNDO,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {5,IDT_EDIT_REDO,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {0,0,0,TBSTYLE_SEP,0,0},
                           {6,IDT_EDIT_CUT,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {7,IDT_EDIT_COPY,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {8,IDT_EDIT_PASTE,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {0,0,0,TBSTYLE_SEP,0,0},
                           {9,IDT_EDIT_FIND,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {10,IDT_EDIT_REPLACE,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {0,0,0,TBSTYLE_SEP,0,0},
                           {11,IDT_VIEW_WORDWRAP,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {0,0,0,TBSTYLE_SEP,0,0},
                           {12,IDT_VIEW_ZOOMIN,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {13,IDT_VIEW_ZOOMOUT,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {0,0,0,TBSTYLE_SEP,0,0},
                           {14,IDT_VIEW_SCHEME,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {15,IDT_VIEW_SCHEMECONFIG,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {0,0,0,TBSTYLE_SEP,0,0},
                           {16,IDT_FILE_EXIT,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {17,IDT_FILE_SAVEAS,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {18,IDT_FILE_SAVECOPY,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {19,IDT_EDIT_CLEAR,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {20,IDT_FILE_PRINT,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {21,IDT_FILE_OPENFAV,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
                           {22,IDT_FILE_ADDTOFAV,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0} };

// The first document, and the active document (see tabs.h for all of them)
// hwndEdit always equals pCurDoc->hwndEdit
extern EDITLEXER lexDefault;
DOCUMENT  docMain = { NULL, &lexDefault };
DOCUMENT *pCurDoc = &docMain;

WCHAR      szIniFile[MAX_PATH] = L"";
WCHAR      szIniFile2[MAX_PATH] = L"";
BOOL      bSaveSettings;
BOOL      bSaveRecentFiles;
BOOL      bSaveFindReplace;
WCHAR      tchLastSaveCopyDir[MAX_PATH] = L"";
WCHAR      tchOpenWithDir[MAX_PATH];
WCHAR      tchFavoritesDir[MAX_PATH];
WCHAR      tchDefaultDir[MAX_PATH];
WCHAR      tchDefaultExtension[64];
WCHAR      tchFileDlgFilters[5*1024];
WCHAR      tchToolbarButtons[512];
WCHAR      tchToolbarBitmap[MAX_PATH];
WCHAR      tchToolbarBitmapHot[MAX_PATH];
WCHAR      tchToolbarBitmapDisabled[MAX_PATH];
int       iPathNameFormat;
BOOL      fWordWrapG;
int       iWordWrapMode;
int       iWordWrapIndent;
int       iWordWrapSymbols;
BOOL      bShowWordWrapSymbols;
BOOL      bMatchBraces;
BOOL      bAutoIndent;
BOOL      bAutoCloseTags;
BOOL      bShowIndentGuides;
BOOL      bHiliteCurrentLine;
BOOL      bTabsAsSpacesG;
BOOL      bTabIndentsG;
BOOL      bBackspaceUnindents;
int       iTabWidthG;
int       iIndentWidthG;
BOOL      bMarkLongLines;
int       iLongLinesLimitG;
int       iLongLineMode;
BOOL      bShowSelectionMargin;
BOOL      bShowLineNumbers;
BOOL      bViewWhiteSpace;
BOOL      bViewEOLs;
int       iDefaultEncoding;
BOOL      bSkipUnicodeDetection;
BOOL      bLoadASCIIasUTF8;
BOOL      bNoEncodingTags;
int       iSrcEncoding = -1;
int       iWeakSrcEncoding = -1;
int       iDefaultEOLMode;
BOOL      bFixLineEndings;
BOOL      bAutoStripBlanks;
int       iPrintHeader;
int       iPrintFooter;
int       iPrintColor;
int       iPrintZoom;
RECT      pagesetupMargin;
BOOL      bSaveBeforeRunningTools;
int       iFileWatchingMode;
BOOL      bResetFileWatching;
DWORD     dwFileCheckInverval;
DWORD     dwAutoReloadTimeout;
int       iEscFunction;
BOOL      bAlwaysOnTop;
BOOL      bMinimizeToTray;
BOOL      bRecentTabOrder;
BOOL      bTransparentMode;
BOOL      bTransparentModeAvailable;
BOOL      bShowToolbar;
int       iToolbarIconSize; // 0 = automatic, else 16, 24, 32 or 42 pixels
BOOL      bShowStatusbar;

typedef struct _wi
{
  int x;
  int y;
  int cx;
  int cy;
  int max;
} WININFO;

WININFO wi;
BOOL    bStickyWinPos;

BOOL    bIsAppThemed;
int     cyReBar;
int     cyReBarFrame;
int     cxEditFrame;
int     cyEditFrame;
RECT    rcEdit;   // position of the editors, only the active one is kept up to date

int     cxEncodingDlg;
int     cyEncodingDlg;
int     cxRecodeDlg;
int     cyRecodeDlg;
int     cxFileMRUDlg;
int     cyFileMRUDlg;
int     cxOpenWithDlg;
int     cyOpenWithDlg;
int     cxFavoritesDlg;
int     cyFavoritesDlg;
int     xFindReplaceDlg;
int     yFindReplaceDlg;

LPWSTR      lpFileList[512];
int         cFileList = 0;
LPWSTR      lpFileArg = NULL;
BOOL        bFileArgQuoted = FALSE;
LPWSTR      lpSchemeArg = NULL;
LPWSTR      lpMatchArg = NULL;
LPWSTR      lpEncodingArg = NULL;
LPMRULIST  pFileMRU;
LPMRULIST  mruFind;
LPMRULIST  mruReplace;

DWORD     dwLastIOError;

int       iDefaultCodePage;
int       iDefaultCharSet;

int       iInitialLine;
int       iInitialColumn;

int       iInitialLexer;

BOOL      bLastCopyFromMe = FALSE;
DWORD     dwLastCopyTime;

UINT      uidsAppTitle = IDS_APPTITLE;
int       fKeepTitleExcerpt = 0;


UINT      msgTaskbarCreated = 0;

HMODULE   hModUxTheme = NULL;

EDITFINDREPLACE efrData = { "", "", "", "", 0, 0, 0, 0, 0, 0, NULL };
UINT cpLastFind = 0;
BOOL bReplaceInitialized = FALSE;

extern NP3ENCODING mEncoding[];

int iLineEndings[3] = {
  SC_EOL_CRLF,
  SC_EOL_LF,
  SC_EOL_CR
};

WCHAR wchPrefixSelection[256] = L"";
WCHAR wchAppendSelection[256] = L"";

WCHAR wchPrefixLines[256] = L"";
WCHAR wchAppendLines[256] = L"";

int   iSortOptions = 0;
int   iAlignMode   = 0;

BOOL      fIsElevated = FALSE;
WCHAR     wchWndClass[16] = WC_NOTEPAD3;

HINSTANCE g_hInstance;
UINT16    g_uWinVer;
WCHAR     g_wchAppUserModelID[32] = L"";
WCHAR     g_wchWorkingDirectory[MAX_PATH] = L"";



//=============================================================================
//
// Flags
//
int flagNoReuseWindow      = 0;
int flagReuseWindow        = 0;
int flagMultiFileArg       = 0;
int flagSingleFileInstance = 0;
int flagStartAsTrayIcon    = 0;
int flagAlwaysOnTop        = 0;
int flagRelativeFileMRU    = 0;
int flagPortableMyDocs     = 0;
int flagNoFadeHidden       = 0;
int flagToolbarLook        = 0;
int flagSimpleIndentGuides = 0;
int fNoHTMLGuess           = 0;
int fNoCGIGuess            = 0;
int fNoFileVariables       = 0;
int flagPosParam           = 0;
int flagDefaultPos         = 0;
int flagNewFromClipboard   = 0;
int flagPasteBoard         = 0;
int flagSetEncoding        = 0;
int flagSetEOLMode         = 0;
int flagJumpTo             = 0;
int flagMatchText          = 0;
int flagChangeNotify       = 0;
int flagLexerSpecified     = 0;
int flagQuietCreate        = 0;
int flagUseSystemMRU       = 0;
int flagRelaunchElevated   = 0;
int flagDisplayHelp        = 0;


// Ctrl+Tab in recently used order, the history isn't changed until Ctrl is released
BOOL bTabWalk = FALSE;


//=============================================================================
//
// Documents and tabs
//
DOCUMENT *DocCreate(HWND);
void      DocDestroy(DOCUMENT*);
void      DocActivate(DOCUMENT*);
void      DocActivateNext(BOOL);
void      EndTabWalk();
BOOL      DocNew();
BOOL      DocShowBlank();
BOOL      DocClose(DOCUMENT*);
BOOL      DocIsPristine(const DOCUMENT*);
BOOL      QueryCloseWindow();
void      UpdateLineNumberWidthEx(HWND);
void      UpdateBraceMatch();
void      ApplyViewSettings(DOCUMENT*);
void      ApplyViewSettingsToAll();
void      ApplyStylesToOthers();
void      ApplyColorMode(HWND);
void      InstallFileWatching(DOCUMENT*);
void      StopFileWatching(DOCUMENT*);
void      SetChangePending(DOCUMENT*);
void      SetAskEOLs(DOCUMENT*);
void      AskEOLs(DOCUMENT*,BOOL);
void      SetFileWatchingMode(DOCUMENT*,int);


//=============================================================================
//
//  WinMain()
//
//
int WINAPI WinMain(HINSTANCE hInstance,HINSTANCE hPrevInst,LPSTR lpCmdLine,int nCmdShow)
{

  MSG msg;
  HWND hwnd;
  HANDLE hMutex = NULL;
  BOOL bSeparate;
  BOOL bIniArg;
  HACCEL hAccMain;
  HACCEL hAccFindReplace;
  INITCOMMONCONTROLSEX icex;
  //HMODULE hSciLexer;
  WCHAR wchWorkingDirectory[MAX_PATH];

  // Set global variable g_hInstance
  g_hInstance = hInstance;

  // Set the Windows version global variable
  g_uWinVer = LOWORD(GetVersion());
  g_uWinVer = MAKEWORD(HIBYTE(g_uWinVer),LOBYTE(g_uWinVer));

  // Don't keep working directory locked
  GetCurrentDirectory(COUNTOF(g_wchWorkingDirectory),g_wchWorkingDirectory);
  GetModuleFileName(NULL,wchWorkingDirectory,COUNTOF(wchWorkingDirectory));
  PathRemoveFileSpec(wchWorkingDirectory);
  SetCurrentDirectory(wchWorkingDirectory);

  SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOOPENFILEERRORBOX);

  // Only write a file with administrator rights for another window, and quit
  {
    int iExitCode = 0;
    if (ElevatedSave_IsHelperCall(&iExitCode))
      return(iExitCode);
  }

  // check if running at least on Windows 2000
  if (!Is2k()) {
    LPVOID lpMsgBuf;
    FormatMessage(
        FORMAT_MESSAGE_ALLOCATE_BUFFER|
        FORMAT_MESSAGE_FROM_SYSTEM|
        FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL,
        ERROR_OLD_WIN_VERSION,
        MAKELANGID(LANG_NEUTRAL,SUBLANG_DEFAULT), // Default language
        (LPWSTR)&lpMsgBuf,
        0,
        NULL);
    MessageBox(NULL,(LPCWSTR)lpMsgBuf,L"Notepad3",MB_OK|MB_ICONEXCLAMATION);
    LocalFree(lpMsgBuf);
    return(0);
  }

  // Check if running with elevated privileges
  fIsElevated = IsElevated();

  // Default Encodings (may already be used for command line parsing)
  Encoding_InitDefaults();

  // Command Line, Ini File and Flags
  ParseCommandLine();
  bSeparate = flagNoReuseWindow;
  bIniArg = (lstrlen(szIniFile) != 0);
  FindIniFile();
  TestIniFile();
  CreateIniFile();
  CreateDefaultIniFile(bIniArg);
  LoadFlags();
  Session_Init(bSeparate,bIniArg);

  // set AppUserModelID
  PrivateSetCurrentProcessExplicitAppUserModelID(g_wchAppUserModelID);

  // Command Line Help Dialog
  if (flagDisplayHelp) {
    DisplayCmdLineHelp();
    return(0);
  }

  // Adapt window class name
  if (fIsElevated)
    StrCat(wchWndClass,L"U");
  if (flagPasteBoard)
    StrCat(wchWndClass,L"B");

  // Relaunch with elevated privileges
  if (RelaunchElevated())
    return(0);

  // Files to open
  BuildFileList();

  // Let only one process at a time look for a window or create one, so that
  // several files opened at once by Explorer end up in the same window
  if (!flagNoReuseWindow || flagSingleFileInstance) {
    WCHAR tchMutex[64];
    wsprintf(tchMutex,L"Local\\%s.%s",PROP_NOTEPAD3_TABS,wchWndClass);
    if (hMutex = CreateMutex(NULL,FALSE,tchMutex))
      WaitForSingleObject(hMutex,10000);
  }

  // Try to activate another window
  if (ActivatePrevInst())
    return(0);

  // Init OLE and Common Controls
  OleInitialize(NULL);

  icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
  icex.dwICC  = ICC_WIN95_CLASSES|ICC_COOL_CLASSES|ICC_BAR_CLASSES|ICC_USEREX_CLASSES;
  InitCommonControlsEx(&icex);

  msgTaskbarCreated = RegisterWindowMessage(L"TaskbarCreated");

  hModUxTheme = LoadLibrary(L"uxtheme.dll");

  Scintilla_RegisterClasses(hInstance);

  // Load Settings
  LoadSettings();

  // Color mode, before any window is created
  DarkMode_Init();
  Style_SetDarkMode(DarkMode_IsActive());

  if (!InitApplication(hInstance))
    return FALSE;

  if (!(hwnd = InitInstance(hInstance,lpCmdLine,nCmdShow)))
    return FALSE;

  if (hMutex) {
    ReleaseMutex(hMutex);
    CloseHandle(hMutex);
  }

  hAccMain = LoadAccelerators(hInstance,MAKEINTRESOURCE(IDR_MAINWND));
  hAccFindReplace = LoadAccelerators(hInstance,MAKEINTRESOURCE(IDR_ACCFINDREPLACE));

  while (GetMessage(&msg,NULL,0,0))
  {
    if (bTabWalk && GetKeyState(VK_CONTROL) >= 0)
      EndTabWalk();

    if (IsWindow(hDlgFindReplace) && (msg.hwnd == hDlgFindReplace || IsChild(hDlgFindReplace,msg.hwnd)))
      if (TranslateAccelerator(hDlgFindReplace,hAccFindReplace,&msg) || IsDialogMessage(hDlgFindReplace,&msg))
        continue;

    Preview_PreTranslate(&msg);

    if (!TranslateAccelerator(hwnd,hAccMain,&msg)) {
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }
  }

  // Save Settings is done elsewhere

  Scintilla_ReleaseResources();
  UnregisterClass(wchWndClass,hInstance);

  if (hModUxTheme)
    FreeLibrary(hModUxTheme);

  OleUninitialize();

  return(int)(msg.wParam);

  hPrevInst;

}


//=============================================================================
//
//  InitApplication()
//
//
BOOL InitApplication(HINSTANCE hInstance)
{

  WNDCLASS   wc;

  wc.style         = CS_BYTEALIGNWINDOW | CS_DBLCLKS;
  wc.lpfnWndProc   = (WNDPROC)MainWndProc;
  wc.cbClsExtra    = 0;
  wc.cbWndExtra    = 0;
  wc.hInstance     = hInstance;
  wc.hIcon         = LoadIcon(hInstance,MAKEINTRESOURCE(IDR_MAINWND));
  wc.hCursor       = LoadCursor(NULL,IDC_ARROW);
  wc.hbrBackground = (HBRUSH)(COLOR_3DFACE+1);
  wc.lpszMenuName  = MAKEINTRESOURCE(IDR_MAINWND);
  wc.lpszClassName = wchWndClass;

  return RegisterClass(&wc);

}


//=============================================================================
//
//  ApplyFileOptions()
//
//  Command line options for one of several files: encoding, EOL mode, lexer
//
// bConvert: also the encoding and line ending options, which change the text
static void ApplyFileOptions(BOOL bConvert)
{
  if (bConvert && 0 != flagSetEncoding)
    SendMessage(hwndMain,WM_COMMAND,MAKELONG(IDM_ENCODING_ANSI + flagSetEncoding -1,1),0);

  if (bConvert && 0 != flagSetEOLMode)
    SendMessage(hwndMain,WM_COMMAND,MAKELONG(IDM_LINEENDINGS_CRLF + flagSetEOLMode -1,1),0);

  if (flagLexerSpecified) {
    if (lpSchemeArg)
      Style_SetLexerFromName(hwndEdit,pCurDoc->szCurFile,lpSchemeArg);
    else if (iInitialLexer >=0 && iInitialLexer < NUMLEXERS)
      Style_SetLexerFromID(hwndEdit,iInitialLexer);
  }
}


//=============================================================================
//
//  InitInstance()
//
//
HWND InitInstance(HINSTANCE hInstance,LPSTR pszCmdLine,int nCmdShow)
{

  RECT rc = { wi.x, wi.y, wi.x+wi.cx, wi.y+wi.cy };
  RECT rc2;
  MONITORINFO mi;
  WCHAR tchExcerpt[COUNTOF(pCurDoc->szTitleExcerpt)];
  BOOL bRestored;

  HMONITOR hMonitor = MonitorFromRect(&rc,MONITOR_DEFAULTTONEAREST);
  mi.cbSize = sizeof(mi);
  GetMonitorInfo(hMonitor,&mi);

  if (flagDefaultPos == 1) {
    wi.x = wi.y = wi.cx = wi.cy = CW_USEDEFAULT;
    wi.max = 0;
  }

  else if (flagDefaultPos >= 4) {
    SystemParametersInfo(SPI_GETWORKAREA,0,&rc,0);
    if (flagDefaultPos & 8)
      wi.x = (rc.right - rc.left) / 2;
    else
      wi.x = rc.left;
    wi.cx = rc.right - rc.left;
    if (flagDefaultPos & (4|8))
      wi.cx /= 2;
    if (flagDefaultPos & 32)
      wi.y = (rc.bottom - rc.top) / 2;
    else
      wi.y = rc.top;
    wi.cy = rc.bottom - rc.top;
    if (flagDefaultPos & (16|32))
      wi.cy /= 2;
    if (flagDefaultPos & 64) {
      wi.x = rc.left;
      wi.y = rc.top;
      wi.cx = rc.right - rc.left;
      wi.cy = rc.bottom - rc.top;
    }
    if (flagDefaultPos & 128) {
      wi.x += (flagDefaultPos & 8) ? 4 : 8;
      wi.cx -= (flagDefaultPos & (4|8)) ? 12 : 16;
      wi.y += (flagDefaultPos & 32) ? 4 : 8;
      wi.cy -= (flagDefaultPos & (16|32)) ? 12 : 16;
    }
  }

  else if (flagDefaultPos == 2 || flagDefaultPos == 3 ||
      wi.x == CW_USEDEFAULT || wi.y == CW_USEDEFAULT ||
      wi.cx == CW_USEDEFAULT || wi.cy == CW_USEDEFAULT) {

    // default window position
    SystemParametersInfo(SPI_GETWORKAREA,0,&rc,0);
    wi.y = rc.top + 16;
    wi.cy = rc.bottom - rc.top - 32;
    wi.cx = min(rc.right - rc.left - 32,wi.cy);
    wi.x = (flagDefaultPos == 3) ? rc.left + 16 : rc.right - wi.cx - 16;
  }

  else {

    // fit window into working area of current monitor
    wi.x += (mi.rcWork.left - mi.rcMonitor.left);
    wi.y += (mi.rcWork.top - mi.rcMonitor.top);
    if (wi.x < mi.rcWork.left)
      wi.x = mi.rcWork.left;
    if (wi.y < mi.rcWork.top)
      wi.y = mi.rcWork.top;
    if (wi.x + wi.cx > mi.rcWork.right) {
      wi.x -= (wi.x + wi.cx - mi.rcWork.right);
      if (wi.x < mi.rcWork.left)
        wi.x = mi.rcWork.left;
      if (wi.x + wi.cx > mi.rcWork.right)
        wi.cx = mi.rcWork.right - wi.x;
    }
    if (wi.y + wi.cy > mi.rcWork.bottom) {
      wi.y -= (wi.y + wi.cy - mi.rcWork.bottom);
      if (wi.y < mi.rcWork.top)
        wi.y = mi.rcWork.top;
      if (wi.y + wi.cy > mi.rcWork.bottom)
        wi.cy = mi.rcWork.bottom - wi.y;
    }
    SetRect(&rc,wi.x,wi.y,wi.x+wi.cx,wi.y+wi.cy);
    if (!IntersectRect(&rc2,&rc,&mi.rcWork)) {
      wi.y = mi.rcWork.top + 16;
      wi.cy = mi.rcWork.bottom - mi.rcWork.top - 32;
      wi.cx = min(mi.rcWork.right - mi.rcWork.left - 32,wi.cy);
      wi.x = mi.rcWork.right - wi.cx - 16;
    }
  }

  hwndMain = CreateWindowEx(
               0,
               wchWndClass,
               L"Notepad3",
               WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
               wi.x,
               wi.y,
               wi.cx,
               wi.cy,
               NULL,
               NULL,
               hInstance,
               NULL);

  // Dark title bar and menus, before the window is shown
  if (hwndMain)
    DarkMode_ApplyToMainWindow(hwndMain,FALSE);

  if (wi.max)
    nCmdShow = SW_SHOWMAXIMIZED;

  if ((bAlwaysOnTop || flagAlwaysOnTop == 2) && flagAlwaysOnTop != 1)
    SetWindowPos(hwndMain,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);

  if (bTransparentMode)
    SetWindowTransparentMode(hwndMain,TRUE);

  // Current file information -- moved in front of ShowWindow()
  FileLoad(TRUE,TRUE,FALSE,FALSE,L"");

  // Tabs of the last session, the files below are opened in addition
  lstrcpy(tchExcerpt,pCurDoc->szTitleExcerpt);
  bRestored = Session_Restore();

  // The options aren't meant for a restored tab
  if (bRestored && !cFileList && !DocIsPristine(pCurDoc) && (lpEncodingArg ||
        flagSetEncoding || flagSetEOLMode || flagLexerSpecified || lstrlen(tchExcerpt)))
    DocNew();
  if (bRestored && !cFileList && lstrlen(tchExcerpt)) {
    lstrcpy(pCurDoc->szTitleExcerpt,tchExcerpt);
    UpdateWindowTitle();
  }

  if (!flagStartAsTrayIcon) {
    ShowWindow(hwndMain,nCmdShow);
    UpdateWindow(hwndMain);
  }
  else {
    ShowWindow(hwndMain,SW_HIDE);    // trick ShowWindow()
    ShowNotifyIcon(hwndMain,TRUE);
  }

  // Source Encoding
  if (lpEncodingArg)
    iSrcEncoding = Encoding_MatchW(lpEncodingArg);

  // Pathname parameter
  if (cFileList /*&& !flagNewFromClipboard*/)
  {
    int i;
    for (i = 0; i < cFileList; i++) {

      BOOL bOpened = FALSE;

      // reset by every loaded file
      if (lpEncodingArg)
        iSrcEncoding = Encoding_MatchW(lpEncodingArg);

      // Open from Directory
      if (PathIsDirectory(lpFileList[i])) {
        WCHAR tchFile[MAX_PATH];
        if (OpenFileDlg(hwndMain,tchFile,COUNTOF(tchFile),lpFileList[i]))
          bOpened = FileLoad(FALSE,FALSE,FALSE,FALSE,tchFile);
      }
      else {
        if (bOpened = FileLoad(FALSE,FALSE,FALSE,FALSE,lpFileList[i])) {
          if (flagJumpTo) { // Jump to position
            EditJumpTo(hwndEdit,iInitialLine,iInitialColumn);
            EditEnsureSelectionVisible(hwndEdit);
          }
        }
      }
      LocalFree(lpFileList[i]);

      if (bRestored) {
        if (bOpened && lstrlen(tchExcerpt)) {
          lstrcpy(pCurDoc->szTitleExcerpt,tchExcerpt);
          lstrcpy(tchExcerpt,L"");
          UpdateWindowTitle();
        }
        // Don't convert a restored tab. The options stay for the files after
        // it; only the last file's are applied below, to the current tab.
        if (i == cFileList-1 && (bOpened == FILELOAD_ALREADYOPEN || !bOpened)) {
          flagSetEncoding = 0;
          flagSetEOLMode = 0;
          if (!bOpened && flagLexerSpecified) {
            LocalFree(lpSchemeArg);
            lpSchemeArg = NULL;
            flagLexerSpecified = 0;
          }
        }
      }

      if (bOpened) {
        if (flagChangeNotify == 1)
          SetFileWatchingMode(pCurDoc,0);
        else if (flagChangeNotify == 2)
          SetFileWatchingMode(pCurDoc,2);

        // The last file is handled below
        if (i < cFileList-1)
          ApplyFileOptions(!(bRestored && bOpened == FILELOAD_ALREADYOPEN));
      }
    }
    cFileList = 0;
  }

  else {
    if (iSrcEncoding != -1) {
      pCurDoc->iEncoding = iSrcEncoding;
      pCurDoc->iOriginalEncoding = iSrcEncoding;
      SendMessage(hwndEdit,SCI_SETCODEPAGE,(pCurDoc->iEncoding == CPI_DEFAULT) ? iDefaultCodePage : SC_CP_UTF8,0);
    }
  }

  // reset
  iSrcEncoding = -1;
  flagQuietCreate = 0;
  fKeepTitleExcerpt = 0;

  // Check for /c [if no file is specified] -- even if a file is specified
  /*else */if (flagNewFromClipboard) {
    if (SendMessage(hwndEdit,SCI_CANPASTE,0,0)) {
      BOOL bAutoIndent2 = bAutoIndent;
      bAutoIndent = 0;
      EditJumpTo(hwndEdit,-1,0);
      SendMessage(hwndEdit,SCI_BEGINUNDOACTION,0,0);
      if (SendMessage(hwndEdit,SCI_GETLENGTH,0,0) > 0)
        SendMessage(hwndEdit,SCI_NEWLINE,0,0);
      SendMessage(hwndEdit,SCI_PASTE,0,0);
      SendMessage(hwndEdit,SCI_NEWLINE,0,0);
      SendMessage(hwndEdit,SCI_ENDUNDOACTION,0,0);
      bAutoIndent = bAutoIndent2;
      if (flagJumpTo)
        EditJumpTo(hwndEdit,iInitialLine,iInitialColumn);
      EditEnsureSelectionVisible(hwndEdit);
    }
  }

  // Encoding
  if (0 != flagSetEncoding) {
    SendMessage(
      hwndMain,
      WM_COMMAND,
      MAKELONG(IDM_ENCODING_ANSI + flagSetEncoding -1,1),
      0);
    flagSetEncoding = 0;
  }

  // EOL mode
  if (0 != flagSetEOLMode) {
    SendMessage(
      hwndMain,
      WM_COMMAND,
      MAKELONG(IDM_LINEENDINGS_CRLF + flagSetEOLMode -1,1),
      0);
    flagSetEOLMode = 0;
  }

  // Match Text
  if (flagMatchText && lpMatchArg) {
    if (lstrlen(lpMatchArg) && SendMessage(hwndEdit,SCI_GETLENGTH,0,0)) {

      BOOL bFindAllTabs;
      UINT cp = (UINT)SendMessage(hwndEdit,SCI_GETCODEPAGE,0,0);
      WideCharToMultiByte(cp,0,lpMatchArg,-1,efrData.szFind,COUNTOF(efrData.szFind),NULL,NULL);
      WideCharToMultiByte(CP_UTF8,0,lpMatchArg,-1,efrData.szFindUTF8,COUNTOF(efrData.szFindUTF8),NULL,NULL);
      cpLastFind = cp;

      // Only in the file specified on the command line
      bFindAllTabs = efrData.bAllTabs;
      efrData.bAllTabs = FALSE;

      if (flagMatchText & 4)
        efrData.fuFlags |= SCFIND_REGEXP | SCFIND_POSIX;
      else if (flagMatchText & 8)
        efrData.bTransformBS = TRUE;

      if (flagMatchText & 2) {
        if (!flagJumpTo)
          EditJumpTo(hwndEdit,-1,0);
        EditFindPrev(hwndEdit,&efrData,FALSE);
        EditEnsureSelectionVisible(hwndEdit);
      }
      else {
        if (!flagJumpTo)
          SendMessage(hwndEdit,SCI_DOCUMENTSTART,0,0);
        EditFindNext(hwndEdit,&efrData,FALSE);
        EditEnsureSelectionVisible(hwndEdit);
      }

      efrData.bAllTabs = bFindAllTabs;
    }
    GlobalFree(lpMatchArg);
  }

  // Check for Paste Board option -- after loading files
  if (flagPasteBoard) {
    bLastCopyFromMe = TRUE;
    hwndNextCBChain = SetClipboardViewer(hwndMain);
    uidsAppTitle = IDS_APPTITLE_PASTEBOARD;
    UpdateWindowTitle();
    bLastCopyFromMe = FALSE;

    dwLastCopyTime = 0;
    SetTimer(hwndMain,ID_PASTEBOARDTIMER,100,PasteBoardTimer);
  }

  // check if a lexer was specified from the command line
  if (flagLexerSpecified) {
    if (lpSchemeArg) {
      Style_SetLexerFromName(hwndEdit,pCurDoc->szCurFile,lpSchemeArg);
      LocalFree(lpSchemeArg);
    }
    else if (iInitialLexer >=0 && iInitialLexer < NUMLEXERS)
      Style_SetLexerFromID(hwndEdit,iInitialLexer);
    flagLexerSpecified = 0;
  }

  // If start as tray icon, set current filename as tooltip
  if (flagStartAsTrayIcon)
    SetNotifyIconTitle(hwndMain);

  UpdateToolbar();
  UpdateStatusbar();

  return(hwndMain);

}


//=============================================================================
//
//  TabMenu_CopyPath() - Puts a tab's full path on the clipboard
//
static void TabMenu_CopyPath(HWND hwnd,LPCWSTR pszPath)
{
  HANDLE hData;
  WCHAR *pData;
  int cch = lstrlen(pszPath) + 1;

  if (!OpenClipboard(hwnd))
    return;
  EmptyClipboard();
  if (hData = GlobalAlloc(GMEM_MOVEABLE,sizeof(WCHAR) * cch)) {
    if (pData = GlobalLock(hData)) {
      CopyMemory(pData,pszPath,sizeof(WCHAR) * cch);
      GlobalUnlock(hData);
      if (!SetClipboardData(CF_UNICODETEXT,hData))
        GlobalFree(hData);
    }
    else
      GlobalFree(hData);
  }
  CloseClipboard();
}


//=============================================================================
//
//  TabMenu_Reveal() - Opens Explorer on the folder, with the file selected
//
static void TabMenu_Reveal(HWND hwnd,LPCWSTR pszPath)
{
  PIDLIST_ABSOLUTE pidl = ILCreateFromPath(pszPath);
  HRESULT hr = E_FAIL;

  if (pidl) {
    hr = SHOpenFolderAndSelectItems(pidl,0,NULL,0);
    ILFree(pidl);
  }
  if (FAILED(hr)) {
    WCHAR szParam[MAX_PATH+64];
    wsprintf(szParam,L"/select,\"%s\"",pszPath);
    ShellExecute(hwnd,NULL,L"explorer.exe",szParam,NULL,SW_SHOWNORMAL);
  }
}


//=============================================================================
//
//  TabBar_ContextMenu() - Copy Full Path and Reveal in Explorer for the
//                         tab under the mouse, which may not be the active one
//
static void TabBar_ContextMenu(HWND hwnd,LPARAM lParam)
{
  HMENU hmenu;
  HMENU hpopup;
  DOCUMENT *pDoc;
  WCHAR szPath[COUNTOF(pCurDoc->szCurFile)];
  POINT pt;
  int i;
  UINT uCmd;

  pt.x = (int)(short)LOWORD(lParam);
  pt.y = (int)(short)HIWORD(lParam);

  if (pt.x == -1 && pt.y == -1) {
    // Keyboard: the active tab
    RECT rc;
    i = TabCtrl_GetCurSel(hwndTabBar);
    if (i == -1 || !TabCtrl_GetItemRect(hwndTabBar,i,&rc))
      return;
    pt.x = rc.left;
    pt.y = rc.bottom;
    ClientToScreen(hwndTabBar,&pt);
  }
  else {
    TCHITTESTINFO ht;
    ht.pt = pt;
    ScreenToClient(hwndTabBar,&ht.pt);
    i = TabCtrl_HitTest(hwndTabBar,&ht);
  }

  if (i == -1 || !(pDoc = Doc_Get(i)))
    return;

  // Keep a copy, the tab may close while the menu is open
  lstrcpyn(szPath,pDoc->szCurFile,COUNTOF(szPath));

  hmenu = LoadMenu(g_hInstance,MAKEINTRESOURCE(IDR_POPUPMENU));
  hpopup = GetSubMenu(hmenu,3);
  EnableMenuItem(hpopup,IDM_TAB_COPYPATH,MF_BYCOMMAND|(*szPath ? MF_ENABLED : MF_GRAYED));
  EnableMenuItem(hpopup,IDM_TAB_REVEAL,MF_BYCOMMAND|(*szPath ? MF_ENABLED : MF_GRAYED));

  uCmd = (UINT)TrackPopupMenuEx(hpopup,TPM_LEFTBUTTON|TPM_RIGHTBUTTON|TPM_RETURNCMD,
                                pt.x+1,pt.y+1,hwnd,NULL);
  DestroyMenu(hmenu);

  if (uCmd == IDM_TAB_COPYPATH)
    TabMenu_CopyPath(hwnd,szPath);
  else if (uCmd == IDM_TAB_REVEAL)
    TabMenu_Reveal(hwnd,szPath);
}


//=============================================================================
//
//  MainWndProc()
//
//  Messages are distributed to the MsgXXX-handlers
//
//
LRESULT CALLBACK MainWndProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  static BOOL bShutdownOK;

  // Dark menu bar and background, nothing in light mode
  {
    LRESULT lr;
    if (DarkMode_MainWndProc(hwnd,umsg,wParam,lParam,&lr))
      return(lr);
  }

  switch(umsg)
  {

    // Quickly handle painting and sizing messages, found in ScintillaWin.cxx
    // Cool idea, don't know if this has any effect... ;-)
    case WM_MOVE:
    case WM_MOUSEACTIVATE:
    case WM_NCHITTEST:
    case WM_NCCALCSIZE:
    case WM_NCPAINT:
    case WM_PAINT:
    case WM_ERASEBKGND:
    case WM_NCMOUSEMOVE:
    case WM_NCLBUTTONDOWN:
    case WM_WINDOWPOSCHANGING:
    case WM_WINDOWPOSCHANGED:
      return DefWindowProc(hwnd,umsg,wParam,lParam);

    case WM_CREATE:
      return MsgCreate(hwnd,wParam,lParam);


    case WM_DESTROY:
    case WM_ENDSESSION:
      // Windows isn't shut down, another program has prevented it
      if (umsg == WM_ENDSESSION && !wParam) {
        Session_Resume();
        break;
      }
      if (!bShutdownOK) {

        WINDOWPLACEMENT wndpl;

        // Before the state of the documents is changed below
        if (Session_IsActive())
          Session_Flush();
        Session_Close();

        // Terminate file watching
        {
          int i;
          for (i = 0; i < Doc_GetCount(); i++)
            StopFileWatching(Doc_Get(i));
        }
        RemoveProp(hwnd,PROP_NOTEPAD3_TABS);

        // GetWindowPlacement
        wndpl.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(hwnd,&wndpl);

        wi.x = wndpl.rcNormalPosition.left;
        wi.y = wndpl.rcNormalPosition.top;
        wi.cx = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
        wi.cy = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;
        wi.max = (IsZoomed(hwnd) || (wndpl.flags & WPF_RESTORETOMAXIMIZED));

        DragAcceptFiles(hwnd,FALSE);

        // Terminate clipboard watching
        if (flagPasteBoard) {
          KillTimer(hwnd,ID_PASTEBOARDTIMER);
          ChangeClipboardChain(hwnd,hwndNextCBChain);
        }

        // Destroy find / replace dialog
        if (IsWindow(hDlgFindReplace))
          DestroyWindow(hDlgFindReplace);

        // call SaveSettings() when hwndToolbar is still valid
        SaveSettings(FALSE);

        if (lstrlen(szIniFile) != 0) {

          // Cleanup unwanted MRU's
          if (!bSaveRecentFiles) {
            MRU_Empty(pFileMRU);
            MRU_Save(pFileMRU);
          }
          else
            MRU_MergeSave(pFileMRU,TRUE,flagRelativeFileMRU,flagPortableMyDocs);
          MRU_Destroy(pFileMRU);

          if (!bSaveFindReplace) {
            MRU_Empty(mruFind);
            MRU_Empty(mruReplace);
            MRU_Save(mruFind);
            MRU_Save(mruReplace);
          }
          else {
            MRU_MergeSave(mruFind,FALSE,FALSE,FALSE);
            MRU_MergeSave(mruReplace,FALSE,FALSE,FALSE);
          }
          MRU_Destroy(mruFind);
          MRU_Destroy(mruReplace);
        }

        // Remove tray icon if necessary
        ShowNotifyIcon(hwnd,FALSE);

        bShutdownOK = TRUE;
      }
      if (umsg == WM_DESTROY)
        PostQuitMessage(0);
      break;


    case WM_CLOSE:
      if (QueryCloseWindow())
        DestroyWindow(hwnd);
      break;


    case WM_CLOSETAB:
      // Ignore if the tab is gone, or a dialog box is open
      if (Doc_GetIndex((DOCUMENT*)lParam) != -1 && IsWindowEnabled(hwnd))
        DocClose((DOCUMENT*)lParam);
      break;


    case WM_DRAWITEM:
      if (wParam != IDC_TABBAR)
        return DefWindowProc(hwnd,umsg,wParam,lParam);
      TabBar_DrawItem((LPDRAWITEMSTRUCT)lParam);
      return TRUE;


    case WM_SETTINGCHANGE:
      // Follow Windows switching between light and dark mode
      if (DarkMode_IsColorSchemeChange(lParam) && iColorMode == COLORMODE_SYSTEM &&
          DarkMode_Update())
        ApplyColorMode(hwnd);
      SendMessage(hwndTabBar,umsg,wParam,lParam);
      if (!IsIconic(hwnd))
        SendWMSize(hwnd);
      return DefWindowProc(hwnd,umsg,wParam,lParam);


    case WM_QUERYENDSESSION:
      if (QueryCloseWindow())
        return TRUE;
      else
        return FALSE;


    // Reinitialize theme-dependent values and resize windows
    case WM_THEMECHANGED:
      MsgThemeChanged(hwnd,wParam,lParam);
      break;


    // update Scintilla colors
    case WM_SYSCOLORCHANGE:
      {
        Style_SetLexer(hwndEdit,pCurDoc->pLexCurrent);
        ApplyStylesToOthers();
        SendMessage(hwndTabBar,umsg,wParam,lParam);
        InvalidateRect(hwndTabBar,NULL,TRUE);
        return DefWindowProc(hwnd,umsg,wParam,lParam);
      }


    //case WM_TIMER:
    //  break;


    case WM_SIZE:
      MsgSize(hwnd,wParam,lParam);
      break;


    case WM_ACTIVATEAPP:
      // Ctrl may be released in another application
      if (!wParam)
        EndTabWalk();
      return DefWindowProc(hwnd,umsg,wParam,lParam);


    case WM_SETFOCUS:
      SetFocus(Preview_GetFocusWindow());

      UpdateToolbar();
      UpdateStatusbar();

      //if (bPendingChangeNotify)
      //  PostMessage(hwnd,WM_CHANGENOTIFY,0,0);
      break;


    case WM_DROPFILES:
      {
        WCHAR szBuf[MAX_PATH+40];
        HDROP hDrop = (HDROP)wParam;
        UINT i;
        UINT cFiles = DragQueryFile(hDrop,(UINT)(-1),NULL,0);

        // Reset Change Notify
        //bPendingChangeNotify = FALSE;

        if (IsIconic(hwnd))
          ShowWindow(hwnd,SW_RESTORE);

        //SetForegroundWindow(hwnd);

        for (i = 0; i < cFiles; i++) {

          DragQueryFile(hDrop,i,szBuf,COUNTOF(szBuf));

          if (PathIsDirectory(szBuf))
            OpenFilesDlg(hwndMain,szBuf);

          else
            FileLoad(FALSE,FALSE,FALSE,FALSE,szBuf);
        }

        DragFinish(hDrop);
      }
      break;


    case WM_COPYDATA:
      {
        PCOPYDATASTRUCT pcds = (PCOPYDATASTRUCT)lParam;

        if (pcds->dwData == DATA_NOTEPAD3_HASFILE)
          return(Doc_FromFile((LPCWSTR)pcds->lpData) != NULL);

        // Don't switch tabs behind an open dialog box, only the question about
        // line endings is asked again as soon as its tab is active
        if (!IsWindowEnabled(hwnd) && !(GetProp(hwnd,PROP_NOTEPAD3_ASKEOLS) && LineEndingsDlg_Postpone()))
          return FALSE;

        // Reset Change Notify
        //bPendingChangeNotify = FALSE;

        SetDlgItemInt(hwnd,IDC_REUSELOCK,GetTickCount(),FALSE);

        // Started again without a file
        if (pcds->dwData == DATA_NOTEPAD3_BLANKTAB)
          return(DocShowBlank());

        if (pcds->dwData == DATA_NOTEPAD3_PARAMS) {
          BOOL bOpened = TRUE;
          LPNP3PARAMS params = LocalAlloc(LPTR,pcds->cbData);
          CopyMemory(params,pcds->lpData,pcds->cbData);

          if (params->flagLexerSpecified)
            flagLexerSpecified = 1;

          if (params->flagQuietCreate)
            flagQuietCreate = 1;

          if (params->flagFileSpecified) {

            bOpened = FALSE;
            iSrcEncoding = params->iSrcEncoding;

            if (PathIsDirectory(&params->wchData)) {
              WCHAR tchFile[MAX_PATH];
              if (OpenFileDlg(hwndMain,tchFile,COUNTOF(tchFile),&params->wchData))
                bOpened = FileLoad(FALSE,FALSE,FALSE,FALSE,tchFile);
            }

            else
              bOpened = FileLoad(FALSE,FALSE,FALSE,FALSE,&params->wchData);

            if (bOpened) {

              if (params->flagChangeNotify == 1)
                SetFileWatchingMode(pCurDoc,0);
              else if (params->flagChangeNotify == 2)
                SetFileWatchingMode(pCurDoc,2);

              // Don't convert a file that was already open
              if (0 != params->flagSetEncoding && bOpened != FILELOAD_ALREADYOPEN) {
                flagSetEncoding = params->flagSetEncoding;
                SendMessage(
                  hwnd,
                  WM_COMMAND,
                  MAKELONG(IDM_ENCODING_ANSI + flagSetEncoding -1,1),
                  0);
                flagSetEncoding = 0;
              }

              if (0 != params->flagSetEOLMode && bOpened != FILELOAD_ALREADYOPEN) {
                flagSetEOLMode = params->flagSetEOLMode;
                SendMessage(
                  hwndMain,
                  WM_COMMAND,
                  MAKELONG(IDM_LINEENDINGS_CRLF + flagSetEOLMode -1,1),
                  0);
                flagSetEOLMode = 0;
              }

              if (params->flagLexerSpecified) {
                if (params->iInitialLexer < 0) {
                  WCHAR wchExt[32] = L".";
                  lstrcpyn(CharNext(wchExt),StrEnd(&params->wchData)+1,30);
                  Style_SetLexerFromName(hwndEdit,&params->wchData,wchExt);
                }
                else if (params->iInitialLexer >=0 && params->iInitialLexer < NUMLEXERS)
                  Style_SetLexerFromID(hwndEdit,params->iInitialLexer);
              }

              if (params->flagTitleExcerpt) {
                lstrcpyn(pCurDoc->szTitleExcerpt,StrEnd(&params->wchData)+1,COUNTOF(pCurDoc->szTitleExcerpt));
                UpdateWindowTitle();
              }
            }
            // reset
            iSrcEncoding = -1;
          }

          if (params->flagJumpTo && bOpened) {
            if (params->iInitialLine == 0)
              params->iInitialLine = 1;
            EditJumpTo(hwndEdit,params->iInitialLine,params->iInitialColumn);
            EditEnsureSelectionVisible(hwndEdit);
          }

          flagLexerSpecified = 0;
          flagQuietCreate = 0;

          LocalFree(params);

          UpdateStatusbar();
        }
      }
      return TRUE;


    case WM_CONTEXTMENU:
    {
      HMENU hmenu;
      int imenu = 0;
      POINT pt;
      int nID = GetDlgCtrlID((HWND)wParam);

      if ((HWND)wParam == hwndTabBar) {
        TabBar_ContextMenu(hwnd,lParam);
        return(0);
      }

      if ((nID != IDC_EDIT) && (nID != IDC_STATUSBAR) &&
          (nID != IDC_REBAR) && (nID != IDC_TOOLBAR))
        return DefWindowProc(hwnd,umsg,wParam,lParam);

      hmenu = LoadMenu(g_hInstance,MAKEINTRESOURCE(IDR_POPUPMENU));
      //SetMenuDefaultItem(GetSubMenu(hmenu,1),0,FALSE);

      pt.x = (int)(short)LOWORD(lParam);
      pt.y = (int)(short)HIWORD(lParam);

      switch(nID)
      {
        case IDC_EDIT:
          {
            int iSelStart = (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);
            int iSelEnd   = (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0);

            if (iSelStart == iSelEnd && pt.x != -1 && pt.y != -1)
            {
              int iNewPos;
              POINT ptc = { pt.x, pt.y };
              ScreenToClient(hwndEdit,&ptc);
              iNewPos = (int)SendMessage(hwndEdit,SCI_POSITIONFROMPOINT,(WPARAM)ptc.x,(LPARAM)ptc.y);
              SendMessage(hwndEdit,SCI_GOTOPOS,(WPARAM)iNewPos,0);
            }

            if (pt.x == -1 && pt.y == -1)
            {
              int iCurrentPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
              pt.x = (int)SendMessage(hwndEdit,SCI_POINTXFROMPOSITION,0,(LPARAM)iCurrentPos);
              pt.y = (int)SendMessage(hwndEdit,SCI_POINTYFROMPOSITION,0,(LPARAM)iCurrentPos);
              ClientToScreen(hwndEdit,&pt);
            }
            imenu = 0;
          }
          break;

        case IDC_TOOLBAR:
        case IDC_STATUSBAR:
        case IDC_REBAR:
          if (pt.x == -1 && pt.y == -1)
            GetCursorPos(&pt);
          imenu = 1;
          break;
      }

      TrackPopupMenuEx(GetSubMenu(hmenu,imenu),
        TPM_LEFTBUTTON | TPM_RIGHTBUTTON,pt.x+1,pt.y+1,hwnd,NULL);

      DestroyMenu(hmenu);
    }
    break;


    case WM_INITMENU:
      MsgInitMenu(hwnd,wParam,lParam);
      break;


    case WM_NOTIFY:
      return MsgNotify(hwnd,wParam,lParam);


    case WM_COMMAND:
      {
        LRESULT lrv = MsgCommand(hwnd,wParam,lParam);
        Session_Changed();
        return(lrv);
      }


    case WM_SYSCOMMAND:
      switch (wParam)
      {
        case SC_MINIMIZE:
          ShowOwnedPopups(hwnd,FALSE);
          if (bMinimizeToTray) {
            MinimizeWndToTray(hwnd);
            ShowNotifyIcon(hwnd,TRUE);
            SetNotifyIconTitle(hwnd);
            return(0);
          }
          else
            return DefWindowProc(hwnd,umsg,wParam,lParam);

        case SC_RESTORE: {
          LRESULT lrv = DefWindowProc(hwnd,umsg,wParam,lParam);
          ShowOwnedPopups(hwnd,TRUE);
          return(lrv);
        }
      }
      return DefWindowProc(hwnd,umsg,wParam,lParam);


      // The file of the active tab was changed, or one that was changed before
      // has become active. If busy the timer sends this message again later.
      case WM_CHANGENOTIFY:
        {
          DOCUMENT *pDoc = pCurDoc;

          if (!pDoc->bChangePending || !IsWindowEnabled(hwnd))
            break;

          // Not another message box on top of this one
          Session_ShowNote();

          // Until the file is loaded or saved again
          pDoc->bFileDiffers = TRUE;
          pDoc->bChangePending = FALSE;
          TabBar_Update(pDoc);

          if (pDoc->iFileWatchingMode == 1 || Doc_IsModified(pDoc))
            SetForegroundWindow(hwnd);

          if (PathFileExists(pCurDoc->szCurFile)) {

            if ((pDoc->iFileWatchingMode == 2 && !Doc_IsModified(pDoc)) ||
                 (MsgBox(MBYESNO,IDS_FILECHANGENOTIFY) == IDYES && pDoc == pCurDoc)) {

              int iCurPos     = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
              int iAnchorPos  = (int)SendMessage(hwndEdit,SCI_GETANCHOR,0,0);
              int iVisTopLine = (int)SendMessage(hwndEdit,SCI_GETFIRSTVISIBLELINE,0,0);
              int iDocTopLine = (int)SendMessage(hwndEdit,SCI_DOCLINEFROMVISIBLE,(WPARAM)iVisTopLine,0);
              int iXOffset    = (int)SendMessage(hwndEdit,SCI_GETXOFFSET,0,0);
              BOOL bIsTail    = (iCurPos == iAnchorPos) && (iCurPos == SendMessage(hwndEdit,SCI_GETLENGTH,0,0));
              BOOL bAutoReload = (pDoc->iFileWatchingMode == 2 && !Doc_IsModified(pDoc));
              BOOL bAskEOLs    = pDoc->bAskEOLs;

              iWeakSrcEncoding = pCurDoc->iEncoding;
              if (FileLoad(TRUE,FALSE,TRUE,FALSE,pCurDoc->szCurFile)) {

                // The user didn't ask for this
                if (bAutoReload)
                  pDoc->bAskEOLs = bAskEOLs;

                if (bIsTail && pDoc->iFileWatchingMode == 2) {
                  EditJumpTo(hwndEdit,-1,0);
                  EditEnsureSelectionVisible(hwndEdit);
                }

                else if (SendMessage(hwndEdit,SCI_GETLENGTH,0,0) >= 4) {
                  char tch[5] = "";
                  SendMessage(hwndEdit,SCI_GETTEXT,5,(LPARAM)tch);
                  if (lstrcmpiA(tch,".LOG") != 0) {
                    int iNewTopLine;
                    SendMessage(hwndEdit,SCI_SETSEL,iAnchorPos,iCurPos);
                    SendMessage(hwndEdit,SCI_ENSUREVISIBLE,(WPARAM)iDocTopLine,0);
                    iNewTopLine = (int)SendMessage(hwndEdit,SCI_GETFIRSTVISIBLELINE,0,0);
                    SendMessage(hwndEdit,SCI_LINESCROLL,0,(LPARAM)iVisTopLine - iNewTopLine);
                    SendMessage(hwndEdit,SCI_SETXOFFSET,(WPARAM)iXOffset,0);
                  }
                }
              }
            }
          }
          else {

            if (MsgBox(MBYESNO,IDS_FILECHANGENOTIFY2) == IDYES && pDoc == pCurDoc)
              FileSave(TRUE,FALSE,FALSE,FALSE);
          }

          if (Doc_GetIndex(pDoc) != -1) {
            // Don't tell about the same change again after a restart
            if (pDoc->bFileDiffers) {
              GetFileStamp(pDoc->szCurFile,&pDoc->fsFile);
              Session_DocRebased(pDoc);
            }
            if (!pDoc->bRunningWatch)
              InstallFileWatching(pDoc);
            Session_Changed();
          }
        }
        break;


      case WM_SESSIONNOTE:
        Session_ShowNote();
        break;


      case WM_PREVIEWFOCUS:
        UpdateToolbar();
        break;


    //// This message is posted before Notepad3 reactivates itself
    //case WM_CHANGENOTIFYCLEAR:
    //  bPendingChangeNotify = FALSE;
    //  break;


    case WM_DRAWCLIPBOARD:
      if (!bLastCopyFromMe)
        dwLastCopyTime = GetTickCount();
      else
        bLastCopyFromMe = FALSE;
      if (hwndNextCBChain)
        SendMessage(hwndNextCBChain,WM_DRAWCLIPBOARD,wParam,lParam);
      break;


    case WM_CHANGECBCHAIN:
      if ((HWND)wParam == hwndNextCBChain)
        hwndNextCBChain = (HWND)lParam;
      if (hwndNextCBChain)
        SendMessage(hwndNextCBChain,WM_CHANGECBCHAIN,lParam,wParam);
      break;


    case WM_TRAYMESSAGE:
      switch(lParam)
      {
        case WM_RBUTTONUP: {

          HMENU hMenu = LoadMenu(g_hInstance,MAKEINTRESOURCE(IDR_POPUPMENU));
          HMENU hMenuPopup = GetSubMenu(hMenu,2);

          POINT pt;
          int iCmd;

          SetForegroundWindow(hwnd);

          GetCursorPos(&pt);
          SetMenuDefaultItem(hMenuPopup,IDM_TRAY_RESTORE,FALSE);
          iCmd = TrackPopupMenu(hMenuPopup,
                   TPM_NONOTIFY|TPM_RETURNCMD|TPM_LEFTBUTTON|TPM_RIGHTBUTTON,
                   pt.x,pt.y,0,hwnd,NULL);

          PostMessage(hwnd,WM_NULL,0,0);

          DestroyMenu(hMenu);

          if (iCmd == IDM_TRAY_RESTORE) {
            ShowNotifyIcon(hwnd,FALSE);
            RestoreWndFromTray(hwnd);
            ShowOwnedPopups(hwnd,TRUE);
          }

          else if (iCmd == IDM_TRAY_EXIT) {
              //ShowNotifyIcon(hwnd,FALSE);
              SendMessage(hwnd,WM_CLOSE,0,0);
            }
          }
          return TRUE;

        case WM_LBUTTONUP:
          ShowNotifyIcon(hwnd,FALSE);
          RestoreWndFromTray(hwnd);
          ShowOwnedPopups(hwnd,TRUE);
          return TRUE;
      }
      break;


    default:

      if (umsg == msgTaskbarCreated) {
        if (!IsWindowVisible(hwnd))
          ShowNotifyIcon(hwnd,TRUE);
          SetNotifyIconTitle(hwnd);
        return(0);
      }

      return DefWindowProc(hwnd,umsg,wParam,lParam);

  }

  return(0);

}


//=============================================================================
//
//  UpdateEditFrame(), UpdateEditBorder() - Adapt to visual styles
//
//
void UpdateEditFrame()
{
  cxEditFrame = 0;
  cyEditFrame = 0;

  bIsAppThemed = PrivateIsAppThemed() ? TRUE : FALSE;

  if (bIsAppThemed && !IsVista()) {
    RECT rc, rc2;

    SetWindowPos(hwndEditFrame,NULL,0,0,0,0,SWP_NOZORDER|SWP_NOMOVE|SWP_NOSIZE|SWP_FRAMECHANGED);
    GetClientRect(hwndEditFrame,&rc);
    GetWindowRect(hwndEditFrame,&rc2);

    cxEditFrame = ((rc2.right-rc2.left) - (rc.right-rc.left)) / 2;
    cyEditFrame = ((rc2.bottom-rc2.top) - (rc.bottom-rc.top)) / 2;
  }
}

static void UpdateEditBorder(HWND hwnd)
{
  LONG_PTR dwExStyle = GetWindowLongPtr(hwnd,GWL_EXSTYLE);
  if (bIsAppThemed)
    dwExStyle &= ~WS_EX_CLIENTEDGE;
  else
    dwExStyle |= WS_EX_CLIENTEDGE;
  SetWindowLongPtr(hwnd,GWL_EXSTYLE,dwExStyle);
  SetWindowPos(hwnd,NULL,0,0,0,0,SWP_NOZORDER|SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_FRAMECHANGED);
}


//=============================================================================
//
//  MsgCreate() - Handles WM_CREATE
//
//
LRESULT MsgCreate(HWND hwnd,WPARAM wParam,LPARAM lParam)
{

  HINSTANCE hInstance = ((LPCREATESTRUCT)lParam)->hInstance;

  // Setup tab strip
  if (!TabBar_Create(hwnd,hInstance))
    return(-1);

  // Find All results, hidden until there are some
  if (!FindAll_Create(hwnd,hInstance))
    return(-1);

  // Markdown preview, hidden in Source Only
  if (!Preview_Create(hwnd,hInstance))
    return(-1);

  hwndEditFrame = CreateWindowEx(
                    WS_EX_CLIENTEDGE,
                    WC_LISTVIEW,
                    NULL,
                    WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|WS_CLIPCHILDREN,
                    0,0,100,100,
                    hwnd,
                    (HMENU)IDC_EDITFRAME,
                    hInstance,
                    NULL);

  UpdateEditFrame();

  // Setup edit control
  if (!DocCreate(hwnd))
    return(-1);
  hwndEdit = pCurDoc->hwndEdit;
  TabBar_Select(pCurDoc);

  // Create Toolbar and Statusbar
  CreateBars(hwnd,hInstance);

  // Window Initialization

  CreateWindow(
    WC_STATIC,
    NULL,
    WS_CHILD|WS_CLIPSIBLINGS|WS_CLIPCHILDREN,
    0,0,10,10,
    hwnd,
    (HMENU)IDC_FILENAME,
    hInstance,
    NULL);

  SetDlgItemText(hwnd,IDC_FILENAME,pCurDoc->szCurFile);

  CreateWindow(
    WC_STATIC,
    NULL,
    WS_CHILD|WS_CLIPSIBLINGS|WS_CLIPCHILDREN,
    10,10,10,10,
    hwnd,
    (HMENU)IDC_REUSELOCK,
    hInstance,
    NULL);

  SetDlgItemInt(hwnd,IDC_REUSELOCK,GetTickCount(),FALSE);
  SetProp(hwnd,PROP_NOTEPAD3_TABS,(HANDLE)(INT_PTR)Session_GetWindowKind());

  // Menu
  //SetMenuDefaultItem(GetSubMenu(GetMenu(hwnd),0),0);

  // Drag & Drop
  DragAcceptFiles(hwnd,TRUE);

  // File MRU
  pFileMRU = MRU_Create(L"Recent Files",MRU_NOCASE,32);
  MRU_Load(pFileMRU);

  mruFind = MRU_Create(L"Recent Find",(/*IsWindowsNT()*/1) ? MRU_UTF8 : 0,16);
  MRU_Load(mruFind);

  mruReplace = MRU_Create(L"Recent Replace",(/*IsWindowsNT()*/1) ? MRU_UTF8 : 0,16);
  MRU_Load(mruReplace);

  if (hwndEdit == NULL || hwndEditFrame == NULL ||
      hwndStatus == NULL || hwndToolbar == NULL || hwndReBar == NULL)
    return(-1);

  return(0);

}


//=============================================================================
//
//  CreateBars() - Create Toolbar and Statusbar
//
//
void CreateBars(HWND hwnd,HINSTANCE hInstance)
{
  RECT rc;

  REBARINFO rbi;
  REBARBANDINFO rbBand;

  BITMAP bmp;
  HBITMAP hbmp, hbmpCopy = NULL;
  HIMAGELIST himl;
  WCHAR szTmp[MAX_PATH];
  BOOL bExternalBitmap = FALSE;
  int cxImage,cyImage;

  DWORD dwToolbarStyle = WS_TOOLBAR;
  DWORD dwStatusbarStyle = WS_CHILD | WS_CLIPSIBLINGS;
  DWORD dwReBarStyle = WS_REBAR;

  BOOL bIsAppThemed = PrivateIsAppThemed();

  int i,n;
  WCHAR tchDesc[256];
  WCHAR tchIndex[256];

  WCHAR *pIniSection = NULL;
  int   cchIniSection = 0;

  if (bShowToolbar)
    dwReBarStyle |= WS_VISIBLE;

  hwndToolbar = CreateWindowEx(0,TOOLBARCLASSNAME,NULL,dwToolbarStyle,
                               0,0,0,0,hwnd,(HMENU)IDC_TOOLBAR,hInstance,NULL);

  SendMessage(hwndToolbar,TB_BUTTONSTRUCTSIZE,(WPARAM)sizeof(TBBUTTON),0);

  // Add normal Toolbar Bitmap
  hbmp = NULL;
  if (lstrlen(tchToolbarBitmap))
  {
    if (!SearchPath(NULL,tchToolbarBitmap,NULL,COUNTOF(szTmp),szTmp,NULL))
      lstrcpy(szTmp,tchToolbarBitmap);
    hbmp = LoadImage(NULL,szTmp,IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION|LR_LOADFROMFILE);
  }
  if (hbmp)
    bExternalBitmap = TRUE;
  else
    hbmp = LoadImage(hInstance,MAKEINTRESOURCE(IDR_MAINWND),IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION);
  GetObject(hbmp,sizeof(BITMAP),&bmp);
  // The icon size: a user bitmap keeps its own size unless a size is chosen
  cxImage = bmp.bmWidth/NUMTOOLBITMAPS;
  cyImage = bmp.bmHeight;
  if (iToolbarIconSize || !bExternalBitmap) {
    int cx = GetToolbarIconSize();
    cyImage = (cxImage > 0) ? MulDiv(cyImage,cx,cxImage) : cx;
    cxImage = cx;
  }
  hbmp = ScaleToolbarBitmap(hbmp,cxImage,cyImage);
  if (!bExternalBitmap)
    hbmpCopy = CopyImage(hbmp,IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION);
  GetObject(hbmp,sizeof(BITMAP),&bmp);
  if (!IsXP())
    BitmapMergeAlpha(hbmp,GetSysColor(COLOR_3DFACE));
  himl = ImageList_Create(cxImage,cyImage,ILC_COLOR32|ILC_MASK,0,0);
  ImageList_AddMasked(himl,hbmp,CLR_DEFAULT);
  DeleteObject(hbmp);
  SendMessage(hwndToolbar,TB_SETIMAGELIST,0,(LPARAM)himl);

  // Optionally add hot Toolbar Bitmap
  hbmp = NULL;
  if (lstrlen(tchToolbarBitmapHot))
  {
    if (!SearchPath(NULL,tchToolbarBitmapHot,NULL,COUNTOF(szTmp),szTmp,NULL))
      lstrcpy(szTmp,tchToolbarBitmapHot);
    if (hbmp = LoadImage(NULL,szTmp,IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION|LR_LOADFROMFILE))
    {
      hbmp = ScaleToolbarBitmap(hbmp,cxImage,cyImage);
      himl = ImageList_Create(cxImage,cyImage,ILC_COLOR32|ILC_MASK,0,0);
      ImageList_AddMasked(himl,hbmp,CLR_DEFAULT);
      DeleteObject(hbmp);
      SendMessage(hwndToolbar,TB_SETHOTIMAGELIST,0,(LPARAM)himl);
    }
  }

  // Optionally add disabled Toolbar Bitmap
  hbmp = NULL;
  if (lstrlen(tchToolbarBitmapDisabled))
  {
    if (!SearchPath(NULL,tchToolbarBitmapDisabled,NULL,COUNTOF(szTmp),szTmp,NULL))
      lstrcpy(szTmp,tchToolbarBitmapDisabled);
    if (hbmp = LoadImage(NULL,szTmp,IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION|LR_LOADFROMFILE))
    {
      hbmp = ScaleToolbarBitmap(hbmp,cxImage,cyImage);
      himl = ImageList_Create(cxImage,cyImage,ILC_COLOR32|ILC_MASK,0,0);
      ImageList_AddMasked(himl,hbmp,CLR_DEFAULT);
      DeleteObject(hbmp);
      SendMessage(hwndToolbar,TB_SETDISABLEDIMAGELIST,0,(LPARAM)himl);
      bExternalBitmap = TRUE;
    }
  }

  if (!bExternalBitmap) {
    BOOL fProcessed = FALSE;
    if (flagToolbarLook == 1)
      fProcessed = BitmapAlphaBlend(hbmpCopy,GetSysColor(COLOR_3DFACE),0x60);
    else if (flagToolbarLook == 2 || (!IsXP() && flagToolbarLook == 0))
      fProcessed = BitmapGrayScale(hbmpCopy);
    if (fProcessed && !IsXP())
      BitmapMergeAlpha(hbmpCopy,GetSysColor(COLOR_3DFACE));
    if (fProcessed) {
      himl = ImageList_Create(cxImage,cyImage,ILC_COLOR32|ILC_MASK,0,0);
      ImageList_AddMasked(himl,hbmpCopy,CLR_DEFAULT);
      SendMessage(hwndToolbar,TB_SETDISABLEDIMAGELIST,0,(LPARAM)himl);
    }
  }
  if (hbmpCopy)
    DeleteObject(hbmpCopy);

  // Load toolbar labels
  pIniSection = LocalAlloc(LPTR,sizeof(WCHAR)*32*1024);
  cchIniSection = (int)LocalSize(pIniSection)/sizeof(WCHAR);
  LoadIniSection(L"Toolbar Labels",pIniSection,cchIniSection);
  n = 1;
  for (i = 0; i < COUNTOF(tbbMainWnd); i++) {

    if (tbbMainWnd[i].fsStyle == TBSTYLE_SEP)
      continue;

    wsprintf(tchIndex,L"%02i",n++);

    if (IniSectionGetString(pIniSection,tchIndex,L"",tchDesc,COUNTOF(tchDesc))) {
      tbbMainWnd[i].iString = SendMessage(hwndToolbar,TB_ADDSTRING,0,(LPARAM)tchDesc);
      tbbMainWnd[i].fsStyle |= BTNS_AUTOSIZE | BTNS_SHOWTEXT;
    }

    else
      tbbMainWnd[i].fsStyle &= ~(BTNS_AUTOSIZE | BTNS_SHOWTEXT);
  }
  LocalFree(pIniSection);

  SendMessage(hwndToolbar,TB_SETEXTENDEDSTYLE,0,
    SendMessage(hwndToolbar,TB_GETEXTENDEDSTYLE,0,0) | TBSTYLE_EX_MIXEDBUTTONS);

  SendMessage(hwndToolbar,TB_ADDBUTTONS,NUMINITIALTOOLS,(LPARAM)tbbMainWnd);
  if (Toolbar_SetButtons(hwndToolbar,IDT_FILE_NEW,tchToolbarButtons,tbbMainWnd,COUNTOF(tbbMainWnd)) == 0)
    SendMessage(hwndToolbar,TB_ADDBUTTONS,NUMINITIALTOOLS,(LPARAM)tbbMainWnd);
  SendMessage(hwndToolbar,TB_GETITEMRECT,0,(LPARAM)&rc);
  //SendMessage(hwndToolbar,TB_SETINDENT,2,0);

  if (bShowStatusbar)
    dwStatusbarStyle |= WS_VISIBLE;

  hwndStatus = CreateStatusWindow(dwStatusbarStyle,NULL,hwnd,IDC_STATUSBAR);

  // Create ReBar and add Toolbar
  hwndReBar = CreateWindowEx(WS_EX_TOOLWINDOW,REBARCLASSNAME,NULL,dwReBarStyle,
                             0,0,0,0,hwnd,(HMENU)IDC_REBAR,hInstance,NULL);

  rbi.cbSize = sizeof(REBARINFO);
  rbi.fMask  = 0;
  rbi.himl   = (HIMAGELIST)NULL;
  SendMessage(hwndReBar,RB_SETBARINFO,0,(LPARAM)&rbi);

  rbBand.cbSize  = sizeof(REBARBANDINFO);
  rbBand.fMask   = /*RBBIM_COLORS | RBBIM_TEXT | RBBIM_BACKGROUND | */
                   RBBIM_STYLE | RBBIM_CHILD | RBBIM_CHILDSIZE /*| RBBIM_SIZE*/;
  rbBand.fStyle  = /*RBBS_CHILDEDGE |*//* RBBS_BREAK |*/ RBBS_FIXEDSIZE /*| RBBS_GRIPPERALWAYS*/;
  if (bIsAppThemed)
    rbBand.fStyle |= RBBS_CHILDEDGE;
  rbBand.hbmBack = NULL;
  rbBand.lpText     = L"Toolbar";
  rbBand.hwndChild  = hwndToolbar;
  rbBand.cxMinChild = (rc.right - rc.left) * COUNTOF(tbbMainWnd);
  rbBand.cyMinChild = (rc.bottom - rc.top) + 2 * rc.top;
  rbBand.cx         = 0;
  SendMessage(hwndReBar,RB_INSERTBAND,(WPARAM)-1,(LPARAM)&rbBand);

  SetWindowPos(hwndReBar,NULL,0,0,0,0,SWP_NOZORDER);
  GetWindowRect(hwndReBar,&rc);
  cyReBar = rc.bottom - rc.top;

  // Drawn dark in dark mode
  DarkMode_SubclassBars(hwndStatus,hwndReBar);

  cyReBarFrame = bIsAppThemed ? 0 : 2;
}


//=============================================================================
//
//  MsgThemeChanged() - Handle WM_THEMECHANGED
//
//
void MsgThemeChanged(HWND hwnd,WPARAM wParam,LPARAM lParam)
{
  int i;

  // reinitialize edit frame
  UpdateEditFrame();
  for (i = 0; i < Doc_GetCount(); i++)
    UpdateEditBorder(Doc_Get(i)->hwndEdit);

  // recreate toolbar and statusbar
  RecreateBars(hwnd);
}


//=============================================================================
//
//  RecreateBars() - Rebuild toolbar, rebar and statusbar, e.g. for a new
//  theme or icon size; keeps the button order, button states and layout
//
//
void RecreateBars(HWND hwnd)
{
  RECT rc;
  HIMAGELIST himl[3];
  int i;
  HINSTANCE hInstance = (HINSTANCE)(INT_PTR)GetWindowLongPtr(hwnd,GWLP_HINSTANCE);

  Toolbar_GetButtons(hwndToolbar,IDT_FILE_NEW,tchToolbarButtons,COUNTOF(tchToolbarButtons));

  // the toolbar does not free its image lists
  himl[0] = (HIMAGELIST)SendMessage(hwndToolbar,TB_GETIMAGELIST,0,0);
  himl[1] = (HIMAGELIST)SendMessage(hwndToolbar,TB_GETHOTIMAGELIST,0,0);
  himl[2] = (HIMAGELIST)SendMessage(hwndToolbar,TB_GETDISABLEDIMAGELIST,0,0);

  DestroyWindow(hwndToolbar);
  DestroyWindow(hwndReBar);
  DestroyWindow(hwndStatus);
  for (i = 0; i < COUNTOF(himl); i++)
    if (himl[i])
      ImageList_Destroy(himl[i]);

  CreateBars(hwnd,hInstance);
  UpdateToolbar();

  GetClientRect(hwnd,&rc);
  SendMessage(hwnd,WM_SIZE,SIZE_RESTORED,MAKELONG(rc.right,rc.bottom));
  UpdateStatusbar();
}


//=============================================================================
//
//  GetToolbarIconSize() - Toolbar icon width in pixels for the setting:
//  Automatic follows the system DPI exactly, 16 pixels at 96 DPI
//
//
int GetToolbarIconSize()
{
  HDC hdc;
  int dpi;

  if (iToolbarIconSize)
    return iToolbarIconSize;

  hdc = GetDC(NULL);
  dpi = GetDeviceCaps(hdc,LOGPIXELSY);
  ReleaseDC(NULL,hdc);
  return (dpi > 96) ? MulDiv(16,dpi,96) : 16;
}


//=============================================================================
//
//  ScaleToolbarBitmap() - Scale a toolbar bitmap strip to images of cx by cy;
//  returns the bitmap to use and frees the old one if it was replaced
//
//
HBITMAP ScaleToolbarBitmap(HBITMAP hbmp,int cx,int cy)
{
  BITMAP bmp;
  HBITMAP hbmpNew;

  if (!GetObject(hbmp,sizeof(BITMAP),&bmp) ||
      (bmp.bmWidth/NUMTOOLBITMAPS == cx && bmp.bmHeight == cy))
    return hbmp;

  hbmpNew = BitmapScaleStrip(hbmp,NUMTOOLBITMAPS,cx,cy);
  if (!hbmpNew)
    return hbmp;
  DeleteObject(hbmp);
  return hbmpNew;
}


//=============================================================================
//
//  MsgSize() - Handles WM_SIZE
//
//
void MsgSize(HWND hwnd,WPARAM wParam,LPARAM lParam)
{

  RECT rc;
  int i,x,y,cx,cy;
  HDWP hdwp;

  // Statusbar
  int aWidth[7];

  if (wParam == SIZE_MINIMIZED)
    return;

  x = 0;
  y = 0;

  cx = LOWORD(lParam);
  cy = HIWORD(lParam);

  if (bShowToolbar)
  {
/*  SendMessage(hwndToolbar,WM_SIZE,0,0);
    GetWindowRect(hwndToolbar,&rc);
    y = (rc.bottom - rc.top);
    cy -= (rc.bottom - rc.top);*/

    //SendMessage(hwndToolbar,TB_GETITEMRECT,0,(LPARAM)&rc);
    SetWindowPos(hwndReBar,NULL,0,0,LOWORD(lParam),cyReBar,SWP_NOZORDER);
    // the ReBar automatically sets the correct height
    // calling SetWindowPos() with the height of one toolbar button
    // causes the control not to temporarily use the whole client area
    // and prevents flickering

    //GetWindowRect(hwndReBar,&rc);
    y = cyReBar + cyReBarFrame;    // define
    cy -= cyReBar + cyReBarFrame;  // border
  }

  if (bShowStatusbar)
  {
    SendMessage(hwndStatus,WM_SIZE,0,0);
    GetWindowRect(hwndStatus,&rc);
    cy -= (rc.bottom - rc.top);
  }

  // Tab strip
  i = TabBar_GetHeight();
  SetWindowPos(hwndTabBar,NULL,x,y,cx,i,SWP_NOZORDER|SWP_NOACTIVATE);
  y += i;
  cy -= i;

  // Find All results, between the editor and the statusbar
  if (FindAll_IsShown()) {
    i = FindAll_GetLayoutHeight(cy);
    SetWindowPos(hwndFindAll,NULL,x,y+cy-i,cx,i,SWP_NOZORDER|SWP_NOACTIVATE);
    cy -= i;
  }

  SetRect(&rcEdit,x+cxEditFrame,y+cyEditFrame,
          x+cx-cxEditFrame,y+cy-cyEditFrame);

  // The Markdown preview takes its part of the editor area
  Preview_Layout(&rcEdit);

  hdwp = BeginDeferWindowPos(2);

  DeferWindowPos(hdwp,hwndEditFrame,NULL,x,y,cx,cy,
                 SWP_NOZORDER | SWP_NOACTIVATE);

  // The other editors are resized when their tab is activated
  DeferWindowPos(hdwp,hwndEdit,NULL,rcEdit.left,rcEdit.top,
                 rcEdit.right-rcEdit.left,rcEdit.bottom-rcEdit.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);

  EndDeferWindowPos(hdwp);

  // Statusbar width
  aWidth[0] = max(120,min(cx/3,StatusCalcPaneWidth(hwndStatus,L"Ln 9'999'999 : 9'999'999   Col 9'999'999 : 999   Sel 9'999'999")));
  aWidth[1] = aWidth[0] + StatusCalcPaneWidth(hwndStatus,L"9'999'999 Bytes");
  aWidth[2] = aWidth[1] + StatusCalcPaneWidth(hwndStatus,L"Unicode BE BOM");
  aWidth[3] = aWidth[2] + StatusCalcPaneWidth(hwndStatus,L"CR+LF");
  aWidth[4] = aWidth[3] + StatusCalcPaneWidth(hwndStatus,L"OVR");
  aWidth[5] = aWidth[4] + StatusCalcPaneWidth(hwndStatus,L"Zoom +20");
  aWidth[6] = -1;

  SendMessage(hwndStatus,SB_SETPARTS,COUNTOF(aWidth),(LPARAM)aWidth);

  //UpdateStatusbar();

}


//=============================================================================
//
//  FindsInOtherTabs() - Find Next and Find Previous are useful in an empty tab
//
static BOOL FindsInOtherTabs()
{
  return(efrData.bAllTabs && Doc_GetCount() > 1);
}


//=============================================================================
//
//  Registry-based replacement of Windows Notepad: Windows starts the program
//  named as "Debugger" of notepad.exe, followed by the command line Notepad
//  was to get. /z skips the first argument of that, the path of notepad.exe.
//
//
static const WCHAR wchNotepadIFEO[] =
  L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\notepad.exe";

static void GetNotepadReplacementCmd(LPWSTR lpCmd,int cchCmd)
{
  WCHAR tchModule[MAX_PATH];
  GetModuleFileName(NULL,tchModule,COUNTOF(tchModule));
  wnsprintf(lpCmd,cchCmd,L"\"%s\" /z",tchModule);
}

// TRUE if Windows Notepad is replaced by this program file
static BOOL IsNotepadReplaced()
{
  WCHAR tchCmd[MAX_PATH+16];
  WCHAR tchValue[MAX_PATH+64] = L"";
  DWORD cb = sizeof(tchValue) - sizeof(WCHAR);
  DWORD dwType = 0;
  HKEY  hKey;
  LONG  lr;

  if (RegOpenKeyEx(HKEY_LOCAL_MACHINE,wchNotepadIFEO,0,KEY_QUERY_VALUE,&hKey) != ERROR_SUCCESS)
    return FALSE;
  lr = RegQueryValueEx(hKey,L"Debugger",NULL,&dwType,(LPBYTE)tchValue,&cb);
  RegCloseKey(hKey);
  if (lr != ERROR_SUCCESS || dwType != REG_SZ)
    return FALSE;

  GetNotepadReplacementCmd(tchCmd,COUNTOF(tchCmd));
  return (lstrcmpi(tchValue,tchCmd) == 0);
}

// Only an administrator can write the value, so this is left to reg.exe,
// started with a request for elevation. FALSE if the user did not allow it.
static BOOL SetNotepadReplacement(BOOL bSet)
{
  WCHAR tchReg[MAX_PATH];
  WCHAR tchCmd[MAX_PATH+16];
  WCHAR tchParam[2*MAX_PATH+256];
  SHELLEXECUTEINFO sei;

  GetSystemDirectory(tchReg,COUNTOF(tchReg));
  PathAppend(tchReg,L"reg.exe");

  if (bSet) {
    WCHAR tchModule[MAX_PATH];
    GetModuleFileName(NULL,tchModule,COUNTOF(tchModule));
    GetNotepadReplacementCmd(tchCmd,COUNTOF(tchCmd));
    wnsprintf(tchParam,COUNTOF(tchParam),
      L"add \"HKLM\\%s\" /v Debugger /t REG_SZ /d \"\\\"%s\\\" /z\" /f",wchNotepadIFEO,tchModule);
  }
  else
    wnsprintf(tchParam,COUNTOF(tchParam),
      L"delete \"HKLM\\%s\" /v Debugger /f",wchNotepadIFEO);

  ZeroMemory(&sei,sizeof(SHELLEXECUTEINFO));
  sei.cbSize = sizeof(SHELLEXECUTEINFO);
  sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
  sei.hwnd = hwndMain;
  sei.lpVerb = L"runas";
  sei.lpFile = tchReg;
  sei.lpParameters = tchParam;
  sei.nShow = SW_HIDE;

  if (!ShellExecuteEx(&sei))
    return FALSE;
  if (sei.hProcess) {
    WaitForSingleObject(sei.hProcess,15000);
    CloseHandle(sei.hProcess);
  }
  return TRUE;
}


//=============================================================================
//
//  Commands that change the source text. While the rendered Markdown has the
//  focus, or the source isn't shown at all, they are disabled: in the menus,
//  on the toolbar and as shortcuts. Copy and Select All work on the preview.
//
static const int aSourceEditCmds[] = {
  IDM_EDIT_UNDO,IDM_EDIT_REDO,IDM_EDIT_CUT,IDM_EDIT_PASTE,IDM_EDIT_SWAP,IDM_EDIT_CLEAR,
  IDM_EDIT_MOVELINEUP,IDM_EDIT_MOVELINEDOWN,IDM_EDIT_DUPLICATELINE,IDM_EDIT_CUTLINE,
  IDM_EDIT_REPLACE,IDM_EDIT_REPLACENEXT,
  IDT_EDIT_UNDO,IDT_EDIT_REDO,IDT_EDIT_CUT,IDT_EDIT_PASTE,IDT_EDIT_REPLACE,IDT_EDIT_CLEAR,
  CMD_CTRLENTER,CMD_CTRLBACK,CMD_CTRLDEL,CMD_TIMESTAMPS,CMD_STRINGIFY,CMD_STRINGIFY2,
  CMD_EMBRACE,CMD_EMBRACE2,CMD_EMBRACE3,CMD_EMBRACE4,CMD_INCREASENUM,CMD_DECREASENUM
};

static BOOL IsSourceEditCmd(int iCmd)
{
  int i;
  // Delete line ... Hex to char: the line, block, insert and conversion commands
  if (iCmd >= IDM_EDIT_DELETELINE && iCmd <= IDM_EDIT_HEX2CHAR)
    return(TRUE);
  for (i = 0; i < COUNTOF(aSourceEditCmds); i++)
    if (aSourceEditCmds[i] == iCmd)
      return(TRUE);
  return(FALSE);
}

BOOL IsSourceLocked()
{
  return(Preview_HasFocus() ||
         (Preview_IsAvailable(pCurDoc) && pCurDoc->iPreviewMode == PREVIEW_RENDERED));
}


//=============================================================================
//
//  MsgInitMenu() - Handles WM_INITMENU
//
//
void MsgInitMenu(HWND hwnd,WPARAM wParam,LPARAM lParam)
{

  int i,i2;
  HMENU hmenu = (HMENU)wParam;

  i = Doc_GetIndex(pCurDoc);
  EnableCmd(hmenu,IDM_FILE_MOVETABLEFT,i > 0);
  EnableCmd(hmenu,IDM_FILE_MOVETABRIGHT,i != -1 && i < Doc_GetCount() - 1);

  i = lstrlen(pCurDoc->szCurFile);
  EnableCmd(hmenu,IDM_FILE_REVERT,i);
  EnableCmd(hmenu,IDM_FILE_LAUNCH,i);
  EnableCmd(hmenu,IDM_FILE_PROPERTIES,i);
  EnableCmd(hmenu,IDM_FILE_CREATELINK,i);
  EnableCmd(hmenu,IDM_FILE_ADDTOFAV,i);

  EnableCmd(hmenu,IDM_FILE_READONLY,i);
  CheckCmd(hmenu,IDM_FILE_READONLY,pCurDoc->bReadOnly);

  //EnableCmd(hmenu,IDM_ENCODING_UNICODEREV,!bReadOnly);
  //EnableCmd(hmenu,IDM_ENCODING_UNICODE,!bReadOnly);
  //EnableCmd(hmenu,IDM_ENCODING_UTF8SIGN,!bReadOnly);
  //EnableCmd(hmenu,IDM_ENCODING_UTF8,!bReadOnly);
  //EnableCmd(hmenu,IDM_ENCODING_ANSI,!bReadOnly);
  //EnableCmd(hmenu,IDM_LINEENDINGS_CRLF,!bReadOnly);
  //EnableCmd(hmenu,IDM_LINEENDINGS_LF,!bReadOnly);
  //EnableCmd(hmenu,IDM_LINEENDINGS_CR,!bReadOnly);

  EnableCmd(hmenu,IDM_ENCODING_RECODE,i);

  if (mEncoding[pCurDoc->iEncoding].uFlags & NCP_UNICODE_REVERSE)
    i = IDM_ENCODING_UNICODEREV;
  else if (mEncoding[pCurDoc->iEncoding].uFlags & NCP_UNICODE)
    i = IDM_ENCODING_UNICODE;
  else if (mEncoding[pCurDoc->iEncoding].uFlags & NCP_UTF8_SIGN)
    i = IDM_ENCODING_UTF8SIGN;
  else if (mEncoding[pCurDoc->iEncoding].uFlags & NCP_UTF8)
    i = IDM_ENCODING_UTF8;
  else if (mEncoding[pCurDoc->iEncoding].uFlags & NCP_DEFAULT)
    i = IDM_ENCODING_ANSI;
  else
    i = -1;
  CheckMenuRadioItem(hmenu,IDM_ENCODING_ANSI,IDM_ENCODING_UTF8SIGN,i,MF_BYCOMMAND);

  if (pCurDoc->iEOLMode == SC_EOL_CRLF)
    i = IDM_LINEENDINGS_CRLF;
  else if (pCurDoc->iEOLMode == SC_EOL_LF)
    i = IDM_LINEENDINGS_LF;
  else
    i = IDM_LINEENDINGS_CR;
  CheckMenuRadioItem(hmenu,IDM_LINEENDINGS_CRLF,IDM_LINEENDINGS_CR,i,MF_BYCOMMAND);

  EnableCmd(hmenu,IDM_FILE_RECENT,(MRU_Enum(pFileMRU,0,NULL,0) > 0));

  EnableCmd(hmenu,IDM_EDIT_UNDO,SendMessage(hwndEdit,SCI_CANUNDO,0,0) /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_REDO,SendMessage(hwndEdit,SCI_CANREDO,0,0) /*&& !bReadOnly*/);

  i  = (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0) - (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);
  i2 = (int)SendMessage(hwndEdit,SCI_CANPASTE,0,0);

  EnableCmd(hmenu,IDM_EDIT_CUT,i /*&& !bReadOnly*/);
  // The rendered Markdown has the focus: Copy copies what is selected there
  EnableCmd(hmenu,IDM_EDIT_COPY,(Preview_HasFocus() ? Preview_CanCopy() : i) /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_COPYALL,SendMessage(hwndEdit,SCI_GETLENGTH,0,0) /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_COPYADD,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_PASTE,i2 /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_SWAP,i || i2 /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_CLEAR,i /*&& !bReadOnly*/);

  OpenClipboard(hwnd);
  EnableCmd(hmenu,IDM_EDIT_CLEARCLIPBOARD,CountClipboardFormats());
  CloseClipboard();

  //EnableCmd(hmenu,IDM_EDIT_MOVELINEUP,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_MOVELINEDOWN,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_DUPLICATELINE,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_CUTLINE,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_COPYLINE,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_DELETELINE,!bReadOnly);

  //EnableCmd(hmenu,IDM_EDIT_INDENT,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_UNINDENT,!bReadOnly);

  //EnableCmd(hmenu,IDM_EDIT_PADWITHSPACES,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_STRIP1STCHAR,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_STRIPLASTCHAR,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_TRIMLINES,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_MERGEBLANKLINES,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_REMOVEBLANKLINES,!bReadOnly);

  EnableCmd(hmenu,IDM_EDIT_SORTLINES,
    SendMessage(hwndEdit,SCI_LINEFROMPOSITION,(WPARAM)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0),0) -
    SendMessage(hwndEdit,SCI_LINEFROMPOSITION,(WPARAM)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0),0) >= 1);

  EnableCmd(hmenu,IDM_EDIT_COLUMNWRAP,i /*&& IsWindowsNT()*/);
  EnableCmd(hmenu,IDM_EDIT_SPLITLINES,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_JOINLINES,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_JOINLINESEX,i /*&& !bReadOnly*/);

  EnableCmd(hmenu,IDM_EDIT_CONVERTUPPERCASE,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_CONVERTLOWERCASE,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_INVERTCASE,i /*&& !bReadOnly*/ /*&& IsWindowsNT()*/);
  EnableCmd(hmenu,IDM_EDIT_TITLECASE,i /*&& !bReadOnly*/ /*&& IsWindowsNT()*/);
  EnableCmd(hmenu,IDM_EDIT_SENTENCECASE,i /*&& !bReadOnly*/ /*&& IsWindowsNT()*/);

  EnableCmd(hmenu,IDM_EDIT_CONVERTTABS,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_CONVERTSPACES,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_CONVERTTABS2,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_CONVERTSPACES2,i /*&& !bReadOnly*/);

  EnableCmd(hmenu,IDM_EDIT_URLENCODE,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_URLDECODE,i /*&& !bReadOnly*/);

  EnableCmd(hmenu,IDM_EDIT_ESCAPECCHARS,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_UNESCAPECCHARS,i /*&& !bReadOnly*/);

  EnableCmd(hmenu,IDM_EDIT_CHAR2HEX,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_HEX2CHAR,i /*&& !bReadOnly*/);

  //EnableCmd(hmenu,IDM_EDIT_INCREASENUM,i /*&& !bReadOnly*/);
  //EnableCmd(hmenu,IDM_EDIT_DECREASENUM,i /*&& !bReadOnly*/);

  EnableCmd(hmenu,IDM_VIEW_SHOWEXCERPT,i);

  i = (int)SendMessage(hwndEdit,SCI_GETLEXER,0,0);
  EnableCmd(hmenu,IDM_EDIT_LINECOMMENT,
    !(i == SCLEX_NULL || i == SCLEX_CSS || i == SCLEX_DIFF));
  EnableCmd(hmenu,IDM_EDIT_STREAMCOMMENT,
    !(i == SCLEX_NULL || i == SCLEX_VBSCRIPT || i == SCLEX_MAKEFILE || i == SCLEX_VB || i == SCLEX_ASM ||
      i == SCLEX_SQL || i == SCLEX_PERL || i == SCLEX_PYTHON || i == SCLEX_PROPERTIES ||i == SCLEX_CONF ||
      i == SCLEX_POWERSHELL || i == SCLEX_BATCH || i == SCLEX_DIFF));

  EnableCmd(hmenu,IDM_EDIT_INSERT_ENCODING,*mEncoding[pCurDoc->iEncoding].pszParseNames);

  //EnableCmd(hmenu,IDM_EDIT_INSERT_SHORTDATE,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_INSERT_LONGDATE,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_INSERT_FILENAME,!bReadOnly);
  //EnableCmd(hmenu,IDM_EDIT_INSERT_PATHNAME,!bReadOnly);

  i = (int)SendMessage(hwndEdit,SCI_GETLENGTH,0,0);
  EnableCmd(hmenu,IDM_EDIT_FIND,i || FindsInOtherTabs());
  EnableCmd(hmenu,IDM_EDIT_SAVEFIND,i);
  EnableCmd(hmenu,IDM_EDIT_FINDNEXT,i || FindsInOtherTabs());
  EnableCmd(hmenu,IDM_EDIT_FINDPREV,(i || FindsInOtherTabs()) && lstrlenA(efrData.szFind));
  EnableCmd(hmenu,IDM_EDIT_REPLACE,i /*&& !bReadOnly*/);
  EnableCmd(hmenu,IDM_EDIT_REPLACENEXT,i);
  EnableCmd(hmenu,IDM_EDIT_SELTONEXT,i && lstrlenA(efrData.szFind));
  EnableCmd(hmenu,IDM_EDIT_SELTOPREV,i && lstrlenA(efrData.szFind));
  EnableCmd(hmenu,IDM_EDIT_FINDMATCHINGBRACE,i);
  EnableCmd(hmenu,IDM_EDIT_SELTOMATCHINGBRACE,i);

  CheckCmd(hmenu,IDM_VIEW_USE2NDDEFAULT,Style_GetUse2ndDefault(hwndEdit));

  CheckCmd(hmenu,IDM_VIEW_WORDWRAP,pCurDoc->fWordWrap);
  CheckCmd(hmenu,IDM_VIEW_LONGLINEMARKER,bMarkLongLines);
  CheckCmd(hmenu,IDM_VIEW_TABSASSPACES,pCurDoc->bTabsAsSpaces);
  CheckCmd(hmenu,IDM_VIEW_SHOWINDENTGUIDES,bShowIndentGuides);
  CheckCmd(hmenu,IDM_VIEW_AUTOINDENTTEXT,bAutoIndent);
  CheckCmd(hmenu,IDM_VIEW_LINENUMBERS,bShowLineNumbers);
  CheckCmd(hmenu,IDM_VIEW_MARGIN,bShowSelectionMargin);
  CheckCmd(hmenu,IDM_VIEW_SHOWWHITESPACE,bViewWhiteSpace);
  CheckCmd(hmenu,IDM_VIEW_SHOWEOLS,bViewEOLs);
  CheckCmd(hmenu,IDM_VIEW_WORDWRAPSYMBOLS,bShowWordWrapSymbols);
  CheckCmd(hmenu,IDM_VIEW_MATCHBRACES,bMatchBraces);
  CheckCmd(hmenu,IDM_VIEW_TOOLBAR,bShowToolbar);
  EnableCmd(hmenu,IDM_VIEW_CUSTOMIZETB,bShowToolbar);
  CheckCmd(hmenu,IDM_VIEW_STATUSBAR,bShowStatusbar);
  if (iToolbarIconSize == 16)
    i = IDM_VIEW_TBICONS_SMALL;
  else if (iToolbarIconSize == 24)
    i = IDM_VIEW_TBICONS_MEDIUM;
  else if (iToolbarIconSize == 32)
    i = IDM_VIEW_TBICONS_LARGE;
  else if (iToolbarIconSize == 42)
    i = IDM_VIEW_TBICONS_XLARGE;
  else
    i = IDM_VIEW_TBICONS_AUTO;
  CheckMenuRadioItem(hmenu,IDM_VIEW_TBICONS_AUTO,IDM_VIEW_TBICONS_XLARGE,i,MF_BYCOMMAND);
  CheckMenuRadioItem(hmenu,IDM_VIEW_COLORMODE_LIGHT,IDM_VIEW_COLORMODE_SYSTEM,
    IDM_VIEW_COLORMODE_LIGHT + iColorMode,MF_BYCOMMAND);
  Preview_InitMenu(hmenu);

  i = (int)SendMessage(hwndEdit,SCI_GETLEXER,0,0);
  //EnableCmd(hmenu,IDM_VIEW_AUTOCLOSETAGS,(i == SCLEX_HTML || i == SCLEX_XML));
  CheckCmd(hmenu,IDM_VIEW_AUTOCLOSETAGS,bAutoCloseTags /*&& (i == SCLEX_HTML || i == SCLEX_XML)*/);
  CheckCmd(hmenu,IDM_VIEW_HILITECURRENTLINE,bHiliteCurrentLine);

  i = IniGetInt(L"Settings2",L"ReuseWindow",1);
  CheckCmd(hmenu,IDM_VIEW_REUSEWINDOW,i);
  i = IniGetInt(L"Settings2",L"SingleFileInstance",0);
  CheckCmd(hmenu,IDM_VIEW_SINGLEFILEINSTANCE,i);
  bStickyWinPos = IniGetInt(L"Settings2",L"StickyWindowPosition",0);
  CheckCmd(hmenu,IDM_VIEW_STICKYWINPOS,bStickyWinPos);
  CheckCmd(hmenu,IDM_VIEW_ALWAYSONTOP,((bAlwaysOnTop || flagAlwaysOnTop == 2) && flagAlwaysOnTop != 1));
  CheckCmd(hmenu,IDM_VIEW_MINTOTRAY,bMinimizeToTray);
  CheckCmd(hmenu,IDM_VIEW_TRANSPARENT,bTransparentMode && bTransparentModeAvailable);
  EnableCmd(hmenu,IDM_VIEW_TRANSPARENT,bTransparentModeAvailable);

  CheckCmd(hmenu,IDM_VIEW_NOSAVERECENT,bSaveRecentFiles);
  CheckCmd(hmenu,IDM_VIEW_NOSAVEFINDREPL,bSaveFindReplace);
  CheckCmd(hmenu,IDM_VIEW_SAVEBEFORERUNNINGTOOLS,bSaveBeforeRunningTools);
  CheckCmd(hmenu,IDM_VIEW_RECENTTABORDER,bRecentTabOrder);
  CheckCmd(hmenu,IDM_VIEW_SAVESESSION,Session_IsActive());
  EnableCmd(hmenu,IDM_VIEW_SAVESESSION,Session_IsActive() || Session_IsOff());

  CheckCmd(hmenu,IDM_VIEW_CHANGENOTIFY,pCurDoc->iFileWatchingMode);

  if (lstrlen(pCurDoc->szTitleExcerpt))
    i = IDM_VIEW_SHOWEXCERPT;
  else if (iPathNameFormat == 0)
    i = IDM_VIEW_SHOWFILENAMEONLY;
  else if (iPathNameFormat == 1)
    i = IDM_VIEW_SHOWFILENAMEFIRST;
  else
    i = IDM_VIEW_SHOWFULLPATH;
  CheckMenuRadioItem(hmenu,IDM_VIEW_SHOWFILENAMEONLY,IDM_VIEW_SHOWEXCERPT,i,MF_BYCOMMAND);

  if (iEscFunction == 1)
    i = IDM_VIEW_ESCMINIMIZE;
  else if (iEscFunction == 2)
    i = IDM_VIEW_ESCEXIT;
  else
    i = IDM_VIEW_NOESCFUNC;
  CheckMenuRadioItem(hmenu,IDM_VIEW_NOESCFUNC,IDM_VIEW_ESCEXIT,i,MF_BYCOMMAND);

  i = lstrlen(szIniFile);
  CheckCmd(hmenu,IDM_VIEW_SAVESETTINGS,bSaveSettings && i);

  EnableCmd(hmenu,IDM_VIEW_REUSEWINDOW,i);
  EnableCmd(hmenu,IDM_VIEW_STICKYWINPOS,i);
  EnableCmd(hmenu,IDM_VIEW_SINGLEFILEINSTANCE,i);
  EnableCmd(hmenu,IDM_VIEW_NOSAVERECENT,i);
  EnableCmd(hmenu,IDM_VIEW_NOSAVEFINDREPL,i);
  // The same choice as "Don't display this message again" in the question
  CheckCmd(hmenu,IDM_VIEW_ASKFINDWRAP,
    !(IniGetInt(L"Suppressed Messages",L"MsgFindWrap1",0) == 1 &&
      IniGetInt(L"Suppressed Messages",L"MsgFindWrap2",0) == 1));
  EnableCmd(hmenu,IDM_VIEW_ASKFINDWRAP,i);
  CheckCmd(hmenu,IDM_VIEW_REPLACENOTEPAD,IsNotepadReplaced());
  EnableCmd(hmenu,IDM_VIEW_SAVESETTINGS,i);

  i = (lstrlen(szIniFile) > 0 || lstrlen(szIniFile2) > 0);
  EnableCmd(hmenu,IDM_VIEW_SAVESETTINGSNOW,i);

  // The rendered Markdown has the focus, or the source isn't shown
  if (IsSourceLocked()) {
    for (i = IDM_EDIT_UNDO; i <= IDM_EDIT_SELTOPREV; i++)
      if (IsSourceEditCmd(i))
        EnableCmd(hmenu,i,FALSE);
  }

}


//=============================================================================
//
//  MsgCommand() - Handles WM_COMMAND
//
//
LRESULT MsgCommand(HWND hwnd,WPARAM wParam,LPARAM lParam)
{

  // Nothing changes text the user can't see, see IsSourceEditCmd()
  if (IsSourceEditCmd(LOWORD(wParam)) && IsSourceLocked()) {
    MessageBeep(MB_OK);
    return(0);
  }

  switch(LOWORD(wParam))
  {

    case IDM_FILE_NEW:
      DocNew();
      break;


    case IDM_FILE_CLOSETAB:
      DocClose(pCurDoc);
      break;


    case IDM_FILE_MOVETABLEFT:
    case IDM_FILE_MOVETABRIGHT:
      Doc_Move(pCurDoc,Doc_GetIndex(pCurDoc) + (LOWORD(wParam) == IDM_FILE_MOVETABLEFT ? -1 : 1));
      break;


    case IDM_FILE_OPEN:
      OpenFilesDlg(hwndMain,NULL);
      break;


    case IDM_FILE_REVERT:
      {
        if (lstrlen(pCurDoc->szCurFile)) {

          WCHAR tchCurFile2[MAX_PATH];

          int iCurPos     = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
          int iAnchorPos  = (int)SendMessage(hwndEdit,SCI_GETANCHOR,0,0);
          int iVisTopLine = (int)SendMessage(hwndEdit,SCI_GETFIRSTVISIBLELINE,0,0);
          int iDocTopLine = (int)SendMessage(hwndEdit,SCI_DOCLINEFROMVISIBLE,(WPARAM)iVisTopLine,0);
          int iXOffset    = (int)SendMessage(hwndEdit,SCI_GETXOFFSET,0,0);

          if ((pCurDoc->bModified || pCurDoc->iEncoding != pCurDoc->iOriginalEncoding) && MsgBox(MBOKCANCEL,IDS_ASK_REVERT) != IDOK)
            return(0);

          lstrcpy(tchCurFile2,pCurDoc->szCurFile);

          iWeakSrcEncoding = pCurDoc->iEncoding;
          if (FileLoad(TRUE,FALSE,TRUE,FALSE,tchCurFile2))
          {
            if (SendMessage(hwndEdit,SCI_GETLENGTH,0,0) >= 4) {
              char tch[5] = "";
              SendMessage(hwndEdit,SCI_GETTEXT,5,(LPARAM)tch);
              if (lstrcmpiA(tch,".LOG") != 0) {
                int iNewTopLine;
                SendMessage(hwndEdit,SCI_SETSEL,iAnchorPos,iCurPos);
                SendMessage(hwndEdit,SCI_ENSUREVISIBLE,(WPARAM)iDocTopLine,0);
                iNewTopLine = (int)SendMessage(hwndEdit,SCI_GETFIRSTVISIBLELINE,0,0);
                SendMessage(hwndEdit,SCI_LINESCROLL,0,(LPARAM)iVisTopLine - iNewTopLine);
                SendMessage(hwndEdit,SCI_SETXOFFSET,(WPARAM)iXOffset,0);
              }
            }
          }
        }
      }
      break;


    case IDM_FILE_SAVE:
      FileSave(TRUE,FALSE,FALSE,FALSE);
      break;


    case IDM_FILE_SAVEAS:
      FileSave(TRUE,FALSE,TRUE,FALSE);
      break;


    case IDM_FILE_SAVECOPY:
      FileSave(TRUE,FALSE,TRUE,TRUE);
      break;


    case IDM_FILE_READONLY:
      //bReadOnly = (bReadOnly) ? FALSE : TRUE;
      //SendMessage(hwndEdit,SCI_SETREADONLY,bReadOnly,0);
      //UpdateToolbar();
      //UpdateStatusbar();
      if (lstrlen(pCurDoc->szCurFile))
      {
        DWORD dwFileAttributes = GetFileAttributes(pCurDoc->szCurFile);
        if (dwFileAttributes != INVALID_FILE_ATTRIBUTES) {
          if (pCurDoc->bReadOnly)
            dwFileAttributes = (dwFileAttributes & ~FILE_ATTRIBUTE_READONLY);
          else
            dwFileAttributes |= FILE_ATTRIBUTE_READONLY;
          if (!SetFileAttributes(pCurDoc->szCurFile,dwFileAttributes))
            MsgBox(MBWARN,IDS_READONLY_MODIFY,pCurDoc->szCurFile);
        }
        else
          MsgBox(MBWARN,IDS_READONLY_MODIFY,pCurDoc->szCurFile);

        dwFileAttributes = GetFileAttributes(pCurDoc->szCurFile);
        if (dwFileAttributes != INVALID_FILE_ATTRIBUTES)
          pCurDoc->bReadOnly = (dwFileAttributes & FILE_ATTRIBUTE_READONLY);

        UpdateWindowTitle();
      }
      break;


    case IDM_FILE_BROWSE:
      {
        SHELLEXECUTEINFO sei;
        WCHAR tchParam[MAX_PATH+4] = L"";
        WCHAR tchExeFile[MAX_PATH+4];
        WCHAR tchTemp[MAX_PATH+4];

        if (!IniGetString(L"Settings2",L"filebrowser.exe",L"",tchTemp,COUNTOF(tchTemp))) {
          if (!SearchPath(NULL,L"metapath.exe",NULL,COUNTOF(tchExeFile),tchExeFile,NULL)) {
            GetModuleFileName(NULL,tchExeFile,COUNTOF(tchExeFile));
            PathRemoveFileSpec(tchExeFile);
            PathAppend(tchExeFile,L"metapath.exe");
          }
        }

        else {
          ExtractFirstArgument(tchTemp,tchExeFile,tchParam);
          if (PathIsRelative(tchExeFile)) {
            if (!SearchPath(NULL,tchExeFile,NULL,COUNTOF(tchTemp),tchTemp,NULL)) {
              GetModuleFileName(NULL,tchTemp,COUNTOF(tchTemp));
              PathRemoveFileSpec(tchTemp);
              PathAppend(tchTemp,tchExeFile);
              lstrcpy(tchExeFile,tchTemp);
            }
          }
        }

        if (lstrlen(tchParam) && lstrlen(pCurDoc->szCurFile))
          StrCatBuff(tchParam,L" ",COUNTOF(tchParam));

        if (lstrlen(pCurDoc->szCurFile)) {
          lstrcpy(tchTemp,pCurDoc->szCurFile);
          PathQuoteSpaces(tchTemp);
          StrCatBuff(tchParam,tchTemp,COUNTOF(tchParam));
        }

        ZeroMemory(&sei,sizeof(SHELLEXECUTEINFO));

        sei.cbSize = sizeof(SHELLEXECUTEINFO);
        sei.fMask = SEE_MASK_FLAG_NO_UI | /*SEE_MASK_NOZONECHECKS*/0x00800000;
        sei.hwnd = hwnd;
        sei.lpVerb = NULL;
        sei.lpFile = tchExeFile;
        sei.lpParameters = tchParam;
        sei.lpDirectory = NULL;
        sei.nShow = SW_SHOWNORMAL;

        ShellExecuteEx(&sei);

        if ((INT_PTR)sei.hInstApp < 32)
          MsgBox(MBWARN,IDS_ERR_BROWSE);
      }
      break;


    case IDM_FILE_NEWWINDOW:
    case IDM_FILE_NEWWINDOW2:
      {
        SHELLEXECUTEINFO sei;
        WCHAR szModuleName[MAX_PATH];
        WCHAR szFileName[MAX_PATH];
        WCHAR szParameters[2*MAX_PATH+64];

        MONITORINFO mi;
        HMONITOR hMonitor;
        WINDOWPLACEMENT wndpl;
        int x,y,cx,cy,imax;
        WCHAR tch[64];

        if (bSaveBeforeRunningTools && !FileSave(FALSE,TRUE,FALSE,FALSE))
          break;

        GetModuleFileName(NULL,szModuleName,COUNTOF(szModuleName));

        wsprintf(tch,L"\"-appid=%s\"",g_wchAppUserModelID);
        lstrcpy(szParameters,tch);

        wsprintf(tch,L" \"-sysmru=%i\"",(flagUseSystemMRU == 2) ? 1 : 0);
        lstrcat(szParameters,tch);

        lstrcat(szParameters,L" -f");
        if (lstrlen(szIniFile)) {
          lstrcat(szParameters,L" \"");
          lstrcat(szParameters,szIniFile);
          lstrcat(szParameters,L"\"");
        }
        else
          lstrcat(szParameters,L"0");

        lstrcat(szParameters,L" -n");

        wndpl.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(hwnd,&wndpl);

        hMonitor = MonitorFromRect(&wndpl.rcNormalPosition,MONITOR_DEFAULTTONEAREST);
        mi.cbSize = sizeof(mi);
        GetMonitorInfo(hMonitor,&mi);

        // offset new window position +10/+10
        x = wndpl.rcNormalPosition.left + 10;
        y = wndpl.rcNormalPosition.top  + 10;
        cx = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
        cy = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;

        // check if window fits monitor
        if ((x + cx) > mi.rcWork.right || (y + cy) > mi.rcWork.bottom) {
          x = mi.rcMonitor.left;
          y = mi.rcMonitor.top;
        }

        imax = IsZoomed(hwnd);

        wsprintf(tch,L" -pos %i,%i,%i,%i,%i",x,y,cx,cy,imax);
        lstrcat(szParameters,tch);

        if (LOWORD(wParam) != IDM_FILE_NEWWINDOW2 && lstrlen(pCurDoc->szCurFile)) {
          lstrcpy(szFileName,pCurDoc->szCurFile);
          PathQuoteSpaces(szFileName);
          lstrcat(szParameters,L" ");
          lstrcat(szParameters,szFileName);
        }

        ZeroMemory(&sei,sizeof(SHELLEXECUTEINFO));

        sei.cbSize = sizeof(SHELLEXECUTEINFO);
        sei.fMask = /*SEE_MASK_NOZONECHECKS*/0x00800000;
        sei.hwnd = hwnd;
        sei.lpVerb = NULL;
        sei.lpFile = szModuleName;
        sei.lpParameters = szParameters;
        sei.lpDirectory = g_wchWorkingDirectory;
        sei.nShow = SW_SHOWNORMAL;

        ShellExecuteEx(&sei);
      }
      break;


    case IDM_FILE_LAUNCH:
      {
        SHELLEXECUTEINFO sei;
        WCHAR wchDirectory[MAX_PATH] = L"";

        if (!lstrlen(pCurDoc->szCurFile))
          break;

        if (bSaveBeforeRunningTools && !FileSave(FALSE,TRUE,FALSE,FALSE))
          break;

        if (lstrlen(pCurDoc->szCurFile)) {
          lstrcpy(wchDirectory,pCurDoc->szCurFile);
          PathRemoveFileSpec(wchDirectory);
        }

        ZeroMemory(&sei,sizeof(SHELLEXECUTEINFO));

        sei.cbSize = sizeof(SHELLEXECUTEINFO);
        sei.fMask = 0;
        sei.hwnd = hwnd;
        sei.lpVerb = NULL;
        sei.lpFile = pCurDoc->szCurFile;
        sei.lpParameters = NULL;
        sei.lpDirectory = wchDirectory;
        sei.nShow = SW_SHOWNORMAL;

        ShellExecuteEx(&sei);
      }
      break;


    case IDM_FILE_RUN:
      {
        WCHAR tchCmdLine[MAX_PATH+4];

        if (bSaveBeforeRunningTools && !FileSave(FALSE,TRUE,FALSE,FALSE))
          break;

        lstrcpy(tchCmdLine,pCurDoc->szCurFile);
        PathQuoteSpaces(tchCmdLine);

        RunDlg(hwnd,tchCmdLine);
      }
      break;


    case IDM_FILE_OPENWITH:
      if (bSaveBeforeRunningTools && !FileSave(FALSE,TRUE,FALSE,FALSE))
        break;
      OpenWithDlg(hwnd,pCurDoc->szCurFile);
      break;


    case IDM_FILE_PAGESETUP:
      EditPrintSetup(hwndEdit);
      break;

    case IDM_FILE_PRINT:
      {
        SHFILEINFO shfi;
        WCHAR *pszTitle;
        WCHAR tchUntitled[32];
        WCHAR tchPageFmt[32];

        if (lstrlen(pCurDoc->szCurFile)) {
          SHGetFileInfo2(pCurDoc->szCurFile,0,&shfi,sizeof(SHFILEINFO),SHGFI_DISPLAYNAME);
          pszTitle = shfi.szDisplayName;
        }
        else {
          GetString(IDS_UNTITLED,tchUntitled,COUNTOF(tchUntitled));
          pszTitle = tchUntitled;
        }

        GetString(IDS_PRINT_PAGENUM,tchPageFmt,COUNTOF(tchPageFmt));

        if (!EditPrint(hwndEdit,pszTitle,tchPageFmt))
          MsgBox(MBWARN,IDS_PRINT_ERROR,pszTitle);
      }
      break;


    case IDM_FILE_PROPERTIES:
      {
        SHELLEXECUTEINFO sei;

        if (lstrlen(pCurDoc->szCurFile) == 0)
          break;

        ZeroMemory(&sei,sizeof(SHELLEXECUTEINFO));

        sei.cbSize = sizeof(SHELLEXECUTEINFO);
        sei.fMask = SEE_MASK_INVOKEIDLIST;
        sei.hwnd = hwnd;
        sei.lpVerb = L"properties";
        sei.lpFile = pCurDoc->szCurFile;
        sei.nShow = SW_SHOWNORMAL;

        ShellExecuteEx(&sei);
      }
      break;

    case IDM_FILE_CREATELINK:
      {
        if (!lstrlen(pCurDoc->szCurFile))
          break;

        if (!PathCreateDeskLnk(pCurDoc->szCurFile))
          MsgBox(MBWARN,IDS_ERR_CREATELINK);
      }
      break;


    case IDM_FILE_OPENFAV:
      {
        WCHAR tchSelItem[MAX_PATH];

        if (FavoritesDlg(hwnd,tchSelItem))
        {
          if (PathIsLnkToDirectory(tchSelItem,NULL,0))
            PathGetLnkPath(tchSelItem,tchSelItem,COUNTOF(tchSelItem));

          if (PathIsDirectory(tchSelItem))
            OpenFilesDlg(hwndMain,tchSelItem);
          else
            FileLoad(FALSE,FALSE,FALSE,FALSE,tchSelItem);
          }
        }
      break;


    case IDM_FILE_ADDTOFAV:
      if (lstrlen(pCurDoc->szCurFile)) {
        SHFILEINFO shfi;
        SHGetFileInfo2(pCurDoc->szCurFile,0,&shfi,sizeof(SHFILEINFO),SHGFI_DISPLAYNAME);
        AddToFavDlg(hwnd,shfi.szDisplayName,pCurDoc->szCurFile);
      }
      break;


    case IDM_FILE_MANAGEFAV:
      {
        SHELLEXECUTEINFO sei;
        ZeroMemory(&sei,sizeof(SHELLEXECUTEINFO));

        sei.cbSize = sizeof(SHELLEXECUTEINFO);
        sei.fMask = 0;
        sei.hwnd = hwnd;
        sei.lpVerb = NULL;
        sei.lpFile = tchFavoritesDir;
        sei.lpParameters = NULL;
        sei.lpDirectory = NULL;
        sei.nShow = SW_SHOWNORMAL;

        // Run favorites directory
        ShellExecuteEx(&sei);
      }
      break;


    case IDM_FILE_RECENT:
      if (MRU_Enum(pFileMRU,0,NULL,0) > 0) {
        WCHAR tchFile[MAX_PATH];
        if (FileMRUDlg(hwnd,tchFile))
          FileLoad(FALSE,FALSE,FALSE,FALSE,tchFile);
      }
      break;


    case IDM_FILE_EXIT:
      SendMessage(hwnd,WM_CLOSE,0,0);
      break;


    case IDM_ENCODING_ANSI:
    case IDM_ENCODING_UNICODE:
    case IDM_ENCODING_UNICODEREV:
    case IDM_ENCODING_UTF8:
    case IDM_ENCODING_UTF8SIGN:
    case IDM_ENCODING_SELECT:
      {
        int iNewEncoding = pCurDoc->iEncoding;
        if (LOWORD(wParam) == IDM_ENCODING_SELECT && !SelectEncodingDlg(hwnd,&iNewEncoding))
          break;
        else {
          switch (LOWORD(wParam)) {
            case IDM_ENCODING_UNICODE:    iNewEncoding = CPI_UNICODEBOM; break;
            case IDM_ENCODING_UNICODEREV: iNewEncoding = CPI_UNICODEBEBOM; break;
            case IDM_ENCODING_UTF8:       iNewEncoding = CPI_UTF8; break;
            case IDM_ENCODING_UTF8SIGN:   iNewEncoding = CPI_UTF8SIGN; break;
            case IDM_ENCODING_ANSI:       iNewEncoding = CPI_DEFAULT; break;
          }
        }

        if (EditSetNewEncoding(hwndEdit,
          pCurDoc->iEncoding,iNewEncoding,
          (flagSetEncoding),lstrlen(pCurDoc->szCurFile) == 0)) {

          if (SendMessage(hwndEdit,SCI_GETLENGTH,0,0) == 0) {
            pCurDoc->iEncoding = iNewEncoding;
            pCurDoc->iOriginalEncoding = iNewEncoding;
          }
          else {
            if (pCurDoc->iEncoding == CPI_DEFAULT || iNewEncoding == CPI_DEFAULT)
              pCurDoc->iOriginalEncoding = -1;
            pCurDoc->iEncoding = iNewEncoding;
          }

          UpdateToolbar();
          UpdateStatusbar();

          UpdateWindowTitle();
        }
      }
      break;


    case IDM_ENCODING_RECODE:
      {
        if (lstrlen(pCurDoc->szCurFile)) {

          WCHAR tchCurFile2[MAX_PATH];

          int iNewEncoding = -1;
          if (pCurDoc->iEncoding != CPI_DEFAULT)
            iNewEncoding = pCurDoc->iEncoding;
          if (pCurDoc->iEncoding == CPI_UTF8SIGN)
            iNewEncoding = CPI_UTF8;
          if (pCurDoc->iEncoding == CPI_UNICODEBOM)
            iNewEncoding = CPI_UNICODE;
          if (pCurDoc->iEncoding == CPI_UNICODEBEBOM)
            iNewEncoding = CPI_UNICODEBE;

          if ((pCurDoc->bModified || pCurDoc->iEncoding != pCurDoc->iOriginalEncoding) && MsgBox(MBOKCANCEL,IDS_ASK_RECODE) != IDOK)
            return(0);

          if (RecodeDlg(hwnd,&iNewEncoding)) {

            lstrcpy(tchCurFile2,pCurDoc->szCurFile);
            iSrcEncoding = iNewEncoding;
            FileLoad(TRUE,FALSE,TRUE,FALSE,tchCurFile2);
          }
        }
      }
      break;


    case IDM_ENCODING_SETDEFAULT:
      SelectDefEncodingDlg(hwnd,&iDefaultEncoding);
      break;


    case IDM_LINEENDINGS_CRLF:
    case IDM_LINEENDINGS_LF:
    case IDM_LINEENDINGS_CR:
      {
        int iNewEOLMode = iLineEndings[LOWORD(wParam)-IDM_LINEENDINGS_CRLF];
        if (Doc_HasMixedEOLs(pCurDoc))
          pCurDoc->bEOLsChosen = TRUE;
        pCurDoc->iEOLMode = iNewEOLMode;
        SendMessage(hwndEdit,SCI_SETEOLMODE,pCurDoc->iEOLMode,0);
        SendMessage(hwndEdit,SCI_CONVERTEOLS,pCurDoc->iEOLMode,0);
        EditFixPositions(hwndEdit);
        UpdateToolbar();
        UpdateStatusbar();
        UpdateWindowTitle();
      }
      break;


    case IDM_LINEENDINGS_SETDEFAULT:
      SelectDefLineEndingDlg(hwnd,&iDefaultEOLMode);
      break;


    case IDM_EDIT_UNDO:
      SendMessage(hwndEdit,SCI_UNDO,0,0);
      break;


    case IDM_EDIT_REDO:
      SendMessage(hwndEdit,SCI_REDO,0,0);
      break;


    case IDM_EDIT_CUT:
      if (flagPasteBoard)
        bLastCopyFromMe = TRUE;
      SendMessage(hwndEdit,SCI_CUT,0,0);
      break;


    case IDM_EDIT_COPY:
      if (flagPasteBoard)
        bLastCopyFromMe = TRUE;
      if (Preview_HasFocus()) {
        Preview_Copy();
        break;
      }
      SendMessage(hwndEdit,SCI_COPY,0,0);
      UpdateToolbar();
      break;


    case IDM_EDIT_COPYALL:
      if (flagPasteBoard)
        bLastCopyFromMe = TRUE;
      SendMessage(hwndEdit,SCI_COPYRANGE,0,SendMessage(hwndEdit,SCI_GETLENGTH,0,0));
      UpdateToolbar();
      break;


    case IDM_EDIT_COPYADD:
      if (flagPasteBoard)
        bLastCopyFromMe = TRUE;
      EditCopyAppend(hwndEdit);
      UpdateToolbar();
      break;


    case IDM_EDIT_PASTE:
      SendMessage(hwndEdit,SCI_PASTE,0,0);
      break;


    case IDM_EDIT_SWAP:
      if (SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0) -
          SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0) == 0) {
        int iNewPos = -1;
        int iPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
        SendMessage(hwndEdit,SCI_PASTE,0,0);
        iNewPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
        SendMessage(hwndEdit,SCI_SETSEL,iPos,iNewPos);
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_CLEARCLIPBOARD,1),0);
      }
      else {
        int iPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
        int iAnchor = (int)SendMessage(hwndEdit,SCI_GETANCHOR,0,0);
        char *pClip = EditGetClipboardText(hwndEdit);
        if (flagPasteBoard)
          bLastCopyFromMe = TRUE;
        SendMessage(hwndEdit,SCI_BEGINUNDOACTION,0,0);
        SendMessage(hwndEdit,SCI_CUT,0,0);
        SendMessage(hwndEdit,SCI_REPLACESEL,(WPARAM)0,(LPARAM)pClip);
        if (iPos > iAnchor)
          SendMessage(hwndEdit,SCI_SETSEL,iAnchor,iAnchor + lstrlenA(pClip));
        else
          SendMessage(hwndEdit,SCI_SETSEL,iPos + lstrlenA(pClip),iPos);
        SendMessage(hwndEdit,SCI_ENDUNDOACTION,0,0);
        LocalFree(pClip);
      }
      break;


    case IDM_EDIT_CLEAR:
      SendMessage(hwndEdit,SCI_CLEAR,0,0);
      break;


    case IDM_EDIT_CLEARCLIPBOARD:
      if (OpenClipboard(hwnd)) {
        if (CountClipboardFormats() > 0) {
          EmptyClipboard();
          UpdateToolbar();
          UpdateStatusbar();
        }
        CloseClipboard();
      }
      break;


    case IDM_EDIT_SELECTALL:
      if (Preview_HasFocus()) {
        Preview_SelectAll();
        break;
      }
      SendMessage(hwndEdit,SCI_SELECTALL,0,0);
      //SendMessage(hwndEdit,SCI_SETSEL,0,(LPARAM)-1);
      break;


    case IDM_EDIT_SELECTWORD:
      {
        int iSel =
          (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0) -
          (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);

        int iPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);

        if (iSel == 0) {

          int iWordStart = (int)SendMessage(hwndEdit,SCI_WORDSTARTPOSITION,iPos,TRUE);
          int iWordEnd   = (int)SendMessage(hwndEdit,SCI_WORDENDPOSITION,iPos,TRUE);

          if (iWordStart == iWordEnd) // we are in whitespace salad...
          {
            iWordStart = (int)SendMessage(hwndEdit,SCI_WORDENDPOSITION,iPos,FALSE);
            iWordEnd   = (int)SendMessage(hwndEdit,SCI_WORDENDPOSITION,iWordStart,TRUE);
            if (iWordStart != iWordEnd) {
              //if (SCLEX_HTML == SendMessage(hwndEdit,SCI_GETLEXER,0,0) &&
              //    SCE_HPHP_VARIABLE == SendMessage(hwndEdit,SCI_GETSTYLEAT,(WPARAM)iWordStart,0) &&
              //    '$' == (char)SendMessage(hwndEdit,SCI_GETCHARAT,(WPARAM)iWordStart-1,0))
              //  iWordStart--;
              SendMessage(hwndEdit,SCI_SETSEL,iWordStart,iWordEnd);
            }
          }
          else {
            //if (SCLEX_HTML == SendMessage(hwndEdit,SCI_GETLEXER,0,0) &&
            //    SCE_HPHP_VARIABLE == SendMessage(hwndEdit,SCI_GETSTYLEAT,(WPARAM)iWordStart,0) &&
            //    '$' == (char)SendMessage(hwndEdit,SCI_GETCHARAT,(WPARAM)iWordStart-1,0))
            //  iWordStart--;
            SendMessage(hwndEdit,SCI_SETSEL,iWordStart,iWordEnd);
          }

          iSel =
            (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0) -
            (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);

          if (iSel == 0) {
            int iLine = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,iPos,0);
            int iLineStart = (int)SendMessage(hwndEdit,SCI_GETLINEINDENTPOSITION,iLine,0);
            int iLineEnd   = (int)SendMessage(hwndEdit,SCI_GETLINEENDPOSITION,iLine,0);
            SendMessage(hwndEdit,SCI_SETSEL,iLineStart,iLineEnd);
          }
        }
        else {
          int iLine = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,iPos,0);
          int iLineStart = (int)SendMessage(hwndEdit,SCI_GETLINEINDENTPOSITION,iLine,0);
          int iLineEnd   = (int)SendMessage(hwndEdit,SCI_GETLINEENDPOSITION,iLine,0);
          SendMessage(hwndEdit,SCI_SETSEL,iLineStart,iLineEnd);
        }
      }

      break;


    case IDM_EDIT_SELECTLINE:
      {
        int iSelStart  = (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);
        int iSelEnd    = (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0);
        int iLineStart = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,iSelStart,0);
        int iLineEnd   = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,iSelEnd,0);
        iSelStart = (int)SendMessage(hwndEdit,SCI_POSITIONFROMLINE,iLineStart,0);
        iSelEnd   = (int)SendMessage(hwndEdit,SCI_POSITIONFROMLINE,iLineEnd+1,0);
        SendMessage(hwndEdit,SCI_SETSEL,iSelStart,iSelEnd);
        SendMessage(hwndEdit,SCI_CHOOSECARETX,0,0);
      }
      break;


    case IDM_EDIT_MOVELINEUP:
      EditMoveUp(hwndEdit);
      break;


    case IDM_EDIT_MOVELINEDOWN:
      EditMoveDown(hwndEdit);
      break;


    case IDM_EDIT_DUPLICATELINE:
      SendMessage(hwndEdit,SCI_LINEDUPLICATE,0,0);
      break;


    case IDM_EDIT_CUTLINE:
      if (flagPasteBoard)
        bLastCopyFromMe = TRUE;
      SendMessage(hwndEdit,SCI_LINECUT,0,0);
      break;


    case IDM_EDIT_COPYLINE:
      if (flagPasteBoard)
        bLastCopyFromMe = TRUE;
      SendMessage(hwndEdit,SCI_LINECOPY,0,0);
      UpdateToolbar();
      break;


    case IDM_EDIT_DELETELINE:
      SendMessage(hwndEdit,SCI_LINEDELETE,0,0);
      break;


    case IDM_EDIT_DELETELINELEFT:
      SendMessage(hwndEdit,SCI_DELLINELEFT,0,0);
      break;


    case IDM_EDIT_DELETELINERIGHT:
      SendMessage(hwndEdit,SCI_DELLINERIGHT,0,0);
      break;


    case IDM_EDIT_INDENT:
      {
        int iLineSelStart = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,
          (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0),0);
        int iLineSelEnd   = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,
          (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0),0);

        SendMessage(hwndEdit,SCI_SETTABINDENTS,TRUE,0);
        if (iLineSelStart == iLineSelEnd) {
          SendMessage(hwndEdit,SCI_VCHOME,0,0);
          SendMessage(hwndEdit,SCI_TAB,0,0);
        }
        else
          SendMessage(hwndEdit,SCI_TAB,0,0);
        SendMessage(hwndEdit,SCI_SETTABINDENTS,pCurDoc->bTabIndents,0);
      }
      break;


    case IDM_EDIT_UNINDENT:
      {
        int iLineSelStart = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,
          (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0),0);
        int iLineSelEnd   = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,
          (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0),0);

        SendMessage(hwndEdit,SCI_SETTABINDENTS,TRUE,0);
        if (iLineSelStart == iLineSelEnd) {
          SendMessage(hwndEdit,SCI_VCHOME,0,0);
          SendMessage(hwndEdit,SCI_BACKTAB,0,0);
        }
        else
          SendMessage(hwndEdit,SCI_BACKTAB,0,0);
        SendMessage(hwndEdit,SCI_SETTABINDENTS,pCurDoc->bTabIndents,0);
      }
      break;


    case IDM_EDIT_ENCLOSESELECTION:
      if (EditEncloseSelectionDlg(hwnd,wchPrefixSelection,wchAppendSelection)) {
        BeginWaitCursor();
        EditEncloseSelection(hwndEdit,wchPrefixSelection,wchAppendSelection);
        EndWaitCursor();
      }
      break;


    case IDM_EDIT_SELECTIONDUPLICATE:
      SendMessage(hwndEdit,SCI_BEGINUNDOACTION,0,0);
      SendMessage(hwndEdit,SCI_SELECTIONDUPLICATE,0,0);
      SendMessage(hwndEdit,SCI_ENDUNDOACTION,0,0);
      break;


    case IDM_EDIT_PADWITHSPACES:
      BeginWaitCursor();
      EditPadWithSpaces(hwndEdit,FALSE,FALSE);
      EndWaitCursor();
      break;


    case IDM_EDIT_STRIP1STCHAR:
      BeginWaitCursor();
      EditStripFirstCharacter(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_STRIPLASTCHAR:
      BeginWaitCursor();
      EditStripLastCharacter(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_TRIMLINES:
      BeginWaitCursor();
      EditStripTrailingBlanks(hwndEdit,FALSE);
      EndWaitCursor();
      break;


    case IDM_EDIT_COMPRESSWS:
      BeginWaitCursor();
      EditCompressSpaces(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_MERGEBLANKLINES:
      BeginWaitCursor();
      EditRemoveBlankLines(hwndEdit,TRUE);
      EndWaitCursor();
      break;


    case IDM_EDIT_REMOVEBLANKLINES:
      BeginWaitCursor();
      EditRemoveBlankLines(hwndEdit,FALSE);
      EndWaitCursor();
      break;


    case IDM_EDIT_MODIFYLINES:
      if (EditModifyLinesDlg(hwnd,wchPrefixLines,wchAppendLines)) {
        BeginWaitCursor();
        EditModifyLines(hwndEdit,wchPrefixLines,wchAppendLines);
        EndWaitCursor();
      }
      break;


    case IDM_EDIT_ALIGN:
      if (EditAlignDlg(hwnd,&iAlignMode)) {
        BeginWaitCursor();
        EditAlignText(hwndEdit,iAlignMode);
        EndWaitCursor();
      }
      break;


    case IDM_EDIT_SORTLINES:
      if (EditSortDlg(hwnd,&iSortOptions)) {
        BeginWaitCursor();
        StatusSetText(hwndStatus,255,L"...");
        StatusSetSimple(hwndStatus,TRUE);
        InvalidateRect(hwndStatus,NULL,TRUE);
        UpdateWindow(hwndStatus);
        EditSortLines(hwndEdit,iSortOptions);
        StatusSetSimple(hwndStatus,FALSE);
        EndWaitCursor();
      }
      break;


    case IDM_EDIT_COLUMNWRAP:
      {
        if (pCurDoc->iWrapCol == 0)
          pCurDoc->iWrapCol = pCurDoc->iLongLinesLimit;

        if (ColumnWrapDlg(hwnd,IDD_COLUMNWRAP,&pCurDoc->iWrapCol))
        {
          pCurDoc->iWrapCol = max(min(pCurDoc->iWrapCol,512),1);
          BeginWaitCursor();
          EditWrapToColumn(hwndEdit,pCurDoc->iWrapCol);
          EndWaitCursor();
        }
      }
      break;


    case IDM_EDIT_SPLITLINES:
      BeginWaitCursor();
      SendMessage(hwndEdit,SCI_TARGETFROMSELECTION,0,0);
      SendMessage(hwndEdit,SCI_LINESSPLIT,0,0);
      EndWaitCursor();
      break;


    case IDM_EDIT_JOINLINES:
      BeginWaitCursor();
      SendMessage(hwndEdit,SCI_TARGETFROMSELECTION,0,0);
      SendMessage(hwndEdit,SCI_LINESJOIN,0,0);
      EditJoinLinesEx(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_JOINLINESEX:
      BeginWaitCursor();
      EditJoinLinesEx(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_CONVERTUPPERCASE:
      BeginWaitCursor();
      SendMessage(hwndEdit,SCI_UPPERCASE,0,0);
      EndWaitCursor();
      break;


    case IDM_EDIT_CONVERTLOWERCASE:
      BeginWaitCursor();
      SendMessage(hwndEdit,SCI_LOWERCASE,0,0);
      EndWaitCursor();
      break;


    case IDM_EDIT_INVERTCASE:
      BeginWaitCursor();
      EditInvertCase(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_TITLECASE:
      BeginWaitCursor();
      EditTitleCase(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_SENTENCECASE:
      BeginWaitCursor();
      EditSentenceCase(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_CONVERTTABS:
      BeginWaitCursor();
      EditTabsToSpaces(hwndEdit,pCurDoc->iTabWidth,FALSE);
      EndWaitCursor();
      break;


    case IDM_EDIT_CONVERTSPACES:
      BeginWaitCursor();
      EditSpacesToTabs(hwndEdit,pCurDoc->iTabWidth,FALSE);
      EndWaitCursor();
      break;


    case IDM_EDIT_CONVERTTABS2:
      BeginWaitCursor();
      EditTabsToSpaces(hwndEdit,pCurDoc->iTabWidth,TRUE);
      EndWaitCursor();
      break;


    case IDM_EDIT_CONVERTSPACES2:
      BeginWaitCursor();
      EditSpacesToTabs(hwndEdit,pCurDoc->iTabWidth,TRUE);
      EndWaitCursor();
      break;


    case IDM_EDIT_INSERT_TAG:
      {
        WCHAR wszOpen[256] = L"";
        WCHAR wszClose[256] = L"";
        if (EditInsertTagDlg(hwnd,wszOpen,wszClose))
          EditEncloseSelection(hwndEdit,wszOpen,wszClose);
      }
      break;


    case IDM_EDIT_INSERT_ENCODING:
      {
        if (*mEncoding[pCurDoc->iEncoding].pszParseNames) {
          char msz[32];
          char *p;
          //int iSelStart;
          lstrcpynA(msz,mEncoding[pCurDoc->iEncoding].pszParseNames,COUNTOF(msz));
          if (p = StrChrA(msz,','))
            *p = 0;
          //iSelStart = SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);
          SendMessage(hwndEdit,SCI_REPLACESEL,0,(LPARAM)msz);
          //SendMessage(hwndEdit,SCI_SETANCHOR,(WPARAM)iSelStart,0);
        }
      }
      break;


    case IDM_EDIT_INSERT_SHORTDATE:
    case IDM_EDIT_INSERT_LONGDATE:
      {
        WCHAR tchDate[128];
        WCHAR tchTime[128];
        WCHAR tchDateTime[256];
        WCHAR tchTemplate[256];
        SYSTEMTIME st;
        char  mszBuf[MAX_PATH*3];
        UINT  uCP;
        //int   iSelStart;

        GetLocalTime(&st);

        if (IniGetString(L"Settings2",
              (LOWORD(wParam) == IDM_EDIT_INSERT_SHORTDATE) ? L"DateTimeShort" : L"DateTimeLong",
              L"",tchTemplate,COUNTOF(tchTemplate))) {
          struct tm sst;
          sst.tm_isdst       = -1;
          sst.tm_sec         = (int)st.wSecond;
          sst.tm_min         = (int)st.wMinute;
          sst.tm_hour        = (int)st.wHour;
          sst.tm_mday        = (int)st.wDay;
          sst.tm_mon         = (int)st.wMonth - 1;
          sst.tm_year        = (int)st.wYear - 1900;
          sst.tm_wday        = (int)st.wDayOfWeek;
          mktime(&sst);
          wcsftime(tchDateTime,COUNTOF(tchDateTime),tchTemplate,&sst);
        }
        else {
          GetDateFormat(LOCALE_USER_DEFAULT,(
            LOWORD(wParam) == IDM_EDIT_INSERT_SHORTDATE) ? DATE_SHORTDATE : DATE_LONGDATE,
            &st,NULL,tchDate,COUNTOF(tchDate));
          GetTimeFormat(LOCALE_USER_DEFAULT,TIME_NOSECONDS,&st,NULL,tchTime,COUNTOF(tchTime));

          wsprintf(tchDateTime,L"%s %s",tchTime,tchDate);
        }

        uCP = (SendMessage(hwndEdit,SCI_GETCODEPAGE,0,0) == SC_CP_UTF8) ? CP_UTF8 : CP_ACP;
        WideCharToMultiByte(uCP,0,tchDateTime,-1,mszBuf,COUNTOF(mszBuf),NULL,NULL);
        //iSelStart = SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);
        SendMessage(hwndEdit,SCI_REPLACESEL,0,(LPARAM)mszBuf);
        //SendMessage(hwndEdit,SCI_SETANCHOR,(WPARAM)iSelStart,0);
      }
      break;


    case IDM_EDIT_INSERT_FILENAME:
    case IDM_EDIT_INSERT_PATHNAME:
      {
        SHFILEINFO shfi;
        WCHAR *pszInsert;
        WCHAR tchUntitled[32];
        char  mszBuf[MAX_PATH*3];
        UINT  uCP;
        //int   iSelStart;

        if (lstrlen(pCurDoc->szCurFile)) {
          if (LOWORD(wParam) == IDM_EDIT_INSERT_FILENAME) {
            SHGetFileInfo2(pCurDoc->szCurFile,0,&shfi,sizeof(SHFILEINFO),SHGFI_DISPLAYNAME);
            pszInsert = shfi.szDisplayName;
          }
          else
            pszInsert = pCurDoc->szCurFile;
        }

        else {
          GetString(IDS_UNTITLED,tchUntitled,COUNTOF(tchUntitled));
          pszInsert = tchUntitled;
        }

        uCP = (SendMessage(hwndEdit,SCI_GETCODEPAGE,0,0) == SC_CP_UTF8) ? CP_UTF8 : CP_ACP;
        WideCharToMultiByte(uCP,0,pszInsert,-1,mszBuf,COUNTOF(mszBuf),NULL,NULL);
        //iSelStart = SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);
        SendMessage(hwndEdit,SCI_REPLACESEL,0,(LPARAM)mszBuf);
        //SendMessage(hwndEdit,SCI_SETANCHOR,(WPARAM)iSelStart,0);
      }
      break;


    case IDM_EDIT_LINECOMMENT:
      switch (SendMessage(hwndEdit,SCI_GETLEXER,0,0)) {
        case SCLEX_NULL:
        case SCLEX_CSS:
        case SCLEX_DIFF:
          break;
        case SCLEX_HTML:
        case SCLEX_XML:
        case SCLEX_CPP:
        case SCLEX_PASCAL:
          BeginWaitCursor();
          EditToggleLineComments(hwndEdit,L"//",FALSE);
          EndWaitCursor();
          break;
        case SCLEX_VBSCRIPT:
        case SCLEX_VB:
          BeginWaitCursor();
          EditToggleLineComments(hwndEdit,L"'",FALSE);
          EndWaitCursor();
          break;
        case SCLEX_MAKEFILE:
        case SCLEX_PERL:
        case SCLEX_PYTHON:
        case SCLEX_CONF:
        case SCLEX_POWERSHELL:
          BeginWaitCursor();
          EditToggleLineComments(hwndEdit,L"#",TRUE);
          EndWaitCursor();
          break;
        case SCLEX_ASM:
        case SCLEX_PROPERTIES:
          BeginWaitCursor();
          EditToggleLineComments(hwndEdit,L";",TRUE);
          EndWaitCursor();
          break;
        case SCLEX_SQL:
          BeginWaitCursor();
          EditToggleLineComments(hwndEdit,L"--",TRUE);
          EndWaitCursor();
          break;
        case SCLEX_BATCH:
          BeginWaitCursor();
          EditToggleLineComments(hwndEdit,L"rem ",TRUE);
          EndWaitCursor();
          break;
      }
      break;


    case IDM_EDIT_STREAMCOMMENT:
      switch (SendMessage(hwndEdit,SCI_GETLEXER,0,0)) {
        case SCLEX_NULL:
        case SCLEX_VBSCRIPT:
        case SCLEX_MAKEFILE:
        case SCLEX_VB:
        case SCLEX_ASM:
        case SCLEX_SQL:
        case SCLEX_PERL:
        case SCLEX_PYTHON:
        case SCLEX_PROPERTIES:
        case SCLEX_CONF:
        case SCLEX_POWERSHELL:
        case SCLEX_BATCH:
        case SCLEX_DIFF:
          break;
        case SCLEX_HTML:
        case SCLEX_XML:
        case SCLEX_CSS:
        case SCLEX_CPP:
          EditEncloseSelection(hwndEdit,L"/*",L"*/");
          break;
        case SCLEX_PASCAL:
          EditEncloseSelection(hwndEdit,L"{",L"}");
      }
      break;


    case IDM_EDIT_URLENCODE:
      BeginWaitCursor();
      EditURLEncode(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_URLDECODE:
      BeginWaitCursor();
      EditURLDecode(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_ESCAPECCHARS:
      BeginWaitCursor();
      EditEscapeCChars(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_UNESCAPECCHARS:
      BeginWaitCursor();
      EditUnescapeCChars(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_CHAR2HEX:
      BeginWaitCursor();
      EditChar2Hex(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_HEX2CHAR:
      BeginWaitCursor();
      EditHex2Char(hwndEdit);
      EndWaitCursor();
      break;


    case IDM_EDIT_FINDMATCHINGBRACE:
      {
        int iBrace2 = -1;
        int iPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
        char c = (char)SendMessage(hwndEdit,SCI_GETCHARAT,iPos,0);
        if (StrChrA("()[]{}",c))
          iBrace2 = (int)SendMessage(hwndEdit,SCI_BRACEMATCH,iPos,0);
        // Try one before
        else {
          iPos = (int)SendMessage(hwndEdit,SCI_POSITIONBEFORE,iPos,0);
          c = (char)SendMessage(hwndEdit,SCI_GETCHARAT,iPos,0);
          if (StrChrA("()[]{}",c))
            iBrace2 = (int)SendMessage(hwndEdit,SCI_BRACEMATCH,iPos,0);
        }
        if (iBrace2 != -1)
          SendMessage(hwndEdit,SCI_GOTOPOS,(WPARAM)iBrace2,0);
      }
      break;


    case IDM_EDIT_SELTOMATCHINGBRACE:
      {
        int iBrace2 = -1;
        int iPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
        char c = (char)SendMessage(hwndEdit,SCI_GETCHARAT,iPos,0);
        if (StrChrA("()[]{}",c))
          iBrace2 = (int)SendMessage(hwndEdit,SCI_BRACEMATCH,iPos,0);
        // Try one before
        else {
          iPos = (int)SendMessage(hwndEdit,SCI_POSITIONBEFORE,iPos,0);
          c = (char)SendMessage(hwndEdit,SCI_GETCHARAT,iPos,0);
          if (StrChrA("()[]{}",c))
            iBrace2 = (int)SendMessage(hwndEdit,SCI_BRACEMATCH,iPos,0);
        }
        if (iBrace2 != -1) {
          if (iBrace2 > iPos)
            SendMessage(hwndEdit,SCI_SETSEL,(WPARAM)iPos,(LPARAM)iBrace2+1);
          else
            SendMessage(hwndEdit,SCI_SETSEL,(WPARAM)iPos+1,(LPARAM)iBrace2);
        }
      }
      break;


    case IDM_EDIT_FIND:
      if (!IsWindow(hDlgFindReplace))
        hDlgFindReplace = EditFindReplaceDlg(hwndEdit,&efrData,FALSE);
      else {
        if (GetDlgItem(hDlgFindReplace,IDC_REPLACE)) {
          SendMessage(hDlgFindReplace,WM_COMMAND,MAKELONG(IDMSG_SWITCHTOFIND,1),0);
          DestroyWindow(hDlgFindReplace);
          hDlgFindReplace = EditFindReplaceDlg(hwndEdit,&efrData,FALSE);
        }
        else {
          SetForegroundWindow(hDlgFindReplace);
          PostMessage(hDlgFindReplace,WM_NEXTDLGCTL,(WPARAM)(GetDlgItem(hDlgFindReplace,IDC_FINDTEXT)),1);
        }
      }
      break;


    case IDM_EDIT_FINDNEXT:
    case IDM_EDIT_FINDPREV:
    case IDM_EDIT_REPLACENEXT:
    case IDM_EDIT_SELTONEXT:
    case IDM_EDIT_SELTOPREV:

      if (SendMessage(hwndEdit,SCI_GETLENGTH,0,0) == 0 &&
          !((LOWORD(wParam) == IDM_EDIT_FINDNEXT || LOWORD(wParam) == IDM_EDIT_FINDPREV) &&
            FindsInOtherTabs()))
        break;

      if (!lstrlenA(efrData.szFind)) {
        if (LOWORD(wParam) != IDM_EDIT_REPLACENEXT)
          SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_FIND,1),0);
        else
          SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_REPLACE,1),0);
      }

      else {

        UINT cp = (UINT)SendMessage(hwndEdit,SCI_GETCODEPAGE,0,0);
        if (cpLastFind != cp) {
          if (cp != SC_CP_UTF8) {

            WCHAR wch[512];

            MultiByteToWideChar(CP_UTF8,0,efrData.szFindUTF8,-1,wch,COUNTOF(wch));
            WideCharToMultiByte(cp,0,wch,-1,efrData.szFind,COUNTOF(efrData.szFind),NULL,NULL);

            MultiByteToWideChar(CP_UTF8,0,efrData.szReplaceUTF8,-1,wch,COUNTOF(wch));
            WideCharToMultiByte(cp,0,wch,-1,efrData.szReplace,COUNTOF(efrData.szReplace),NULL,NULL);
          }
          else {

            lstrcpynA(efrData.szFind,efrData.szFindUTF8,COUNTOF(efrData.szFind));
            lstrcpynA(efrData.szReplace,efrData.szReplaceUTF8,COUNTOF(efrData.szReplace));
          }
        }
        cpLastFind = cp;
        switch (LOWORD(wParam)) {

          case IDM_EDIT_FINDNEXT:
            EditFindNext(hwndEdit,&efrData,FALSE);
            break;

          case IDM_EDIT_FINDPREV:
            EditFindPrev(hwndEdit,&efrData,FALSE);
            break;

          case IDM_EDIT_REPLACENEXT:
            if (bReplaceInitialized)
              EditReplace(hwndEdit,&efrData);
            else
              SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_REPLACE,1),0);
            break;

          case IDM_EDIT_SELTONEXT:
            EditFindNext(hwndEdit,&efrData,TRUE);
            break;

          case IDM_EDIT_SELTOPREV:
            EditFindPrev(hwndEdit,&efrData,TRUE);
            break;
        }
      }
      break;


    case IDM_EDIT_REPLACE:
      if (!IsWindow(hDlgFindReplace))
        hDlgFindReplace = EditFindReplaceDlg(hwndEdit,&efrData,TRUE);
      else {
        if (!GetDlgItem(hDlgFindReplace,IDC_REPLACE)) {
          SendMessage(hDlgFindReplace,WM_COMMAND,MAKELONG(IDMSG_SWITCHTOREPLACE,1),0);
          DestroyWindow(hDlgFindReplace);
          hDlgFindReplace = EditFindReplaceDlg(hwndEdit,&efrData,TRUE);
        }
        else {
          SetForegroundWindow(hDlgFindReplace);
          PostMessage(hDlgFindReplace,WM_NEXTDLGCTL,(WPARAM)(GetDlgItem(hDlgFindReplace,IDC_FINDTEXT)),1);
        }
      }
      break;


    case IDM_EDIT_GOTOLINE:
      EditLinenumDlg(hwndEdit);
      break;


    case IDM_VIEW_SCHEME:
      Style_SelectLexerDlg(hwndEdit);
      UpdateStatusbar();
      UpdateLineNumberWidth();
      break;


    case IDM_VIEW_USE2NDDEFAULT:
      Style_ToggleUse2ndDefault(hwndEdit);
      ApplyStylesToOthers();
      UpdateStatusbar();
      UpdateLineNumberWidth();
      break;


    case IDM_VIEW_SCHEMECONFIG:
      Style_ConfigDlg(hwndEdit);
      ApplyStylesToOthers();
      UpdateStatusbar();
      UpdateLineNumberWidth();
      break;


    case IDM_VIEW_FONT:
      Style_SetDefaultFont(hwndEdit);
      ApplyStylesToOthers();
      UpdateStatusbar();
      UpdateLineNumberWidth();
      break;


    case IDM_VIEW_WORDWRAP:
      pCurDoc->fWordWrap = (pCurDoc->fWordWrap) ? FALSE : TRUE;
      fWordWrapG = pCurDoc->fWordWrap;
      ApplyViewSettingsToAll();
      UpdateToolbar();
      break;


    case IDM_VIEW_WORDWRAPSETTINGS:
      if (WordWrapSettingsDlg(hwnd,IDD_WORDWRAP,&iWordWrapIndent))
        ApplyViewSettingsToAll();
      break;


    case IDM_VIEW_LONGLINEMARKER:
      bMarkLongLines = (bMarkLongLines) ? FALSE: TRUE;
      ApplyViewSettingsToAll();
      UpdateStatusbar();
      break;


    case IDM_VIEW_LONGLINESETTINGS:
      if (LongLineSettingsDlg(hwnd,IDD_LONGLINES,&pCurDoc->iLongLinesLimit)) {
        bMarkLongLines = TRUE;
        pCurDoc->iLongLinesLimit = max(min(pCurDoc->iLongLinesLimit,4096),0);
        iLongLinesLimitG = pCurDoc->iLongLinesLimit;
        ApplyViewSettingsToAll();
        UpdateStatusbar();
      }
      break;


    case IDM_VIEW_TABSASSPACES:
      pCurDoc->bTabsAsSpaces = (pCurDoc->bTabsAsSpaces) ? FALSE : TRUE;
      bTabsAsSpacesG = pCurDoc->bTabsAsSpaces;
      ApplyViewSettingsToAll();
      break;


    case IDM_VIEW_TABSETTINGS:
      if (TabSettingsDlg(hwnd,IDD_TABSETTINGS,NULL))
      {
        pCurDoc->iTabWidth = max(min(pCurDoc->iTabWidth,256),1);
        pCurDoc->iIndentWidth = max(min(pCurDoc->iIndentWidth,256),0);
        bTabsAsSpacesG = pCurDoc->bTabsAsSpaces;
        bTabIndentsG   = pCurDoc->bTabIndents;
        iTabWidthG     = pCurDoc->iTabWidth;
        iIndentWidthG  = pCurDoc->iIndentWidth;
        ApplyViewSettingsToAll();
      }
      break;


    case IDM_VIEW_SHOWINDENTGUIDES:
      bShowIndentGuides = (bShowIndentGuides) ? FALSE : TRUE;
      ApplyViewSettingsToAll();
      break;


    case IDM_VIEW_AUTOINDENTTEXT:
      bAutoIndent = (bAutoIndent) ? FALSE : TRUE;
      break;


    case IDM_VIEW_LINENUMBERS:
      bShowLineNumbers = (bShowLineNumbers) ? FALSE : TRUE;
      ApplyViewSettingsToAll();
      //SendMessage(hwndEdit,SCI_SETMARGINWIDTHN,0,
      //  (bShowLineNumbers)?SendMessage(hwndEdit,SCI_TEXTWIDTH,STYLE_LINENUMBER,(LPARAM)"_999999_"):0);
      break;


    case IDM_VIEW_MARGIN:
      bShowSelectionMargin = (bShowSelectionMargin) ? FALSE : TRUE;
      ApplyViewSettingsToAll();
      break;


    case IDM_VIEW_SHOWWHITESPACE:
      bViewWhiteSpace = (bViewWhiteSpace) ? FALSE : TRUE;
      ApplyViewSettingsToAll();
      break;


    case IDM_VIEW_SHOWEOLS:
      bViewEOLs = (bViewEOLs) ? FALSE : TRUE;
      ApplyViewSettingsToAll();
      break;


    case IDM_VIEW_WORDWRAPSYMBOLS:
      bShowWordWrapSymbols = (bShowWordWrapSymbols) ? 0 : 1;
      ApplyViewSettingsToAll();
      break;


    case IDM_VIEW_MATCHBRACES:
      bMatchBraces = (bMatchBraces) ? FALSE : TRUE;
      if (bMatchBraces)
        UpdateBraceMatch();
      else {
        int i;
        for (i = 0; i < Doc_GetCount(); i++)
          SendMessage(Doc_Get(i)->hwndEdit,SCI_BRACEHIGHLIGHT,(WPARAM)-1,(LPARAM)-1);
      }
      break;


    case IDM_VIEW_AUTOCLOSETAGS:
      bAutoCloseTags = (bAutoCloseTags) ? FALSE : TRUE;
      break;


    case IDM_VIEW_HILITECURRENTLINE:
      bHiliteCurrentLine = (bHiliteCurrentLine) ? FALSE : TRUE;
      {
        int i;
        for (i = 0; i < Doc_GetCount(); i++)
          Style_SetCurrentLineBackground(Doc_Get(i)->hwndEdit);
      }
      break;


    case IDM_VIEW_ZOOMIN:
      SendMessage(hwndEdit,SCI_ZOOMIN,0,0);
      //UpdateLineNumberWidth();
      break;


    case IDM_VIEW_ZOOMOUT:
      SendMessage(hwndEdit,SCI_ZOOMOUT,0,0);
      //UpdateLineNumberWidth();
      break;


    case IDM_VIEW_RESETZOOM:
      SendMessage(hwndEdit,SCI_SETZOOM,0,0);
      //UpdateLineNumberWidth();
      break;


    case IDM_VIEW_TOOLBAR:
      if (bShowToolbar) {
        bShowToolbar = 0;
        ShowWindow(hwndReBar,SW_HIDE);
      }
      else {
        bShowToolbar = 1;
        UpdateToolbar();
        ShowWindow(hwndReBar,SW_SHOW);
      }
      SendWMSize(hwnd);
      break;


    case IDM_VIEW_CUSTOMIZETB:
      SendMessage(hwndToolbar,TB_CUSTOMIZE,0,0);
      break;


    case IDM_VIEW_TBICONS_AUTO:
    case IDM_VIEW_TBICONS_SMALL:
    case IDM_VIEW_TBICONS_MEDIUM:
    case IDM_VIEW_TBICONS_LARGE:
    case IDM_VIEW_TBICONS_XLARGE:
      {
        static const int aSize[] = { 0, 16, 24, 32, 42 };
        int iSize = aSize[LOWORD(wParam) - IDM_VIEW_TBICONS_AUTO];
        if (iSize != iToolbarIconSize) {
          iToolbarIconSize = iSize;
          RecreateBars(hwnd);
        }
      }
      break;


    case IDM_VIEW_COLORMODE_LIGHT:
    case IDM_VIEW_COLORMODE_DARK:
    case IDM_VIEW_COLORMODE_SYSTEM:
      iColorMode = LOWORD(wParam) - IDM_VIEW_COLORMODE_LIGHT;
      if (DarkMode_Update())
        ApplyColorMode(hwnd);
      break;


    case IDM_VIEW_PREVIEW_SOURCE:
    case IDM_VIEW_PREVIEW_SPLIT:
    case IDM_VIEW_PREVIEW_RENDERED:
      Preview_SetMode(LOWORD(wParam) - IDM_VIEW_PREVIEW_SOURCE);
      break;


    case IDM_VIEW_PREVIEW_CYCLE:
      Preview_CycleMode();
      break;


    case IDM_VIEW_STATUSBAR:
      if (bShowStatusbar) {
        bShowStatusbar = 0;
        ShowWindow(hwndStatus,SW_HIDE);
      }
      else {
        bShowStatusbar = 1;
        UpdateStatusbar();
        ShowWindow(hwndStatus,SW_SHOW);
      }
      SendWMSize(hwnd);
      break;


    case IDM_VIEW_STICKYWINPOS:
      bStickyWinPos = IniGetInt(L"Settings2",L"StickyWindowPosition",bStickyWinPos);
      if (!bStickyWinPos) {
        WINDOWPLACEMENT wndpl;
        WCHAR tchPosX[32], tchPosY[32], tchSizeX[32], tchSizeY[32], tchMaximized[32];

        int ResX = GetSystemMetrics(SM_CXSCREEN);
        int ResY = GetSystemMetrics(SM_CYSCREEN);

        // GetWindowPlacement
        wndpl.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(hwndMain,&wndpl);

        wi.x = wndpl.rcNormalPosition.left;
        wi.y = wndpl.rcNormalPosition.top;
        wi.cx = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
        wi.cy = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;
        wi.max = (IsZoomed(hwndMain) || (wndpl.flags & WPF_RESTORETOMAXIMIZED));

        wsprintf(tchPosX,L"%ix%i PosX",ResX,ResY);
        wsprintf(tchPosY,L"%ix%i PosY",ResX,ResY);
        wsprintf(tchSizeX,L"%ix%i SizeX",ResX,ResY);
        wsprintf(tchSizeY,L"%ix%i SizeY",ResX,ResY);
        wsprintf(tchMaximized,L"%ix%i Maximized",ResX,ResY);

        bStickyWinPos = 1;
        IniSetInt(L"Settings2",L"StickyWindowPosition",1);

        IniSetInt(L"Window",tchPosX,wi.x);
        IniSetInt(L"Window",tchPosY,wi.y);
        IniSetInt(L"Window",tchSizeX,wi.cx);
        IniSetInt(L"Window",tchSizeY,wi.cy);
        IniSetInt(L"Window",tchMaximized,wi.max);

        InfoBox(0,L"MsgStickyWinPos",IDS_STICKYWINPOS);
      }
      else {
        bStickyWinPos = 0;
        IniSetInt(L"Settings2",L"StickyWindowPosition",0);
      }
      break;


    case IDM_VIEW_REUSEWINDOW:
      if (IniGetInt(L"Settings2",L"ReuseWindow",1))
        IniSetInt(L"Settings2",L"ReuseWindow",0);
      else
        IniSetInt(L"Settings2",L"ReuseWindow",1);
      break;


    case IDM_VIEW_SINGLEFILEINSTANCE:
      if (IniGetInt(L"Settings2",L"SingleFileInstance",0))
        IniSetInt(L"Settings2",L"SingleFileInstance",0);
      else
        IniSetInt(L"Settings2",L"SingleFileInstance",1);
      break;


    case IDM_VIEW_ALWAYSONTOP:
      if ((bAlwaysOnTop || flagAlwaysOnTop == 2) && flagAlwaysOnTop != 1) {
        bAlwaysOnTop = 0;
        flagAlwaysOnTop = 0;
        SetWindowPos(hwnd,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);
      }
      else {
        bAlwaysOnTop = 1;
        flagAlwaysOnTop = 0;
        SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);
      }
      break;


    case IDM_VIEW_MINTOTRAY:
      bMinimizeToTray =(bMinimizeToTray) ? FALSE : TRUE;
      break;


    case IDM_VIEW_TRANSPARENT:
      bTransparentMode =(bTransparentMode) ? FALSE : TRUE;
      SetWindowTransparentMode(hwnd,bTransparentMode);
      break;


    case IDM_VIEW_SHOWFILENAMEONLY:
      iPathNameFormat = 0;
      lstrcpy(pCurDoc->szTitleExcerpt,L"");
      UpdateWindowTitle();
      break;


    case IDM_VIEW_SHOWFILENAMEFIRST:
      iPathNameFormat = 1;
      lstrcpy(pCurDoc->szTitleExcerpt,L"");
      UpdateWindowTitle();
      break;


    case IDM_VIEW_SHOWFULLPATH:
      iPathNameFormat = 2;
      lstrcpy(pCurDoc->szTitleExcerpt,L"");
      UpdateWindowTitle();
      break;


    case IDM_VIEW_SHOWEXCERPT:
      EditGetExcerpt(hwndEdit,pCurDoc->szTitleExcerpt,COUNTOF(pCurDoc->szTitleExcerpt));
      UpdateWindowTitle();
      break;


    case IDM_VIEW_NOSAVERECENT:
      bSaveRecentFiles = (bSaveRecentFiles) ? FALSE : TRUE;
      break;


    case IDM_VIEW_NOSAVEFINDREPL:
      bSaveFindReplace = (bSaveFindReplace) ? FALSE : TRUE;
      break;


    case IDM_VIEW_REPLACENOTEPAD:
      {
        BOOL bSet = !IsNotepadReplaced();
        WCHAR tchModule[MAX_PATH];
        GetModuleFileName(NULL,tchModule,COUNTOF(tchModule));
        if (MsgBox(MBOKCANCEL,(bSet) ? IDS_NPREPLACE_SET : IDS_NPREPLACE_UNSET,tchModule) == IDOK) {
          // Nothing is said if the request for administrator rights was declined
          if (SetNotepadReplacement(bSet) && IsNotepadReplaced() != bSet)
            MsgBox(MBWARN,IDS_NPREPLACE_FAIL);
        }
      }
      break;


    case IDM_VIEW_ASKFINDWRAP:
      {
        // Find next and previous have a question each, they are kept in step
        int i = (IniGetInt(L"Suppressed Messages",L"MsgFindWrap1",0) == 1 &&
                 IniGetInt(L"Suppressed Messages",L"MsgFindWrap2",0) == 1) ? 0 : 1;
        IniSetInt(L"Suppressed Messages",L"MsgFindWrap1",i);
        IniSetInt(L"Suppressed Messages",L"MsgFindWrap2",i);
      }
      break;


    case IDM_VIEW_SAVEBEFORERUNNINGTOOLS:
      bSaveBeforeRunningTools = (bSaveBeforeRunningTools) ? FALSE : TRUE;
      break;


    case IDM_VIEW_RECENTTABORDER:
      bRecentTabOrder = (bRecentTabOrder) ? FALSE : TRUE;
      break;


    case IDM_VIEW_SAVESESSION:
      Session_Enable(!Session_IsActive());
      break;


    case IDM_VIEW_CHANGENOTIFY:
      {
        // The dialog box edits the default, start with the mode of this tab
        int i = iFileWatchingMode;
        iFileWatchingMode = pCurDoc->iFileWatchingMode;
        if (ChangeNotifyDlg(hwnd)) {
          for (i = 0; i < Doc_GetCount(); i++)
            SetFileWatchingMode(Doc_Get(i),iFileWatchingMode);
        }
        else
          iFileWatchingMode = i;
      }
      break;


    case IDM_VIEW_NOESCFUNC:
      iEscFunction = 0;
      break;


    case IDM_VIEW_ESCMINIMIZE:
      iEscFunction = 1;
      break;


    case IDM_VIEW_ESCEXIT:
      iEscFunction = 2;
      break;


    case IDM_VIEW_SAVESETTINGS:
      bSaveSettings = (bSaveSettings) ? FALSE : TRUE;
      break;


    case IDM_VIEW_SAVESETTINGSNOW:
      {
        BOOL bCreateFailure = FALSE;

        if (lstrlen(szIniFile) == 0) {

          if (lstrlen(szIniFile2) > 0) {
            if (CreateIniFileEx(szIniFile2)) {
              lstrcpy(szIniFile,szIniFile2);
              lstrcpy(szIniFile2,L"");
              // Otherwise this is saved as soon as it's changed
              if (Session_IsOff())
                IniSetInt(L"Settings2",L"SaveSession",0);
            }
            else
              bCreateFailure = TRUE;
          }

          else
            break;
        }

        if (!bCreateFailure) {

          if (WritePrivateProfileString(L"Settings",L"WriteTest",L"ok",szIniFile)) {

            BeginWaitCursor();
            StatusSetTextID(hwndStatus,STATUS_HELP,IDS_SAVINGSETTINGS);
            StatusSetSimple(hwndStatus,TRUE);
            InvalidateRect(hwndStatus,NULL,TRUE);
            UpdateWindow(hwndStatus);
            SaveSettings(TRUE);
            StatusSetSimple(hwndStatus,FALSE);
            EndWaitCursor();
            MsgBox(MBINFO,IDS_SAVEDSETTINGS);
          }
          else {
            dwLastIOError = GetLastError();
            MsgBox(MBINFO,IDS_WRITEINI_FAIL);
          }
        }
        else
          MsgBox(MBINFO,IDS_CREATEINI_FAIL);
      }
      break;


    case IDM_HELP_ABOUT:
      ThemedDialogBox(g_hInstance,MAKEINTRESOURCE(IDD_ABOUT),
        hwnd,AboutDlgProc);
      break;


    case CMD_ESCAPE:
      if (FindAll_HasFocus())
        FindAll_Show(FALSE);
      else if (iEscFunction == 1)
        SendMessage(hwnd,WM_SYSCOMMAND,SC_MINIMIZE,0);
      else if (iEscFunction == 2)
        SendMessage(hwnd,WM_CLOSE,0,0);
      break;


    case CMD_SHIFTESC:
      if (FileSave(TRUE,FALSE,FALSE,FALSE))
        SendMessage(hwnd,WM_CLOSE,0,0);
      break;


    // Newline with toggled auto indent setting
    case CMD_CTRLENTER:
      bAutoIndent = (bAutoIndent) ? 0 : 1;
      SendMessage(hwndEdit,SCI_NEWLINE,0,0);
      bAutoIndent = (bAutoIndent) ? 0 : 1;
      break;


    case CMD_CTRLBACK:
      {
        int iPos        = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
        int iAnchor     = (int)SendMessage(hwndEdit,SCI_GETANCHOR,0,0);
        int iLine       = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,(WPARAM)iPos,0);
        int iStartPos   = (int)SendMessage(hwndEdit,SCI_POSITIONFROMLINE,(WPARAM)iLine,0);
        int iIndentPos  = (int)SendMessage(hwndEdit,SCI_GETLINEINDENTPOSITION,(WPARAM)iLine,0);

        if (iPos != iAnchor)
          SendMessage(hwndEdit,SCI_SETSEL,(WPARAM)iPos,(LPARAM)iPos);
        else {
          if (iPos == iStartPos)
            SendMessage(hwndEdit,SCI_DELETEBACK,0,0);
          else if (iPos <= iIndentPos)
            SendMessage(hwndEdit,SCI_DELLINELEFT,0,0);
          else
            SendMessage(hwndEdit,SCI_DELWORDLEFT,0,0);
        }
      }
      break;


    case CMD_CTRLDEL:
      {
        int iPos        = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
        int iAnchor     = (int)SendMessage(hwndEdit,SCI_GETANCHOR,0,0);
        int iLine       = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,(WPARAM)iPos,0);
        int iStartPos   = (int)SendMessage(hwndEdit,SCI_POSITIONFROMLINE,(WPARAM)iLine,0);
        int iEndPos     = (int)SendMessage(hwndEdit,SCI_GETLINEENDPOSITION,(WPARAM)iLine,0);

        if (iPos != iAnchor)
          SendMessage(hwndEdit,SCI_SETSEL,(WPARAM)iPos,(LPARAM)iPos);
        else {
          if (iStartPos != iEndPos)
            SendMessage(hwndEdit,SCI_DELWORDRIGHT,0,0);
          else // iStartPos == iEndPos
            SendMessage(hwndEdit,SCI_LINEDELETE,0,0);
        }
      }
      break;


    case CMD_CTRLTAB:
      SendMessage(hwndEdit,SCI_SETTABINDENTS,FALSE,0);
      SendMessage(hwndEdit,SCI_SETUSETABS,TRUE,0);
      SendMessage(hwndEdit,SCI_TAB,0,0);
      SendMessage(hwndEdit,SCI_SETUSETABS,!pCurDoc->bTabsAsSpaces,0);
      SendMessage(hwndEdit,SCI_SETTABINDENTS,pCurDoc->bTabIndents,0);
      break;


    case CMD_NEXTTAB:
    case CMD_PREVTAB:
      DocActivateNext(LOWORD(wParam) == CMD_NEXTTAB);
      break;


    case CMD_RECODEDEFAULT:
      {
        WCHAR tchCurFile2[MAX_PATH];
        if (lstrlen(pCurDoc->szCurFile)) {
          if (iDefaultEncoding == CPI_UNICODEBOM)
            iSrcEncoding = CPI_UNICODE;
          else if (iDefaultEncoding == CPI_UNICODEBEBOM)
            iSrcEncoding = CPI_UNICODEBE;
          else if (iDefaultEncoding == CPI_UTF8SIGN)
            iSrcEncoding = CPI_UTF8;
          else
            iSrcEncoding = iDefaultEncoding;
          lstrcpy(tchCurFile2,pCurDoc->szCurFile);
          FileLoad(FALSE,FALSE,TRUE,FALSE,tchCurFile2);
        }
      }
      break;


    case CMD_RELOADANSI:
      {
        WCHAR tchCurFile2[MAX_PATH];
        if (lstrlen(pCurDoc->szCurFile)) {
          iSrcEncoding = CPI_DEFAULT;
          lstrcpy(tchCurFile2,pCurDoc->szCurFile);
          FileLoad(FALSE,FALSE,TRUE,FALSE,tchCurFile2);
        }
      }
      break;


    case CMD_RELOADOEM:
      {
        WCHAR tchCurFile2[MAX_PATH];
        if (lstrlen(pCurDoc->szCurFile)) {
          iSrcEncoding = CPI_OEM;
          lstrcpy(tchCurFile2,pCurDoc->szCurFile);
          FileLoad(FALSE,FALSE,TRUE,FALSE,tchCurFile2);
        }
      }
      break;


    case CMD_RELOADASCIIASUTF8:
      {
        WCHAR tchCurFile2[MAX_PATH];
        BOOL _bLoadASCIIasUTF8 = bLoadASCIIasUTF8;
        if (lstrlen(pCurDoc->szCurFile)) {
          bLoadASCIIasUTF8 = 1;
          lstrcpy(tchCurFile2,pCurDoc->szCurFile);
          FileLoad(FALSE,FALSE,TRUE,FALSE,tchCurFile2);
          bLoadASCIIasUTF8 = _bLoadASCIIasUTF8;
        }
      }
      break;


    case CMD_RELOADNOFILEVARS:
      {
        WCHAR tchCurFile2[MAX_PATH];
        if (lstrlen(pCurDoc->szCurFile)) {
          int _fNoFileVariables = fNoFileVariables;
          BOOL _bNoEncodingTags = bNoEncodingTags;
          fNoFileVariables = 1;
          bNoEncodingTags = 1;
          lstrcpy(tchCurFile2,pCurDoc->szCurFile);
          FileLoad(FALSE,FALSE,TRUE,FALSE,tchCurFile2);
          fNoFileVariables = _fNoFileVariables;
          bNoEncodingTags = _bNoEncodingTags;
        }
      }
      break;


    case CMD_LEXDEFAULT:
      Style_SetDefaultLexer(hwndEdit);
      UpdateStatusbar();
      UpdateLineNumberWidth();
      break;


    case CMD_LEXHTML:
      Style_SetHTMLLexer(hwndEdit);
      UpdateStatusbar();
      UpdateLineNumberWidth();
      break;


    case CMD_LEXXML:
      Style_SetXMLLexer(hwndEdit);
      UpdateStatusbar();
      UpdateLineNumberWidth();
      break;


    case CMD_TIMESTAMPS:
      {
        WCHAR wchFind[256] = {0};
        WCHAR wchTemplate[256] = {0};
        WCHAR *pwchSep;
        WCHAR wchReplace[256];

        SYSTEMTIME st;
        struct tm sst;

        UINT cp;
        EDITFINDREPLACE efrTS = { "", "", "", "", SCFIND_REGEXP, 0, 0, 0, 0, 0, hwndEdit };

        IniGetString(L"Settings2",L"TimeStamp",L"\\$Date:[^\\$]+\\$ | $Date: %Y/%m/%d %H:%M:%S $",wchFind,COUNTOF(wchFind));

        if (pwchSep = StrChr(wchFind,L'|')) {
          lstrcpy(wchTemplate,pwchSep+1);
          *pwchSep = 0;
        }

        StrTrim(wchFind,L" ");
        StrTrim(wchTemplate,L" ");

        if (lstrlen(wchFind) == 0 || lstrlen(wchTemplate) == 0)
          break;

        GetLocalTime(&st);
        sst.tm_isdst = -1;
        sst.tm_sec   = (int)st.wSecond;
        sst.tm_min   = (int)st.wMinute;
        sst.tm_hour  = (int)st.wHour;
        sst.tm_mday  = (int)st.wDay;
        sst.tm_mon   = (int)st.wMonth - 1;
        sst.tm_year  = (int)st.wYear - 1900;
        sst.tm_wday  = (int)st.wDayOfWeek;
        mktime(&sst);
        wcsftime(wchReplace,COUNTOF(wchReplace),wchTemplate,&sst);

        cp = (UINT)SendMessage(hwndEdit,SCI_GETCODEPAGE,0,0);
        WideCharToMultiByte(cp,0,wchFind,-1,efrTS.szFind,COUNTOF(efrTS.szFind),NULL,NULL);
        WideCharToMultiByte(cp,0,wchReplace,-1,efrTS.szReplace,COUNTOF(efrTS.szReplace),NULL,NULL);

        if (SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0) !=
            SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0))
          EditReplaceAllInSelection(hwndEdit,&efrTS,TRUE);
        else
          EditReplaceAll(hwndEdit,&efrTS,TRUE);
      }
      break;


    case CMD_WEBACTION1:
    case CMD_WEBACTION2:
      {
        BOOL  bCmdEnabled = FALSE;
        LPWSTR lpszTemplateName;
        WCHAR  szCmdTemplate[256];
        char  mszSelection[512] = { 0 };
        DWORD cchSelection;
        char  *lpsz;
        LPWSTR lpszCommand;
        LPWSTR lpszArgs;
        SHELLEXECUTEINFO sei;
        WCHAR wchDirectory[MAX_PATH] = L"";

        lpszTemplateName = (LOWORD(wParam) == CMD_WEBACTION1) ? L"WebTemplate1" : L"WebTemplate2";

        bCmdEnabled = IniGetString(L"Settings2",lpszTemplateName,L"",szCmdTemplate,COUNTOF(szCmdTemplate));

        if (bCmdEnabled) {

          cchSelection = (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0) -
                          (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);

          if (cchSelection > 0 && cchSelection <= 500 && SendMessage(hwndEdit,SCI_GETSELTEXT,0,0) < COUNTOF(mszSelection))
          {
            SendMessage(hwndEdit,SCI_GETSELTEXT,0,(LPARAM)mszSelection);
            mszSelection[cchSelection] = 0; // zero terminate

            // Check lpszSelection and truncate bad WCHARs
            lpsz = StrChrA(mszSelection,13);
            if (lpsz) *lpsz = '\0';

            lpsz = StrChrA(mszSelection,10);
            if (lpsz) *lpsz = '\0';

            lpsz = StrChrA(mszSelection,9);
            if (lpsz) *lpsz = '\0';

            if (lstrlenA(mszSelection)) {

              WCHAR wszSelection[512];
              UINT uCP = (SendMessage(hwndEdit,SCI_GETCODEPAGE,0,0) == SC_CP_UTF8) ? CP_UTF8 : CP_ACP;
              MultiByteToWideChar(uCP,0,mszSelection,-1,wszSelection,COUNTOF(wszSelection));

              lpszCommand = GlobalAlloc(GPTR,sizeof(WCHAR)*(512+COUNTOF(szCmdTemplate)+MAX_PATH+32));
              wsprintf(lpszCommand,szCmdTemplate,wszSelection);
              ExpandEnvironmentStringsEx(lpszCommand,(DWORD)GlobalSize(lpszCommand)/sizeof(WCHAR));

              lpszArgs = GlobalAlloc(GPTR,GlobalSize(lpszCommand));
              ExtractFirstArgument(lpszCommand,lpszCommand,lpszArgs);

              if (lstrlen(pCurDoc->szCurFile)) {
                lstrcpy(wchDirectory,pCurDoc->szCurFile);
                PathRemoveFileSpec(wchDirectory);
              }

              ZeroMemory(&sei,sizeof(SHELLEXECUTEINFO));

              sei.cbSize = sizeof(SHELLEXECUTEINFO);
              sei.fMask = /*SEE_MASK_NOZONECHECKS*/0x00800000;
              sei.hwnd = NULL;
              sei.lpVerb = NULL;
              sei.lpFile = lpszCommand;
              sei.lpParameters = lpszArgs;
              sei.lpDirectory = wchDirectory;
              sei.nShow = SW_SHOWNORMAL;

              ShellExecuteEx(&sei);

              GlobalFree(lpszCommand);
              GlobalFree(lpszArgs);
            }
          }
        }
      }
      break;


    case CMD_FINDNEXTSEL:
    case CMD_FINDPREVSEL:
    case IDM_EDIT_SAVEFIND:
      {
        int cchSelection = (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0) -
                             (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);

        if (cchSelection == 0)
        {
          SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_SELECTWORD,1),0);
          cchSelection = (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0) -
                           (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);
        }

        if (cchSelection > 0 && cchSelection <= 500 && SendMessage(hwndEdit,SCI_GETSELTEXT,0,0) < 512)
        {
          char  mszSelection[512];
          char  *lpsz;

          SendMessage(hwndEdit,SCI_GETSELTEXT,0,(LPARAM)mszSelection);
          mszSelection[cchSelection] = 0; // zero terminate

          // Check lpszSelection and truncate newlines
          lpsz = StrChrA(mszSelection,'\n');
          if (lpsz) *lpsz = '\0';

          lpsz = StrChrA(mszSelection,'\r');
          if (lpsz) *lpsz = '\0';

          cpLastFind = (UINT)SendMessage(hwndEdit,SCI_GETCODEPAGE,0,0);
          lstrcpyA(efrData.szFind,mszSelection);

          if (cpLastFind != SC_CP_UTF8)
          {
            WCHAR wszBuf[512];

            MultiByteToWideChar(cpLastFind,0,mszSelection,-1,wszBuf,COUNTOF(wszBuf));
            WideCharToMultiByte(CP_UTF8,0,wszBuf,-1,efrData.szFindUTF8,COUNTOF(efrData.szFindUTF8),NULL,NULL);
          }
          else
            lstrcpyA(efrData.szFindUTF8,mszSelection);

          efrData.fuFlags &= (~(SCFIND_REGEXP|SCFIND_POSIX));
          efrData.bTransformBS = FALSE;

          switch (LOWORD(wParam)) {

            case IDM_EDIT_SAVEFIND:
              break;

            case CMD_FINDNEXTSEL:
              EditFindNext(hwndEdit,&efrData,FALSE);
              break;

            case CMD_FINDPREVSEL:
              EditFindPrev(hwndEdit,&efrData,FALSE);
              break;
          }
        }
      }
      break;


    case CMD_INCLINELIMIT:
    case CMD_DECLINELIMIT:
      if (!bMarkLongLines)
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_VIEW_LONGLINEMARKER,1),0);
      else {
        if (LOWORD(wParam) == CMD_INCLINELIMIT)
          pCurDoc->iLongLinesLimit++;
        else
          pCurDoc->iLongLinesLimit--;
        pCurDoc->iLongLinesLimit = max(min(pCurDoc->iLongLinesLimit,4096),0);
        iLongLinesLimitG = pCurDoc->iLongLinesLimit;
        ApplyViewSettingsToAll();
        UpdateStatusbar();
      }
      break;


    case CMD_STRINGIFY:
      EditEncloseSelection(hwndEdit,L"'",L"'");
      break;


    case CMD_STRINGIFY2:
      EditEncloseSelection(hwndEdit,L"\"",L"\"");
      break;


    case CMD_EMBRACE:
      EditEncloseSelection(hwndEdit,L"(",L")");
      break;


    case CMD_EMBRACE2:
      EditEncloseSelection(hwndEdit,L"[",L"]");
      break;


    case CMD_EMBRACE3:
      EditEncloseSelection(hwndEdit,L"{",L"}");
      break;


    case CMD_EMBRACE4:
      EditEncloseSelection(hwndEdit,L"`",L"`");
      break;


    case CMD_INCREASENUM:
      EditModifyNumber(hwndEdit,TRUE);
      break;


    case CMD_DECREASENUM:
      EditModifyNumber(hwndEdit,FALSE);
      break;


    case CMD_TOGGLETITLE:
      EditGetExcerpt(hwndEdit,pCurDoc->szTitleExcerpt,COUNTOF(pCurDoc->szTitleExcerpt));
      UpdateWindowTitle();
      break;


    case CMD_JUMP2SELSTART:
      if (SC_SEL_RECTANGLE != SendMessage(hwnd,SCI_GETSELECTIONMODE,0,0)) {
        int iAnchorPos = (int)SendMessage(hwndEdit,SCI_GETANCHOR,0,0);
        int iCursorPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
        if (iCursorPos > iAnchorPos) {
          SendMessage(hwndEdit,SCI_SETSEL,iCursorPos,iAnchorPos);
          SendMessage(hwndEdit,SCI_CHOOSECARETX,0,0);
        }
      }
      break;


    case CMD_JUMP2SELEND:
      if (SC_SEL_RECTANGLE != SendMessage(hwnd,SCI_GETSELECTIONMODE,0,0)) {
        int iAnchorPos = (int)SendMessage(hwndEdit,SCI_GETANCHOR,0,0);
        int iCursorPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
        if (iCursorPos < iAnchorPos) {
          SendMessage(hwndEdit,SCI_SETSEL,iCursorPos,iAnchorPos);
          SendMessage(hwndEdit,SCI_CHOOSECARETX,0,0);
        }
      }
      break;


    case CMD_COPYPATHNAME: {

        WCHAR *pszCopy;
        WCHAR tchUntitled[32];
        if (lstrlen(pCurDoc->szCurFile))
          pszCopy = pCurDoc->szCurFile;
        else {
          GetString(IDS_UNTITLED,tchUntitled,COUNTOF(tchUntitled));
          pszCopy = tchUntitled;
        }

        if (OpenClipboard(hwnd)) {
          HANDLE hData;
          WCHAR *pData;
          EmptyClipboard();
          hData = GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(WCHAR) * (lstrlen(pszCopy) + 1));
          pData = GlobalLock(hData);
          StrCpyN(pData,pszCopy,(int)GlobalSize(hData) / sizeof(WCHAR));
          GlobalUnlock(hData);
          SetClipboardData(CF_UNICODETEXT,hData);
          CloseClipboard();
        }
      }
      break;


    case CMD_COPYWINPOS: {

        WCHAR wszWinPos[256];
        WINDOWPLACEMENT wndpl;
        int x, y, cx, cy, max;

        wndpl.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(hwndMain,&wndpl);

        x = wndpl.rcNormalPosition.left;
        y = wndpl.rcNormalPosition.top;
        cx = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
        cy = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;
        max = (IsZoomed(hwndMain) || (wndpl.flags & WPF_RESTORETOMAXIMIZED));

        wsprintf(wszWinPos,L"/pos %i,%i,%i,%i,%i",x,y,cx,cy,max);

        if (OpenClipboard(hwnd)) {
          HANDLE hData;
          WCHAR *pData;
          EmptyClipboard();
          hData = GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(WCHAR) * (lstrlen(wszWinPos) + 1));
          pData = GlobalLock(hData);
          StrCpyN(pData,wszWinPos,(int)GlobalSize(hData) / sizeof(WCHAR));
          GlobalUnlock(hData);
          SetClipboardData(CF_UNICODETEXT,hData);
          CloseClipboard();
        }

        UpdateToolbar();
      }
      break;


    case CMD_DEFAULTWINPOS:
      SnapToDefaultPos(hwnd);
      break;


    case CMD_OPENINIFILE:
      if (lstrlen(szIniFile)) {
        CreateIniFile();
        FileLoad(FALSE,FALSE,FALSE,FALSE,szIniFile);
      }
      break;


    case IDT_FILE_NEW:
      if (IsCmdEnabled(hwnd,IDM_FILE_NEW))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_FILE_NEW,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_FILE_OPEN:
      if (IsCmdEnabled(hwnd,IDM_FILE_OPEN))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_FILE_OPEN,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_FILE_BROWSE:
      if (IsCmdEnabled(hwnd,IDM_FILE_BROWSE))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_FILE_BROWSE,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_FILE_SAVE:
      if (IsCmdEnabled(hwnd,IDM_FILE_SAVE))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_FILE_SAVE,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_EDIT_UNDO:
      if (IsCmdEnabled(hwnd,IDM_EDIT_UNDO))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_UNDO,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_EDIT_REDO:
      if (IsCmdEnabled(hwnd,IDM_EDIT_REDO))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_REDO,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_EDIT_CUT:
      if (IsCmdEnabled(hwnd,IDM_EDIT_CUT))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_CUT,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_EDIT_COPY:
      if (Preview_HasFocus()) {
        Preview_Copy();
        break;
      }
      if (IsCmdEnabled(hwnd,IDM_EDIT_COPY))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_COPY,1),0);
      else
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_COPYALL,1),0);
      break;


    case IDT_EDIT_PASTE:
      if (IsCmdEnabled(hwnd,IDM_EDIT_PASTE))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_PASTE,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_EDIT_FIND:
      if (IsCmdEnabled(hwnd,IDM_EDIT_FIND))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_FIND,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_EDIT_REPLACE:
      if (IsCmdEnabled(hwnd,IDM_EDIT_REPLACE))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_REPLACE,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_VIEW_WORDWRAP:
      if (IsCmdEnabled(hwnd,IDM_VIEW_WORDWRAP))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_VIEW_WORDWRAP,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_VIEW_ZOOMIN:
      if (IsCmdEnabled(hwnd,IDM_VIEW_ZOOMIN))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_VIEW_ZOOMIN,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_VIEW_ZOOMOUT:
      if (IsCmdEnabled(hwnd,IDM_VIEW_ZOOMOUT))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_VIEW_ZOOMOUT,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_VIEW_SCHEME:
      if (IsCmdEnabled(hwnd,IDM_VIEW_SCHEME))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_VIEW_SCHEME,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_VIEW_SCHEMECONFIG:
      if (IsCmdEnabled(hwnd,IDM_VIEW_SCHEMECONFIG))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_VIEW_SCHEMECONFIG,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_FILE_EXIT:
      SendMessage(hwnd,WM_CLOSE,0,0);
      break;


    case IDT_FILE_SAVEAS:
      if (IsCmdEnabled(hwnd,IDM_FILE_SAVEAS))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_FILE_SAVEAS,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_FILE_SAVECOPY:
      if (IsCmdEnabled(hwnd,IDM_FILE_SAVECOPY))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_FILE_SAVECOPY,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_EDIT_CLEAR:
      if (IsCmdEnabled(hwnd,IDM_EDIT_CLEAR))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_EDIT_CLEAR,1),0);
      else
        SendMessage(hwndEdit,SCI_CLEARALL,0,0);
      break;


    case IDT_FILE_PRINT:
      if (IsCmdEnabled(hwnd,IDM_FILE_PRINT))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_FILE_PRINT,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_FILE_OPENFAV:
      if (IsCmdEnabled(hwnd,IDM_FILE_OPENFAV))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_FILE_OPENFAV,1),0);
      else
        MessageBeep(0);
      break;


    case IDT_FILE_ADDTOFAV:
      if (IsCmdEnabled(hwnd,IDM_FILE_ADDTOFAV))
        SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_FILE_ADDTOFAV,1),0);
      else
        MessageBeep(0);
      break;

  }

  return(0);

}


//=============================================================================
//
//  MsgNotify() - Handles WM_NOTIFY
//
//
LRESULT MsgNotify(HWND hwnd,WPARAM wParam,LPARAM lParam)
{

  LPNMHDR pnmh = (LPNMHDR)lParam;
  struct SCNotification* scn = (struct SCNotification*)lParam;

  // The ids of the tooltips are the tab numbers
  if (pnmh->code == TTN_NEEDTEXT && TabBar_NeedText(pnmh))
    return(0);

  switch(pnmh->idFrom)
  {

    case IDC_TABBAR:

      if (pnmh->code == TCN_SELCHANGE)
        DocActivate(Doc_Get(TabCtrl_GetCurSel(hwndTabBar)));
      break;


    case IDC_EDIT:

      // A match found at the caret is gone with any change of the text
      if (pnmh->code == SCN_MODIFIED && (scn->modificationType & (SC_MOD_INSERTTEXT|SC_MOD_DELETETEXT)))
        EditFindForget(pnmh->hwndFrom);

      // Only track the modified state of background tabs
      if (pnmh->hwndFrom != hwndEdit) {
        DOCUMENT *pDoc = Doc_FromEdit(pnmh->hwndFrom);
        if (pDoc && pnmh->code == SCN_MODIFIED)
          Doc_TrackEOLs(pDoc,scn);
        if (pDoc && (pnmh->code == SCN_SAVEPOINTREACHED || pnmh->code == SCN_SAVEPOINTLEFT)) {
          pDoc->bModified = (pnmh->code == SCN_SAVEPOINTLEFT || pDoc->bSavePointLost);
          TabBar_Update(pDoc);
          Session_Changed();
        }
        else if (pnmh->code == SCN_MODIFIED) {
          Session_DocEdited(pDoc);
          if (scn->modificationType & (SC_MOD_INSERTTEXT|SC_MOD_DELETETEXT))
            Preview_TextChanged(pDoc);
        }
        break;
      }

      switch(pnmh->code)
      {
        case SCN_UPDATEUI:

          if (scn->updated & ~(SC_UPDATE_V_SCROLL | SC_UPDATE_H_SCROLL)) {

            UpdateToolbar();
            UpdateStatusbar();

            // Invalidate invalid selections
            // #pragma message("TODO: Remove check for invalid selections once fixed in Scintilla")
            if (SendMessage(hwndEdit,SCI_GETSELECTIONS,0,0) > 1 &&
                SendMessage(hwndEdit,SCI_GETSELECTIONMODE,0,0) != SC_SEL_RECTANGLE) {
              int iCurPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
              SendMessage(hwndEdit,WM_CANCELMODE,0,0);
              SendMessage(hwndEdit,SCI_CLEARSELECTIONS,0,0);
              SendMessage(hwndEdit,SCI_SETSELECTION,(WPARAM)iCurPos,(LPARAM)iCurPos);
            }

            // Brace Match
            if (bMatchBraces)
            {
              int iPos;
              char c;

              int iEndStyled = (int)SendMessage(hwndEdit,SCI_GETENDSTYLED,0,0);
              if (iEndStyled < (int)SendMessage(hwndEdit,SCI_GETLENGTH,0,0)) {
                int iLine = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,iEndStyled,0);
                int iEndStyled = (int)SendMessage(hwndEdit,SCI_POSITIONFROMLINE,iLine,0);
                SendMessage(hwndEdit,SCI_COLOURISE,iEndStyled,-1);
              }

              iPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
              c = (char)SendMessage(hwndEdit,SCI_GETCHARAT,iPos,0);
              if (StrChrA("()[]{}",c)) {
                int iBrace2 = (int)SendMessage(hwndEdit,SCI_BRACEMATCH,iPos,0);
                if (iBrace2 != -1) {
                  int col1 = (int)SendMessage(hwndEdit,SCI_GETCOLUMN,iPos,0);
                  int col2 = (int)SendMessage(hwndEdit,SCI_GETCOLUMN,iBrace2,0);
                  SendMessage(hwndEdit,SCI_BRACEHIGHLIGHT,iPos,iBrace2);
                  SendMessage(hwndEdit,SCI_SETHIGHLIGHTGUIDE,min(col1,col2),0);
                }
                else {
                  SendMessage(hwndEdit,SCI_BRACEBADLIGHT,iPos,0);
                  SendMessage(hwndEdit,SCI_SETHIGHLIGHTGUIDE,0,0);
                }
              }
              // Try one before
              else
              {
                iPos = (int)SendMessage(hwndEdit,SCI_POSITIONBEFORE,iPos,0);
                c = (char)SendMessage(hwndEdit,SCI_GETCHARAT,iPos,0);
                if (StrChrA("()[]{}",c)) {
                  int iBrace2 = (int)SendMessage(hwndEdit,SCI_BRACEMATCH,iPos,0);
                  if (iBrace2 != -1) {
                    int col1 = (int)SendMessage(hwndEdit,SCI_GETCOLUMN,iPos,0);
                    int col2 = (int)SendMessage(hwndEdit,SCI_GETCOLUMN,iBrace2,0);
                    SendMessage(hwndEdit,SCI_BRACEHIGHLIGHT,iPos,iBrace2);
                    SendMessage(hwndEdit,SCI_SETHIGHLIGHTGUIDE,min(col1,col2),0);
                  }
                  else {
                    SendMessage(hwndEdit,SCI_BRACEBADLIGHT,iPos,0);
                    SendMessage(hwndEdit,SCI_SETHIGHLIGHTGUIDE,0,0);
                  }
                }
                else {
                  SendMessage(hwndEdit,SCI_BRACEHIGHLIGHT,(WPARAM)-1,(LPARAM)-1);
                  SendMessage(hwndEdit,SCI_SETHIGHLIGHTGUIDE,0,0);
                }
              }
            }
          }
          break;

        case SCN_CHARADDED:
          // Auto indent
          if (bAutoIndent && (scn->ch == '\x0D' || scn->ch == '\x0A'))
          {
            // in CRLF mode handle LF only...
            if ((SC_EOL_CRLF == pCurDoc->iEOLMode && scn->ch != '\x0A') || SC_EOL_CRLF != pCurDoc->iEOLMode)
            {
              char *pLineBuf;
              char *pPos;
              //int  iIndentLen;

              int iCurPos    = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
              //int iAnchorPos = (int)SendMessage(hwndEdit,SCI_GETANCHOR,0,0);
              int iCurLine = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,(WPARAM)iCurPos,0);
              //int iLineLength = (int)SendMessage(hwndEdit,SCI_LINELENGTH,iCurLine,0);
              //int iIndentBefore = (int)SendMessage(hwndEdit,SCI_GETLINEINDENTATION,(WPARAM)iCurLine-1,0);

              if (iCurLine > 0/* && iLineLength <= 2*/)
              {
                int iPrevLineLength = (int)SendMessage(hwndEdit,SCI_LINELENGTH,iCurLine-1,0);
                if (pLineBuf = GlobalAlloc(GPTR,iPrevLineLength+1))
                {
                  SendMessage(hwndEdit,SCI_GETLINE,iCurLine-1,(LPARAM)pLineBuf);
                  *(pLineBuf+iPrevLineLength) = '\0';
                  for (pPos = pLineBuf; *pPos; pPos++) {
                    if (*pPos != ' ' && *pPos != '\t')
                      *pPos = '\0';
                  }
                  if (*pLineBuf) {
                    //int iPrevLineStartPos;
                    //int iPrevLineEndPos;
                    //int iPrevLineIndentPos;

                    SendMessage(hwndEdit,SCI_BEGINUNDOACTION,0,0);
                    SendMessage(hwndEdit,SCI_ADDTEXT,lstrlenA(pLineBuf),(LPARAM)pLineBuf);
                    SendMessage(hwndEdit,SCI_ENDUNDOACTION,0,0);

                    //iPrevLineStartPos  = (int)SendMessage(hwndEdit,SCI_POSITIONFROMLINE,(WPARAM)iCurLine-1,0);
                    //iPrevLineEndPos    = (int)SendMessage(hwndEdit,SCI_GETLINEENDPOSITION,(WPARAM)iCurLine-1,0);
                    //iPrevLineIndentPos = (int)SendMessage(hwndEdit,SCI_GETLINEINDENTPOSITION,(WPARAM)iCurLine-1,0);

                    //if (iPrevLineEndPos == iPrevLineIndentPos) {
                    //  SendMessage(hwndEdit,SCI_BEGINUNDOACTION,0,0);
                    //  SendMessage(hwndEdit,SCI_SETTARGETSTART,(WPARAM)iPrevLineStartPos,0);
                    //  SendMessage(hwndEdit,SCI_SETTARGETEND,(WPARAM)iPrevLineEndPos,0);
                    //  SendMessage(hwndEdit,SCI_REPLACETARGET,0,(LPARAM)"");
                    //  SendMessage(hwndEdit,SCI_ENDUNDOACTION,0,0);
                    //}
                  }
                  GlobalFree(pLineBuf);
                  //int iIndent = (int)SendMessage(hwndEdit,SCI_GETLINEINDENTATION,(WPARAM)iCurLine,0);
                  //SendMessage(hwndEdit,SCI_SETLINEINDENTATION,(WPARAM)iCurLine,(LPARAM)iIndentBefore);
                  //iIndentLen = /*- iIndent +*/ SendMessage(hwndEdit,SCI_GETLINEINDENTATION,(WPARAM)iCurLine,0);
                  //if (iIndentLen > 0)
                  //  SendMessage(hwndEdit,SCI_SETSEL,(WPARAM)iAnchorPos+iIndentLen,(LPARAM)iCurPos+iIndentLen);
                }
              }
            }
          }
          // Auto close tags
          else if (bAutoCloseTags && scn->ch == '>')
          {
            //int iLexer = (int)SendMessage(hwndEdit,SCI_GETLEXER,0,0);
            if (/*iLexer == SCLEX_HTML || iLexer == SCLEX_XML*/ 1)
            {
              char tchBuf[512];
              char tchIns[516] = "</";
              int  cchIns = 2;
              int  iCurPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);
              int  iHelper = iCurPos - (COUNTOF(tchBuf) - 1);
              int  iStartPos = max(0,iHelper);
              int  iSize = iCurPos - iStartPos;

              if (iSize >= 3) {

                struct TextRange tr = { { iStartPos, iCurPos }, tchBuf };
                SendMessage(hwndEdit,SCI_GETTEXTRANGE,0,(LPARAM)&tr);

                if (tchBuf[iSize - 2] != '/') {

                  const char* pBegin = &tchBuf[0];
                  const char* pCur = &tchBuf[iSize - 2];

                  while (pCur > pBegin && *pCur != '<' && *pCur != '>')
                    --pCur;

                  if (*pCur == '<') {
                    pCur++;
                    while (StrChrA(":_-.", *pCur) || IsCharAlphaNumericA(*pCur)) {
                      tchIns[cchIns++] = *pCur;
                      pCur++;
                    }
                  }

                  tchIns[cchIns++] = '>';
                  tchIns[cchIns] = 0;

                  if (cchIns > 3 &&
                      lstrcmpiA(tchIns,"</base>") &&
                      lstrcmpiA(tchIns,"</bgsound>") &&
                      lstrcmpiA(tchIns,"</br>") &&
                      lstrcmpiA(tchIns,"</embed>") &&
                      lstrcmpiA(tchIns,"</hr>") &&
                      lstrcmpiA(tchIns,"</img>") &&
                      lstrcmpiA(tchIns,"</input>") &&
                      lstrcmpiA(tchIns,"</link>") &&
                      lstrcmpiA(tchIns,"</meta>"))
                  {
                    SendMessage(hwndEdit,SCI_BEGINUNDOACTION,0,0);
                    SendMessage(hwndEdit,SCI_REPLACESEL,0,(LPARAM)tchIns);
                    SendMessage(hwndEdit,SCI_SETSEL,iCurPos,iCurPos);
                    SendMessage(hwndEdit,SCI_ENDUNDOACTION,0,0);
                  }
                }
              }
            }
          }
          break;

        case SCN_ZOOM:
          // Each tab has its own zoom, and it's not always the active one
          UpdateLineNumberWidthEx(((LPNMHDR)lParam)->hwndFrom);
          if (((LPNMHDR)lParam)->hwndFrom == hwndEdit)
            UpdateStatusbar();
          break;

        case SCN_MODIFIED:
          Doc_TrackEOLs(pCurDoc,scn);
          UpdateLineNumberWidth();
          Session_DocEdited(pCurDoc);
          if (scn->modificationType & (SC_MOD_INSERTTEXT|SC_MOD_DELETETEXT))
            Preview_TextChanged(pCurDoc);
          break;

        case SCN_SAVEPOINTREACHED:
          pCurDoc->bModified = pCurDoc->bSavePointLost;
          UpdateWindowTitle();
          break;

        case SCN_SAVEPOINTLEFT:
          pCurDoc->bModified = TRUE;
          UpdateWindowTitle();
          break;
      }
      break;


    case IDC_TOOLBAR:

      if (pnmh->code == NM_CUSTOMDRAW && DarkMode_IsActive())
        return DarkMode_ToolbarCustomDraw((LPNMTBCUSTOMDRAW)lParam);

      switch(pnmh->code)
      {

        case TBN_ENDADJUST:
          UpdateToolbar();
          break;

        case TBN_QUERYDELETE:
        case TBN_QUERYINSERT:
          return TRUE;

        case TBN_GETBUTTONINFO:
          {
            if (((LPTBNOTIFY)lParam)->iItem < COUNTOF(tbbMainWnd))
            {
              WCHAR tch[256];
              GetString(tbbMainWnd[((LPTBNOTIFY)lParam)->iItem].idCommand,tch,COUNTOF(tch));
              lstrcpyn(((LPTBNOTIFY)lParam)->pszText,/*StrChr(tch,L'\n')+1*/tch,((LPTBNOTIFY)lParam)->cchText);
              CopyMemory(&((LPTBNOTIFY)lParam)->tbButton,&tbbMainWnd[((LPTBNOTIFY)lParam)->iItem],sizeof(TBBUTTON));
              return TRUE;
            }
          }
          return FALSE;

        case TBN_RESET:
          {
            int i; int c = (int)SendMessage(hwndToolbar,TB_BUTTONCOUNT,0,0);
            for (i = 0; i < c; i++)
              SendMessage(hwndToolbar,TB_DELETEBUTTON,0,0);
            SendMessage(hwndToolbar,TB_ADDBUTTONS,NUMINITIALTOOLS,(LPARAM)tbbMainWnd);
            return(0);
          }

      }
      break;


    case IDC_STATUSBAR:

      switch(pnmh->code)
      {

        case NM_CLICK:
          {
            LPNMMOUSE pnmm = (LPNMMOUSE)lParam;

            switch (pnmm->dwItemSpec)
            {
              case STATUS_EOLMODE:
                if (Doc_HasMixedEOLs(pCurDoc)) {
                  AskEOLs(pCurDoc,TRUE);
                  return TRUE;
                }
                SendMessage(hwndEdit,SCI_CONVERTEOLS,SendMessage(hwndEdit,SCI_GETEOLMODE,0,0),0);
                EditFixPositions(hwndEdit);
                return TRUE;

              default:
                return FALSE;
            }
          }

        case NM_DBLCLK:
          {
            int i;
            LPNMMOUSE pnmm = (LPNMMOUSE)lParam;

            switch (pnmm->dwItemSpec)
            {
              case STATUS_CODEPAGE:
                SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_ENCODING_SELECT,1),0);
                return TRUE;

              case STATUS_EOLMODE:
                if (pCurDoc->iEOLMode == SC_EOL_CRLF)
                  i = IDM_LINEENDINGS_CRLF;
                else if (pCurDoc->iEOLMode == SC_EOL_LF)
                  i = IDM_LINEENDINGS_LF;
                else
                  i = IDM_LINEENDINGS_CR;
                i++;
                if (i > IDM_LINEENDINGS_CR)
                  i = IDM_LINEENDINGS_CRLF;
                SendMessage(hwnd,WM_COMMAND,MAKELONG(i,1),0);
                return TRUE;

              case STATUS_LEXER:
                SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_VIEW_SCHEME,1),0);
                return TRUE;

              case STATUS_OVRMODE:
                SendMessage(hwndEdit,SCI_EDITTOGGLEOVERTYPE,0,0);
                return TRUE;

              case STATUS_ZOOM:
                SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_VIEW_RESETZOOM,1),0);
                return TRUE;

              default:
                return FALSE;
            }
          }
          break;

      }
      break;


    default:

      switch(pnmh->code)
      {

        case TTN_NEEDTEXT:
          {
            WCHAR tch[256];

            if (((LPTOOLTIPTEXT)lParam)->uFlags & TTF_IDISHWND)
            {
              ;
            }

            else
            {
              GetString((UINT)pnmh->idFrom,tch,COUNTOF(tch));
              lstrcpyn(((LPTOOLTIPTEXT)lParam)->szText,/*StrChr(tch,L'\n')+1*/tch,80);
            }
          }
          break;

      }
      break;

  }


  return(0);

}


//=============================================================================
//
//  LoadSettings()
//
//
void LoadSettings()
{
  WCHAR *pIniSection = LocalAlloc(LPTR,sizeof(WCHAR)*32*1024);
  int   cchIniSection = (int)LocalSize(pIniSection)/sizeof(WCHAR);

  LoadIniSection(L"Settings",pIniSection,cchIniSection);

  bSaveSettings =
    IniSectionGetInt(pIniSection,L"SaveSettings",1);
  if (bSaveSettings) bSaveSettings = 1;

  bSaveRecentFiles =
    IniSectionGetInt(pIniSection,L"SaveRecentFiles",0);
  if (bSaveRecentFiles) bSaveRecentFiles = 1;

  bSaveFindReplace =
    IniSectionGetInt(pIniSection,L"SaveFindReplace",0);
  if (bSaveFindReplace) bSaveFindReplace = 1;

  efrData.bFindClose = IniSectionGetInt(pIniSection,L"CloseFind",0);
  if (efrData.bFindClose) efrData.bReplaceClose = TRUE;

  efrData.bReplaceClose = IniSectionGetInt(pIniSection,L"CloseReplace",0);
  if (efrData.bReplaceClose) efrData.bReplaceClose = TRUE;

  efrData.bNoFindWrap = IniSectionGetInt(pIniSection,L"NoFindWrap",0);
  if (efrData.bNoFindWrap) efrData.bNoFindWrap = TRUE;

  efrData.bAllTabs = IniSectionGetInt(pIniSection,L"FindAllTabs",0);
  if (efrData.bAllTabs) efrData.bAllTabs = TRUE;

  iFindAllHeight = max(IniSectionGetInt(pIniSection,L"FindAllHeight",0),0);

  iPreviewSplit = max(min(IniSectionGetInt(pIniSection,L"PreviewSplit",50),90),10);
  iPreviewZoom = max(min(IniSectionGetInt(pIniSection,L"PreviewZoom",100),300),50);

  if (!IniSectionGetString(pIniSection,L"OpenWithDir",L"",
        tchOpenWithDir,COUNTOF(tchOpenWithDir)))
    SHGetSpecialFolderPath(NULL,tchOpenWithDir,CSIDL_DESKTOPDIRECTORY,TRUE);
  else
    PathAbsoluteFromApp(tchOpenWithDir,NULL,COUNTOF(tchOpenWithDir),TRUE);

  if (!IniSectionGetString(pIniSection,L"Favorites",L"",
        tchFavoritesDir,COUNTOF(tchFavoritesDir)))
    SHGetFolderPath(NULL,CSIDL_PERSONAL,NULL,SHGFP_TYPE_CURRENT,tchFavoritesDir);
  else
    PathAbsoluteFromApp(tchFavoritesDir,NULL,COUNTOF(tchFavoritesDir),TRUE);

  iPathNameFormat = IniSectionGetInt(pIniSection,L"PathNameFormat",0);
  iPathNameFormat = max(min(iPathNameFormat,2),0);

  pCurDoc->fWordWrap = IniSectionGetInt(pIniSection,L"WordWrap",0);
  if (pCurDoc->fWordWrap) pCurDoc->fWordWrap = 1;
  fWordWrapG = pCurDoc->fWordWrap;

  iWordWrapMode = IniSectionGetInt(pIniSection,L"WordWrapMode",0);
  iWordWrapMode = max(min(iWordWrapMode,1),0);

  iWordWrapIndent = IniSectionGetInt(pIniSection,L"WordWrapIndent",0);
  iWordWrapIndent = max(min(iWordWrapIndent,6),0);

  iWordWrapSymbols = IniSectionGetInt(pIniSection,L"WordWrapSymbols",22);
  iWordWrapSymbols = max(min(iWordWrapSymbols%10,2),0)+max(min((iWordWrapSymbols%100-iWordWrapSymbols%10)/10,2),0)*10;

  bShowWordWrapSymbols = IniSectionGetInt(pIniSection,L"ShowWordWrapSymbols",0);
  if (bShowWordWrapSymbols) bShowWordWrapSymbols = 1;

  bMatchBraces = IniSectionGetInt(pIniSection,L"MatchBraces",1);
  if (bMatchBraces) bMatchBraces = 1;

  bAutoCloseTags = IniSectionGetInt(pIniSection,L"AutoCloseTags",0);
  if (bAutoCloseTags) bAutoCloseTags = 1;

  bHiliteCurrentLine = IniSectionGetInt(pIniSection,L"HighlightCurrentLine",0);
  if (bHiliteCurrentLine) bHiliteCurrentLine = 1;

  bAutoIndent = IniSectionGetInt(pIniSection,L"AutoIndent",1);
  if (bAutoIndent) bAutoIndent = 1;

  bShowIndentGuides = IniSectionGetInt(pIniSection,L"ShowIndentGuides",0);
  if (bShowIndentGuides) bShowIndentGuides = 1;

  pCurDoc->bTabsAsSpaces = IniSectionGetInt(pIniSection,L"TabsAsSpaces",1);
  if (pCurDoc->bTabsAsSpaces) pCurDoc->bTabsAsSpaces = 1;
  bTabsAsSpacesG = pCurDoc->bTabsAsSpaces;

  pCurDoc->bTabIndents = IniSectionGetInt(pIniSection,L"TabIndents",1);
  if (pCurDoc->bTabIndents) pCurDoc->bTabIndents = 1;
  bTabIndentsG = pCurDoc->bTabIndents;

  bBackspaceUnindents = IniSectionGetInt(pIniSection,L"BackspaceUnindents",0);
  if (bBackspaceUnindents) bBackspaceUnindents = 1;

  pCurDoc->iTabWidth = IniSectionGetInt(pIniSection,L"TabWidth",2);
  pCurDoc->iTabWidth = max(min(pCurDoc->iTabWidth,256),1);
  iTabWidthG = pCurDoc->iTabWidth;

  pCurDoc->iIndentWidth = IniSectionGetInt(pIniSection,L"IndentWidth",0);
  pCurDoc->iIndentWidth = max(min(pCurDoc->iIndentWidth,256),0);
  iIndentWidthG = pCurDoc->iIndentWidth;

  bMarkLongLines = IniSectionGetInt(pIniSection,L"MarkLongLines",0);
  if (bMarkLongLines) bMarkLongLines = 1;

  pCurDoc->iLongLinesLimit = IniSectionGetInt(pIniSection,L"LongLinesLimit",72);
  pCurDoc->iLongLinesLimit = max(min(pCurDoc->iLongLinesLimit,4096),0);
  iLongLinesLimitG = pCurDoc->iLongLinesLimit;

  iLongLineMode = IniSectionGetInt(pIniSection,L"LongLineMode",EDGE_LINE);
  iLongLineMode = max(min(iLongLineMode,EDGE_BACKGROUND),EDGE_LINE);

  bShowSelectionMargin = IniSectionGetInt(pIniSection,L"ShowSelectionMargin",0);
  if (bShowSelectionMargin) bShowSelectionMargin = 1;

  bShowLineNumbers = IniSectionGetInt(pIniSection,L"ShowLineNumbers",1);
  if (bShowLineNumbers) bShowLineNumbers = 1;

  bViewWhiteSpace = IniSectionGetInt(pIniSection,L"ViewWhiteSpace",0);
  if (bViewWhiteSpace) bViewWhiteSpace = 1;

  bViewEOLs = IniSectionGetInt(pIniSection,L"ViewEOLs",0);
  if (bViewEOLs) bViewEOLs = 1;

  iDefaultEncoding = IniSectionGetInt(pIniSection,L"DefaultEncoding",0);
  iDefaultEncoding = Encoding_MapIniSetting(TRUE,iDefaultEncoding);
  if (!Encoding_IsValid(iDefaultEncoding)) iDefaultEncoding = CPI_DEFAULT;

  bSkipUnicodeDetection = IniSectionGetInt(pIniSection,L"SkipUnicodeDetection",0);
  if (bSkipUnicodeDetection) bSkipUnicodeDetection = 1;

  bLoadASCIIasUTF8 = IniSectionGetInt(pIniSection,L"LoadASCIIasUTF8",0);
  if (bLoadASCIIasUTF8) bLoadASCIIasUTF8 = 1;

  bNoEncodingTags = IniSectionGetInt(pIniSection,L"NoEncodingTags",0);
  if (bNoEncodingTags) bNoEncodingTags = 1;

  iDefaultEOLMode = IniSectionGetInt(pIniSection,L"DefaultEOLMode",0);
  iDefaultEOLMode = max(min(iDefaultEOLMode,2),0);

  bFixLineEndings = IniSectionGetInt(pIniSection,L"FixLineEndings",1);
  if (bFixLineEndings) bFixLineEndings = 1;

  bAutoStripBlanks = IniSectionGetInt(pIniSection,L"FixTrailingBlanks",0);
  if (bAutoStripBlanks) bAutoStripBlanks = 1;

  iPrintHeader = IniSectionGetInt(pIniSection,L"PrintHeader",1);
  iPrintHeader = max(min(iPrintHeader,3),0);

  iPrintFooter = IniSectionGetInt(pIniSection,L"PrintFooter",0);
  iPrintFooter = max(min(iPrintFooter,1),0);

  iPrintColor = IniSectionGetInt(pIniSection,L"PrintColorMode",3);
  iPrintColor = max(min(iPrintColor,4),0);

  iPrintZoom = IniSectionGetInt(pIniSection,L"PrintZoom",10)-10;
  iPrintZoom = max(min(iPrintZoom,20),-10);

  pagesetupMargin.left = IniSectionGetInt(pIniSection,L"PrintMarginLeft",-1);
  pagesetupMargin.left = max(pagesetupMargin.left,-1);

  pagesetupMargin.top = IniSectionGetInt(pIniSection,L"PrintMarginTop",-1);
  pagesetupMargin.top = max(pagesetupMargin.top,-1);

  pagesetupMargin.right = IniSectionGetInt(pIniSection,L"PrintMarginRight",-1);
  pagesetupMargin.right = max(pagesetupMargin.right,-1);

  pagesetupMargin.bottom = IniSectionGetInt(pIniSection,L"PrintMarginBottom",-1);
  pagesetupMargin.bottom = max(pagesetupMargin.bottom,-1);

  bSaveBeforeRunningTools = IniSectionGetInt(pIniSection,L"SaveBeforeRunningTools",0);
  if (bSaveBeforeRunningTools) bSaveBeforeRunningTools = 1;

  iFileWatchingMode = IniSectionGetInt(pIniSection,L"FileWatchingMode",1);
  iFileWatchingMode = max(min(iFileWatchingMode,2),0);

  bResetFileWatching = IniSectionGetInt(pIniSection,L"ResetFileWatching",0);
  if (bResetFileWatching) bResetFileWatching = 1;

  iEscFunction = IniSectionGetInt(pIniSection,L"EscFunction",0);
  iEscFunction = max(min(iEscFunction,2),0);

  bAlwaysOnTop = IniSectionGetInt(pIniSection,L"AlwaysOnTop",0);
  if (bAlwaysOnTop) bAlwaysOnTop = 1;

  bMinimizeToTray = IniSectionGetInt(pIniSection,L"MinimizeToTray",0);
  if (bMinimizeToTray) bMinimizeToTray = 1;

  bRecentTabOrder = IniSectionGetInt(pIniSection,L"RecentTabOrder",0);
  if (bRecentTabOrder) bRecentTabOrder = 1;

  bTransparentMode = IniSectionGetInt(pIniSection,L"TransparentMode",0);
  if (bTransparentMode) bTransparentMode = 1;

  // Check if SetLayeredWindowAttributes() is available
  bTransparentModeAvailable =
    (GetProcAddress(GetModuleHandle(L"User32"),"SetLayeredWindowAttributes") != NULL);

  IniSectionGetString(pIniSection,L"ToolbarButtons",L"",
    tchToolbarButtons,COUNTOF(tchToolbarButtons));

  bShowToolbar = IniSectionGetInt(pIniSection,L"ShowToolbar",1);
  if (bShowToolbar) bShowToolbar = 1;

  iToolbarIconSize = IniSectionGetInt(pIniSection,L"ToolbarIconSize",0);
  if (iToolbarIconSize != 16 && iToolbarIconSize != 24 && iToolbarIconSize != 32 && iToolbarIconSize != 42)
    iToolbarIconSize = 0;

  iColorMode = IniSectionGetInt(pIniSection,L"ColorMode",COLORMODE_LIGHT);
  if (iColorMode != COLORMODE_DARK && iColorMode != COLORMODE_SYSTEM)
    iColorMode = COLORMODE_LIGHT;

  bShowStatusbar = IniSectionGetInt(pIniSection,L"ShowStatusbar",1);
  if (bShowStatusbar) bShowStatusbar = 1;

  cxEncodingDlg = IniSectionGetInt(pIniSection,L"EncodingDlgSizeX",256);
  cxEncodingDlg = max(cxEncodingDlg,0);

  cyEncodingDlg = IniSectionGetInt(pIniSection,L"EncodingDlgSizeY",262);
  cyEncodingDlg = max(cyEncodingDlg,0);

  cxRecodeDlg = IniSectionGetInt(pIniSection,L"RecodeDlgSizeX",256);
  cxRecodeDlg = max(cxRecodeDlg,0);

  cyRecodeDlg = IniSectionGetInt(pIniSection,L"RecodeDlgSizeY",262);
  cyRecodeDlg = max(cyRecodeDlg,0);

  cxFileMRUDlg = IniSectionGetInt(pIniSection,L"FileMRUDlgSizeX",412);
  cxFileMRUDlg = max(cxFileMRUDlg,0);

  cyFileMRUDlg = IniSectionGetInt(pIniSection,L"FileMRUDlgSizeY",376);
  cyFileMRUDlg = max(cyFileMRUDlg,0);

  cxOpenWithDlg = IniSectionGetInt(pIniSection,L"OpenWithDlgSizeX",384);
  cxOpenWithDlg = max(cxOpenWithDlg,0);

  cyOpenWithDlg = IniSectionGetInt(pIniSection,L"OpenWithDlgSizeY",386);
  cyOpenWithDlg = max(cyOpenWithDlg,0);

  cxFavoritesDlg = IniSectionGetInt(pIniSection,L"FavoritesDlgSizeX",334);
  cxFavoritesDlg = max(cxFavoritesDlg,0);

  cyFavoritesDlg = IniSectionGetInt(pIniSection,L"FavoritesDlgSizeY",316);
  cyFavoritesDlg = max(cyFavoritesDlg,0);

  xFindReplaceDlg = IniSectionGetInt(pIniSection,L"FindReplaceDlgPosX",0);
  yFindReplaceDlg = IniSectionGetInt(pIniSection,L"FindReplaceDlgPosY",0);

  LoadIniSection(L"Settings2",pIniSection,cchIniSection);

  bStickyWinPos = IniSectionGetInt(pIniSection,L"StickyWindowPosition",0);
  if (bStickyWinPos) bStickyWinPos = 1;

  IniSectionGetString(pIniSection,L"DefaultExtension",L"txt",
    tchDefaultExtension,COUNTOF(tchDefaultExtension));
  StrTrim(tchDefaultExtension,L" \t.\"");

  IniSectionGetString(pIniSection,L"DefaultDirectory",L"",
    tchDefaultDir,COUNTOF(tchDefaultDir));

  ZeroMemory(tchFileDlgFilters,sizeof(WCHAR)*COUNTOF(tchFileDlgFilters));
  IniSectionGetString(pIniSection,L"FileDlgFilters",L"",
    tchFileDlgFilters,COUNTOF(tchFileDlgFilters)-2);

  dwFileCheckInverval = IniSectionGetInt(pIniSection,L"FileCheckInverval",2000);
  dwAutoReloadTimeout = IniSectionGetInt(pIniSection,L"AutoReloadTimeout",2000);

  LoadIniSection(L"Toolbar Images",pIniSection,cchIniSection);
  IniSectionGetString(pIniSection,L"BitmapDefault",L"",
    tchToolbarBitmap,COUNTOF(tchToolbarBitmap));
  IniSectionGetString(pIniSection,L"BitmapHot",L"",
    tchToolbarBitmapHot,COUNTOF(tchToolbarBitmap));
  IniSectionGetString(pIniSection,L"BitmapDisabled",L"",
    tchToolbarBitmapDisabled,COUNTOF(tchToolbarBitmap));

  if (!flagPosParam /*|| bStickyWinPos*/) { // ignore window position if /p was specified

    WCHAR tchPosX[32], tchPosY[32], tchSizeX[32], tchSizeY[32], tchMaximized[32];

    int ResX = GetSystemMetrics(SM_CXSCREEN);
    int ResY = GetSystemMetrics(SM_CYSCREEN);

    wsprintf(tchPosX,L"%ix%i PosX",ResX,ResY);
    wsprintf(tchPosY,L"%ix%i PosY",ResX,ResY);
    wsprintf(tchSizeX,L"%ix%i SizeX",ResX,ResY);
    wsprintf(tchSizeY,L"%ix%i SizeY",ResX,ResY);
    wsprintf(tchMaximized,L"%ix%i Maximized",ResX,ResY);

    LoadIniSection(L"Window",pIniSection,cchIniSection);

    wi.x = IniSectionGetInt(pIniSection,tchPosX,CW_USEDEFAULT);
    wi.y = IniSectionGetInt(pIniSection,tchPosY,CW_USEDEFAULT);
    wi.cx = IniSectionGetInt(pIniSection,tchSizeX,CW_USEDEFAULT);
    wi.cy = IniSectionGetInt(pIniSection,tchSizeY,CW_USEDEFAULT);
    wi.max = IniSectionGetInt(pIniSection,tchMaximized,0);
    if (wi.max) wi.max = 1;
  }

  LocalFree(pIniSection);

  iDefaultCodePage = 0; {
    int acp = GetACP();
    if (acp == 932 || acp == 936 || acp == 949 || acp == 950 || acp == 1361)
      iDefaultCodePage = acp;
  }

  {
    CHARSETINFO ci;
    if (TranslateCharsetInfo((DWORD*)(UINT_PTR)iDefaultCodePage,&ci,TCI_SRCCODEPAGE))
      iDefaultCharSet = ci.ciCharset;
    else
      iDefaultCharSet = ANSI_CHARSET;
  }

  // Scintilla Styles
  Style_Load();

}


//=============================================================================
//
//  SaveSettings()
//
//
void SaveSettings(BOOL bSaveSettingsNow)
{
  WCHAR *pIniSection = NULL;
  int   cchIniSection = 0;

  WCHAR wchTmp[MAX_PATH];

  if (lstrlen(szIniFile) == 0)
    return;

  CreateIniFile();

  if (!bSaveSettings && !bSaveSettingsNow) {
    IniSetInt(L"Settings",L"SaveSettings",bSaveSettings);
    return;
  }

  pIniSection = LocalAlloc(LPTR,sizeof(WCHAR)*32*1024);
  cchIniSection = (int)LocalSize(pIniSection)/sizeof(WCHAR);

  IniSectionSetInt(pIniSection,L"SaveSettings",bSaveSettings);
  IniSectionSetInt(pIniSection,L"SaveRecentFiles",bSaveRecentFiles);
  IniSectionSetInt(pIniSection,L"SaveFindReplace",bSaveFindReplace);
  IniSectionSetInt(pIniSection,L"CloseFind",efrData.bFindClose);
  IniSectionSetInt(pIniSection,L"CloseReplace",efrData.bReplaceClose);
  IniSectionSetInt(pIniSection,L"NoFindWrap",efrData.bNoFindWrap);
  IniSectionSetInt(pIniSection,L"FindAllTabs",efrData.bAllTabs);
  IniSectionSetInt(pIniSection,L"FindAllHeight",iFindAllHeight);
  IniSectionSetInt(pIniSection,L"PreviewSplit",iPreviewSplit);
  IniSectionSetInt(pIniSection,L"PreviewZoom",iPreviewZoom);
  PathRelativeToApp(tchOpenWithDir,wchTmp,COUNTOF(wchTmp),FALSE,TRUE,flagPortableMyDocs);
  IniSectionSetString(pIniSection,L"OpenWithDir",wchTmp);
  PathRelativeToApp(tchFavoritesDir,wchTmp,COUNTOF(wchTmp),FALSE,TRUE,flagPortableMyDocs);
  IniSectionSetString(pIniSection,L"Favorites",wchTmp);
  IniSectionSetInt(pIniSection,L"PathNameFormat",iPathNameFormat);
  IniSectionSetInt(pIniSection,L"WordWrap",fWordWrapG);
  IniSectionSetInt(pIniSection,L"WordWrapMode",iWordWrapMode);
  IniSectionSetInt(pIniSection,L"WordWrapIndent",iWordWrapIndent);
  IniSectionSetInt(pIniSection,L"WordWrapSymbols",iWordWrapSymbols);
  IniSectionSetInt(pIniSection,L"ShowWordWrapSymbols",bShowWordWrapSymbols);
  IniSectionSetInt(pIniSection,L"MatchBraces",bMatchBraces);
  IniSectionSetInt(pIniSection,L"AutoCloseTags",bAutoCloseTags);
  IniSectionSetInt(pIniSection,L"HighlightCurrentLine",bHiliteCurrentLine);
  IniSectionSetInt(pIniSection,L"AutoIndent",bAutoIndent);
  IniSectionSetInt(pIniSection,L"ShowIndentGuides",bShowIndentGuides);
  IniSectionSetInt(pIniSection,L"TabsAsSpaces",bTabsAsSpacesG);
  IniSectionSetInt(pIniSection,L"TabIndents",bTabIndentsG);
  IniSectionSetInt(pIniSection,L"BackspaceUnindents",bBackspaceUnindents);
  IniSectionSetInt(pIniSection,L"TabWidth",iTabWidthG);
  IniSectionSetInt(pIniSection,L"IndentWidth",iIndentWidthG);
  IniSectionSetInt(pIniSection,L"MarkLongLines",bMarkLongLines);
  IniSectionSetInt(pIniSection,L"LongLinesLimit",iLongLinesLimitG);
  IniSectionSetInt(pIniSection,L"LongLineMode",iLongLineMode);
  IniSectionSetInt(pIniSection,L"ShowSelectionMargin",bShowSelectionMargin);
  IniSectionSetInt(pIniSection,L"ShowLineNumbers",bShowLineNumbers);
  IniSectionSetInt(pIniSection,L"ViewWhiteSpace",bViewWhiteSpace);
  IniSectionSetInt(pIniSection,L"ViewEOLs",bViewEOLs);
  IniSectionSetInt(pIniSection,L"DefaultEncoding",Encoding_MapIniSetting(FALSE,iDefaultEncoding));
  IniSectionSetInt(pIniSection,L"SkipUnicodeDetection",bSkipUnicodeDetection);
  IniSectionSetInt(pIniSection,L"LoadASCIIasUTF8",bLoadASCIIasUTF8);
  IniSectionSetInt(pIniSection,L"NoEncodingTags",bNoEncodingTags);
  IniSectionSetInt(pIniSection,L"DefaultEOLMode",iDefaultEOLMode);
  IniSectionSetInt(pIniSection,L"FixLineEndings",bFixLineEndings);
  IniSectionSetInt(pIniSection,L"FixTrailingBlanks",bAutoStripBlanks);
  IniSectionSetInt(pIniSection,L"PrintHeader",iPrintHeader);
  IniSectionSetInt(pIniSection,L"PrintFooter",iPrintFooter);
  IniSectionSetInt(pIniSection,L"PrintColorMode",iPrintColor);
  IniSectionSetInt(pIniSection,L"PrintZoom",iPrintZoom+10);
  IniSectionSetInt(pIniSection,L"PrintMarginLeft",pagesetupMargin.left);
  IniSectionSetInt(pIniSection,L"PrintMarginTop",pagesetupMargin.top);
  IniSectionSetInt(pIniSection,L"PrintMarginRight",pagesetupMargin.right);
  IniSectionSetInt(pIniSection,L"PrintMarginBottom",pagesetupMargin.bottom);
  IniSectionSetInt(pIniSection,L"SaveBeforeRunningTools",bSaveBeforeRunningTools);
  IniSectionSetInt(pIniSection,L"FileWatchingMode",iFileWatchingMode);
  IniSectionSetInt(pIniSection,L"ResetFileWatching",bResetFileWatching);
  IniSectionSetInt(pIniSection,L"EscFunction",iEscFunction);
  IniSectionSetInt(pIniSection,L"AlwaysOnTop",bAlwaysOnTop);
  IniSectionSetInt(pIniSection,L"MinimizeToTray",bMinimizeToTray);
  IniSectionSetInt(pIniSection,L"RecentTabOrder",bRecentTabOrder);
  IniSectionSetInt(pIniSection,L"TransparentMode",bTransparentMode);
  Toolbar_GetButtons(hwndToolbar,IDT_FILE_NEW,tchToolbarButtons,COUNTOF(tchToolbarButtons));
  IniSectionSetString(pIniSection,L"ToolbarButtons",tchToolbarButtons);
  IniSectionSetInt(pIniSection,L"ShowToolbar",bShowToolbar);
  IniSectionSetInt(pIniSection,L"ToolbarIconSize",iToolbarIconSize);
  IniSectionSetInt(pIniSection,L"ColorMode",iColorMode);
  IniSectionSetInt(pIniSection,L"ShowStatusbar",bShowStatusbar);
  IniSectionSetInt(pIniSection,L"EncodingDlgSizeX",cxEncodingDlg);
  IniSectionSetInt(pIniSection,L"EncodingDlgSizeY",cyEncodingDlg);
  IniSectionSetInt(pIniSection,L"RecodeDlgSizeX",cxRecodeDlg);
  IniSectionSetInt(pIniSection,L"RecodeDlgSizeY",cyRecodeDlg);
  IniSectionSetInt(pIniSection,L"FileMRUDlgSizeX",cxFileMRUDlg);
  IniSectionSetInt(pIniSection,L"FileMRUDlgSizeY",cyFileMRUDlg);
  IniSectionSetInt(pIniSection,L"OpenWithDlgSizeX",cxOpenWithDlg);
  IniSectionSetInt(pIniSection,L"OpenWithDlgSizeY",cyOpenWithDlg);
  IniSectionSetInt(pIniSection,L"FavoritesDlgSizeX",cxFavoritesDlg);
  IniSectionSetInt(pIniSection,L"FavoritesDlgSizeY",cyFavoritesDlg);
  IniSectionSetInt(pIniSection,L"FindReplaceDlgPosX",xFindReplaceDlg);
  IniSectionSetInt(pIniSection,L"FindReplaceDlgPosY",yFindReplaceDlg);

  SaveIniSection(L"Settings",pIniSection);
  LocalFree(pIniSection);

  /*
    SaveSettingsNow(): query Window Dimensions
  */

  if (bSaveSettingsNow)
  {
    WINDOWPLACEMENT wndpl;

    // GetWindowPlacement
    wndpl.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(hwndMain,&wndpl);

    wi.x = wndpl.rcNormalPosition.left;
    wi.y = wndpl.rcNormalPosition.top;
    wi.cx = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
    wi.cy = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;
    wi.max = (IsZoomed(hwndMain) || (wndpl.flags & WPF_RESTORETOMAXIMIZED));
  }

  if (!IniGetInt(L"Settings2",L"StickyWindowPosition",0)) {

    WCHAR tchPosX[32], tchPosY[32], tchSizeX[32], tchSizeY[32], tchMaximized[32];

    int ResX = GetSystemMetrics(SM_CXSCREEN);
    int ResY = GetSystemMetrics(SM_CYSCREEN);

    wsprintf(tchPosX,L"%ix%i PosX",ResX,ResY);
    wsprintf(tchPosY,L"%ix%i PosY",ResX,ResY);
    wsprintf(tchSizeX,L"%ix%i SizeX",ResX,ResY);
    wsprintf(tchSizeY,L"%ix%i SizeY",ResX,ResY);
    wsprintf(tchMaximized,L"%ix%i Maximized",ResX,ResY);

    IniSetInt(L"Window",tchPosX,wi.x);
    IniSetInt(L"Window",tchPosY,wi.y);
    IniSetInt(L"Window",tchSizeX,wi.cx);
    IniSetInt(L"Window",tchSizeY,wi.cy);
    IniSetInt(L"Window",tchMaximized,wi.max);
  }

  // Scintilla Styles
  Style_Save();

}


//=============================================================================
//
//  ParseCommandLine()
//
//
void ParseCommandLine()
{

  LPWSTR lp1,lp2,lp3;
  BOOL bContinue = TRUE;
  BOOL bIsFileArg = FALSE;
  BOOL bIsNotepadReplacement = FALSE;

  LPWSTR lpCmdLine = GetCommandLine();

  if (lstrlen(lpCmdLine) == 0)
    return;

  // Good old console can also send args separated by Tabs
  StrTab2Space(lpCmdLine);

  lp1 = LocalAlloc(LPTR,sizeof(WCHAR)*(lstrlen(lpCmdLine) + 1));
  lp2 = LocalAlloc(LPTR,sizeof(WCHAR)*(lstrlen(lpCmdLine) + 1));
  lp3 = LocalAlloc(LPTR,sizeof(WCHAR)*(lstrlen(lpCmdLine) + 1));

  // Start with 2nd argument
  ExtractFirstArgument(lpCmdLine,lp1,lp3);

  while (bContinue && ExtractFirstArgument(lp3,lp1,lp2))
  {

    // options
    if (!bIsFileArg && lstrcmp(lp1,L"+") == 0) {
      flagMultiFileArg = 2;
      bIsFileArg = TRUE;
    }

    else if (!bIsFileArg && lstrcmp(lp1,L"-") == 0) {
      flagMultiFileArg = 1;
      bIsFileArg = TRUE;
    }

    else if (!bIsFileArg && ((*lp1 == L'/') || (*lp1 == L'-')))
    {

      // LTrim
      StrLTrim(lp1,L"-/");

      // Encoding
      if (lstrcmpi(lp1,L"ANSI") == 0 || lstrcmpi(lp1,L"A") == 0 || lstrcmpi(lp1,L"MBCS") == 0)
        flagSetEncoding = IDM_ENCODING_ANSI-IDM_ENCODING_ANSI + 1;
      else if (lstrcmpi(lp1,L"UNICODE") == 0 || lstrcmpi(lp1,L"W") == 0)
        flagSetEncoding = IDM_ENCODING_UNICODE-IDM_ENCODING_ANSI + 1;
      else if (lstrcmpi(lp1,L"UNICODEBE") == 0 || lstrcmpi(lp1,L"UNICODE-BE") == 0)
        flagSetEncoding = IDM_ENCODING_UNICODEREV-IDM_ENCODING_ANSI + 1;
      else if (lstrcmpi(lp1,L"UTF8") == 0 || lstrcmpi(lp1,L"UTF-8") == 0)
        flagSetEncoding = IDM_ENCODING_UTF8-IDM_ENCODING_ANSI + 1;
      else if (lstrcmpi(lp1,L"UTF8SIG") == 0 || lstrcmpi(lp1,L"UTF-8SIG") == 0 ||
               lstrcmpi(lp1,L"UTF8SIGNATURE") == 0 || lstrcmpi(lp1,L"UTF-8SIGNATURE") == 0 ||
               lstrcmpi(lp1,L"UTF8-SIGNATURE") == 0 || lstrcmpi(lp1,L"UTF-8-SIGNATURE") == 0)
        flagSetEncoding = IDM_ENCODING_UTF8SIGN-IDM_ENCODING_ANSI + 1;

      // EOL Mode
      else if (lstrcmpi(lp1,L"CRLF") == 0 || lstrcmpi(lp1,L"CR+LF") == 0)
        flagSetEOLMode = IDM_LINEENDINGS_CRLF-IDM_LINEENDINGS_CRLF + 1;
      else if (lstrcmpi(lp1,L"LF") == 0)
        flagSetEOLMode = IDM_LINEENDINGS_LF-IDM_LINEENDINGS_CRLF + 1;
      else if (lstrcmpi(lp1,L"CR") == 0)
        flagSetEOLMode = IDM_LINEENDINGS_CR-IDM_LINEENDINGS_CRLF + 1;

      // Shell integration
      else if (StrCmpNI(lp1,L"appid=",CSTRLEN(L"appid=")) == 0) {
        StrCpyN(g_wchAppUserModelID,lp1+CSTRLEN(L"appid="),COUNTOF(g_wchAppUserModelID));
        StrTrim(g_wchAppUserModelID,L" ");
        if (lstrlen(g_wchAppUserModelID) == 0)
          lstrcpy(g_wchAppUserModelID,L"(default)");
      }
      else if (StrCmpNI(lp1,L"sysmru=",CSTRLEN(L"sysmru=")) == 0) {
        WCHAR wch[8];
        StrCpyN(wch,lp1+CSTRLEN(L"sysmru="),COUNTOF(wch));
        StrTrim(wch,L" ");
        if (*wch == L'1')
          flagUseSystemMRU = 2;
        else
          flagUseSystemMRU = 1;
      }

      else switch (*CharUpper(lp1))
      {

        case L'N':
          flagReuseWindow = 0;
          flagNoReuseWindow = 1;
          if (*CharUpper(lp1+1) == L'S')
            flagSingleFileInstance = 1;
          else
            flagSingleFileInstance = 0;
          break;

        case L'R':
          flagReuseWindow = 1;
          flagNoReuseWindow = 0;
          if (*CharUpper(lp1+1) == L'S')
            flagSingleFileInstance = 1;
          else
            flagSingleFileInstance = 0;
          break;

        case L'F':
          if (*(lp1+1) == L'0' || *CharUpper(lp1+1) == L'O')
            lstrcpy(szIniFile,L"*?");
          else if (ExtractFirstArgument(lp2,lp1,lp2)) {
            StrCpyN(szIniFile,lp1,COUNTOF(szIniFile));
            TrimString(szIniFile);
            PathUnquoteSpaces(szIniFile);
          }
          break;

        case L'I':
          flagStartAsTrayIcon = 1;
          break;

        case L'O':
          if (*(lp1+1) == L'0' || *(lp1+1) == L'-' || *CharUpper(lp1+1) == L'O')
            flagAlwaysOnTop = 1;
          else
            flagAlwaysOnTop = 2;
          break;

        case L'P':
          {
            WCHAR *lp = lp1;
            if (StrCmpNI(lp1,L"POS:",CSTRLEN(L"POS:")) == 0)
              lp += CSTRLEN(L"POS:") -1;
            else if (StrCmpNI(lp1,L"POS",CSTRLEN(L"POS")) == 0)
              lp += CSTRLEN(L"POS") -1;
            else if (*(lp1+1) == L':')
              lp += 1;
            else if (bIsNotepadReplacement) {
              if (*(lp1+1) == L'T')
                ExtractFirstArgument(lp2,lp1,lp2);
              break;
            }
            if (*(lp+1) == L'0' || *CharUpper(lp+1) == L'O') {
              flagPosParam = 1;
              flagDefaultPos = 1;
            }
            else if (*CharUpper(lp+1) == L'D' || *CharUpper(lp+1) == L'S') {
              flagPosParam = 1;
              flagDefaultPos = (StrChrI((lp+1),L'L')) ? 3 : 2;
            }
            else if (StrChrI(L"FLTRBM",*(lp+1))) {
              WCHAR *p = (lp+1);
              flagPosParam = 1;
              flagDefaultPos = 0;
              while (*p) {
                switch (*CharUpper(p)) {
                  case L'F':
                    flagDefaultPos &= ~(4|8|16|32);
                    flagDefaultPos |= 64;
                    break;
                  case L'L':
                    flagDefaultPos &= ~(8|64);
                    flagDefaultPos |= 4;
                    break;
                  case  L'R':
                    flagDefaultPos &= ~(4|64);
                    flagDefaultPos |= 8;
                    break;
                  case L'T':
                    flagDefaultPos &= ~(32|64);
                    flagDefaultPos |= 16;
                    break;
                  case L'B':
                    flagDefaultPos &= ~(16|64);
                    flagDefaultPos |= 32;
                    break;
                  case L'M':
                    if (flagDefaultPos == 0)
                      flagDefaultPos |= 64;
                    flagDefaultPos |= 128;
                    break;
                }
                p = CharNext(p);
              }
            }
            else if (ExtractFirstArgument(lp2,lp1,lp2)) {
              int itok =
                swscanf(lp1,L"%i,%i,%i,%i,%i",&wi.x,&wi.y,&wi.cx,&wi.cy,&wi.max);
              if (itok == 4 || itok == 5) { // scan successful
                flagPosParam = 1;
                flagDefaultPos = 0;
                if (wi.cx < 1) wi.cx = CW_USEDEFAULT;
                if (wi.cy < 1) wi.cy = CW_USEDEFAULT;
                if (wi.max) wi.max = 1;
                if (itok == 4) wi.max = 0;
              }
            }
          }
          break;

        case L'T':
          if (ExtractFirstArgument(lp2,lp1,lp2)) {
            StrCpyN(pCurDoc->szTitleExcerpt,lp1,COUNTOF(pCurDoc->szTitleExcerpt));
            fKeepTitleExcerpt = 1;
          }
          break;

        case L'C':
          flagNewFromClipboard = 1;
          break;

        case L'B':
          flagPasteBoard = 1;
          break;

        case L'E':
          if (ExtractFirstArgument(lp2,lp1,lp2)) {
            if (lpEncodingArg)
              LocalFree(lpEncodingArg);
            lpEncodingArg = StrDup(lp1);
          }
          break;

        case L'G':
          if (ExtractFirstArgument(lp2,lp1,lp2)) {
            int itok =
              swscanf(lp1,L"%i,%i",&iInitialLine,&iInitialColumn);
            if (itok == 1 || itok == 2) { // scan successful
              flagJumpTo = 1;
            }
          }
          break;

        case L'M':
          {
            BOOL bFindUp  = FALSE;
            BOOL bRegex   = FALSE;
            BOOL bTransBS = FALSE;

            if (StrChr(lp1,L'-'))
              bFindUp = TRUE;
            if (StrChr(lp1,L'R'))
              bRegex = TRUE;
            if (StrChr(lp1,L'B'))
              bTransBS = TRUE;

            if (ExtractFirstArgument(lp2,lp1,lp2)) {
              if (lpMatchArg)
                GlobalFree(lpMatchArg);
              lpMatchArg = StrDup(lp1);
              flagMatchText = 1;

              if (bFindUp)
                flagMatchText |= 2;

              if (bRegex) {
                flagMatchText &= ~8;
                flagMatchText |= 4;
              }

              if (bTransBS) {
                flagMatchText &= ~4;
                flagMatchText |= 8;
              }
            }
          }
          break;

        case L'L':
          if (*(lp1+1) == L'0' || *(lp1+1) == L'-' || *CharUpper(lp1+1) == L'O')
            flagChangeNotify = 1;
          else
            flagChangeNotify = 2;
          break;

        case L'Q':
          flagQuietCreate = 1;
          break;

        case L'S':
          if (ExtractFirstArgument(lp2,lp1,lp2)) {
            if (lpSchemeArg)
              LocalFree(lpSchemeArg);
            lpSchemeArg = StrDup(lp1);
            flagLexerSpecified = 1;
          }
          break;

        case L'D':
          if (lpSchemeArg) {
            LocalFree(lpSchemeArg);
            lpSchemeArg = NULL;
          }
          iInitialLexer = 0;
          flagLexerSpecified = 1;
          break;

        case L'H':
          if (lpSchemeArg) {
            LocalFree(lpSchemeArg);
            lpSchemeArg = NULL;
          }
          iInitialLexer = 1;
          flagLexerSpecified = 1;
          break;

        case L'X':
          if (lpSchemeArg) {
            LocalFree(lpSchemeArg);
            lpSchemeArg = NULL;
          }
          iInitialLexer = 2;
          flagLexerSpecified = 1;
          break;

        case L'U':
          flagRelaunchElevated = 1;
          break;

        case L'Z':
          ExtractFirstArgument(lp2,lp1,lp2);
          flagMultiFileArg = 1;
          bIsNotepadReplacement = TRUE;
          break;

        case L'?':
          flagDisplayHelp = 1;
          break;

        default:
          break;

      }

    }

    // pathname
    else
    {
      LPWSTR lpFileBuf = LocalAlloc(LPTR,sizeof(WCHAR)*(lstrlen(lpCmdLine) + 1));

      bFileArgQuoted = (StrChr(lp3,L'\"') != NULL);

      if (lpFileArg)
        GlobalFree(lpFileArg);

      lpFileArg = GlobalAlloc(GPTR,sizeof(WCHAR)*(MAX_PATH+2));
      StrCpyN(lpFileArg,lp3,MAX_PATH);

      PathFixBackslashes(lpFileArg);

      if (!PathIsRelative(lpFileArg) && !PathIsUNC(lpFileArg) &&
            PathGetDriveNumber(lpFileArg) == -1 /*&& PathGetDriveNumber(g_wchWorkingDirectory) != -1*/) {

        WCHAR wchPath[MAX_PATH];
        lstrcpy(wchPath,g_wchWorkingDirectory);
        PathStripToRoot(wchPath);
        PathAppend(wchPath,lpFileArg);
        lstrcpy(lpFileArg,wchPath);
      }

      StrTrim(lpFileArg,L" \"");

      while (cFileList < COUNTOF(lpFileList) && ExtractFirstArgument(lp3,lpFileBuf,lp3))
        lpFileList[cFileList++] = StrDup(lpFileBuf);

      bContinue = FALSE;
      LocalFree(lpFileBuf);
    }

    // Continue with next argument
    if (bContinue)
      lstrcpy(lp3,lp2);

  }

  LocalFree(lp1);
  LocalFree(lp2);
  LocalFree(lp3);

}


//=============================================================================
//
//  LoadFlags()
//
//
void LoadFlags()
{
  WCHAR *pIniSection = LocalAlloc(LPTR,sizeof(WCHAR)*32*1024);
  int   cchIniSection = (int)LocalSize(pIniSection)/sizeof(WCHAR);

  LoadIniSection(L"Settings2",pIniSection,cchIniSection);

  if (!flagReuseWindow && !flagNoReuseWindow) {

    if (!IniSectionGetInt(pIniSection,L"ReuseWindow",1))
      flagNoReuseWindow = 1;

    if (IniSectionGetInt(pIniSection,L"SingleFileInstance",0))
      flagSingleFileInstance = 1;
  }

  if (flagMultiFileArg == 0) {
    if (IniSectionGetInt(pIniSection,L"MultiFileArg",0))
      flagMultiFileArg = 2;
  }

  if (IniSectionGetInt(pIniSection,L"RelativeFileMRU",1))
    flagRelativeFileMRU = 1;

  if (IniSectionGetInt(pIniSection,L"PortableMyDocs",flagRelativeFileMRU))
    flagPortableMyDocs = 1;

  if (IniSectionGetInt(pIniSection,L"NoFadeHidden",0))
    flagNoFadeHidden = 1;

  flagToolbarLook = IniSectionGetInt(pIniSection,L"ToolbarLook",IsXP() ? 1 : 2);
  flagToolbarLook = max(min(flagToolbarLook,2),0);

  if (IniSectionGetInt(pIniSection,L"SimpleIndentGuides",0))
    flagSimpleIndentGuides = 1;

  if (IniSectionGetInt(pIniSection,L"NoHTMLGuess",0))
    fNoHTMLGuess = 1;

  if (IniSectionGetInt(pIniSection,L"NoCGIGuess",0))
    fNoCGIGuess = 1;

  if (IniSectionGetInt(pIniSection,L"NoFileVariables",0))
    fNoFileVariables = 1;

  if (lstrlen(g_wchAppUserModelID) == 0) {
    IniSectionGetString(pIniSection,L"ShellAppUserModelID",L"(default)",
      g_wchAppUserModelID,COUNTOF(g_wchAppUserModelID));
  }

  if (flagUseSystemMRU == 0) {
    if (IniSectionGetInt(pIniSection,L"ShellUseSystemMRU",0))
      flagUseSystemMRU = 2;
  }

  LocalFree(pIniSection);
}


//=============================================================================
//
//  FindIniFile()
//
//
int CheckIniFile(LPWSTR lpszFile,LPCWSTR lpszModule)
{
  WCHAR tchFileExpanded[MAX_PATH];
  WCHAR tchBuild[MAX_PATH];
  ExpandEnvironmentStrings(lpszFile,tchFileExpanded,COUNTOF(tchFileExpanded));

  if (PathIsRelative(tchFileExpanded)) {
    // program directory
    lstrcpy(tchBuild,lpszModule);
    lstrcpy(PathFindFileName(tchBuild),tchFileExpanded);
    if (PathFileExists(tchBuild)) {
      lstrcpy(lpszFile,tchBuild);
      return(1);
    }
    // %appdata%
    if (S_OK == SHGetFolderPath(NULL,CSIDL_APPDATA,NULL,SHGFP_TYPE_CURRENT,tchBuild)) {
      PathAppend(tchBuild,tchFileExpanded);
      if (PathFileExists(tchBuild)) {
        lstrcpy(lpszFile,tchBuild);
        return(1);
      }
    }
    // general
    if (SearchPath(NULL,tchFileExpanded,NULL,COUNTOF(tchBuild),tchBuild,NULL)) {
      lstrcpy(lpszFile,tchBuild);
      return(1);
    }
  }

  else if (PathFileExists(tchFileExpanded)) {
    lstrcpy(lpszFile,tchFileExpanded);
    return(1);
  }

  return(0);
}

int CheckIniFileRedirect(LPWSTR lpszFile,LPCWSTR lpszModule)
{
  WCHAR tch[MAX_PATH];
  if (GetPrivateProfileString(L"Notepad3",L"Notepad3.ini",L"",tch,COUNTOF(tch),lpszFile)) {
    if (CheckIniFile(tch,lpszModule)) {
      lstrcpy(lpszFile,tch);
      return(1);
    }
    else {
      WCHAR tchFileExpanded[MAX_PATH];
      ExpandEnvironmentStrings(tch,tchFileExpanded,COUNTOF(tchFileExpanded));
      if (PathIsRelative(tchFileExpanded)) {
        lstrcpy(lpszFile,lpszModule);
        lstrcpy(PathFindFileName(lpszFile),tchFileExpanded);
        return(1);
      }
      else {
        lstrcpy(lpszFile,tchFileExpanded);
        return(1);
      }
    }
  }
  return(0);
}

int FindIniFile() {

  int bFound = 0;
  WCHAR tchTest[MAX_PATH];
  WCHAR tchModule[MAX_PATH];
  GetModuleFileName(NULL,tchModule,COUNTOF(tchModule));

  if (lstrlen(szIniFile)) {
    if (lstrcmpi(szIniFile,L"*?") == 0)
      return(0);
    else {
      if (!CheckIniFile(szIniFile,tchModule)) {
        ExpandEnvironmentStringsEx(szIniFile,COUNTOF(szIniFile));
        if (PathIsRelative(szIniFile)) {
          lstrcpy(tchTest,tchModule);
          PathRemoveFileSpec(tchTest);
          PathAppend(tchTest,szIniFile);
          lstrcpy(szIniFile,tchTest);
        }
      }
    }
    return(1);
  }

  lstrcpy(tchTest,PathFindFileName(tchModule));
  PathRenameExtension(tchTest,L".ini");
  bFound = CheckIniFile(tchTest,tchModule);

  if (!bFound) {
    lstrcpy(tchTest,L"Notepad3.ini");
    bFound = CheckIniFile(tchTest,tchModule);
  }

  if (bFound) {
    // allow two redirections: administrator -> user -> custom
    if (CheckIniFileRedirect(tchTest,tchModule))
      CheckIniFileRedirect(tchTest,tchModule);
    lstrcpy(szIniFile,tchTest);
  }

  else {
    lstrcpy(szIniFile,tchModule);
    PathRenameExtension(szIniFile,L".ini");
  }

  return(1);
}


int TestIniFile() {

  if (lstrcmpi(szIniFile,L"*?") == 0) {
    lstrcpy(szIniFile2,L"");
    lstrcpy(szIniFile,L"");
    return(0);
  }

  if (PathIsDirectory(szIniFile) || *CharPrev(szIniFile,StrEnd(szIniFile)) == L'\\') {
    WCHAR wchModule[MAX_PATH];
    GetModuleFileName(NULL,wchModule,COUNTOF(wchModule));
    PathAppend(szIniFile,PathFindFileName(wchModule));
    PathRenameExtension(szIniFile,L".ini");
    if (!PathFileExists(szIniFile)) {
      lstrcpy(PathFindFileName(szIniFile),L"Notepad3.ini");
      if (!PathFileExists(szIniFile)) {
        lstrcpy(PathFindFileName(szIniFile),PathFindFileName(wchModule));
        PathRenameExtension(szIniFile,L".ini");
      }
    }
  }

  if (!PathFileExists(szIniFile) || PathIsDirectory(szIniFile)) {
    lstrcpy(szIniFile2,szIniFile);
    lstrcpy(szIniFile,L"");
    return(0);
  }
  else
    return(1);
}


int CreateIniFile() {

  return(CreateIniFileEx(szIniFile));
}


//=============================================================================
//
//  CreateDefaultIniFile() - Without an ini-file no settings are kept, so it's
//  created if it wasn't found: where it was expected, and in %APPDATA% if that
//  directory can't be written. A file given with /f is never redirected, and
//  with /f0 there's no name at all.
//
int CreateDefaultIniFile(BOOL bIniArg) {

  WCHAR tch[MAX_PATH];

  if (lstrlen(szIniFile) || !lstrlen(szIniFile2))
    return(0);

  lstrcpy(tch,szIniFile2);
  if (!CreateIniFileEx(tch)) {
    if (bIniArg)
      return(0);
    if (S_OK != SHGetFolderPath(NULL,CSIDL_APPDATA,NULL,SHGFP_TYPE_CURRENT,tch))
      return(0);
    PathAppend(tch,L"Notepad3.ini");
    if (!CreateIniFileEx(tch))
      return(0);
  }

  lstrcpy(szIniFile,tch);
  lstrcpy(szIniFile2,L"");
  return(1);
}


int CreateIniFileEx(LPCWSTR lpszIniFile) {

  if (*lpszIniFile) {

    HANDLE hFile;
    WCHAR *pwchTail;

    if (pwchTail = StrRChrW(lpszIniFile,NULL,L'\\')) {
      *pwchTail = 0;
      SHCreateDirectoryEx(NULL,lpszIniFile,NULL);
      *pwchTail = L'\\';
    }

    hFile = CreateFile(lpszIniFile,
              GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
              NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    dwLastIOError = GetLastError();
    if (hFile != INVALID_HANDLE_VALUE) {
      if (GetFileSize(hFile,NULL) == 0) {
        DWORD dw;
        WriteFile(hFile,(LPCVOID)L"\xFEFF[Notepad3]\r\n",26,&dw,NULL);
      }
      CloseHandle(hFile);
      return(1);
    }
    else
      return(0);
  }

  else
    return(0);
}


//=============================================================================
//
//  UpdateWindowTitle() - And the label of the active tab
//
//
void UpdateWindowTitle()
{
  SetWindowTitle(hwndMain,uidsAppTitle,fIsElevated,IDS_UNTITLED,pCurDoc->szCurFile,
    iPathNameFormat,Doc_IsModified(pCurDoc),
    IDS_READONLY,pCurDoc->bReadOnly,pCurDoc->szTitleExcerpt);
  TabBar_Update(pCurDoc);
  Session_Changed();
}


//=============================================================================
//
//  UpdateToolbar()
//
//
#define EnableTool(id,b) SendMessage(hwndToolbar,TB_ENABLEBUTTON,id, \
                           MAKELONG(((b) ? 1 : 0), 0))

#define CheckTool(id,b)  SendMessage(hwndToolbar,TB_CHECKBUTTON,id, \
                           MAKELONG(b,0))

void UpdateToolbar()
{

  int i;

  if (!bShowToolbar)
    return;

  EnableTool(IDT_FILE_ADDTOFAV,lstrlen(pCurDoc->szCurFile));

  EnableTool(IDT_EDIT_UNDO,SendMessage(hwndEdit,SCI_CANUNDO,0,0) /*&& !bReadOnly*/);
  EnableTool(IDT_EDIT_REDO,SendMessage(hwndEdit,SCI_CANREDO,0,0) /*&& !bReadOnly*/);

  i = (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0) - (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);
  EnableTool(IDT_EDIT_CUT,i /*&& !bReadOnly*/);
  EnableTool(IDT_EDIT_COPY,SendMessage(hwndEdit,SCI_GETLENGTH,0,0));
  EnableTool(IDT_EDIT_PASTE,SendMessage(hwndEdit,SCI_CANPASTE,0,0) /*&& !bReadOnly*/);

  i = (int)SendMessage(hwndEdit,SCI_GETLENGTH,0,0);
  EnableTool(IDT_EDIT_FIND,i || FindsInOtherTabs());
  //EnableTool(IDT_EDIT_FINDNEXT,i);
  //EnableTool(IDT_EDIT_FINDPREV,i && lstrlen(efrData.szFind));
  EnableTool(IDT_EDIT_REPLACE,i /*&& !bReadOnly*/);
  EnableTool(IDT_EDIT_CLEAR,i /*&& !bReadOnly*/);

  CheckTool(IDT_VIEW_WORDWRAP,pCurDoc->fWordWrap);

  // The rendered Markdown has the focus, or the source isn't shown
  if (IsSourceLocked()) {
    for (i = 0; i < COUNTOF(aSourceEditCmds); i++)
      if (aSourceEditCmds[i] >= IDT_EDIT_UNDO && aSourceEditCmds[i] <= IDT_EDIT_CLEAR)
        EnableTool(aSourceEditCmds[i],FALSE);
  }

}


//=============================================================================
//
//  UpdateStatusbar()
//
//
void UpdateStatusbar()
{

  int iPos;
  int iLn;
  int iLines;
  int iCol;
  int iSel;
  WCHAR tchLn[32];
  WCHAR tchLines[32];
  WCHAR tchCol[32];
  WCHAR tchCols[32];
  WCHAR tchSel[32];
  WCHAR tchDocPos[256];

  int iBytes;
  WCHAR tchBytes[64];
  WCHAR tchDocSize[256];

  WCHAR tchEOLMode[32];
  WCHAR tchOvrMode[32];
  WCHAR tchLexerName[128];

  if (!bShowStatusbar)
    return;

  iPos = (int)SendMessage(hwndEdit,SCI_GETCURRENTPOS,0,0);

  iLn = (int)SendMessage(hwndEdit,SCI_LINEFROMPOSITION,iPos,0) + 1;
  wsprintf(tchLn,L"%i",iLn);
  FormatNumberStr(tchLn);

  iLines = (int)SendMessage(hwndEdit,SCI_GETLINECOUNT,0,0);
  wsprintf(tchLines,L"%i",iLines);
  FormatNumberStr(tchLines);

  iCol = (int)SendMessage(hwndEdit,SCI_GETCOLUMN,iPos,0) + 1;
  wsprintf(tchCol,L"%i",iCol);
  FormatNumberStr(tchCol);

  if (bMarkLongLines) {
    wsprintf(tchCols,L"%i",pCurDoc->iLongLinesLimit);
    FormatNumberStr(tchCols);
  }

  if (SC_SEL_RECTANGLE != SendMessage(hwndEdit,SCI_GETSELECTIONMODE,0,0))
  {
    iSel = (int)SendMessage(hwndEdit,SCI_GETSELECTIONEND,0,0) - (int)SendMessage(hwndEdit,SCI_GETSELECTIONSTART,0,0);
    wsprintf(tchSel,L"%i",iSel);
    FormatNumberStr(tchSel);
  }
  else
    lstrcpy(tchSel,L"--");

  if (!bMarkLongLines)
    FormatString(tchDocPos,COUNTOF(tchDocPos),IDS_DOCPOS,tchLn,tchLines,tchCol,tchSel);
  else
    FormatString(tchDocPos,COUNTOF(tchDocPos),IDS_DOCPOS2,tchLn,tchLines,tchCol,tchCols,tchSel);

  iBytes = (int)SendMessage(hwndEdit,SCI_GETLENGTH,0,0);
  StrFormatByteSize(iBytes,tchBytes,COUNTOF(tchBytes));

  FormatString(tchDocSize,COUNTOF(tchDocSize),IDS_DOCSIZE,tchBytes);

  Encoding_GetLabel(pCurDoc->iEncoding);

  if (Doc_HasMixedEOLs(pCurDoc))
    lstrcpy(tchEOLMode,L"Mixed");
  else if (pCurDoc->iEOLMode == SC_EOL_CR)
    lstrcpy(tchEOLMode,L"CR");
  else if (pCurDoc->iEOLMode == SC_EOL_LF)
    lstrcpy(tchEOLMode,L"LF");
  else
    lstrcpy(tchEOLMode,L"CR+LF");

  if (SendMessage(hwndEdit,SCI_GETOVERTYPE,0,0))
    lstrcpy(tchOvrMode,L"OVR");
  else
    lstrcpy(tchOvrMode,L"INS");

  Style_GetCurrentLexerName(tchLexerName,COUNTOF(tchLexerName));

  StatusSetText(hwndStatus,STATUS_DOCPOS,tchDocPos);
  StatusSetText(hwndStatus,STATUS_DOCSIZE,tchDocSize);
  StatusSetText(hwndStatus,STATUS_CODEPAGE,mEncoding[pCurDoc->iEncoding].wchLabel);
  StatusSetText(hwndStatus,STATUS_EOLMODE,tchEOLMode);
  StatusSetText(hwndStatus,STATUS_OVRMODE,tchOvrMode);
  {
    // The zoom of the tab, in points added to the font size
    WCHAR tchZoom[32];
    int iZoom = (int)SendMessage(hwndEdit,SCI_GETZOOM,0,0);
    wsprintf(tchZoom,(iZoom >= 0) ? L"Zoom +%i" : L"Zoom %i",iZoom);
    StatusSetText(hwndStatus,STATUS_ZOOM,tchZoom);
  }
  StatusSetText(hwndStatus,STATUS_LEXER,tchLexerName);

  //InvalidateRect(hwndStatus,NULL,TRUE);

}


//=============================================================================
//
//  UpdateLineNumberWidth()
//
//
void UpdateLineNumberWidthEx(HWND hwnd)
{
  char tchLines[32];
  int  iLineMarginWidthNow;
  int  iLineMarginWidthFit;

  if (bShowLineNumbers) {

    wsprintfA(tchLines,"_%i_",SendMessage(hwnd,SCI_GETLINECOUNT,0,0));

    iLineMarginWidthNow = (int)SendMessage(hwnd,SCI_GETMARGINWIDTHN,0,0);
    iLineMarginWidthFit = (int)SendMessage(hwnd,SCI_TEXTWIDTH,STYLE_LINENUMBER,(LPARAM)tchLines);

    if (iLineMarginWidthNow != iLineMarginWidthFit) {
      //SendMessage(hwnd,SCI_SETMARGINWIDTHN,0,0);
      SendMessage(hwnd,SCI_SETMARGINWIDTHN,0,iLineMarginWidthFit);
    }
  }

  else
    SendMessage(hwnd,SCI_SETMARGINWIDTHN,0,0);
}

void UpdateLineNumberWidth()
{
  UpdateLineNumberWidthEx(hwndEdit);
}


//=============================================================================
//
//  ApplyViewSettings() - Applies the current settings to one editor
//
//
void ApplyViewSettings(DOCUMENT *pDoc)
{
  HWND hwnd = pDoc->hwndEdit;
  int iWrapMode;

  // Tabs
  SendMessage(hwnd,SCI_SETUSETABS,!pDoc->bTabsAsSpaces,0);
  SendMessage(hwnd,SCI_SETTABINDENTS,pDoc->bTabIndents,0);
  SendMessage(hwnd,SCI_SETBACKSPACEUNINDENTS,bBackspaceUnindents,0);
  SendMessage(hwnd,SCI_SETTABWIDTH,pDoc->iTabWidth,0);
  SendMessage(hwnd,SCI_SETINDENT,pDoc->iIndentWidth,0);

  // Indent Guides
  Style_SetIndentGuides(hwnd,bShowIndentGuides);

  // Word wrap, setting the mode resets the horizontal scroll position
  if (!pDoc->fWordWrap)
    iWrapMode = SC_WRAP_NONE;
  else
    iWrapMode = (iWordWrapMode == 0) ? SC_WRAP_WORD : SC_WRAP_CHAR;
  if (SendMessage(hwnd,SCI_GETWRAPMODE,0,0) != iWrapMode)
    SendMessage(hwnd,SCI_SETWRAPMODE,iWrapMode,0);
  if (iWordWrapIndent == 5)
    SendMessage(hwnd,SCI_SETWRAPINDENTMODE,SC_WRAPINDENT_SAME,0);
  else if (iWordWrapIndent == 6)
    SendMessage(hwnd,SCI_SETWRAPINDENTMODE,SC_WRAPINDENT_INDENT,0);
  else {
    int i = 0;
    switch (iWordWrapIndent) {
      case 1: i = 1; break;
      case 2: i = 2; break;
      case 3: i = (pDoc->iIndentWidth) ? 1 * pDoc->iIndentWidth : 1 * pDoc->iTabWidth; break;
      case 4: i = (pDoc->iIndentWidth) ? 2 * pDoc->iIndentWidth : 2 * pDoc->iTabWidth; break;
    }
    SendMessage(hwnd,SCI_SETWRAPSTARTINDENT,i,0);
    SendMessage(hwnd,SCI_SETWRAPINDENTMODE,SC_WRAPINDENT_FIXED,0);
  }
  if (bShowWordWrapSymbols) {
    int wrapVisualFlags = 0;
    int wrapVisualFlagsLocation = 0;
    if (iWordWrapSymbols == 0)
      iWordWrapSymbols = 22;
    switch (iWordWrapSymbols%10) {
      case 1: wrapVisualFlags |= SC_WRAPVISUALFLAG_END; wrapVisualFlagsLocation |= SC_WRAPVISUALFLAGLOC_END_BY_TEXT; break;
      case 2: wrapVisualFlags |= SC_WRAPVISUALFLAG_END; break;
    }
    switch (((iWordWrapSymbols%100)-(iWordWrapSymbols%10))/10) {
      case 1: wrapVisualFlags |= SC_WRAPVISUALFLAG_START; wrapVisualFlagsLocation |= SC_WRAPVISUALFLAGLOC_START_BY_TEXT; break;
      case 2: wrapVisualFlags |= SC_WRAPVISUALFLAG_START; break;
    }
    SendMessage(hwnd,SCI_SETWRAPVISUALFLAGSLOCATION,wrapVisualFlagsLocation,0);
    SendMessage(hwnd,SCI_SETWRAPVISUALFLAGS,wrapVisualFlags,0);
  }
  else {
    SendMessage(hwnd,SCI_SETWRAPVISUALFLAGS,0,0);
  }

  // Long Lines
  if (bMarkLongLines)
    SendMessage(hwnd,SCI_SETEDGEMODE,(iLongLineMode == EDGE_LINE)?EDGE_LINE:EDGE_BACKGROUND,0);
  else
    SendMessage(hwnd,SCI_SETEDGEMODE,EDGE_NONE,0);
  SendMessage(hwnd,SCI_SETEDGECOLUMN,pDoc->iLongLinesLimit,0);

  // Margins
  SendMessage(hwnd,SCI_SETMARGINWIDTHN,2,0);
  SendMessage(hwnd,SCI_SETMARGINWIDTHN,1,(bShowSelectionMargin)?16:0);
  UpdateLineNumberWidthEx(hwnd);

  // Nonprinting characters
  SendMessage(hwnd,SCI_SETVIEWWS,(bViewWhiteSpace)?SCWS_VISIBLEALWAYS:SCWS_INVISIBLE,0);
  SendMessage(hwnd,SCI_SETVIEWEOL,bViewEOLs,0);
}


//=============================================================================
//
//  ApplyDefaultSettings() - Default tab, wrap and long line settings, except
//                           for those defined by the file variables
//
static void ApplyDefaultSettings(DOCUMENT *pDoc)
{
  int mask = pDoc->fvCurFile.mask;

  if (!(mask & FV_TABWIDTH))
    pDoc->iTabWidth = iTabWidthG;
  if (!(mask & (FV_TABWIDTH|FV_INDENTWIDTH)))
    pDoc->iIndentWidth = iIndentWidthG;
  if (!(mask & FV_TABSASSPACES))
    pDoc->bTabsAsSpaces = bTabsAsSpacesG;
  if (!(mask & FV_TABINDENTS))
    pDoc->bTabIndents = bTabIndentsG;
  if (!(mask & FV_WORDWRAP))
    pDoc->fWordWrap = fWordWrapG;
  if (!(mask & FV_LONGLINESLIMIT))
    pDoc->iLongLinesLimit = iLongLinesLimitG;
}


//=============================================================================
//
//  ApplyViewSettingsToAll() - After a setting was changed, the active document
//                             already has the new values
//
void ApplyViewSettingsToAll()
{
  int i;
  for (i = 0; i < Doc_GetCount(); i++) {
    DOCUMENT *pDoc = Doc_Get(i);
    if (pDoc != pCurDoc)
      ApplyDefaultSettings(pDoc);
    ApplyViewSettings(pDoc);
    if (bMarkLongLines)
      Style_SetLongLineColors(pDoc->hwndEdit);
  }
}


//=============================================================================
//
//  ApplyStylesToOthers() - After styles or system colors were changed, the
//                          active editor is already up to date
//
void ApplyStylesToOthers()
{
  DOCUMENT *pActive = pCurDoc;
  int i;

  // Style_SetLexer() stores the lexer in the active document
  for (i = 0; i < Doc_GetCount(); i++) {
    DOCUMENT *pDoc = Doc_Get(i);
    if (pDoc != pActive) {
      pCurDoc = pDoc;
      hwndEdit = pDoc->hwndEdit;
      Style_SetLexer(hwndEdit,pDoc->pLexCurrent);
      UpdateLineNumberWidth();
    }
  }

  pCurDoc = pActive;
  hwndEdit = pActive->hwndEdit;
}


//=============================================================================
//
//  ApplyColorMode() - After a switch between light and dark mode: the colours
//  of every editor, the controls, the window frame and the menus
//
//
void ApplyColorMode(HWND hwnd)
{
  int i;

  Style_SetDarkMode(DarkMode_IsActive());
  Style_SetLexer(hwndEdit,pCurDoc->pLexCurrent);
  ApplyStylesToOthers();
  UpdateLineNumberWidth();

  for (i = 0; i < Doc_GetCount(); i++)
    DarkMode_ApplyToControl(Doc_Get(i)->hwndEdit,L"DarkMode_Explorer");
  FindAll_ApplyColorMode();
  Preview_ApplyColorMode();

  DarkMode_ApplyToMainWindow(hwnd,TRUE);
  UpdateStatusbar();
}


//=============================================================================
//
//  UpdateBraceMatch() - Also updates toolbar and statusbar
//
//
void UpdateBraceMatch()
{
  struct SCNotification scn;
  ZeroMemory(&scn,sizeof(scn));
  scn.nmhdr.hwndFrom = hwndEdit;
  scn.nmhdr.idFrom = IDC_EDIT;
  scn.nmhdr.code = SCN_UPDATEUI;
  scn.updated = SC_UPDATE_CONTENT;
  SendMessage(hwndMain,WM_NOTIFY,IDC_EDIT,(LPARAM)&scn);
}


//=============================================================================
//
//  DocCreate() - Creates a document with its editor and tab, not yet active
//
//
DOCUMENT *DocCreate(HWND hwnd)
{
  BOOL bFirst = (Doc_GetCount() == 0);
  DOCUMENT *pDoc;

  if (bFirst)
    pDoc = &docMain;
  else {
    if (!(pDoc = LocalAlloc(LPTR,sizeof(DOCUMENT))))
      return(NULL);
    pDoc->pLexCurrent = &lexDefault;
    pDoc->iEncoding = iDefaultEncoding;
    pDoc->iOriginalEncoding = iDefaultEncoding;
    pDoc->iEOLMode = iLineEndings[iDefaultEOLMode];
  }

  pDoc->hwndEdit = EditCreate(hwnd);
  if (!pDoc->hwndEdit || !Doc_Add(pDoc)) {
    if (pDoc->hwndEdit)
      DestroyWindow(pDoc->hwndEdit);
    pDoc->hwndEdit = NULL;
    if (!bFirst)
      LocalFree(pDoc);
    return(NULL);
  }

  // Above the edit frame, only the active editor is visible
  SetWindowPos(pDoc->hwndEdit,HWND_TOP,0,0,0,0,
    SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|(bFirst ? 0 : SWP_HIDEWINDOW));
  UpdateEditBorder(pDoc->hwndEdit);
  DarkMode_ApplyToControl(pDoc->hwndEdit,L"DarkMode_Explorer");  // scrollbars

  ApplyDefaultSettings(pDoc);
  ApplyViewSettings(pDoc);
  // A new tab starts with the zoom of the tab it was opened from
  if (!bFirst)
    SendMessage(pDoc->hwndEdit,SCI_SETZOOM,SendMessage(hwndEdit,SCI_GETZOOM,0,0),0);

  return(pDoc);
}


//=============================================================================
//
//  DocDestroy() - The document must not be active
//
//
void DocDestroy(DOCUMENT *pDoc)
{
  StopFileWatching(pDoc);
  FindAll_DocClosed(pDoc);
  Preview_DocClosed(pDoc);
  Doc_Remove(pDoc);
  TabBar_Select(pCurDoc);

  DestroyWindow(pDoc->hwndEdit);
  pDoc->hwndEdit = NULL;
  if (pDoc != &docMain)
    LocalFree(pDoc);
}


//=============================================================================
//
//  DocSwitch() - The only place where the active document is changed
//
//
static void DocSwitch(DOCUMENT *pDoc)
{
  HWND hwndPrev = hwndEdit;

  if (!pDoc || pDoc == pCurDoc)
    return;

  pCurDoc = pDoc;
  hwndEdit = pDoc->hwndEdit;

  // Find / replace dialog
  efrData.hwnd = hwndEdit;

  // Show the new editor first, and don't take the focus from a dialog box
  // or another application
  SetWindowPos(hwndEdit,HWND_TOP,rcEdit.left,rcEdit.top,
    rcEdit.right-rcEdit.left,rcEdit.bottom-rcEdit.top,
    SWP_NOACTIVATE|SWP_SHOWWINDOW);
  if (GetFocus() == hwndPrev || GetActiveWindow() == hwndMain)
    SetFocus(hwndEdit);
  ShowWindow(hwndPrev,SW_HIDE);

  TabBar_Select(pDoc);
  SetDlgItemText(hwndMain,IDC_FILENAME,pDoc->szCurFile);
  UpdateWindowTitle();
  UpdateLineNumberWidth();
  UpdateBraceMatch();

  // The file was changed while the tab was in the background
  if (pDoc->bChangePending)
    PostMessage(hwndMain,WM_CHANGENOTIFY,0,0);

  if (pDoc->bAskEOLs)
    SetAskEOLs(pDoc);

  // This tab's preview mode
  Preview_DocSwitched();
}


//=============================================================================
//
//  DocActivate() - Switches to a document and records it in the history
//
//
void DocActivate(DOCUMENT *pDoc)
{
  EndTabWalk();
  DocSwitch(pDoc);
  Doc_SetRecent(pCurDoc);
}


//=============================================================================
//
//  DocActivateNext() - Ctrl+Tab and Ctrl+Shift+Tab
//
//
void DocActivateNext(BOOL bForward)
{
  int c = Doc_GetCount();
  int iStep = bForward ? 1 : c-1;

  if (bRecentTabOrder) {
    bTabWalk = TRUE;
    DocSwitch(Doc_GetRecent((Doc_GetRecentIndex(pCurDoc) + iStep) % c));
  }
  else
    DocActivate(Doc_Get((Doc_GetIndex(pCurDoc) + iStep) % c));
}


//=============================================================================
//
//  EndTabWalk() - Ctrl was released, the active document is the most recent one
//
//
void EndTabWalk()
{
  if (bTabWalk) {
    bTabWalk = FALSE;
    Doc_SetRecent(pCurDoc);
  }
}


//=============================================================================
//
//  DocNew() - Opens a new untitled tab
//
//
BOOL DocNew()
{
  DOCUMENT *pDoc = DocCreate(hwndMain);
  if (!pDoc)
    return(FALSE);

  DocActivate(pDoc);
  return(FileLoad(TRUE,TRUE,FALSE,FALSE,L""));
}


//=============================================================================
//
//  DocShowBlank() - Shows an empty untitled tab, reusing one if there is one
//
//
BOOL DocShowBlank()
{
  int i;

  if (DocIsPristine(pCurDoc))
    return(TRUE);

  for (i = 0; i < Doc_GetCount(); i++) {
    DOCUMENT *pDoc = Doc_Get(i);
    if (DocIsPristine(pDoc)) {
      DocActivate(pDoc);
      return(TRUE);
    }
  }
  return(DocNew());
}


//=============================================================================
//
//  DocIsPristine() - Untitled and never edited, can be reused for a file
//
//
BOOL DocIsPristine(const DOCUMENT *pDoc)
{
  return(lstrlen(pDoc->szCurFile) == 0 && !Doc_IsModified(pDoc) &&
         SendMessage(pDoc->hwndEdit,SCI_GETLENGTH,0,0) == 0 &&
         !SendMessage(pDoc->hwndEdit,SCI_CANUNDO,0,0) &&
         !SendMessage(pDoc->hwndEdit,SCI_CANREDO,0,0));
}


//=============================================================================
//
//  DocQuerySave() - Activates a modified document and asks to save it
//
//
static BOOL DocQuerySave(DOCUMENT *pDoc)
{
  if (!Doc_IsModified(pDoc))
    return(TRUE);

  DocActivate(pDoc);
  if (pDoc->bChangePending)
    SendMessage(hwndMain,WM_CHANGENOTIFY,0,0);
  return(FileSave(FALSE,TRUE,FALSE,FALSE));
}


//=============================================================================
//
//  DocClose() - Closes a tab, returns FALSE if cancelled
//
//
BOOL DocClose(DOCUMENT *pDoc)
{
  DOCUMENT *pPrevDoc = pCurDoc;
  BOOL bBackup;

  if (!DocQuerySave(pDoc))
    return(FALSE);

  bBackup = (pDoc->iBackup != 0);

  // There's always one tab
  if (Doc_GetCount() == 1)
    FileLoad(TRUE,TRUE,FALSE,FALSE,L"");

  else {
    if (pDoc == pPrevDoc) {
      int i = Doc_GetIndex(pDoc);
      pPrevDoc = Doc_Get((i < Doc_GetCount()-1) ? i+1 : i-1);
    }
    DocActivate(pPrevDoc);
    DocDestroy(pDoc);
  }

  // Don't leave text on disk that was just discarded
  Session_Changed();
  if (bBackup)
    Session_Commit();
  return(TRUE);
}


//=============================================================================
//
//  QueryCloseWindow() - Saves the session, or asks to save each modified tab
//                       before the window is closed, returns FALSE if cancelled
//
BOOL QueryCloseWindow()
{
  BOOL bModified = FALSE;
  int i;

  if (Session_IsActive()) {
    EndTabWalk();
    if (Session_Flush())
      return(TRUE);
    for (i = 0; i < Doc_GetCount(); i++) {
      if (Doc_IsModified(Doc_Get(i)))
        bModified = TRUE;
    }
    if (bModified)
      Session_WarnFailed();
  }

  for (i = 0; i < Doc_GetCount(); i++) {
    if (!DocQuerySave(Doc_Get(i)))
      return(FALSE);
  }
  Session_Discard();
  return(TRUE);
}


//=============================================================================
//
//  FileIO()
//
//
BOOL FileIO(BOOL fLoad,LPCWSTR psz,BOOL bNoEncDetect,int *ienc,int *ieol,
            BOOL *pbUnicodeErr,BOOL *pbFileTooBig,
            BOOL *pbCancelDataLoss,BOOL bSaveCopy)
{
  WCHAR tch[MAX_PATH+40];
  BOOL fSuccess;
  DWORD dwFileAttributes;
  FILESTAMP fs;

  BeginWaitCursor();

  FormatString(tch,COUNTOF(tch),(fLoad) ? IDS_LOADFILE : IDS_SAVEFILE,PathFindFileName(psz));

  StatusSetText(hwndStatus,STATUS_HELP,tch);
  StatusSetSimple(hwndStatus,TRUE);

  InvalidateRect(hwndStatus,NULL,TRUE);
  UpdateWindow(hwndStatus);

  if (fLoad) {
    GetFileStamp(psz,&fs);
    fSuccess = EditLoadFile(hwndEdit,psz,bNoEncDetect,ienc,ieol,pbUnicodeErr,pbFileTooBig);
  }
  else {
    fSuccess = EditSaveFile(hwndEdit,psz,*ienc,pbCancelDataLoss,bSaveCopy);
    GetFileStamp(psz,&fs);
  }

  // The text is the same as in the file now
  if (fSuccess && !bSaveCopy) {
    pCurDoc->fsFile = fs;
    pCurDoc->bFileDiffers = FALSE;
    pCurDoc->bSavePointLost = FALSE;
    Session_DocRebased(pCurDoc);
  }

  dwFileAttributes = GetFileAttributes(psz);
  pCurDoc->bReadOnly = (dwFileAttributes != INVALID_FILE_ATTRIBUTES && dwFileAttributes & FILE_ATTRIBUTE_READONLY);

  StatusSetSimple(hwndStatus,FALSE);

  EndWaitCursor();

  return(fSuccess);
}


//=============================================================================
//
//  FileLoad()
//
//
BOOL FileLoad(BOOL bDontSave,BOOL bNew,BOOL bReload,BOOL bNoEncDetect,LPCWSTR lpszFile)
{
  WCHAR tch[MAX_PATH] = L"";
  WCHAR szFileName[MAX_PATH] = L"";
  BOOL fSuccess;
  BOOL bUnicodeErr = FALSE;
  BOOL bFileTooBig = FALSE;
  DOCUMENT *pDoc;
  DOCUMENT *pPrevDoc = NULL;

  // Opening a file doesn't replace the active document
  if (!bDontSave && (bNew || bReload))
  {
    if (!FileSave(FALSE,TRUE,FALSE,FALSE))
      return FALSE;
  }

  if (bNew) {
    lstrcpy(pCurDoc->szCurFile,L"");
    SetDlgItemText(hwndMain,IDC_FILENAME,pCurDoc->szCurFile);
    SetDlgItemInt(hwndMain,IDC_REUSELOCK,GetTickCount(),FALSE);
    if (!fKeepTitleExcerpt)
      lstrcpy(pCurDoc->szTitleExcerpt,L"");
    FileVars_Init(NULL,0,&pCurDoc->fvCurFile);
    EditSetNewText(hwndEdit,"",0);
    Style_SetLexer(hwndEdit,NULL);
    UpdateLineNumberWidth();
    pCurDoc->bModified = FALSE;
    pCurDoc->bSavePointLost = FALSE;
    pCurDoc->bFileDiffers = FALSE;
    pCurDoc->bReadOnly = FALSE;
    pCurDoc->bAskEOLs = FALSE;
    pCurDoc->bKeepEOLs = FALSE;
    pCurDoc->bEOLsChosen = FALSE;
    pCurDoc->iEOLMode = iLineEndings[iDefaultEOLMode];
    SendMessage(hwndEdit,SCI_SETEOLMODE,iLineEndings[iDefaultEOLMode],0);
    pCurDoc->iEncoding = iDefaultEncoding;
    pCurDoc->iOriginalEncoding = iDefaultEncoding;
    SendMessage(hwndEdit,SCI_SETCODEPAGE,(iDefaultEncoding == CPI_DEFAULT) ? iDefaultCodePage : SC_CP_UTF8,0);
    EditSetNewText(hwndEdit,"",0);
    UpdateWindowTitle();

    // Terminate file watching
    pCurDoc->iFileWatchingMode = bResetFileWatching ? 0 : iFileWatchingMode;
    StopFileWatching(pCurDoc);

    return TRUE;
  }

  if (!lpszFile || lstrlen(lpszFile) == 0) {
    if (!OpenFileDlg(hwndMain,tch,COUNTOF(tch),NULL))
      return FALSE;
  }

  else
    lstrcpy(tch,lpszFile);

  ExpandEnvironmentStringsEx(tch,COUNTOF(tch));

  if (PathIsRelative(tch)) {
    StrCpyN(szFileName,g_wchWorkingDirectory,COUNTOF(szFileName));
    PathAppend(szFileName,tch);
    if (!PathFileExists(szFileName)) {
      WCHAR wchFullPath[MAX_PATH];
      if (SearchPath(NULL,tch,NULL,COUNTOF(wchFullPath),wchFullPath,NULL)) {
        lstrcpy(szFileName,wchFullPath);
      }
    }
  }
  else
    lstrcpy(szFileName,tch);

  PathCanonicalizeEx(szFileName);
  GetLongPathNameEx(szFileName,COUNTOF(szFileName));

  if (PathIsLnkFile(szFileName))
    PathGetLnkPath(szFileName,szFileName,COUNTOF(szFileName));

  // Already open
  if (!bReload && (pDoc = Doc_FromFile(szFileName))) {
    DocActivate(pDoc);
    return(FILELOAD_ALREADYOPEN);
  }

  // Ask to create a new file...
  if (!bReload && !PathFileExists(szFileName))
  {
    if (flagQuietCreate || MsgBox(MBYESNO,IDS_ASK_CREATE,szFileName) == IDYES) {
      HANDLE hFile = CreateFile(szFileName,
                      GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
                      NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
      dwLastIOError = GetLastError();
      if (fSuccess = (hFile != INVALID_HANDLE_VALUE)) {
        CloseHandle(hFile);
        if (!DocIsPristine(pCurDoc) && !DocNew())
          return FALSE;
        FileVars_Init(NULL,0,&pCurDoc->fvCurFile);
        EditSetNewText(hwndEdit,"",0);
        Style_SetLexer(hwndEdit,NULL);
        pCurDoc->iEOLMode = iLineEndings[iDefaultEOLMode];
        SendMessage(hwndEdit,SCI_SETEOLMODE,iLineEndings[iDefaultEOLMode],0);
        if (iSrcEncoding != -1) {
          pCurDoc->iEncoding = iSrcEncoding;
          pCurDoc->iOriginalEncoding = iSrcEncoding;
        }
        else {
          pCurDoc->iEncoding = iDefaultEncoding;
          pCurDoc->iOriginalEncoding = iDefaultEncoding;
        }
        SendMessage(hwndEdit,SCI_SETCODEPAGE,(pCurDoc->iEncoding == CPI_DEFAULT) ? iDefaultCodePage : SC_CP_UTF8,0);
        pCurDoc->bReadOnly = FALSE;
        EditSetNewText(hwndEdit,"",0);
        GetFileStamp(szFileName,&pCurDoc->fsFile);
        Session_DocRebased(pCurDoc);
      }
    }
    else
      return FALSE;
  }

  else {
    if (!bReload && !DocIsPristine(pCurDoc)) {
      pPrevDoc = pCurDoc;
      if (!DocNew())
        return FALSE;
    }
    fSuccess = FileIO(TRUE,szFileName,bNoEncDetect,&pCurDoc->iEncoding,&pCurDoc->iEOLMode,&bUnicodeErr,&bFileTooBig,NULL,FALSE);

    // Nothing to show in the new tab
    if (!fSuccess && pPrevDoc) {
      pDoc = pCurDoc;
      DocActivate(pPrevDoc);
      DocDestroy(pDoc);
    }
  }

  if (fSuccess) {
    lstrcpy(pCurDoc->szCurFile,szFileName);
    SetDlgItemText(hwndMain,IDC_FILENAME,pCurDoc->szCurFile);
    SetDlgItemInt(hwndMain,IDC_REUSELOCK,GetTickCount(),FALSE);
    if (!fKeepTitleExcerpt)
      lstrcpy(pCurDoc->szTitleExcerpt,L"");
    if (!flagLexerSpecified) // flag will be cleared
      Style_SetLexerFromFile(hwndEdit,pCurDoc->szCurFile);
    UpdateLineNumberWidth();
    pCurDoc->iOriginalEncoding = pCurDoc->iEncoding;
    pCurDoc->bModified = FALSE;
    //bReadOnly = FALSE;
    SendMessage(hwndEdit,SCI_SETEOLMODE,pCurDoc->iEOLMode,0);
    MRU_AddFile(pFileMRU,szFileName,flagRelativeFileMRU,flagPortableMyDocs);
    if (flagUseSystemMRU == 2)
      SHAddToRecentDocs(SHARD_PATHW,szFileName);
    UpdateWindowTitle();

    // Install watching of the current file
    if (!bReload)
      pCurDoc->iFileWatchingMode = bResetFileWatching ? 0 : iFileWatchingMode;
    InstallFileWatching(pCurDoc);

    pCurDoc->bEOLsChosen = FALSE;
    if (!bReload)
      pCurDoc->bKeepEOLs = FALSE;
    if (!pCurDoc->bKeepEOLs)
      SetAskEOLs(pCurDoc);

    // the .LOG feature ...
    if (SendMessage(hwndEdit,SCI_GETLENGTH,0,0) >= 4) {
      char tchLog[5] = "";
      SendMessage(hwndEdit,SCI_GETTEXT,5,(LPARAM)tchLog);
      if (lstrcmpiA(tchLog,".LOG") == 0) {
        EditJumpTo(hwndEdit,-1,0);
        SendMessage(hwndEdit,SCI_BEGINUNDOACTION,0,0);
        SendMessage(hwndEdit,SCI_NEWLINE,0,0);
        SendMessage(hwndMain,WM_COMMAND,MAKELONG(IDM_EDIT_INSERT_SHORTDATE,1),0);
        EditJumpTo(hwndEdit,-1,0);
        SendMessage(hwndEdit,SCI_NEWLINE,0,0);
        SendMessage(hwndEdit,SCI_ENDUNDOACTION,0,0);
        EditJumpTo(hwndEdit,-1,0);
        EditEnsureSelectionVisible(hwndEdit);
      }
    }

    // Show warning: Unicode file loaded as ANSI
    if (bUnicodeErr)
      MsgBox(MBWARN,IDS_ERR_UNICODE);
  }

  else if (!bFileTooBig)
    MsgBox(MBWARN,IDS_ERR_LOADFILE,szFileName);

  return(fSuccess);
}


//=============================================================================
//
//  FileSave()
//
//
BOOL FileSave(BOOL bSaveAlways,BOOL bAsk,BOOL bSaveAs,BOOL bSaveCopy)
{
  WCHAR tchFile[MAX_PATH];
  BOOL fSuccess = FALSE;
  BOOL bCancelDataLoss = FALSE;

  BOOL bIsEmptyNewFile = FALSE;
  if (lstrlen(pCurDoc->szCurFile) == 0) {
    int cchText = (int)SendMessage(hwndEdit,SCI_GETLENGTH,0,0);
    if (cchText == 0)
      bIsEmptyNewFile = TRUE;
    else if (cchText < 1023) {
      char tchText[2048];
      SendMessage(hwndEdit,SCI_GETTEXT,(WPARAM)2047,(LPARAM)tchText);
      StrTrimA(tchText," \t\n\r");
      if (lstrlenA(tchText) == 0)
        bIsEmptyNewFile = TRUE;
    }
  }

  if (!bSaveAlways && (!pCurDoc->bModified && pCurDoc->iEncoding == pCurDoc->iOriginalEncoding || bIsEmptyNewFile) && !bSaveAs)
    return TRUE;

  if (bAsk)
  {
    // File or "Untitled" ...
    WCHAR tch[MAX_PATH];
    if (lstrlen(pCurDoc->szCurFile))
      lstrcpy(tch,pCurDoc->szCurFile);
    else
      GetString(IDS_UNTITLED,tch,COUNTOF(tch));

    switch (MsgBox(MBYESNOCANCEL,IDS_ASK_SAVE,tch)) {
      case IDCANCEL:
        return FALSE;
      case IDNO:
        return TRUE;
    }
  }

  // Read only...
  if (!bSaveAs && !bSaveCopy && lstrlen(pCurDoc->szCurFile))
  {
    DWORD dwFileAttributes = GetFileAttributes(pCurDoc->szCurFile);
    if (dwFileAttributes != INVALID_FILE_ATTRIBUTES)
      pCurDoc->bReadOnly = (dwFileAttributes & FILE_ATTRIBUTE_READONLY);
    if (pCurDoc->bReadOnly) {
      UpdateWindowTitle();
      if (MsgBox(MBYESNOWARN,IDS_READONLY_SAVE,pCurDoc->szCurFile) == IDYES)
        bSaveAs = TRUE;
      else
        return FALSE;
    }
  }

  // Never convert inconsistent line endings if the user didn't choose to
  if (bFixLineEndings && !pCurDoc->bKeepEOLs && !pCurDoc->bEOLsChosen && Doc_HasMixedEOLs(pCurDoc))
    AskEOLs(pCurDoc,TRUE);

  // Save As...
  if (bSaveAs || bSaveCopy || lstrlen(pCurDoc->szCurFile) == 0)
  {
    WCHAR tchInitialDir[MAX_PATH] = L"";
    if (bSaveCopy && lstrlen(tchLastSaveCopyDir)) {
      lstrcpy(tchInitialDir,tchLastSaveCopyDir);
      lstrcpy(tchFile,tchLastSaveCopyDir);
      PathAppend(tchFile,PathFindFileName(pCurDoc->szCurFile));
    }
    else
      lstrcpy(tchFile,pCurDoc->szCurFile);

    if (SaveFileDlg(hwndMain,tchFile,COUNTOF(tchFile),tchInitialDir))
    {
      // Don't overwrite a file behind the back of its tab
      DOCUMENT *pDoc = Doc_FromFile(tchFile);
      if (pDoc && pDoc != pCurDoc) {
        MsgBox(MBWARN,IDS_ERR_FILEINTAB,tchFile);
        return FALSE;
      }

      if (fSuccess = FileIO(FALSE,tchFile,FALSE,&pCurDoc->iEncoding,&pCurDoc->iEOLMode,NULL,NULL,&bCancelDataLoss,bSaveCopy))
      {
        if (!bSaveCopy)
        {
          lstrcpy(pCurDoc->szCurFile,tchFile);
          SetDlgItemText(hwndMain,IDC_FILENAME,pCurDoc->szCurFile);
          SetDlgItemInt(hwndMain,IDC_REUSELOCK,GetTickCount(),FALSE);
          if (!fKeepTitleExcerpt)
            lstrcpy(pCurDoc->szTitleExcerpt,L"");
          Style_SetLexerFromFile(hwndEdit,pCurDoc->szCurFile);
          UpdateStatusbar();
          UpdateLineNumberWidth();
        }
        else {
          lstrcpy(tchLastSaveCopyDir,tchFile);
          PathRemoveFileSpec(tchLastSaveCopyDir);
        }
      }
    }
    else
      return FALSE;
  }

  else
    fSuccess = FileIO(FALSE,pCurDoc->szCurFile,FALSE,&pCurDoc->iEncoding,&pCurDoc->iEOLMode,NULL,NULL,&bCancelDataLoss,FALSE);

  if (fSuccess)
  {
    if (!bSaveCopy)
    {
      pCurDoc->bModified = FALSE;
      pCurDoc->iOriginalEncoding = pCurDoc->iEncoding;
      MRU_AddFile(pFileMRU,pCurDoc->szCurFile,flagRelativeFileMRU,flagPortableMyDocs);
      if (flagUseSystemMRU == 2)
        SHAddToRecentDocs(SHARD_PATHW,pCurDoc->szCurFile);
      UpdateWindowTitle();

      // Install watching of the current file
      if (bSaveAs && bResetFileWatching)
        pCurDoc->iFileWatchingMode = 0;
      InstallFileWatching(pCurDoc);
    }
  }

  else if (!bCancelDataLoss)
  {
    if (lstrlen(pCurDoc->szCurFile) != 0)
      lstrcpy(tchFile,pCurDoc->szCurFile);

    UpdateWindowTitle();

    MsgBox(MBWARN,IDS_ERR_SAVEFILE,tchFile);
  }

  return(fSuccess);
}


//=============================================================================
//
//  GetOpenDlgDir() - The folder the Open dialog box starts in
//
static void GetOpenDlgDir(LPWSTR lpszDir,int cchDir)
{
  if (lstrlen(pCurDoc->szCurFile)) {
    lstrcpyn(lpszDir,pCurDoc->szCurFile,cchDir);
    PathRemoveFileSpec(lpszDir);
  }
  else if (lstrlen(tchDefaultDir)) {
    ExpandEnvironmentStrings(tchDefaultDir,lpszDir,cchDir);
    if (PathIsRelative(lpszDir)) {
      WCHAR tchModule[MAX_PATH];
      GetModuleFileName(NULL,tchModule,COUNTOF(tchModule));
      PathRemoveFileSpec(tchModule);
      PathAppend(tchModule,lpszDir);
      PathCanonicalize(lpszDir,tchModule);
    }
  }
  else
    lstrcpyn(lpszDir,g_wchWorkingDirectory,cchDir);
}


//=============================================================================
//
//  OpenFileDlg() - Selects a single file
//
//
BOOL OpenFileDlg(HWND hwnd,LPWSTR lpstrFile,int cchFile,LPCWSTR lpstrInitialDir)
{
  OPENFILENAME ofn;
  WCHAR szFile[MAX_PATH];
  WCHAR szFilter[NUMLEXERS*1024];
  WCHAR tchInitialDir[MAX_PATH] = L"";

  lstrcpy(szFile,L"");
  Style_GetOpenDlgFilterStr(szFilter,COUNTOF(szFilter));

  if (!lpstrInitialDir)
    GetOpenDlgDir(tchInitialDir,COUNTOF(tchInitialDir));

  ZeroMemory(&ofn,sizeof(OPENFILENAME));
  ofn.lStructSize = sizeof(OPENFILENAME);
  ofn.hwndOwner = hwnd;
  ofn.lpstrFilter = szFilter;
  ofn.lpstrFile = szFile;
  ofn.lpstrInitialDir = (lpstrInitialDir) ? lpstrInitialDir : tchInitialDir;
  ofn.nMaxFile = COUNTOF(szFile);
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | /* OFN_NOCHANGEDIR |*/
            OFN_DONTADDTORECENT | OFN_PATHMUSTEXIST |
              OFN_SHAREAWARE /*| OFN_NODEREFERENCELINKS*/;
  ofn.lpstrDefExt = (lstrlen(tchDefaultExtension)) ? tchDefaultExtension : NULL;

  if (GetOpenFileName(&ofn)) {
    lstrcpyn(lpstrFile,szFile,cchFile);
    return TRUE;
  }

  else
    return FALSE;
}


//=============================================================================
//
//  OpenFilesDlg() - Selects one or more files and opens each in a tab
//
//
BOOL OpenFilesDlg(HWND hwnd,LPCWSTR lpstrInitialDir)
{
  BOOL bOpened = FALSE;
  WCHAR szFilter[NUMLEXERS*1024];
  WCHAR tchInitialDir[MAX_PATH] = L"";
  LPWSTR lpList, lpFile;

  Style_GetOpenDlgFilterStr(szFilter,COUNTOF(szFilter));
  if (!lpstrInitialDir)
    GetOpenDlgDir(tchInitialDir,COUNTOF(tchInitialDir));

  lpList = OpenDlg_SelectFiles(hwnd,(lpstrInitialDir) ? lpstrInitialDir : tchInitialDir,
             szFilter,tchDefaultExtension);
  if (!lpList)
    return FALSE;

  for (lpFile = lpList; *lpFile; lpFile += lstrlen(lpFile) + 1) {
    if (lstrlen(lpFile) >= MAX_PATH)
      MsgBox(MBWARN,IDS_ERR_LOADFILE,lpFile);
    else if (FileLoad(FALSE,FALSE,FALSE,FALSE,lpFile))
      bOpened = TRUE;
  }

  LocalFree(lpList);
  return bOpened;
}


//=============================================================================
//
//  SaveFileDlg()
//
//
BOOL SaveFileDlg(HWND hwnd,LPWSTR lpstrFile,int cchFile,LPCWSTR lpstrInitialDir)
{
  OPENFILENAME ofn;
  WCHAR szNewFile[MAX_PATH];
  WCHAR szFilter[NUMLEXERS*1024];
  WCHAR tchInitialDir[MAX_PATH] = L"";

  lstrcpy(szNewFile,lpstrFile);
  Style_GetOpenDlgFilterStr(szFilter,COUNTOF(szFilter));

  if (lstrlen(lpstrInitialDir))
    lstrcpy(tchInitialDir,lpstrInitialDir);
  else if (lstrlen(pCurDoc->szCurFile)) {
    lstrcpy(tchInitialDir,pCurDoc->szCurFile);
    PathRemoveFileSpec(tchInitialDir);
  }
  else if (lstrlen(tchDefaultDir)) {
    ExpandEnvironmentStrings(tchDefaultDir,tchInitialDir,COUNTOF(tchInitialDir));
    if (PathIsRelative(tchInitialDir)) {
      WCHAR tchModule[MAX_PATH];
      GetModuleFileName(NULL,tchModule,COUNTOF(tchModule));
      PathRemoveFileSpec(tchModule);
      PathAppend(tchModule,tchInitialDir);
      PathCanonicalize(tchInitialDir,tchModule);
    }
  }
  else
    lstrcpy(tchInitialDir,g_wchWorkingDirectory);

  ZeroMemory(&ofn,sizeof(OPENFILENAME));
  ofn.lStructSize = sizeof(OPENFILENAME);
  ofn.hwndOwner = hwnd;
  ofn.lpstrFilter = szFilter;
  ofn.lpstrFile = szNewFile;
  ofn.lpstrInitialDir = tchInitialDir;
  ofn.nMaxFile = MAX_PATH;
  ofn.Flags = OFN_HIDEREADONLY /*| OFN_NOCHANGEDIR*/ |
            /*OFN_NODEREFERENCELINKS |*/ OFN_OVERWRITEPROMPT |
            OFN_DONTADDTORECENT | OFN_PATHMUSTEXIST;
  ofn.lpstrDefExt = (lstrlen(tchDefaultExtension)) ? tchDefaultExtension : NULL;

  if (GetSaveFileName(&ofn)) {
    lstrcpyn(lpstrFile,szNewFile,cchFile);
    return TRUE;
  }

  else
    return FALSE;
}


//=============================================================================
//
//  ResolveFileArg() - Full path of a command line argument, lpszFile is a
//                     buffer of at least MAX_PATH characters
//
static void ResolveFileArg(LPWSTR lpszFile)
{
  WCHAR tchTmp[MAX_PATH];

  ExpandEnvironmentStringsEx(lpszFile,MAX_PATH);

  // Search working directory from second instance, first!
  if (PathIsRelative(lpszFile)) {
    StrCpyN(tchTmp,g_wchWorkingDirectory,COUNTOF(tchTmp));
    PathAppend(tchTmp,lpszFile);
    if (!PathFileExists(tchTmp)) {
      WCHAR tchFound[MAX_PATH];
      if (SearchPath(NULL,lpszFile,NULL,COUNTOF(tchFound),tchFound,NULL))
        lstrcpy(tchTmp,tchFound);
    }
    lstrcpy(lpszFile,tchTmp);
  }

  PathCanonicalizeEx(lpszFile);
  GetLongPathNameEx(lpszFile,MAX_PATH);
}


//=============================================================================
//
//  BuildFileList()
//
//  Replaces the raw arguments in lpFileList with the full paths of the files
//  to open. By default, several arguments are taken for a single file name
//  with unquoted spaces only if there's nothing that tells otherwise.
//
static BOOL FileArgExists(LPCWSTR lpszArg)
{
  WCHAR tch[MAX_PATH];
  WCHAR tchArg[MAX_PATH];

  StrCpyN(tchArg,lpszArg,COUNTOF(tchArg));
  ExpandEnvironmentStringsEx(tchArg,COUNTOF(tchArg));
  if (!PathIsRelative(tchArg))
    return(PathFileExists(tchArg));

  StrCpyN(tch,g_wchWorkingDirectory,COUNTOF(tch));
  return(PathAppend(tch,tchArg) && PathFileExists(tch));
}

void BuildFileList()
{
  int i;
  BOOL bMultiple = (flagMultiFileArg == 2);

  if (!lpFileArg)
    return;

  if (flagMultiFileArg == 0 && cFileList > 1 && !FileArgExists(lpFileArg)) {
    bMultiple = bFileArgQuoted;
    for (i = 0; i < cFileList && !bMultiple; i++)
      bMultiple = FileArgExists(lpFileList[i]);
  }

  if (!bMultiple) {
    for (i = 0; i < cFileList; i++)
      LocalFree(lpFileList[i]);
    lpFileList[0] = StrDup(lpFileArg);
    cFileList = 1;
  }

  for (i = 0; i < cFileList; i++) {
    LPWSTR lpszFile = LocalAlloc(LPTR,sizeof(WCHAR)*(MAX_PATH+2));
    StrCpyN(lpszFile,lpFileList[i],MAX_PATH);
    LocalFree(lpFileList[i]);
    if (bMultiple) {
      StrTrim(lpszFile,L" \"");
      PathFixBackslashes(lpszFile);

      // Relative to the root of the current drive
      if (*lpszFile == L'\\' && !PathIsUNC(lpszFile)) {
        WCHAR wchPath[MAX_PATH];
        lstrcpy(wchPath,g_wchWorkingDirectory);
        PathStripToRoot(wchPath);
        PathAppend(wchPath,lpszFile);
        lstrcpy(lpszFile,wchPath);
      }
    }
    ResolveFileArg(lpszFile);
    lpFileList[i] = lpszFile;
  }

  GlobalFree(lpFileArg);
  lpFileArg = NULL;
}


/******************************************************************************
*
* ActivatePrevInst()
*
* Tries to find and activate an already open Notepad3 Window
*
*
******************************************************************************/
static BOOL IsTabsWindow(HWND hwnd)
{
  WCHAR szClassName[64];

  // Don't send anything to the original Notepad2, it would replace its file
  return(GetClassName(hwnd,szClassName,COUNTOF(szClassName)) &&
         lstrcmpi(szClassName,wchWndClass) == 0 &&
         GetProp(hwnd,PROP_NOTEPAD3_TABS) != NULL);
}

// Can files be sent to the window?
static BOOL IsWindowReady(HWND hwnd)
{
  return(IsWindowEnabled(hwnd) || GetProp(hwnd,PROP_NOTEPAD3_ASKEOLS) != NULL);
}

typedef struct _enumreuse
{
  HWND hwnd;
  int iRank;
} ENUMREUSE;

// Find the best window to reuse, the topmost one if there are several
BOOL CALLBACK EnumWndProc(HWND hwnd,LPARAM lParam)
{
  ENUMREUSE *per = (ENUMREUSE*)lParam;

  if (IsTabsWindow(hwnd)) {

    int iRank = IsWindowReady(hwnd) ? 4 : 1;

    // A window without a session is no replacement for one that has it
    if (Session_CanOwn()) {
      int iKind = (int)(INT_PTR)GetProp(hwnd,PROP_NOTEPAD3_TABS);
      if (iKind == WINDOW_SEPARATE)
        return(TRUE);
      if (iKind == WINDOW_SESSION)
        iRank++;
    }

    if (iRank > per->iRank) {
      per->hwnd = hwnd;
      per->iRank = iRank;
    }
  }
  return(TRUE);
}

typedef struct _enumfile
{
  LPCWSTR lpszFile;
  HWND hwnd;
} ENUMFILE;

// Find the window that has a file open in one of its tabs
BOOL CALLBACK EnumWndProc2(HWND hwnd,LPARAM lParam)
{
  ENUMFILE *pef = (ENUMFILE*)lParam;

  if (IsTabsWindow(hwnd)) {

    COPYDATASTRUCT cds;
    DWORD_PTR dwResult = 0;

    cds.dwData = DATA_NOTEPAD3_HASFILE;
    cds.cbData = (lstrlen(pef->lpszFile) + 1) * sizeof(WCHAR);
    cds.lpData = (PVOID)pef->lpszFile;

    if (SendMessageTimeout(hwnd,WM_COPYDATA,(WPARAM)NULL,(LPARAM)&cds,
          SMTO_ABORTIFHUNG,2000,&dwResult) && dwResult) {
      pef->hwnd = hwnd;
      return(FALSE);
    }
  }
  return(TRUE);
}

// Returns FALSE if the window has an active dialog box
static BOOL SendFileToWindow(HWND hwnd,LPCWSTR lpszFile)
{
  COPYDATASTRUCT cds;
  LPNP3PARAMS params;
  LRESULT lResult;
  DWORD cb = sizeof(NP3PARAMS);
  int cchTitleExcerpt;

  cb += (lstrlen(lpszFile) + 1) * sizeof(WCHAR);

  if (lpSchemeArg)
    cb += (lstrlen(lpSchemeArg) + 1) * sizeof(WCHAR);

  cchTitleExcerpt = lstrlen(pCurDoc->szTitleExcerpt);
  if (cchTitleExcerpt)
    cb += (cchTitleExcerpt + 1) * sizeof(WCHAR);

  params = GlobalAlloc(GPTR,cb);
  params->flagFileSpecified = TRUE;
  lstrcpy(&params->wchData,lpszFile);
  params->flagChangeNotify = flagChangeNotify;
  params->flagQuietCreate = flagQuietCreate;
  params->flagLexerSpecified = flagLexerSpecified;
  if (flagLexerSpecified && lpSchemeArg) {
    lstrcpy(StrEnd(&params->wchData)+1,lpSchemeArg);
    params->iInitialLexer = -1;
  }
  else
    params->iInitialLexer = iInitialLexer;
  params->flagJumpTo = flagJumpTo;
  params->iInitialLine = iInitialLine;
  params->iInitialColumn = iInitialColumn;

  params->iSrcEncoding = (lpEncodingArg) ? Encoding_MatchW(lpEncodingArg) : -1;
  params->flagSetEncoding = flagSetEncoding;
  params->flagSetEOLMode = flagSetEOLMode;

  if (cchTitleExcerpt) {
    lstrcpy(StrEnd(&params->wchData)+1,pCurDoc->szTitleExcerpt);
    params->flagTitleExcerpt = 1;
  }
  else
    params->flagTitleExcerpt = 0;

  cds.dwData = DATA_NOTEPAD3_PARAMS;
  cds.cbData = (DWORD)GlobalSize(params);
  cds.lpData = params;

  lResult = SendMessage(hwnd,WM_COPYDATA,(WPARAM)NULL,(LPARAM)&cds);
  GlobalFree(params);

  return(lResult != 0);
}

static void ActivateTabsWindow(HWND hwnd)
{
  if (IsIconic(hwnd))
    ShowWindowAsync(hwnd,SW_RESTORE);

  if (!IsWindowVisible(hwnd)) {
    SendMessage(hwnd,WM_TRAYMESSAGE,0,WM_LBUTTONDBLCLK);
    SendMessage(hwnd,WM_TRAYMESSAGE,0,WM_LBUTTONUP);
  }

  SetForegroundWindow(hwnd);
}

// Returns TRUE if there's nothing left to do for this process, otherwise
// lpFileList contains the files to be opened in a new window
BOOL ActivatePrevInst()
{
  ENUMREUSE er = { NULL, 0 };
  HWND hwndReuse;
  int i;
  int cRemaining = 0;

  if ((flagNoReuseWindow && !flagSingleFileInstance) || flagStartAsTrayIcon || flagNewFromClipboard || flagPasteBoard)
    return(FALSE);

  if (!flagNoReuseWindow)
    EnumWindows(EnumWndProc,(LPARAM)&er);
  hwndReuse = er.hwnd;

  // No files, activate and show an empty tab, like a new window would
  if (cFileList == 0) {
    COPYDATASTRUCT cds = { DATA_NOTEPAD3_BLANKTAB, 0, NULL };
    if (hwndReuse == NULL)
      return(FALSE);
    if (!IsWindowEnabled(hwndReuse))
      return(IDYES != MsgBox(MBYESNO,IDS_ERR_PREVWINDISABLED));
    ActivateTabsWindow(hwndReuse);
    SendMessage(hwndReuse,WM_COPYDATA,(WPARAM)NULL,(LPARAM)&cds);
    return(TRUE);
  }

  for (i = 0; i < cFileList; i++) {

    HWND hwnd = hwndReuse;

    if (flagSingleFileInstance) {
      ENUMFILE ef = { lpFileList[i], NULL };
      EnumWindows(EnumWndProc2,(LPARAM)&ef);
      if (ef.hwnd != NULL)
        hwnd = ef.hwnd;
    }

    if (hwnd != NULL) {

      BOOL bSent = FALSE;

      if (IsWindowReady(hwnd)) {
        ActivateTabsWindow(hwnd);
        bSent = SendFileToWindow(hwnd,lpFileList[i]);
      }

      if (bSent) {
        LocalFree(lpFileList[i]);
        continue;
      }

      // Ask...
      if (IDYES != MsgBox(MBYESNO,IDS_ERR_PREVWINDISABLED))
        return(TRUE);

      // Open all remaining files in a new window
      while (i < cFileList)
        lpFileList[cRemaining++] = lpFileList[i++];
      break;
    }

    lpFileList[cRemaining++] = lpFileList[i];
  }

  cFileList = cRemaining;
  return(cRemaining == 0);
}


//=============================================================================
//
//  RelaunchElevated()
//
//
BOOL RelaunchElevated() {

  if (!IsVista() || fIsElevated || !flagRelaunchElevated || flagDisplayHelp)
    return(FALSE);

  else {

    LPWSTR lpCmdLine;
    LPWSTR lpArg1, lpArg2;
    STARTUPINFO si;
    SHELLEXECUTEINFO sei;

    si.cb = sizeof(STARTUPINFO);
    GetStartupInfo(&si);

    lpCmdLine = GetCommandLine();
    lpArg1 = LocalAlloc(LPTR,sizeof(WCHAR)*(lstrlen(lpCmdLine) + 1));
    lpArg2 = LocalAlloc(LPTR,sizeof(WCHAR)*(lstrlen(lpCmdLine) + 1));
    ExtractFirstArgument(lpCmdLine,lpArg1,lpArg2);

    if (lstrlen(lpArg1)) {

      ZeroMemory(&sei,sizeof(SHELLEXECUTEINFO));
      sei.cbSize = sizeof(SHELLEXECUTEINFO);
      sei.fMask = SEE_MASK_FLAG_NO_UI | /*SEE_MASK_NOASYNC*/0x00000100 | /*SEE_MASK_NOZONECHECKS*/0x00800000;
      sei.hwnd = GetForegroundWindow();
      sei.lpVerb = L"runas";
      sei.lpFile = lpArg1;
      sei.lpParameters = lpArg2;
      sei.lpDirectory = g_wchWorkingDirectory;
      sei.nShow = si.wShowWindow;

      ShellExecuteEx(&sei);
    }

    LocalFree(lpArg1);
    LocalFree(lpArg2);

    return(TRUE);
  }
}


//=============================================================================
//
//  Elevated save
//
//  When a file can't be written for lack of rights, the text is written to a
//  temporary file in the user's account, and this program is started again
//  with administrator rights, only to copy that file into the target:
//
//    Notepad3.exe /elevatedsave "<temporary file>" "<target file>"
//
//  The helper reads no settings and shows no window. Its exit code is 0 or
//  the Windows error code of the failure. The target is written in place, so
//  an existing file keeps its permissions, owner and attributes; its old
//  contents are copied aside first and put back if the copy fails.
//
#define ELEVATEDSAVE_SWITCH L"/elevatedsave"

static DWORD ElevatedSave_Copy(LPCWSTR lpszTemp,LPCWSTR lpszTarget)
{
  HANDLE hSrc, hDst;
  DWORD  dwError = ERROR_SUCCESS;
  DWORD  cbRead;
  BYTE  *pBuf;
  SAFESAVE ss;

  hSrc = CreateFile(lpszTemp,GENERIC_READ,FILE_SHARE_READ,NULL,
                    OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,NULL);
  if (hSrc == INVALID_HANDLE_VALUE)
    return(GetLastError());

  // Read access too, for the copy of the old contents
  hDst = CreateFile(lpszTarget,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,
                    OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  // Same as EditSaveFile(): hidden or system files need these attributes
  if (hDst == INVALID_HANDLE_VALUE) {
    DWORD dwAttributes;
    dwError = GetLastError();
    dwAttributes = GetFileAttributes(lpszTarget);
    if (dwAttributes != INVALID_FILE_ATTRIBUTES) {
      hDst = CreateFile(lpszTarget,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,
                        OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL |
                        (dwAttributes & (FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM)),NULL);
      if (hDst == INVALID_HANDLE_VALUE)
        dwError = GetLastError();
      else
        dwError = ERROR_SUCCESS;
    }
  }
  if (hDst == INVALID_HANDLE_VALUE) {
    CloseHandle(hSrc);
    return(dwError);
  }

  pBuf = LocalAlloc(LPTR,64*1024);
  if (!pBuf) {
    CloseHandle(hDst);
    CloseHandle(hSrc);
    return(ERROR_NOT_ENOUGH_MEMORY);
  }

  // Written to a new file that replaces the target, or in place with the old
  // contents copied aside and put back if anything fails (see SafeSave_Begin()
  // in Helpers.c)
  dwError = SafeSave_Begin(hDst,lpszTarget,&ss);
  if (dwError == ERROR_SUCCESS) {
    while (dwError == ERROR_SUCCESS) {
#ifdef _DEBUG
      // Test hook, see SafeSave_TestFault() in Helpers.c
      WCHAR wch[32];
      if (GetEnvironmentVariable(L"NP3_TEST_SAVEFAULT",wch,COUNTOF(wch)) &&
          lstrcmpi(wch,L"read") == 0) {
        dwError = ERROR_READ_FAULT;
        break;
      }
#endif
      if (!ReadFile(hSrc,pBuf,64*1024,&cbRead,NULL)) {
        dwError = GetLastError();
        break;
      }
      if (cbRead == 0)
        break;
      dwError = SafeSave_Write(&ss,hDst,pBuf,cbRead);
    }

    dwError = SafeSave_End(&hDst,&ss,dwError);
  }

  LocalFree(pBuf);
  if (hDst != INVALID_HANDLE_VALUE && !CloseHandle(hDst) && dwError == ERROR_SUCCESS)
    dwError = GetLastError();
  CloseHandle(hSrc);

  return(dwError);
}

// TRUE if this process is the helper; it has done its work then, and
// *piExitCode is what the process returns
BOOL ElevatedSave_IsHelperCall(int *piExitCode)
{
  int argc = 0;
  LPWSTR *argv = CommandLineToArgvW(GetCommandLine(),&argc);
  BOOL bHelper = FALSE;

  if (argv) {
    if (argc >= 2 && lstrcmpi(argv[1],ELEVATEDSAVE_SWITCH) == 0) {
      bHelper = TRUE;
      // Only the exact form is accepted, nothing else from the command line
      if (argc == 4 && !PathIsRelative(argv[2]) && !PathIsRelative(argv[3]))
        *piExitCode = (int)ElevatedSave_Copy(argv[2],argv[3]);
      else
        *piExitCode = ERROR_INVALID_PARAMETER;
    }
    LocalFree(argv);
  }
  return(bHelper);
}

// Can administrator rights help to write this file? Only asked after
// writing it failed with ERROR_ACCESS_DENIED
BOOL ElevatedSave_CanOffer(LPCWSTR lpszFile)
{
  DWORD dwAttributes;

  if (!IsVista() || fIsElevated)
    return(FALSE);

  // Read-only files can't be written by an administrator either
  dwAttributes = GetFileAttributes(lpszFile);
  if (dwAttributes != INVALID_FILE_ATTRIBUTES &&
      (dwAttributes & (FILE_ATTRIBUTE_READONLY|FILE_ATTRIBUTE_DIRECTORY)))
    return(FALSE);

  return(TRUE);
}

// Starts the helper and waits for it. FALSE if the file was not written,
// with *pbCancelled set if the user refused the request for elevation, else
// with dwLastIOError set to the helper's error.
BOOL ElevatedSave_Run(LPCWSTR lpszTemp,LPCWSTR lpszTarget,BOOL *pbCancelled)
{
  WCHAR tchModule[MAX_PATH];
  WCHAR tchParam[2*MAX_PATH+64];
  SHELLEXECUTEINFO sei;
  DWORD dwExitCode = ERROR_GEN_FAILURE;

  *pbCancelled = FALSE;

  GetModuleFileName(NULL,tchModule,COUNTOF(tchModule));
  wnsprintf(tchParam,COUNTOF(tchParam),L"%s \"%s\" \"%s\"",ELEVATEDSAVE_SWITCH,lpszTemp,lpszTarget);

  ZeroMemory(&sei,sizeof(SHELLEXECUTEINFO));
  sei.cbSize = sizeof(SHELLEXECUTEINFO);
  sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI | /*SEE_MASK_NOASYNC*/0x00000100;
  sei.hwnd = hwndMain;
  sei.lpVerb = L"runas";
  sei.lpFile = tchModule;
  sei.lpParameters = tchParam;
  sei.nShow = SW_HIDE;

  if (!ShellExecuteEx(&sei)) {
    dwLastIOError = GetLastError();
    if (dwLastIOError == ERROR_CANCELLED)
      *pbCancelled = TRUE;
    return(FALSE);
  }

  if (!sei.hProcess) {
    dwLastIOError = ERROR_GEN_FAILURE;
    return(FALSE);
  }

  // Keep the window painted while waiting, but take no input
  while (MsgWaitForMultipleObjects(1,&sei.hProcess,FALSE,INFINITE,QS_PAINT) == WAIT_OBJECT_0 + 1) {
    MSG msg;
    while (PeekMessage(&msg,NULL,0,0,PM_REMOVE|PM_QS_PAINT))
      DispatchMessage(&msg);
  }

  GetExitCodeProcess(sei.hProcess,&dwExitCode);
  CloseHandle(sei.hProcess);

  dwLastIOError = dwExitCode;
  return(dwExitCode == ERROR_SUCCESS);
}


//=============================================================================
//
//  SnapToDefaultPos()
//
//  Aligns Notepad3 to the default window position on the current screen
//
//
void SnapToDefaultPos(HWND hwnd)
{
  WINDOWPLACEMENT wndpl;
  HMONITOR hMonitor;
  MONITORINFO mi;
  int x,y,cx,cy;
  RECT rcOld;

  GetWindowRect(hwnd,&rcOld);

  hMonitor = MonitorFromRect(&rcOld,MONITOR_DEFAULTTONEAREST);
  mi.cbSize = sizeof(mi);
  GetMonitorInfo(hMonitor,&mi);

  y = mi.rcWork.top + 16;
  cy = mi.rcWork.bottom - mi.rcWork.top - 32;
  cx = min(mi.rcWork.right - mi.rcWork.left - 32,cy);
  x = mi.rcWork.right - cx - 16;

  wndpl.length = sizeof(WINDOWPLACEMENT);
  wndpl.flags = WPF_ASYNCWINDOWPLACEMENT;
  wndpl.showCmd = SW_RESTORE;

  wndpl.rcNormalPosition.left = x;
  wndpl.rcNormalPosition.top = y;
  wndpl.rcNormalPosition.right = x + cx;
  wndpl.rcNormalPosition.bottom = y + cy;

  if (EqualRect(&rcOld,&wndpl.rcNormalPosition)) {
    x = mi.rcWork.left + 16;
    wndpl.rcNormalPosition.left = x;
    wndpl.rcNormalPosition.right = x + cx;
  }

  if (GetDoAnimateMinimize()) {
    DrawAnimatedRects(hwnd,IDANI_CAPTION,&rcOld,&wndpl.rcNormalPosition);
    OffsetRect(&wndpl.rcNormalPosition,mi.rcMonitor.left - mi.rcWork.left,mi.rcMonitor.top - mi.rcWork.top);
  }

  SetWindowPlacement(hwnd,&wndpl);
}


//=============================================================================
//
//  ShowNotifyIcon()
//
//
void ShowNotifyIcon(HWND hwnd,BOOL bAdd)
{

  static HICON hIcon;
  NOTIFYICONDATA nid;

  if (!hIcon)
    hIcon = LoadImage(g_hInstance,MAKEINTRESOURCE(IDR_MAINWND),
                      IMAGE_ICON,16,16,LR_DEFAULTCOLOR);

  ZeroMemory(&nid,sizeof(NOTIFYICONDATA));
  nid.cbSize = sizeof(NOTIFYICONDATA);
  nid.hWnd = hwnd;
  nid.uID = 0;
  nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
  nid.uCallbackMessage = WM_TRAYMESSAGE;
  nid.hIcon = hIcon;
  lstrcpy(nid.szTip,L"Notepad3");

  if(bAdd)
    Shell_NotifyIcon(NIM_ADD,&nid);
  else
    Shell_NotifyIcon(NIM_DELETE,&nid);

}


//=============================================================================
//
//  SetNotifyIconTitle()
//
//
void SetNotifyIconTitle(HWND hwnd)
{

  NOTIFYICONDATA nid;
  SHFILEINFO shfi;
  WCHAR tchTitle[128];
  WCHAR tchFormat[32];

  ZeroMemory(&nid,sizeof(NOTIFYICONDATA));
  nid.cbSize = sizeof(NOTIFYICONDATA);
  nid.hWnd = hwnd;
  nid.uID = 0;
  nid.uFlags = NIF_TIP;

  if (lstrlen(pCurDoc->szTitleExcerpt)) {
    GetString(IDS_TITLEEXCERPT,tchFormat,COUNTOF(tchFormat));
    wsprintf(tchTitle,tchFormat,pCurDoc->szTitleExcerpt);
  }

  else if (lstrlen(pCurDoc->szCurFile)) {
    SHGetFileInfo2(pCurDoc->szCurFile,0,&shfi,sizeof(SHFILEINFO),SHGFI_DISPLAYNAME);
    PathCompactPathEx(tchTitle,shfi.szDisplayName,COUNTOF(tchTitle)-4,0);
  }
  else
    GetString(IDS_UNTITLED,tchTitle,COUNTOF(tchTitle)-4);

  if (pCurDoc->bModified || pCurDoc->iEncoding != pCurDoc->iOriginalEncoding)
    lstrcpy(nid.szTip,L"* ");
  else
    lstrcpy(nid.szTip,L"");
  lstrcat(nid.szTip,tchTitle);

  Shell_NotifyIcon(NIM_MODIFY,&nid);

}


//=============================================================================
//
//  UpdateWatchTimer() - One timer for all documents
//
//
static void UpdateWatchTimer()
{
  static BOOL bRunning = FALSE;
  BOOL bNeeded = FALSE;
  int i;

  for (i = 0; i < Doc_GetCount() && !bNeeded; i++)
    bNeeded = (Doc_Get(i)->bRunningWatch || Doc_Get(i)->bChangePending);

  if (bNeeded && !bRunning)
    SetTimer(hwndMain,ID_WATCHTIMER,dwFileCheckInverval,WatchTimerProc);
  else if (!bNeeded && bRunning)
    KillTimer(hwndMain,ID_WATCHTIMER);
  bRunning = bNeeded;
}


//=============================================================================
//
//  StopFileWatching()
//
//
static void CloseFileWatching(DOCUMENT *pDoc)
{
  if (pDoc->hChangeHandle && pDoc->hChangeHandle != INVALID_HANDLE_VALUE)
    FindCloseChangeNotification(pDoc->hChangeHandle);
  pDoc->hChangeHandle = NULL;
  pDoc->bRunningWatch = FALSE;
  pDoc->dwChangeNotifyTime = 0;
}

void StopFileWatching(DOCUMENT *pDoc)
{
  CloseFileWatching(pDoc);
  if (pDoc->bChangePending) {
    pDoc->bChangePending = FALSE;
    TabBar_Update(pDoc);
  }
  UpdateWatchTimer();
}


//=============================================================================
//
//  InstallFileWatching() - After loading or saving a document
//
//
void InstallFileWatching(DOCUMENT *pDoc)
{

  WCHAR tchDirectory[MAX_PATH+40];
  HANDLE hFind;

  // Terminate previous watching
  StopFileWatching(pDoc);

  if (!pDoc->iFileWatchingMode || lstrlen(pDoc->szCurFile) == 0)
    return;

  lstrcpy(tchDirectory,pDoc->szCurFile);
  PathRemoveFileSpec(tchDirectory);

  pDoc->hChangeHandle = FindFirstChangeNotification(tchDirectory,FALSE,
    FILE_NOTIFY_CHANGE_FILE_NAME  | \
    FILE_NOTIFY_CHANGE_DIR_NAME   | \
    FILE_NOTIFY_CHANGE_ATTRIBUTES | \
    FILE_NOTIFY_CHANGE_SIZE | \
    FILE_NOTIFY_CHANGE_LAST_WRITE);

  // Save data of current file
  hFind = FindFirstFile(pDoc->szCurFile,&pDoc->fdCurFile);
  if (hFind != INVALID_HANDLE_VALUE)
    FindClose(hFind);
  else
    ZeroMemory(&pDoc->fdCurFile,sizeof(WIN32_FIND_DATA));

  pDoc->bRunningWatch = TRUE;
  UpdateWatchTimer();
}


//=============================================================================
//
//  IsFileChanged() - Check if the file was changed since watching started
//
//
static BOOL IsFileChanged(DOCUMENT *pDoc)
{
  WIN32_FIND_DATA fdUpdated;
  HANDLE hFind = FindFirstFile(pDoc->szCurFile,&fdUpdated);
  if (INVALID_HANDLE_VALUE != hFind)
    FindClose(hFind);
  else
    // The current file has been removed
    ZeroMemory(&fdUpdated,sizeof(WIN32_FIND_DATA));

  return(CompareFileTime(&pDoc->fdCurFile.ftLastWriteTime,&fdUpdated.ftLastWriteTime) != 0 ||
         pDoc->fdCurFile.nFileSizeLow != fdUpdated.nFileSizeLow ||
         pDoc->fdCurFile.nFileSizeHigh != fdUpdated.nFileSizeHigh);
}


//=============================================================================
//
//  SetChangePending() - The change is reported as soon as the tab is active
//
//
void SetChangePending(DOCUMENT *pDoc)
{
  CloseFileWatching(pDoc);
  pDoc->bChangePending = TRUE;
  TabBar_Update(pDoc);
  UpdateWatchTimer();
}


//=============================================================================
//
//  SetFileWatchingMode()
//
//
void SetFileWatchingMode(DOCUMENT *pDoc,int iMode)
{
  pDoc->iFileWatchingMode = iMode;

  // Don't lose a change that was not reported yet
  if (pDoc->bChangePending)
    return;
  if (pDoc->bRunningWatch && IsFileChanged(pDoc))
    SetChangePending(pDoc);
  else
    InstallFileWatching(pDoc);
}


//=============================================================================
//
//  WatchTimerProc()
//
//
void CALLBACK WatchTimerProc(HWND hwnd,UINT uMsg,UINT_PTR idEvent,DWORD dwTime)
{
  int i;
  for (i = 0; i < Doc_GetCount(); i++)
  {
    DOCUMENT *pDoc = Doc_Get(i);

    if (!pDoc->bRunningWatch)
      continue;

    // Auto-reload, wait until the file isn't being changed anymore
    if (pDoc->dwChangeNotifyTime > 0)
    {
      if (GetTickCount() - pDoc->dwChangeNotifyTime > dwAutoReloadTimeout)
        SetChangePending(pDoc);
    }

    // Check Change Notification Handle, or just the file if there's none
    else if (pDoc->hChangeHandle == INVALID_HANDLE_VALUE ||
             WAIT_OBJECT_0 == WaitForSingleObject(pDoc->hChangeHandle,0))
    {
      // Check if the changes affect the current file
      if (IsFileChanged(pDoc))
      {
        if (pDoc->iFileWatchingMode == 2) {
          CloseFileWatching(pDoc);
          pDoc->bRunningWatch = TRUE; /* ! */
          pDoc->dwChangeNotifyTime = GetTickCount();
        }
        else
          SetChangePending(pDoc);
      }

      else if (pDoc->hChangeHandle != INVALID_HANDLE_VALUE)
        FindNextChangeNotification(pDoc->hChangeHandle);
    }
  }

  if (pCurDoc->bChangePending)
    SendMessage(hwndMain,WM_CHANGENOTIFY,0,0);
}


//=============================================================================
//
//  SetAskEOLs() - If the line endings are inconsistent, the user is asked
//                 about them as soon as the tab is active
//
void SetAskEOLs(DOCUMENT *pDoc)
{
  pDoc->bAskEOLs = TRUE;
  SetTimer(hwndMain,ID_ASKEOLSTIMER,ASKEOLSDELAY,AskEOLsTimer);
}


//=============================================================================
//
//  AskEOLs() - bAlways is FALSE for the question that is asked only once
//
void AskEOLs(DOCUMENT *pDoc,BOOL bAlways)
{
  WCHAR tch[COUNTOF(pDoc->szCurFile)];
  int iEOLMode;
  int iDefault = 0;
  int iResult;

  if (!bAlways) {
    if (!pDoc->bAskEOLs)
      return;
    pDoc->bAskEOLs = FALSE;
    if (pDoc->bKeepEOLs || pDoc->bReadOnly || !Doc_HasMixedEOLs(pDoc))
      return;
  }

  if (lstrlen(pDoc->szCurFile))
    lstrcpy(tch,pDoc->szCurFile);
  else
    GetString(IDS_UNTITLED,tch,COUNTOF(tch));

  // Not always the mode of the document, which isn't reset if a conversion is undone
  iEOLMode = EditDetectEOLMode(pDoc->hwndEdit,
    (char*)SendMessage(pDoc->hwndEdit,SCI_GETCHARACTERPOINTER,0,0),
    (DWORD)SendMessage(pDoc->hwndEdit,SCI_GETLENGTH,0,0));
  while (iDefault < 2 && iLineEndings[iDefault] != iEOLMode)
    iDefault++;

  iResult = LineEndingsDlg(hwndMain,tch,iDefault);

  if (Doc_GetIndex(pDoc) == -1)
    return;

  if (iResult == LINEENDINGS_POSTPONE) {
    if (!bAlways)
      SetAskEOLs(pDoc);
  }
  else if (iResult == LINEENDINGS_KEEP) {
    pDoc->bAskEOLs = FALSE;
    pDoc->bKeepEOLs = TRUE;
    Session_Changed();
  }
  else if (pDoc == pCurDoc) {
    pDoc->bAskEOLs = FALSE;
    SendMessage(hwndMain,WM_COMMAND,MAKELONG(IDM_LINEENDINGS_CRLF+iResult,1),0);
  }
}


//=============================================================================
//
//  AskEOLsTimer() - Runs until the question can be asked
//
void CALLBACK AskEOLsTimer(HWND hwnd,UINT uMsg,UINT_PTR idEvent,DWORD dwTime)
{
  DOCUMENT *pDoc = pCurDoc;

  if (pDoc->bAskEOLs) {

    // First comes the question about a changed file, its text may be replaced.
    // Don't interrupt a walk through the tabs, or a mouse or menu action.
    // GetKeyState() doesn't notice a button released in another window.
    if (pDoc->bChangePending || bTabWalk || GetCapture() ||
        GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) < 0 ||
        !IsWindowEnabled(hwnd) || !IsWindowVisible(hwnd) || IsIconic(hwnd))
      return;
  }

  KillTimer(hwnd,ID_ASKEOLSTIMER);

  if (pDoc->bAskEOLs) {
    // Other files may arrive in the meantime
    SetProp(hwnd,PROP_NOTEPAD3_ASKEOLS,(HANDLE)1);
    AskEOLs(pDoc,FALSE);
    RemoveProp(hwnd,PROP_NOTEPAD3_ASKEOLS);
  }
}


//=============================================================================
//
//  PasteBoardTimer()
//
//
void CALLBACK PasteBoardTimer(HWND hwnd,UINT uMsg,UINT_PTR idEvent,DWORD dwTime)
{
  if (dwLastCopyTime > 0 && GetTickCount() - dwLastCopyTime > 200) {

    if (SendMessage(hwndEdit,SCI_CANPASTE,0,0)) {

      BOOL bAutoIndent2 = bAutoIndent;
      bAutoIndent = 0;
      EditJumpTo(hwndEdit,-1,0);
      SendMessage(hwndEdit,SCI_BEGINUNDOACTION,0,0);
      if (SendMessage(hwndEdit,SCI_GETLENGTH,0,0) > 0)
        SendMessage(hwndEdit,SCI_NEWLINE,0,0);
      SendMessage(hwndEdit,SCI_PASTE,0,0);
      SendMessage(hwndEdit,SCI_NEWLINE,0,0);
      SendMessage(hwndEdit,SCI_ENDUNDOACTION,0,0);
      EditEnsureSelectionVisible(hwndEdit);
      bAutoIndent = bAutoIndent2;
    }

    dwLastCopyTime = 0;
  }
}



///  End of Notepad3.c  \\\
