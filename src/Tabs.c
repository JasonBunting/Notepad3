/******************************************************************************
*
*
* Notepad3
*
* Tabs.c
*   List of open documents, and the tab strip showing it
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
#include <shlwapi.h>
#include "scintilla.h"
#include "notepad3.h"
#include "edit.h"
#include "styles.h"
#include "document.h"
#include "tabs.h"
#include "helpers.h"
#include "DarkMode.h"
#include "session.h"
#include "resource.h"


extern HINSTANCE g_hInstance;

HWND hwndTabBar = NULL;

// The index of a document is also the index of its tab
static DOCUMENT **ppDocs = NULL;
static DOCUMENT **ppRecent = NULL;   // same documents, most recently active first
static int cDocs = 0;
static int cDocsMax = 0;

static WNDPROC pfnTabCtrlProc = NULL;
static HFONT hFontTab = NULL;
static int cyTab = 0;
static int cxClose = 0;
static int cxPad = 0;
static int iTabHot = -1;       // tab with the mouse over its close button
static int iTabPressed = -1;   // close button or middle button went down here
static DOCUMENT *pTabDrag = NULL;   // left button went down on this tab
static BOOL bTabDragging = FALSE;   // and the mouse moved far enough to move it
static POINT ptTabDown;             // where the button went down
static int dxTabGrab = 0;           // from the left edge of the tab

#define MAXTABLABEL 40


//=============================================================================
//
//  Doc_GetCount(), Doc_Get(), Doc_GetIndex()
//
int Doc_GetCount()
{
  return(cDocs);
}

DOCUMENT *Doc_Get(int i)
{
  return((i >= 0 && i < cDocs) ? ppDocs[i] : NULL);
}

int Doc_GetIndex(const DOCUMENT *pDoc)
{
  int i;
  for (i = 0; i < cDocs; i++) {
    if (ppDocs[i] == pDoc)
      return(i);
  }
  return(-1);
}


//=============================================================================
//
//  Doc_FromEdit()
//
DOCUMENT *Doc_FromEdit(HWND hwnd)
{
  int i;
  for (i = 0; i < cDocs; i++) {
    if (ppDocs[i]->hwndEdit == hwnd)
      return(ppDocs[i]);
  }
  return(NULL);
}


//=============================================================================
//
//  Doc_FromFile() - lpszFile must be a full path
//
DOCUMENT *Doc_FromFile(LPCWSTR lpszFile)
{
  int i;
  if (lstrlen(lpszFile) == 0)
    return(NULL);
  for (i = 0; i < cDocs; i++) {
    if (lstrcmpi(ppDocs[i]->szCurFile,lpszFile) == 0)
      return(ppDocs[i]);
  }
  return(NULL);
}


//=============================================================================
//
//  Doc_GetRecent(), Doc_GetRecentIndex(), Doc_SetRecent()
//
DOCUMENT *Doc_GetRecent(int i)
{
  return((i >= 0 && i < cDocs) ? ppRecent[i] : NULL);
}

int Doc_GetRecentIndex(const DOCUMENT *pDoc)
{
  int i;
  for (i = 0; i < cDocs; i++) {
    if (ppRecent[i] == pDoc)
      return(i);
  }
  return(-1);
}

void Doc_SetRecent(DOCUMENT *pDoc)
{
  int i = Doc_GetRecentIndex(pDoc);
  if (i > 0) {
    MoveMemory(&ppRecent[1],&ppRecent[0],i*sizeof(DOCUMENT*));
    ppRecent[0] = pDoc;
  }
}


//=============================================================================
//
//  Doc_IsModified()
//
BOOL Doc_IsModified(const DOCUMENT *pDoc)
{
  return(pDoc->bModified || pDoc->iEncoding != pDoc->iOriginalEncoding);
}


//=============================================================================
//
//  Doc_HasMixedEOLs() - The text is only scanned if necessary
//
BOOL Doc_HasMixedEOLs(DOCUMENT *pDoc)
{
  if (pDoc->iEOLsFound == EOLS_UNKNOWN) {
    DWORD cbText = (DWORD)SendMessage(pDoc->hwndEdit,SCI_GETLENGTH,0,0);
    pDoc->iEOLsFound = EditScanEOLs(
      (const char*)SendMessage(pDoc->hwndEdit,SCI_GETCHARACTERPOINTER,0,0),cbText);
  }
  return(pDoc->iEOLsFound == EOLS_MIXED);
}


//=============================================================================
//
//  Doc_TrackEOLs() - For SCN_MODIFIED, decides if the text must be scanned again
//
void Doc_TrackEOLs(DOCUMENT *pDoc,const struct SCNotification *scn)
{
  BOOL bInserted = (scn->modificationType & SC_MOD_INSERTTEXT) != 0;
  const char *lpText = scn->text;
  int cbText = scn->length;
  int iFound;
  char chPrev, chNext;

  if (pDoc->iEOLsFound == EOLS_UNKNOWN)
    return;

  // No text if undo is turned off
  if (!lpText || cbText <= 0) {
    pDoc->iEOLsFound = EOLS_UNKNOWN;
    return;
  }

  // A CR+LF pair was, or is now, split or joined
  chPrev = (char)SendMessage(pDoc->hwndEdit,SCI_GETCHARAT,scn->position-1,0);
  chNext = (char)SendMessage(pDoc->hwndEdit,SCI_GETCHARAT,
                   scn->position + (bInserted ? cbText : 0),0);
  if ((chPrev == '\r' && (chNext == '\n' || lpText[0] == '\n')) ||
      (chNext == '\n' && lpText[cbText-1] == '\r')) {
    pDoc->iEOLsFound = EOLS_UNKNOWN;
    return;
  }

  // Inserted text can only make them inconsistent, and deleted text consistent
  if (bInserted != (pDoc->iEOLsFound == EOLS_MIXED)) {
    iFound = EditScanEOLs(lpText,cbText);
    if (iFound != EOLS_NONE && iFound != pDoc->iEOLsFound)
      pDoc->iEOLsFound = EOLS_UNKNOWN;
  }
}


//=============================================================================
//
//  TabBar_GetLabel()
//
static void TabBar_GetLabel(const DOCUMENT *pDoc,LPWSTR lpszLabel,int cchLabel)
{
  WCHAR tchName[MAX_PATH+40];

  if (lstrlen(pDoc->szCurFile))
    lstrcpy(tchName,PathFindFileName(pDoc->szCurFile));
  else
    GetString(IDS_UNTITLED,tchName,COUNTOF(tchName));

  if (lstrlen(tchName) > MAXTABLABEL)
    lstrcpy(tchName + MAXTABLABEL - 3,L"...");

  StrCpyN(lpszLabel,Doc_IsModified(pDoc) ? L"* " : L"",cchLabel);
  StrCatBuff(lpszLabel,tchName,cchLabel);
}


//=============================================================================
//
//  Doc_Add(), Doc_Remove()
//
BOOL Doc_Add(DOCUMENT *pDoc)
{
  TCITEM tci;
  WCHAR tchLabel[MAXTABLABEL+8];

  if (cDocs == cDocsMax) {
    int cNew = cDocsMax ? cDocsMax * 2 : 16;
    DOCUMENT **ppNew = LocalAlloc(LPTR,cNew*sizeof(DOCUMENT*));
    DOCUMENT **ppNewRecent = LocalAlloc(LPTR,cNew*sizeof(DOCUMENT*));
    if (!ppNew || !ppNewRecent) {
      LocalFree(ppNew);
      LocalFree(ppNewRecent);
      return(FALSE);
    }
    if (ppDocs) {
      CopyMemory(ppNew,ppDocs,cDocs*sizeof(DOCUMENT*));
      CopyMemory(ppNewRecent,ppRecent,cDocs*sizeof(DOCUMENT*));
      LocalFree(ppDocs);
      LocalFree(ppRecent);
    }
    ppDocs = ppNew;
    ppRecent = ppNewRecent;
    cDocsMax = cNew;
  }

  TabBar_GetLabel(pDoc,tchLabel,COUNTOF(tchLabel));
  tci.mask = TCIF_TEXT;
  tci.pszText = tchLabel;
  if (TabCtrl_InsertItem(hwndTabBar,cDocs,&tci) == -1)
    return(FALSE);

  // Not active yet, so it's the last one in the history
  ppRecent[cDocs] = pDoc;
  ppDocs[cDocs++] = pDoc;
  return(TRUE);
}

void Doc_Remove(DOCUMENT *pDoc)
{
  int i = Doc_GetIndex(pDoc);
  int iRecent = Doc_GetRecentIndex(pDoc);
  if (i == -1)
    return;

  cDocs--;
  MoveMemory(&ppDocs[i],&ppDocs[i+1],(cDocs-i)*sizeof(DOCUMENT*));
  MoveMemory(&ppRecent[iRecent],&ppRecent[iRecent+1],(cDocs-iRecent)*sizeof(DOCUMENT*));

  iTabHot = iTabPressed = -1;
  TabCtrl_DeleteItem(hwndTabBar,i);
}


//=============================================================================
//
//  Doc_Move() - Moves a document and its tab to another place in the tab
//               order. The tab strip draws its tabs by index, so the
//               labels of the tabs in between are refreshed.
//
BOOL Doc_Move(DOCUMENT *pDoc,int iNew)
{
  int i = Doc_GetIndex(pDoc);
  int iFirst, iLast, j;
  DOCUMENT *pSel = Doc_Get(TabCtrl_GetCurSel(hwndTabBar));

  if (i == -1 || iNew < 0 || iNew >= cDocs || iNew == i)
    return(FALSE);

  if (iNew > i)
    MoveMemory(&ppDocs[i],&ppDocs[i+1],(iNew-i)*sizeof(DOCUMENT*));
  else
    MoveMemory(&ppDocs[iNew+1],&ppDocs[iNew],(i-iNew)*sizeof(DOCUMENT*));
  ppDocs[iNew] = pDoc;

  iFirst = min(i,iNew);
  iLast = max(i,iNew);
  for (j = iFirst; j <= iLast; j++)
    TabBar_Update(ppDocs[j]);

  if (pSel)
    TabCtrl_SetCurSel(hwndTabBar,Doc_GetIndex(pSel));
  iTabHot = iTabPressed = -1;
  InvalidateRect(hwndTabBar,NULL,FALSE);

  // The open tabs are kept in this order
  Session_Changed();
  return(TRUE);
}


//=============================================================================
//
//  TabBar_InitMetrics()
//
static void TabBar_InitMetrics()
{
  NONCLIENTMETRICS ncm;
  TEXTMETRIC tm;
  HFONT hFontOld = hFontTab;
  HDC hdc;
  int iDpi;

  // The size of the structure without the members added for Vista
  ncm.cbSize = CCSIZEOF_STRUCT(NONCLIENTMETRICS,lfMessageFont);
  if (SystemParametersInfo(SPI_GETNONCLIENTMETRICS,ncm.cbSize,&ncm,0))
    hFontTab = CreateFontIndirect(&ncm.lfMenuFont);
  else
    hFontTab = NULL;

  SendMessage(hwndTabBar,WM_SETFONT,
    (WPARAM)(hFontTab ? hFontTab : GetStockObject(DEFAULT_GUI_FONT)),FALSE);
  if (hFontOld)
    DeleteObject(hFontOld);

  hdc = GetDC(hwndTabBar);
  hFontOld = SelectObject(hdc,hFontTab ? hFontTab : GetStockObject(DEFAULT_GUI_FONT));
  GetTextMetrics(hdc,&tm);
  SelectObject(hdc,hFontOld);
  iDpi = GetDeviceCaps(hdc,LOGPIXELSY);
  ReleaseDC(hwndTabBar,hdc);

  cxPad = MulDiv(7,iDpi,96);
  cxClose = MulDiv(15,iDpi,96);
  cyTab = tm.tmHeight + MulDiv(9,iDpi,96);

  // Label with cxPad on each side, followed by the close button and cxPad/2
  TabCtrl_SetPadding(hwndTabBar,(5*cxPad/2 + cxClose + 1) / 2,0);
  TabCtrl_SetItemSize(hwndTabBar,0,cyTab);
}


//=============================================================================
//
//  TabBar_GetHeight()
//
int TabBar_GetHeight()
{
  return(cyTab + 2);
}


//=============================================================================
//
//  TabBar_Select()
//
void TabBar_Select(const DOCUMENT *pDoc)
{
  int i = Doc_GetIndex(pDoc);
  if (i != -1 && TabCtrl_GetCurSel(hwndTabBar) != i)
    TabCtrl_SetCurSel(hwndTabBar,i);
}


//=============================================================================
//
//  TabBar_Update() - Refreshes label and state of a tab
//
void TabBar_Update(const DOCUMENT *pDoc)
{
  TCITEM tci;
  RECT rc;
  WCHAR tchNew[MAXTABLABEL+8];
  WCHAR tchOld[MAXTABLABEL+8] = L"";
  int i = Doc_GetIndex(pDoc);

  if (i == -1)
    return;

  TabBar_GetLabel(pDoc,tchNew,COUNTOF(tchNew));

  tci.mask = TCIF_TEXT;
  tci.pszText = tchOld;
  tci.cchTextMax = COUNTOF(tchOld);
  TabCtrl_GetItem(hwndTabBar,i,&tci);

  if (lstrcmp(tchOld,tchNew) != 0) {
    tci.mask = TCIF_TEXT;
    tci.pszText = tchNew;
    TabCtrl_SetItem(hwndTabBar,i,&tci);
  }

  if (TabCtrl_GetItemRect(hwndTabBar,i,&rc))
    InvalidateRect(hwndTabBar,&rc,FALSE);
}


//=============================================================================
//
//  TabBar_GetCloseRect(), TabBar_HitTest()
//
static BOOL TabBar_GetCloseRect(int i,LPRECT prc)
{
  if (!TabCtrl_GetItemRect(hwndTabBar,i,prc))
    return(FALSE);
  prc->right -= cxPad/2;
  prc->left = prc->right - cxClose;
  prc->top += (prc->bottom - prc->top - cxClose) / 2;
  prc->bottom = prc->top + cxClose;
  return(TRUE);
}

static int TabBar_HitTest(LPARAM lParam,BOOL *pbClose)
{
  TCHITTESTINFO ht;
  RECT rc;
  int i;

  ht.pt.x = (int)(short)LOWORD(lParam);
  ht.pt.y = (int)(short)HIWORD(lParam);
  i = TabCtrl_HitTest(hwndTabBar,&ht);
  *pbClose = (i != -1 && TabBar_GetCloseRect(i,&rc) && PtInRect(&rc,ht.pt));
  return(i);
}

static void TabBar_InvalidateClose(int i)
{
  RECT rc;
  if (i != -1 && TabBar_GetCloseRect(i,&rc))
    InvalidateRect(hwndTabBar,&rc,FALSE);
}


//=============================================================================
//
//  TabBar_DrawItem() - Handles WM_DRAWITEM of the parent window
//
void TabBar_DrawItem(LPDRAWITEMSTRUCT pdis)
{
  DOCUMENT *pDoc = Doc_Get(pdis->itemID);
  BOOL bSelected = (TabCtrl_GetCurSel(hwndTabBar) == (int)pdis->itemID);
  WCHAR tchLabel[MAXTABLABEL+8];
  RECT rc;
  RECT rcClose;
  HPEN hPen, hPenOld;
  HFONT hFontOld;
  int iColorText = bSelected ? COLOR_WINDOWTEXT : COLOR_BTNTEXT;
  int d;

  if (!pDoc || !TabBar_GetCloseRect(pdis->itemID,&rcClose))
    return;

  // Background, with a line above the active tab and one between the others
  rc = pdis->rcItem;
  FillRect(pdis->hDC,&rc,DarkMode_GetSysColorBrush(bSelected ? COLOR_WINDOW : COLOR_BTNFACE));
  if (bSelected) {
    rc.bottom = rc.top + max(cxClose/6,2);
    FillRect(pdis->hDC,&rc,DarkMode_GetSysColorBrush(COLOR_HIGHLIGHT));
  }
  else {
    rc.left = rc.right - 1;
    FillRect(pdis->hDC,&rc,DarkMode_GetSysColorBrush(COLOR_BTNSHADOW));
  }

  // Label, in red if the file was changed by another program
  TabBar_GetLabel(pDoc,tchLabel,COUNTOF(tchLabel));
  TabCtrl_GetItemRect(hwndTabBar,pdis->itemID,&rc);
  rc.left += cxPad;
  rc.right = rcClose.left;
  SetBkMode(pdis->hDC,TRANSPARENT);
  SetTextColor(pdis->hDC,pDoc->bChangePending ? RGB(192,0,0) : DarkMode_GetSysColor(iColorText));
  hFontOld = SelectObject(pdis->hDC,(HFONT)SendMessage(hwndTabBar,WM_GETFONT,0,0));
  DrawText(pdis->hDC,tchLabel,-1,&rc,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
  SelectObject(pdis->hDC,hFontOld);

  // Close button
  if (iTabHot == (int)pdis->itemID) {
    FillRect(pdis->hDC,&rcClose,DarkMode_GetSysColorBrush(COLOR_HIGHLIGHT));
    iColorText = COLOR_HIGHLIGHTTEXT;
  }
  d = cxClose/3;
  hPen = CreatePen(PS_SOLID,max(cxClose/12,1),DarkMode_GetSysColor(iColorText));
  hPenOld = SelectObject(pdis->hDC,hPen);
  MoveToEx(pdis->hDC,rcClose.left+d,rcClose.top+d,NULL);
  LineTo(pdis->hDC,rcClose.right-d,rcClose.bottom-d);
  MoveToEx(pdis->hDC,rcClose.right-d-1,rcClose.top+d,NULL);
  LineTo(pdis->hDC,rcClose.left+d-1,rcClose.bottom-d);
  SelectObject(pdis->hDC,hPenOld);
  DeleteObject(hPen);
}


//=============================================================================
//
//  TabBar_NeedText() - Handles TTN_NEEDTEXT, returns FALSE if not for a tab
//
BOOL TabBar_NeedText(LPNMHDR pnmh)
{
  static WCHAR tchUntitled[64];
  DOCUMENT *pDoc;

  if (pnmh->hwndFrom != TabCtrl_GetToolTips(hwndTabBar))
    return(FALSE);

  if (pDoc = Doc_Get((int)pnmh->idFrom)) {
    GetString(IDS_UNTITLED,tchUntitled,COUNTOF(tchUntitled));
    ((LPTOOLTIPTEXT)pnmh)->lpszText =
      lstrlen(pDoc->szCurFile) ? pDoc->szCurFile : tchUntitled;
  }
  return(TRUE);
}


//=============================================================================
//
//  TabBar_PaintDark() - In dark mode the strip is drawn here, the items
//                       as they are for WM_DRAWITEM
//
static void TabBar_PaintDark(HWND hwnd)
{
  PAINTSTRUCT ps;
  RECT rc;
  int i, cItems = TabCtrl_GetItemCount(hwnd);
  int iSel = TabCtrl_GetCurSel(hwnd);
  HDC hdc = BeginPaint(hwnd,&ps);

  GetClientRect(hwnd,&rc);
  FillRect(hdc,&rc,DarkMode_GetSysColorBrush(COLOR_BTNFACE));

  for (i = 0; i < cItems; i++) {
    DRAWITEMSTRUCT dis;
    RECT rcItem, rcDummy;
    if (!TabCtrl_GetItemRect(hwnd,i,&rcItem) || !IntersectRect(&rcDummy,&rcItem,&ps.rcPaint))
      continue;
    ZeroMemory(&dis,sizeof(dis));
    dis.CtlType = ODT_TAB;
    dis.CtlID = IDC_TABBAR;
    dis.itemID = i;
    dis.itemAction = ODA_DRAWENTIRE;
    dis.itemState = (i == iSel) ? ODS_SELECTED : 0;
    dis.hwndItem = hwnd;
    dis.hDC = hdc;
    dis.rcItem = rcItem;
    TabBar_DrawItem(&dis);
  }
  EndPaint(hwnd,&ps);
}


//=============================================================================
//
//  Moving a tab with the mouse. The tab passes a neighbour once its edge,
//  kept where it was grabbed, is past the middle of that neighbour; tabs of
//  different widths don't swap back and forth that way.
//
static void TabBar_EndDrag()
{
  BOOL bCapture = (pTabDrag != NULL && GetCapture() == hwndTabBar);
  pTabDrag = NULL;
  bTabDragging = FALSE;
  if (bCapture)
    ReleaseCapture();
}

static void TabBar_DragTo(int x)
{
  RECT rc, rcN;
  int i, cx, xLeft;

  for (;;) {
    i = Doc_GetIndex(pTabDrag);
    if (i == -1 || !TabCtrl_GetItemRect(hwndTabBar,i,&rc))
      return;
    cx = rc.right - rc.left;
    xLeft = x - dxTabGrab;
    if (i > 0 && TabCtrl_GetItemRect(hwndTabBar,i-1,&rcN) && xLeft < (rcN.left + rcN.right) / 2) {
      if (!Doc_Move(pTabDrag,i-1))
        return;
    }
    else if (i < cDocs-1 && TabCtrl_GetItemRect(hwndTabBar,i+1,&rcN) && xLeft + cx > (rcN.left + rcN.right) / 2) {
      if (!Doc_Move(pTabDrag,i+1))
        return;
    }
    else
      return;
    UpdateWindow(hwndTabBar);
  }
}


//=============================================================================
//
//  TabBar_WndProc() - Close button, middle click, and moving tabs
//
static LRESULT CALLBACK TabBar_WndProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  BOOL bClose;
  int i;

  switch (umsg)
  {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK:
      i = TabBar_HitTest(lParam,&bClose);
      iTabPressed = -1;
      if (umsg == WM_MBUTTONDOWN || umsg == WM_MBUTTONDBLCLK || bClose) {
        iTabPressed = i;
        return(0);
      }
      if (umsg == WM_LBUTTONDOWN && i != -1) {
        RECT rc;
        // Selects the tab, then the mouse may move it
        CallWindowProc(pfnTabCtrlProc,hwnd,umsg,wParam,lParam);
        TabBar_EndDrag();
        if (Doc_Get(i) && TabCtrl_GetItemRect(hwnd,i,&rc)) {
          pTabDrag = Doc_Get(i);
          ptTabDown.x = (int)(short)LOWORD(lParam);
          ptTabDown.y = (int)(short)HIWORD(lParam);
          dxTabGrab = ptTabDown.x - rc.left;
          SetCapture(hwnd);
        }
        return(0);
      }
      break;

    case WM_LBUTTONUP:
    case WM_MBUTTONUP:
      if (umsg == WM_LBUTTONUP && pTabDrag) {
        TabBar_EndDrag();
        return(0);
      }
      if (iTabPressed != -1) {
        int iPressed = iTabPressed;
        iTabPressed = -1;
        i = TabBar_HitTest(lParam,&bClose);
        if (i == iPressed && (umsg == WM_MBUTTONUP || bClose))
          PostMessage(GetParent(hwnd),WM_CLOSETAB,0,(LPARAM)Doc_Get(i));
        return(0);
      }
      break;

    case WM_MOUSEMOVE:
      if (pTabDrag) {
        int x = (int)(short)LOWORD(lParam), y = (int)(short)HIWORD(lParam);
        // Also sent when the capture is set: only a move with the button down drags
        if (!(wParam & MK_LBUTTON)) {
          TabBar_EndDrag();
          return(0);
        }
        if (!bTabDragging && abs(x - ptTabDown.x) <= GetSystemMetrics(SM_CXDRAG) &&
                             abs(y - ptTabDown.y) <= GetSystemMetrics(SM_CYDRAG))
          return(0);
        bTabDragging = TRUE;
        TabBar_DragTo(x);
        return(0);
      }
      i = TabBar_HitTest(lParam,&bClose);
      if (!bClose)
        i = -1;
      if (i != iTabHot) {
        TRACKMOUSEEVENT tme = { sizeof(TRACKMOUSEEVENT), TME_LEAVE, hwnd, 0 };
        TabBar_InvalidateClose(iTabHot);
        iTabHot = i;
        TabBar_InvalidateClose(iTabHot);
        TrackMouseEvent(&tme);
      }
      break;

    case WM_CAPTURECHANGED:
      if ((HWND)lParam != hwnd) {
        pTabDrag = NULL;
        bTabDragging = FALSE;
      }
      break;

    case WM_MOUSELEAVE:
      TabBar_InvalidateClose(iTabHot);
      iTabHot = iTabPressed = -1;
      break;

    case WM_SETTINGCHANGE:
      TabBar_InitMetrics();
      break;

    case WM_ERASEBKGND:
      if (DarkMode_IsActive())
        return(1);
      break;

    case WM_PAINT:
      if (DarkMode_IsActive() && !wParam) {
        TabBar_PaintDark(hwnd);
        return(0);
      }
      break;

    case WM_NCDESTROY:
      SetWindowLongPtr(hwnd,GWLP_WNDPROC,(LONG_PTR)pfnTabCtrlProc);
      if (hFontTab)
        DeleteObject(hFontTab);
      hFontTab = NULL;
      break;
  }

  return CallWindowProc(pfnTabCtrlProc,hwnd,umsg,wParam,lParam);
}


//=============================================================================
//
//  TabBar_Create()
//
BOOL TabBar_Create(HWND hwndParent,HINSTANCE hInstance)
{
  HWND hwndTT;

  hwndTabBar = CreateWindowEx(
                 0,
                 WC_TABCONTROL,
                 NULL,
                 WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|WS_CLIPCHILDREN|
                   TCS_SINGLELINE|TCS_FOCUSNEVER|TCS_OWNERDRAWFIXED|TCS_TOOLTIPS,
                 0,0,0,0,
                 hwndParent,
                 (HMENU)IDC_TABBAR,
                 hInstance,
                 NULL);
  if (!hwndTabBar)
    return(FALSE);

  // Don't treat & in file names as a prefix character
  if (hwndTT = TabCtrl_GetToolTips(hwndTabBar))
    SetWindowLongPtr(hwndTT,GWL_STYLE,GetWindowLongPtr(hwndTT,GWL_STYLE) | TTS_NOPREFIX);

  TabBar_InitMetrics();

  pfnTabCtrlProc = (WNDPROC)SetWindowLongPtr(hwndTabBar,GWLP_WNDPROC,(LONG_PTR)TabBar_WndProc);

  return(TRUE);
}


///   End of Tabs.c   \\\
