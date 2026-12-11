/******************************************************************************
*
*
* Notepad3
*
* DarkMode.c
*   Dark mode for the main window, its controls and the menus
*
*   The title bar uses the documented DWM attribute. Dark scrollbars, list
*   views and popup menus need functions that uxtheme.dll exports only by
*   ordinal, and the dark menu bar draws itself on the undocumented
*   WM_UAHDRAWMENU and WM_UAHDRAWMENUITEM messages. All of it is looked up
*   at run time: whatever is missing stays light.
*
*   In Light mode nothing here changes how a window looks, until the dark
*   mode was used once in the process; switching back then undoes it.
*
* See License.txt for details about distribution and modification.
*
*
******************************************************************************/

#include <windows.h>
#include <commctrl.h>
#include <shlwapi.h>
#include "scintilla.h"
#include "helpers.h"
#include "DarkMode.h"


int iColorMode = COLORMODE_LIGHT;

static BOOL  bDarkActive;  // the effective mode
static BOOL  bEverDark;    // dark mode was applied in this process
static DWORD dwBuild;

// uxtheme.dll, by ordinal; 135 is AllowDarkModeForApp(BOOL) before 1903
typedef BOOL (WINAPI *PFNALLOWDARKMODEFORWINDOW)(HWND,BOOL);
typedef int  (WINAPI *PFNSETPREFERREDAPPMODE)(int);
typedef void (WINAPI *PFNFLUSHMENUTHEMES)(void);
typedef void (WINAPI *PFNREFRESHIMMERSIVECOLORPOLICYSTATE)(void);
typedef HRESULT (WINAPI *PFNSETWINDOWTHEME)(HWND,LPCWSTR,LPCWSTR);
typedef HRESULT (WINAPI *PFNDWMSETWINDOWATTRIBUTE)(HWND,DWORD,LPCVOID,DWORD);

static PFNALLOWDARKMODEFORWINDOW pfnAllowDarkModeForWindow;
static PFNSETPREFERREDAPPMODE pfnSetPreferredAppMode;
static PFNFLUSHMENUTHEMES pfnFlushMenuThemes;
static PFNREFRESHIMMERSIVECOLORPOLICYSTATE pfnRefreshImmersiveColorPolicyState;
static PFNSETWINDOWTHEME pfnSetWindowTheme;
static PFNDWMSETWINDOWATTRIBUTE pfnDwmSetWindowAttribute;

#define APPMODE_DEFAULT    0
#define APPMODE_FORCEDARK  2

#define DWMWA_DARKMODE_OLD 19   // before Windows 10 2004
#define DWMWA_DARKMODE     20

// Undocumented menu bar messages
#define WM_UAHDRAWMENU      0x0091
#define WM_UAHDRAWMENUITEM  0x0092

typedef struct _UAHMENU
{
  HMENU hmenu;
  HDC   hdc;
  DWORD dwFlags;
} UAHMENU;

typedef union _UAHMENUITEMMETRICS
{
  struct { DWORD cx; DWORD cy; } rgsizeBar[2];
  struct { DWORD cx; DWORD cy; } rgsizePopup[4];
} UAHMENUITEMMETRICS;

typedef struct _UAHMENUPOPUPMETRICS
{
  DWORD rgcx[4];
  DWORD fUpdateMaxWidths : 2;
} UAHMENUPOPUPMETRICS;

typedef struct _UAHMENUITEM
{
  int iPosition;
  UAHMENUITEMMETRICS umim;
  UAHMENUPOPUPMETRICS umpm;
} UAHMENUITEM;

typedef struct _UAHDRAWMENUITEM
{
  DRAWITEMSTRUCT dis;
  UAHMENU um;
  UAHMENUITEM umi;
} UAHDRAWMENUITEM;

// Colours of the window around the editor
#define DARK_WINDOW      RGB(0x1E,0x1E,0x1E)
#define DARK_FACE        RGB(0x2B,0x2B,0x2B)
#define DARK_TEXT        RGB(0xE0,0xE0,0xE0)
#define DARK_BTNTEXT     RGB(0xC8,0xC8,0xC8)
#define DARK_GRAYTEXT    RGB(0x80,0x80,0x80)
#define DARK_EDGE        RGB(0x45,0x45,0x45)
#define DARK_HOT         RGB(0x3E,0x3E,0x42)
#define DARK_PUSHED      RGB(0x50,0x50,0x56)

static HBRUSH hbrWindow, hbrFace, hbrEdge, hbrHot, hbrPushed;
static HFONT  hFontMenu;


//=============================================================================
//
//  DarkMode_ReadSystemMode() - TRUE if Windows asks apps for dark mode
//
static BOOL DarkMode_ReadSystemMode()
{
  DWORD dwValue = 1, cb = sizeof(DWORD);
  if (RegGetValue(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,NULL,&dwValue,&cb) != ERROR_SUCCESS)
    return FALSE;
  return (dwValue == 0);
}


static BOOL DarkMode_Compute()
{
  if (iColorMode == COLORMODE_DARK)
    return TRUE;
  if (iColorMode == COLORMODE_SYSTEM)
    return DarkMode_ReadSystemMode();
  return FALSE;
}


//=============================================================================
//
//  DarkMode_Init() - After the settings are loaded, before any window
//
void DarkMode_Init()
{
  typedef LONG (WINAPI *PFNRTLGETVERSION)(PRTL_OSVERSIONINFOW);
  PFNRTLGETVERSION pfnRtlGetVersion;
  RTL_OSVERSIONINFOW osvi;
  HMODULE hmod;

  ZeroMemory(&osvi,sizeof(osvi));
  osvi.dwOSVersionInfoSize = sizeof(osvi);
  pfnRtlGetVersion = (PFNRTLGETVERSION)GetProcAddress(GetModuleHandle(L"ntdll.dll"),"RtlGetVersion");
  if (pfnRtlGetVersion && pfnRtlGetVersion(&osvi) == 0 && osvi.dwMajorVersion >= 10)
    dwBuild = osvi.dwBuildNumber;

  if ((hmod = LoadLibraryEx(L"uxtheme.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32)) != NULL) {
    pfnSetWindowTheme = (PFNSETWINDOWTHEME)GetProcAddress(hmod,"SetWindowTheme");
    // The ordinals exist since Windows 10 1809
    if (dwBuild >= 17763) {
      pfnRefreshImmersiveColorPolicyState = (PFNREFRESHIMMERSIVECOLORPOLICYSTATE)GetProcAddress(hmod,MAKEINTRESOURCEA(104));
      pfnAllowDarkModeForWindow = (PFNALLOWDARKMODEFORWINDOW)GetProcAddress(hmod,MAKEINTRESOURCEA(133));
      pfnSetPreferredAppMode = (PFNSETPREFERREDAPPMODE)GetProcAddress(hmod,MAKEINTRESOURCEA(135));
      pfnFlushMenuThemes = (PFNFLUSHMENUTHEMES)GetProcAddress(hmod,MAKEINTRESOURCEA(136));
    }
  }

  if (dwBuild >= 17763 && (hmod = LoadLibraryEx(L"dwmapi.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32)) != NULL)
    pfnDwmSetWindowAttribute = (PFNDWMSETWINDOWATTRIBUTE)GetProcAddress(hmod,"DwmSetWindowAttribute");

  hbrWindow = CreateSolidBrush(DARK_WINDOW);
  hbrFace = CreateSolidBrush(DARK_FACE);
  hbrEdge = CreateSolidBrush(DARK_EDGE);
  hbrHot = CreateSolidBrush(DARK_HOT);
  hbrPushed = CreateSolidBrush(DARK_PUSHED);

  bDarkActive = DarkMode_Compute();
}


BOOL DarkMode_IsActive()
{
  return bDarkActive;
}


//=============================================================================
//
//  DarkMode_Update() - After a change of the setting or of the Windows mode;
//                      TRUE if the effective mode changed
//
BOOL DarkMode_Update()
{
  BOOL bDark = DarkMode_Compute();
  if (bDark == bDarkActive)
    return FALSE;
  bDarkActive = bDark;
  return TRUE;
}


//=============================================================================
//
//  DarkMode_IsColorSchemeChange() - For WM_SETTINGCHANGE
//
BOOL DarkMode_IsColorSchemeChange(LPARAM lParam)
{
  if (lParam && lstrcmpi((LPCWSTR)lParam,L"ImmersiveColorSet") == 0) {
    if (pfnRefreshImmersiveColorPolicyState)
      pfnRefreshImmersiveColorPolicyState();
    return TRUE;
  }
  return FALSE;
}


//=============================================================================
//
//  DarkMode_SetAppMode() - Popup menus follow the app mode
//
static void DarkMode_SetAppMode(BOOL bDark)
{
  if (pfnSetPreferredAppMode) {
    if (dwBuild >= 18362)
      pfnSetPreferredAppMode(bDark ? APPMODE_FORCEDARK : APPMODE_DEFAULT);
    else
      ((BOOL (WINAPI *)(BOOL))pfnSetPreferredAppMode)(bDark);  // AllowDarkModeForApp()
  }
  if (pfnFlushMenuThemes)
    pfnFlushMenuThemes();
}


static void DarkMode_UpdateMenuFont()
{
  NONCLIENTMETRICS ncm;
  if (hFontMenu)
    DeleteObject(hFontMenu);
  hFontMenu = NULL;
  ncm.cbSize = CCSIZEOF_STRUCT(NONCLIENTMETRICS,lfMessageFont);
  if (SystemParametersInfo(SPI_GETNONCLIENTMETRICS,ncm.cbSize,&ncm,0))
    hFontMenu = CreateFontIndirect(&ncm.lfMenuFont);
}


//=============================================================================
//
//  DarkMode_ApplyToMainWindow() - Title bar, menus; bRedraw after a switch
//
void DarkMode_ApplyToMainWindow(HWND hwnd,BOOL bRedraw)
{
  BOOL bDark = bDarkActive;

  if (!bDark && !bEverDark)
    return;
  if (bDark)
    bEverDark = TRUE;

  DarkMode_UpdateMenuFont();

  if (pfnAllowDarkModeForWindow)
    pfnAllowDarkModeForWindow(hwnd,bDark);
  if (pfnDwmSetWindowAttribute) {
    if (FAILED(pfnDwmSetWindowAttribute(hwnd,DWMWA_DARKMODE,&bDark,sizeof(bDark))))
      pfnDwmSetWindowAttribute(hwnd,DWMWA_DARKMODE_OLD,&bDark,sizeof(bDark));
  }
  DarkMode_SetAppMode(bDark);

  if (bRedraw) {
    // The title bar takes the new colours when it is next activated
    if (GetActiveWindow() == hwnd) {
      SendMessage(hwnd,WM_NCACTIVATE,FALSE,0);
      SendMessage(hwnd,WM_NCACTIVATE,TRUE,0);
    }
    else
      SendMessage(hwnd,WM_NCACTIVATE,FALSE,0);
    DrawMenuBar(hwnd);
    RedrawWindow(hwnd,NULL,NULL,RDW_INVALIDATE|RDW_ERASE|RDW_FRAME|RDW_ALLCHILDREN);
  }
}


//=============================================================================
//
//  DarkMode_ApplyToControl() - Dark scrollbars and the like, from the given
//                              theme class, e.g. DarkMode_Explorer
//
void DarkMode_ApplyToControl(HWND hwnd,LPCWSTR pszDarkTheme)
{
  if (!hwnd || (!bDarkActive && !bEverDark))
    return;
  if (bDarkActive)
    bEverDark = TRUE;
  if (pfnAllowDarkModeForWindow)
    pfnAllowDarkModeForWindow(hwnd,bDarkActive);
  if (pfnSetWindowTheme)
    pfnSetWindowTheme(hwnd,bDarkActive ? pszDarkTheme : NULL,NULL);
  SetWindowPos(hwnd,NULL,0,0,0,0,SWP_NOZORDER|SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_FRAMECHANGED);
}


//=============================================================================
//
//  DarkMode_ListViewSubclassProc() - Light text in the dark header
//
static LRESULT CALLBACK DarkMode_ListViewSubclassProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam,
                                                      UINT_PTR uIdSubclass,DWORD_PTR dwRefData)
{
  if (umsg == WM_NOTIFY && bDarkActive) {
    LPNMCUSTOMDRAW pnmcd = (LPNMCUSTOMDRAW)lParam;
    if (pnmcd->hdr.code == NM_CUSTOMDRAW && pnmcd->hdr.hwndFrom == ListView_GetHeader(hwnd)) {
      if (pnmcd->dwDrawStage == CDDS_PREPAINT)
        return CDRF_NOTIFYITEMDRAW;
      if (pnmcd->dwDrawStage == CDDS_ITEMPREPAINT) {
        SetTextColor(pnmcd->hdc,DARK_TEXT);
        return CDRF_DODEFAULT;
      }
    }
  }
  else if (umsg == WM_NCPAINT && bDarkActive) {
    // The client edge, dark instead of the light grey of the theme
    LRESULT lr = DefSubclassProc(hwnd,umsg,wParam,lParam);
    HDC hdc = GetWindowDC(hwnd);
    if (hdc) {
      RECT rcWindow, rcClient;
      int i, cx;
      GetWindowRect(hwnd,&rcWindow);
      GetClientRect(hwnd,&rcClient);
      MapWindowPoints(hwnd,NULL,(POINT*)&rcClient,2);
      cx = rcClient.left - rcWindow.left;
      OffsetRect(&rcWindow,-rcWindow.left,-rcWindow.top);
      for (i = 0; i < cx; i++) {
        FrameRect(hdc,&rcWindow,(i == 0) ? hbrEdge : hbrWindow);
        InflateRect(&rcWindow,-1,-1);
      }
      ReleaseDC(hwnd,hdc);
    }
    return lr;
  }
  else if (umsg == WM_NCDESTROY)
    RemoveWindowSubclass(hwnd,DarkMode_ListViewSubclassProc,uIdSubclass);
  return DefSubclassProc(hwnd,umsg,wParam,lParam);
}


//=============================================================================
//
//  DarkMode_ApplyToListView() - Scrollbars, header and colours
//
void DarkMode_ApplyToListView(HWND hwnd)
{
  if (!hwnd || (!bDarkActive && !bEverDark))
    return;
  SetWindowSubclass(hwnd,DarkMode_ListViewSubclassProc,1,0);
  DarkMode_ApplyToControl(hwnd,L"DarkMode_Explorer");
  DarkMode_ApplyToControl(ListView_GetHeader(hwnd),L"DarkMode_ItemsView");
  ListView_SetBkColor(hwnd,bDarkActive ? DARK_WINDOW : GetSysColor(COLOR_WINDOW));
  ListView_SetTextBkColor(hwnd,bDarkActive ? DARK_WINDOW : GetSysColor(COLOR_WINDOW));
  ListView_SetTextColor(hwnd,bDarkActive ? RGB(0xD4,0xD4,0xD4) : GetSysColor(COLOR_WINDOWTEXT));
  InvalidateRect(hwnd,NULL,TRUE);
}


//=============================================================================
//
//  DarkMode_GetSysColor(), DarkMode_GetSysColorBrush() - System colours, or
//  their counterparts in dark mode
//
COLORREF DarkMode_GetSysColor(int nIndex)
{
  if (bDarkActive) {
    switch (nIndex) {
      case COLOR_WINDOW:     return DARK_WINDOW;
      case COLOR_BTNFACE:    return DARK_FACE;
      case COLOR_WINDOWTEXT: return DARK_TEXT;
      case COLOR_BTNTEXT:    return DARK_BTNTEXT;
      case COLOR_GRAYTEXT:   return DARK_GRAYTEXT;
      case COLOR_BTNSHADOW:  return DARK_EDGE;
    }
  }
  return GetSysColor(nIndex);
}


HBRUSH DarkMode_GetSysColorBrush(int nIndex)
{
  if (bDarkActive) {
    switch (nIndex) {
      case COLOR_WINDOW:     return hbrWindow;
      case COLOR_BTNFACE:    return hbrFace;
      case COLOR_BTNSHADOW:  return hbrEdge;
    }
  }
  return GetSysColorBrush(nIndex);
}


//=============================================================================
//
//  Menu bar
//
static void DarkMode_DrawMenuBar(HWND hwnd,UAHMENU *pUDM)
{
  MENUBARINFO mbi;
  RECT rc, rcWindow;

  mbi.cbSize = sizeof(mbi);
  if (!GetMenuBarInfo(hwnd,OBJID_MENU,0,&mbi))
    return;
  GetWindowRect(hwnd,&rcWindow);
  rc = mbi.rcBar;
  OffsetRect(&rc,-rcWindow.left,-rcWindow.top);
  rc.top -= 1;
  FillRect(pUDM->hdc,&rc,hbrFace);
}


static void DarkMode_DrawMenuBarItem(UAHDRAWMENUITEM *pUDMI)
{
  WCHAR wch[256] = L"";
  MENUITEMINFO mii;
  UINT uState = pUDMI->dis.itemState;
  UINT uFormat = DT_CENTER|DT_SINGLELINE|DT_VCENTER;
  HBRUSH hbr = hbrFace;
  COLORREF crText = DARK_TEXT;
  HFONT hFontOld = NULL;

  ZeroMemory(&mii,sizeof(mii));
  mii.cbSize = sizeof(mii);
  mii.fMask = MIIM_STRING;
  mii.dwTypeData = wch;
  mii.cch = COUNTOF(wch) - 1;
  GetMenuItemInfo(pUDMI->um.hmenu,pUDMI->umi.iPosition,TRUE,&mii);

  if (uState & (ODS_HOTLIGHT))
    hbr = hbrHot;
  if (uState & (ODS_SELECTED))
    hbr = hbrPushed;
  if (uState & (ODS_GRAYED|ODS_DISABLED|ODS_INACTIVE))
    crText = DARK_GRAYTEXT;
  if (uState & ODS_NOACCEL)
    uFormat |= DT_HIDEPREFIX;

  FillRect(pUDMI->um.hdc,&pUDMI->dis.rcItem,hbr);
  SetBkMode(pUDMI->um.hdc,TRANSPARENT);
  SetTextColor(pUDMI->um.hdc,crText);
  if (hFontMenu)
    hFontOld = SelectObject(pUDMI->um.hdc,hFontMenu);
  DrawText(pUDMI->um.hdc,wch,-1,&pUDMI->dis.rcItem,uFormat);
  if (hFontOld)
    SelectObject(pUDMI->um.hdc,hFontOld);
}


// The light line between the menu bar and the client area
static void DarkMode_DrawMenuBarLine(HWND hwnd)
{
  MENUBARINFO mbi;
  RECT rcClient, rcWindow;
  HDC hdc;

  mbi.cbSize = sizeof(mbi);
  if (!GetMenu(hwnd) || !GetMenuBarInfo(hwnd,OBJID_MENU,0,&mbi))
    return;

  GetClientRect(hwnd,&rcClient);
  MapWindowPoints(hwnd,NULL,(POINT*)&rcClient,2);
  GetWindowRect(hwnd,&rcWindow);
  OffsetRect(&rcClient,-rcWindow.left,-rcWindow.top);
  rcClient.bottom = rcClient.top;
  rcClient.top--;

  if ((hdc = GetWindowDC(hwnd)) != NULL) {
    FillRect(hdc,&rcClient,hbrFace);
    ReleaseDC(hwnd,hdc);
  }
}


//=============================================================================
//
//  DarkMode_MainWndProc() - Called first by the main window procedure;
//                           TRUE if the message was handled, with *plr
//
BOOL DarkMode_MainWndProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam,LRESULT *plr)
{
  if (!bDarkActive)
    return FALSE;

  switch (umsg)
  {
    case WM_UAHDRAWMENU:
      DarkMode_DrawMenuBar(hwnd,(UAHMENU*)lParam);
      *plr = TRUE;
      return TRUE;

    case WM_UAHDRAWMENUITEM:
      DarkMode_DrawMenuBarItem((UAHDRAWMENUITEM*)lParam);
      *plr = TRUE;
      return TRUE;

    case WM_NCPAINT:
    case WM_NCACTIVATE:
      *plr = DefWindowProc(hwnd,umsg,wParam,lParam);
      DarkMode_DrawMenuBarLine(hwnd);
      return TRUE;

    case WM_ERASEBKGND:
      {
        RECT rc;
        GetClientRect(hwnd,&rc);
        FillRect((HDC)wParam,&rc,hbrFace);
        *plr = 1;
      }
      return TRUE;
  }
  return FALSE;
}


//=============================================================================
//
//  Status bar, drawn here in dark mode
//
static void DarkMode_PaintStatusBar(HWND hwnd,HDC hdc)
{
  RECT rc;
  HFONT hFont, hFontOld;
  WCHAR wch[512];
  int i, cParts, iDpi, s, cxPad;
  BOOL bSimple = (BOOL)SendMessage(hwnd,SB_ISSIMPLE,0,0);
  HWND hwndParent = GetParent(hwnd);

  GetClientRect(hwnd,&rc);
  FillRect(hdc,&rc,hbrFace);
  // A line at the top, against the window above
  rc.bottom = rc.top + 1;
  FillRect(hdc,&rc,hbrEdge);

  iDpi = GetDeviceCaps(hdc,LOGPIXELSY);
  s = max(iDpi / 96,1);
  cxPad = MulDiv(4,iDpi,96);

  hFont = (HFONT)SendMessage(hwnd,WM_GETFONT,0,0);
  hFontOld = SelectObject(hdc,hFont ? hFont : GetStockObject(DEFAULT_GUI_FONT));
  SetBkMode(hdc,TRANSPARENT);
  SetTextColor(hdc,DARK_TEXT);

  cParts = bSimple ? 1 : (int)SendMessage(hwnd,SB_GETPARTS,0,0);
  for (i = 0; i < cParts; i++) {
    int iPart = bSimple ? SB_SIMPLEID : i;
    *wch = 0;
    if (bSimple)
      GetClientRect(hwnd,&rc);
    else
      SendMessage(hwnd,SB_GETRECT,i,(LPARAM)&rc);
    if (LOWORD(SendMessage(hwnd,SB_GETTEXTLENGTH,iPart,0)) < COUNTOF(wch))
      SendMessage(hwnd,SB_GETTEXT,iPart,(LPARAM)wch);
    if (!bSimple && i < cParts - 1) {
      RECT rcLine = rc;
      rcLine.left = rcLine.right - 1;
      rcLine.top += 3 * s;
      rcLine.bottom -= 2 * s;
      FillRect(hdc,&rcLine,hbrEdge);
    }
    rc.left += cxPad;
    DrawText(hdc,wch,-1,&rc,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
  }
  SelectObject(hdc,hFontOld);

  // Size grip
  if (hwndParent && !IsZoomed(hwndParent) &&
      (GetWindowLongPtr(hwndParent,GWL_STYLE) & WS_THICKFRAME)) {
    int r, c;
    GetClientRect(hwnd,&rc);
    for (r = 0; r < 3; r++) {
      for (c = 0; c < 3; c++) {
        if (r + c >= 2) {
          RECT rcDot;
          rcDot.left = rc.right - (3 - c) * 4 * s;
          rcDot.top = rc.bottom - (3 - r) * 4 * s;
          rcDot.right = rcDot.left + 2 * s;
          rcDot.bottom = rcDot.top + 2 * s;
          FillRect(hdc,&rcDot,hbrPushed);
        }
      }
    }
  }
}


static void DarkMode_PaintReBar(HWND hwnd,HDC hdc)
{
  RECT rc;
  GetClientRect(hwnd,&rc);
  FillRect(hdc,&rc,hbrFace);
}


static LRESULT CALLBACK DarkMode_BarSubclassProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam,
                                                 UINT_PTR uIdSubclass,DWORD_PTR dwRefData)
{
  BOOL bStatus = (uIdSubclass == 1);

  if (umsg == WM_NCDESTROY) {
    RemoveWindowSubclass(hwnd,DarkMode_BarSubclassProc,uIdSubclass);
    return DefSubclassProc(hwnd,umsg,wParam,lParam);
  }
  if (!bDarkActive)
    return DefSubclassProc(hwnd,umsg,wParam,lParam);

  switch (umsg)
  {
    case WM_ERASEBKGND:
      if (!bStatus)
        DarkMode_PaintReBar(hwnd,(HDC)wParam);
      return 1;

    case WM_PRINTCLIENT:
      if (bStatus)
        DarkMode_PaintStatusBar(hwnd,(HDC)wParam);
      else
        DarkMode_PaintReBar(hwnd,(HDC)wParam);
      return 0;

    case WM_PAINT:
      {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd,&ps);
        if (bStatus) {
          // Drawn off screen, the text changes often
          RECT rc;
          HDC hdcMem;
          HBITMAP hbmp, hbmpOld;
          GetClientRect(hwnd,&rc);
          hdcMem = CreateCompatibleDC(hdc);
          hbmp = CreateCompatibleBitmap(hdc,max(rc.right,1),max(rc.bottom,1));
          hbmpOld = SelectObject(hdcMem,hbmp);
          DarkMode_PaintStatusBar(hwnd,hdcMem);
          BitBlt(hdc,0,0,rc.right,rc.bottom,hdcMem,0,0,SRCCOPY);
          SelectObject(hdcMem,hbmpOld);
          DeleteObject(hbmp);
          DeleteDC(hdcMem);
        }
        else
          DarkMode_PaintReBar(hwnd,hdc);
        EndPaint(hwnd,&ps);
      }
      return 0;

    case WM_NCPAINT:
      // The border of the rebar
      if (!bStatus) {
        LRESULT lr = DefSubclassProc(hwnd,umsg,wParam,lParam);
        HDC hdc = GetWindowDC(hwnd);
        if (hdc) {
          RECT rc;
          GetWindowRect(hwnd,&rc);
          OffsetRect(&rc,-rc.left,-rc.top);
          FrameRect(hdc,&rc,hbrEdge);
          ReleaseDC(hwnd,hdc);
        }
        return lr;
      }
      break;
  }
  return DefSubclassProc(hwnd,umsg,wParam,lParam);
}


//=============================================================================
//
//  DarkMode_SubclassBars() - For every new status bar and rebar; does nothing
//                            while the light mode is active
//
void DarkMode_SubclassBars(HWND hwndStatus,HWND hwndReBar)
{
  if (hwndStatus)
    SetWindowSubclass(hwndStatus,DarkMode_BarSubclassProc,1,0);
  if (hwndReBar)
    SetWindowSubclass(hwndReBar,DarkMode_BarSubclassProc,2,0);
}


//=============================================================================
//
//  DarkMode_ToolbarCustomDraw() - NM_CUSTOMDRAW of the toolbar in dark mode:
//                                 the button backgrounds, the icons as usual
//
LRESULT DarkMode_ToolbarCustomDraw(LPNMTBCUSTOMDRAW pnmtb)
{
  switch (pnmtb->nmcd.dwDrawStage)
  {
    case CDDS_PREPAINT:
      return CDRF_NOTIFYITEMDRAW;

    case CDDS_ITEMPREPAINT:
      {
        UINT uState = pnmtb->nmcd.uItemState;
        if (uState & (CDIS_SELECTED|CDIS_CHECKED))
          FillRect(pnmtb->nmcd.hdc,&pnmtb->nmcd.rc,hbrPushed);
        else if (uState & CDIS_HOT)
          FillRect(pnmtb->nmcd.hdc,&pnmtb->nmcd.rc,hbrHot);
        pnmtb->clrText = DARK_TEXT;
        return TBCDRF_NOBACKGROUND | TBCDRF_NOEDGES | TBCDRF_NOETCHEDEFFECT;
      }
  }
  return CDRF_DODEFAULT;
}


// End of DarkMode.c
