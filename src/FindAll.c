/******************************************************************************
*
*
* Notepad3
*
* FindAll.c
*   Find All: every match of the search text, listed below the editor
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
#include <shlwapi.h>
#include <commctrl.h>
#include "scintilla.h"
#include "notepad3.h"
#include "edit.h"
#include "styles.h"
#include "document.h"
#include "tabs.h"
#include "findall.h"
#include "helpers.h"
#include "DarkMode.h"
#include "resource.h"


extern HWND hwndMain;
extern HWND hwndEdit;
extern DOCUMENT *pCurDoc;

void DocActivate(DOCUMENT*);


#define FINDALL_MAXROWS  10000  // more isn't useful, and takes long to list
#define FINDALL_MAXTEXT  240    // bytes shown of a long line (a list view shows 259 characters)
#define FINDALL_CONTEXT  60     // of them before the match


// A match as it was found. The text may have changed since, and the line
// shows what it was then.
typedef struct _findallrow
{
  DOCUMENT  *pDoc;
  int        iLine;
  int        cpMin;
  int        cpMax;
  LPWSTR     pszText;

} FINDALLROW;


HWND hwndFindAll = NULL;
int  iFindAllHeight = 0;

static HWND  hwndHeader;
static HWND  hwndClose;
static HWND  hwndList;
static HFONT hFontPanel;
static int   cyGrip;      // the top edge, dragged to change the height
static int   cyHeader;
static int   cxChar;
static BOOL  bShown;
static BOOL  bDragging;

static FINDALLROW *pRows;
static int   cRows;
static int   cRowsMax;
static BOOL  bLimit;      // there were more matches than rows
static int   cTabsSearched;
static EDITFINDREPLACE efrResults;  // the search that found the rows
static WCHAR wszHeader[1024];

static const WCHAR wchFindAllClass[] = L"Notepad3FindAll";

#define IDC_FINDALLHEADER 1
#define IDC_FINDALLLIST   2


//=============================================================================
//
//  FindAll_Clear()
//
static void FindAll_Clear()
{
  int i;
  for (i = 0; i < cRows; i++)
    LocalFree(pRows[i].pszText);
  cRows = 0;
  bLimit = FALSE;
  if (hwndList)
    ListView_SetItemCountEx(hwndList,0,0);
}


//=============================================================================
//
//  FindAll_GetLineText() - The line of a match as it's shown: without its
//                          indentation, a long line only around the match,
//                          and no tabs or control characters
//
static LPWSTR FindAll_GetLineText(HWND hwnd,int iLine,int cpMatch)
{
  struct TextRange tr;
  int cpStart = (int)SendMessage(hwnd,SCI_POSITIONFROMLINE,iLine,0);
  int cpEnd = (int)SendMessage(hwnd,SCI_GETLINEENDPOSITION,iLine,0);
  BOOL bCutStart = FALSE;
  BOOL bCutEnd = FALSE;
  // The code page of the editor, not the file: CP_ACP for ANSI, else UTF-8
  UINT cp = (UINT)SendMessage(hwnd,SCI_GETCODEPAGE,0,0);
  char *pchText;
  LPWSTR pwchText;
  int cch, cwch, i, j;
  char ch;

  while (cpStart < cpMatch && cpStart < cpEnd &&
         ((ch = (char)SendMessage(hwnd,SCI_GETCHARAT,cpStart,0)) == ' ' || ch == '\t'))
    cpStart++;

  // Cut only at character boundaries
  if (cpEnd - cpStart > FINDALL_MAXTEXT) {
    if (min(cpMatch,cpEnd) - cpStart > FINDALL_CONTEXT) {
      cpStart = (int)SendMessage(hwnd,SCI_POSITIONBEFORE,min(cpMatch,cpEnd) - FINDALL_CONTEXT,0);
      cpStart = (int)SendMessage(hwnd,SCI_POSITIONAFTER,cpStart,0);
      bCutStart = TRUE;
    }
    if (cpEnd - cpStart > FINDALL_MAXTEXT) {
      cpEnd = (int)SendMessage(hwnd,SCI_POSITIONAFTER,cpStart + FINDALL_MAXTEXT,0);
      cpEnd = (int)SendMessage(hwnd,SCI_POSITIONBEFORE,cpEnd,0);
      bCutEnd = TRUE;
    }
  }

  cch = max(cpEnd - cpStart,0);
  pchText = LocalAlloc(LPTR,cch + 1);
  if (!pchText)
    return NULL;
  tr.chrg.cpMin = cpStart;
  tr.chrg.cpMax = cpStart + cch;
  tr.lpstrText = pchText;
  SendMessage(hwnd,SCI_GETTEXTRANGE,0,(LPARAM)&tr);

  cwch = (cch) ? MultiByteToWideChar(cp,0,pchText,cch,NULL,0) : 0;
  pwchText = LocalAlloc(LPTR,(cwch + 3) * sizeof(WCHAR));
  if (pwchText) {
    j = 0;
    if (bCutStart)
      pwchText[j++] = 0x2026;
    MultiByteToWideChar(cp,0,pchText,cch,pwchText + j,cwch);
    for (i = j; i < j + cwch; i++) {
      if (pwchText[i] == L'\t')
        pwchText[i] = L' ';
      else if (pwchText[i] < 0x20 || pwchText[i] == 0x7F)
        pwchText[i] = 0x00B7;
    }
    j += cwch;
    if (bCutEnd)
      pwchText[j++] = 0x2026;
    pwchText[j] = 0;
  }

  LocalFree(pchText);
  return pwchText;
}


//=============================================================================
//
//  FindAll_AddMatch() - EDITMATCHPROC
//
static BOOL FindAll_AddMatch(DOCUMENT *pDoc,const struct CharacterRange *pMatch,
                             int *pcpNext,int *pcpMax,LPVOID lParam)
{
  FINDALLROW *pRow;

  UNREFERENCED_PARAMETER(pcpNext);
  UNREFERENCED_PARAMETER(pcpMax);
  UNREFERENCED_PARAMETER(lParam);

  if (cRows == FINDALL_MAXROWS) {
    bLimit = TRUE;
    return FALSE;
  }

  if (cRows == cRowsMax) {
    int cNew = (cRowsMax) ? cRowsMax * 2 : 256;
    FINDALLROW *pNew = LocalAlloc(LPTR,cNew * sizeof(FINDALLROW));
    if (!pNew) {
      bLimit = TRUE;
      return FALSE;
    }
    if (pRows) {
      CopyMemory(pNew,pRows,cRows * sizeof(FINDALLROW));
      LocalFree(pRows);
    }
    pRows = pNew;
    cRowsMax = cNew;
  }

  pRow = &pRows[cRows++];
  pRow->pDoc = pDoc;
  pRow->cpMin = pMatch->cpMin;
  pRow->cpMax = pMatch->cpMax;
  pRow->iLine = (int)SendMessage(pDoc->hwndEdit,SCI_LINEFROMPOSITION,pMatch->cpMin,0);
  pRow->pszText = FindAll_GetLineText(pDoc->hwndEdit,pRow->iLine,pMatch->cpMin);
  return TRUE;
}


//=============================================================================
//
//  FindAll_FormatHeader() - The search text, and how many matches in how many tabs
//
static void FindAll_FormatHeader(LPWSTR lpszHeader,int cchHeader)
{
  WCHAR wszFind[512];
  WCHAR wszCount[64];
  WCHAR wszMatches[128];
  WCHAR wszSummary[256];
  int cTabs = 0;
  int i;

  if (!MultiByteToWideChar(CP_UTF8,0,efrResults.szFindUTF8,-1,wszFind,COUNTOF(wszFind)))
    lstrcpy(wszFind,L"");
  if (lstrlen(wszFind) > 80)
    lstrcpy(wszFind + 77,L"...");

  // The rows of one tab are together
  for (i = 0; i < cRows; i++)
    if (i == 0 || pRows[i].pDoc != pRows[i-1].pDoc)
      cTabs++;

  if (cRows == 0) {
    if (efrResults.bAllTabs)
      FormatString(wszSummary,COUNTOF(wszSummary),IDS_FINDALL_NONEALL,cTabsSearched);
    else
      GetString(IDS_FINDALL_NONECUR,wszSummary,COUNTOF(wszSummary));
  }
  else {
    if (cRows == 1)
      GetString(IDS_FINDALL_MATCH1,wszMatches,COUNTOF(wszMatches));
    else {
      wsprintf(wszCount,L"%i",cRows);
      FormatNumberStr(wszCount);
      FormatString(wszMatches,COUNTOF(wszMatches),IDS_FINDALL_MATCHES,wszCount);
    }
    FormatString(wszSummary,COUNTOF(wszSummary),
      (cTabs == 1) ? IDS_FINDALL_INTAB : IDS_FINDALL_INTABS,wszMatches,cTabs);
    if (bLimit) {
      lstrcpy(wszMatches,wszSummary);
      FormatString(wszSummary,COUNTOF(wszSummary),IDS_FINDALL_LIMIT,wszMatches);
    }
  }

  FormatString(lpszHeader,cchHeader,IDS_FINDALL_HEADER,wszFind,wszSummary);
}


//=============================================================================
//
//  FindAll_Relayout() - The main window places the panel
//
static void FindAll_Relayout()
{
  RECT rc;
  GetClientRect(hwndMain,&rc);
  SendMessage(hwndMain,WM_SIZE,SIZE_RESTORED,MAKELPARAM(rc.right,rc.bottom));
}


//=============================================================================
//
//  FindAll_GetLayoutHeight() - Height of the panel when cyAvail is left for it
//                              and the editor
//
int FindAll_GetLayoutHeight(int cyAvail)
{
  int cyMin = cyGrip + 3 * cyHeader;
  int cy = (iFindAllHeight > 0) ? iFindAllHeight : cyGrip + 9 * cyHeader;

  cy = max(cy,cyMin);
  cy = min(cy,cyAvail - 2 * cyHeader);  // leave some of the editor
  return max(cy,0);
}


//=============================================================================
//
//  FindAll_IsShown(), FindAll_HasFocus()
//
BOOL FindAll_IsShown()
{
  return bShown;
}

BOOL FindAll_HasFocus()
{
  HWND hwndFocus = GetFocus();
  return (hwndFindAll && hwndFocus &&
          (hwndFocus == hwndFindAll || IsChild(hwndFindAll,hwndFocus)));
}


//=============================================================================
//
//  FindAll_Show() - Hiding the panel also discards the results
//
void FindAll_Show(BOOL bShow)
{
  if (!hwndFindAll)
    return;

  if (bShow) {
    bShown = TRUE;
    FindAll_Relayout();
    ShowWindow(hwndFindAll,SW_SHOWNA);
  }
  else {
    if (FindAll_HasFocus())
      SetFocus(hwndEdit);
    bShown = FALSE;
    ShowWindow(hwndFindAll,SW_HIDE);
    FindAll_Clear();
    FindAll_Relayout();
  }
}


//=============================================================================
//
//  FindAll_Run() - Lists the matches of the current search, replacing the
//                  previous results. Activates, scrolls or changes no tab.
//
void FindAll_Run(LPCEDITFINDREPLACE lpefr)
{
  int cDocs = Doc_GetCount();
  int i;

  if (!hwndFindAll)
    return;

  BeginWaitCursor();

  FindAll_Clear();
  CopyMemory(&efrResults,lpefr,sizeof(EDITFINDREPLACE));
  cTabsSearched = 0;

  // In the order of the tab strip
  for (i = 0; i < cDocs && !bLimit; i++) {
    DOCUMENT *pDoc = (efrResults.bAllTabs) ? Doc_Get(i) : pCurDoc;
    EditEnumMatches(pDoc,&efrResults,0,(int)SendMessage(pDoc->hwndEdit,SCI_GETLENGTH,0,0),
      FindAll_AddMatch,NULL);
    cTabsSearched++;
    if (!efrResults.bAllTabs)
      break;
  }

  ListView_SetItemCountEx(hwndList,cRows,0);
  if (cRows) {
    ListView_SetItemState(hwndList,0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
    ListView_EnsureVisible(hwndList,0,FALSE);
  }
  InvalidateRect(hwndList,NULL,TRUE);

  FindAll_FormatHeader(wszHeader,COUNTOF(wszHeader));
  SetWindowText(hwndHeader,wszHeader);

  if (!bShown)
    FindAll_Show(TRUE);

  EndWaitCursor();
}


//=============================================================================
//
//  FindAll_FindFrom() - The first match from cpMin on, in the search of the rows
//
static BOOL FindAll_TakeFirst(DOCUMENT *pDoc,const struct CharacterRange *pMatch,
                              int *pcpNext,int *pcpMax,LPVOID lParam)
{
  UNREFERENCED_PARAMETER(pDoc);
  UNREFERENCED_PARAMETER(pcpNext);
  UNREFERENCED_PARAMETER(pcpMax);
  *(struct CharacterRange*)lParam = *pMatch;
  return FALSE;
}

static BOOL FindAll_FindFrom(DOCUMENT *pDoc,int cpMin,struct CharacterRange *pMatch)
{
  int iLength = (int)SendMessage(pDoc->hwndEdit,SCI_GETLENGTH,0,0);
  return (cpMin <= iLength &&
          EditEnumMatches(pDoc,&efrResults,cpMin,iLength,FindAll_TakeFirst,pMatch) > 0);
}


//=============================================================================
//
//  FindAll_Jump() - Activates the tab of a row and selects its match. The text
//                   may have changed: then the first match on the same line is
//                   selected, or only the line is shown, which the header says.
//
static void FindAll_Jump(int iRow,BOOL bFocusEdit)
{
  FINDALLROW *pRow;
  DOCUMENT *pDoc;
  HWND hwnd;
  struct CharacterRange match;
  int iLine, cpLine, cpLineEnd;
  BOOL bFound;

  if (iRow < 0 || iRow >= cRows)
    return;

  pRow = &pRows[iRow];
  pDoc = pRow->pDoc;
  if (Doc_GetIndex(pDoc) == -1)
    return;

  hwnd = pDoc->hwndEdit;
  iLine = min(pRow->iLine,(int)SendMessage(hwnd,SCI_GETLINECOUNT,0,0) - 1);
  cpLine = (int)SendMessage(hwnd,SCI_POSITIONFROMLINE,iLine,0);
  cpLineEnd = (int)SendMessage(hwnd,SCI_GETLINEENDPOSITION,iLine,0);

  bFound = (pRow->cpMin >= cpLine && pRow->cpMin <= cpLineEnd &&
            FindAll_FindFrom(pDoc,pRow->cpMin,&match) && match.cpMin == pRow->cpMin);
  if (!bFound)
    bFound = (FindAll_FindFrom(pDoc,cpLine,&match) && match.cpMin <= cpLineEnd);

  // The editor gets its size when it's shown, so scroll to the match after that
  DocActivate(pDoc);

  if (bFound) {
    EditSelectEx(hwnd,match.cpMin,match.cpMax);
    SetWindowText(hwndHeader,wszHeader);
  }
  else {
    WCHAR wszLine[32];
    WCHAR wszGone[COUNTOF(wszHeader)];
    EditSelectEx(hwnd,cpLine,cpLine);
    wsprintf(wszLine,L"%i",iLine + 1);
    FormatNumberStr(wszLine);
    FormatString(wszGone,COUNTOF(wszGone),IDS_FINDALL_GONE,wszHeader,wszLine);
    SetWindowText(hwndHeader,wszGone);
  }

  // Activating the tab gives the editor the focus
  SetFocus(bFocusEdit ? hwndEdit : hwndList);
}


//=============================================================================
//
//  FindAll_DocClosed() - Removes the rows of a tab that is closed
//
void FindAll_DocClosed(const DOCUMENT *pDoc)
{
  int i, j;

  for (i = j = 0; i < cRows; i++) {
    if (pRows[i].pDoc == pDoc)
      LocalFree(pRows[i].pszText);
    else
      pRows[j++] = pRows[i];
  }

  if (j == cRows)
    return;

  cRows = j;
  ListView_SetItemCountEx(hwndList,cRows,LVSICF_NOSCROLL);
  InvalidateRect(hwndList,NULL,TRUE);
  FindAll_FormatHeader(wszHeader,COUNTOF(wszHeader));
  SetWindowText(hwndHeader,wszHeader);
}

// Same as closing it: the rows are removed
void FindAll_DocReset(const DOCUMENT *pDoc)
{
  if (pDoc)
    FindAll_DocClosed(pDoc);
}


//=============================================================================
//
//  FindAll_SizeColumns() - The text column takes the remaining width
//
static void FindAll_SizeColumns()
{
  RECT rc;
  int cx;

  GetClientRect(hwndList,&rc);
  cx = rc.right - ListView_GetColumnWidth(hwndList,0) - ListView_GetColumnWidth(hwndList,1);
  ListView_SetColumnWidth(hwndList,2,max(cx,20 * cxChar));
}


//=============================================================================
//
//  FindAll_CreateChildren()
//
static void FindAll_CreateChildren(HWND hwnd,HINSTANCE hInstance)
{
  NONCLIENTMETRICS ncm;
  TEXTMETRIC tm;
  LVCOLUMN lvc;
  WCHAR wch[64];
  HFONT hFontOld;
  HDC hdc;
  int i;
  static const UINT uidColumns[] = { IDS_FINDALL_COLFILE, IDS_FINDALL_COLLINE, IDS_FINDALL_COLTEXT };
  static const int cchColumns[] = { 20, 8, 40 };

  // The size of the structure without the members added for Vista
  ncm.cbSize = CCSIZEOF_STRUCT(NONCLIENTMETRICS,lfMessageFont);
  if (SystemParametersInfo(SPI_GETNONCLIENTMETRICS,ncm.cbSize,&ncm,0))
    hFontPanel = CreateFontIndirect(&ncm.lfMessageFont);
  if (!hFontPanel)
    hFontPanel = GetStockObject(DEFAULT_GUI_FONT);

  hdc = GetDC(hwnd);
  hFontOld = SelectObject(hdc,hFontPanel);
  GetTextMetrics(hdc,&tm);
  SelectObject(hdc,hFontOld);
  ReleaseDC(hwnd,hdc);

  cxChar = max(tm.tmAveCharWidth,1);
  cyHeader = tm.tmHeight + tm.tmHeight / 2;
  cyGrip = max(tm.tmHeight / 3,4);

  hwndHeader = CreateWindowEx(0,WC_STATIC,L"",
                 WS_CHILD|WS_VISIBLE|SS_LEFT|SS_NOPREFIX|SS_ENDELLIPSIS|SS_CENTERIMAGE,
                 0,0,0,0,hwnd,(HMENU)IDC_FINDALLHEADER,hInstance,NULL);

  hwndClose = CreateWindowEx(0,WC_BUTTON,L"\x00D7",
                WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
                0,0,0,0,hwnd,(HMENU)IDCANCEL,hInstance,NULL);

  hwndList = CreateWindowEx(WS_EX_CLIENTEDGE,WC_LISTVIEW,NULL,
               WS_CHILD|WS_VISIBLE|WS_TABSTOP|LVS_REPORT|LVS_OWNERDATA|LVS_SINGLESEL|
                 LVS_SHOWSELALWAYS|LVS_NOSORTHEADER,
               0,0,0,0,hwnd,(HMENU)IDC_FINDALLLIST,hInstance,NULL);

  SendMessage(hwndHeader,WM_SETFONT,(WPARAM)hFontPanel,FALSE);
  SendMessage(hwndClose,WM_SETFONT,(WPARAM)hFontPanel,FALSE);
  SendMessage(hwndList,WM_SETFONT,(WPARAM)hFontPanel,FALSE);

  ListView_SetExtendedListViewStyle(hwndList,
    LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);

  for (i = 0; i < COUNTOF(uidColumns); i++) {
    GetString(uidColumns[i],wch,COUNTOF(wch));
    ZeroMemory(&lvc,sizeof(lvc));
    lvc.mask = LVCF_TEXT|LVCF_WIDTH|LVCF_FMT;
    lvc.fmt = (i == 1) ? LVCFMT_RIGHT : LVCFMT_LEFT;
    lvc.cx = cchColumns[i] * cxChar;
    lvc.pszText = wch;
    ListView_InsertColumn(hwndList,i,&lvc);
  }
}


//=============================================================================
//
//  FindAll_WndProc()
//
static LRESULT CALLBACK FindAll_WndProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  switch (umsg)
  {
    case WM_CREATE:
      FindAll_CreateChildren(hwnd,((LPCREATESTRUCT)lParam)->hInstance);
      FindAll_ApplyColorMode();
      return 0;

    case WM_DESTROY:
      FindAll_Clear();
      LocalFree(pRows);
      pRows = NULL;
      cRowsMax = 0;
      hwndList = NULL;
      if (hFontPanel && hFontPanel != GetStockObject(DEFAULT_GUI_FONT))
        DeleteObject(hFontPanel);
      hFontPanel = NULL;
      return 0;

    case WM_SIZE:
      {
        int cx = LOWORD(lParam);
        int cy = HIWORD(lParam);
        int y = cyGrip;
        SetWindowPos(hwndHeader,NULL,cxChar,y,max(cx - cyHeader - 3 * cxChar,0),cyHeader,
          SWP_NOZORDER|SWP_NOACTIVATE);
        SetWindowPos(hwndClose,NULL,cx - cyHeader,y + 1,cyHeader - 2,cyHeader - 2,
          SWP_NOZORDER|SWP_NOACTIVATE);
        SetWindowPos(hwndList,NULL,0,y + cyHeader,cx,max(cy - y - cyHeader,0),
          SWP_NOZORDER|SWP_NOACTIVATE);
        FindAll_SizeColumns();
      }
      return 0;

    case WM_PAINT:
      {
        PAINTSTRUCT ps;
        RECT rc;
        HDC hdc = BeginPaint(hwnd,&ps);
        GetClientRect(hwnd,&rc);
        if (DarkMode_IsActive()) {
          rc.bottom = rc.top + 1;
          FillRect(hdc,&rc,DarkMode_GetSysColorBrush(COLOR_BTNSHADOW));
        }
        else
          DrawEdge(hdc,&rc,EDGE_ETCHED,BF_TOP);
        EndPaint(hwnd,&ps);
      }
      return 0;

    case WM_ERASEBKGND:
      if (DarkMode_IsActive()) {
        RECT rc;
        GetClientRect(hwnd,&rc);
        FillRect((HDC)wParam,&rc,DarkMode_GetSysColorBrush(COLOR_BTNFACE));
        return 1;
      }
      break;

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
      if (DarkMode_IsActive()) {
        SetTextColor((HDC)wParam,DarkMode_GetSysColor(COLOR_BTNTEXT));
        SetBkColor((HDC)wParam,DarkMode_GetSysColor(COLOR_BTNFACE));
        return (LRESULT)DarkMode_GetSysColorBrush(COLOR_BTNFACE);
      }
      break;

    // The top edge changes the height
    case WM_SETCURSOR:
      if ((HWND)wParam == hwnd && LOWORD(lParam) == HTCLIENT) {
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(hwnd,&pt);
        if (pt.y < cyGrip) {
          SetCursor(LoadCursor(NULL,IDC_SIZENS));
          return TRUE;
        }
      }
      break;

    case WM_LBUTTONDOWN:
      if ((short)HIWORD(lParam) < cyGrip) {
        bDragging = TRUE;
        SetCapture(hwnd);
      }
      return 0;

    case WM_MOUSEMOVE:
      if (bDragging) {
        POINT pt;
        RECT rc;
        GetCursorPos(&pt);
        GetWindowRect(hwnd,&rc);
        iFindAllHeight = max(rc.bottom - pt.y,1);
        FindAll_Relayout();
        GetWindowRect(hwnd,&rc);
        iFindAllHeight = rc.bottom - rc.top;
      }
      return 0;

    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
      if (bDragging) {
        bDragging = FALSE;
        if (GetCapture() == hwnd)
          ReleaseCapture();
      }
      return 0;

    case WM_COMMAND:
      if (LOWORD(wParam) == IDCANCEL)
        FindAll_Show(FALSE);
      return 0;

    case WM_NOTIFY:
      {
        LPNMHDR pnmh = (LPNMHDR)lParam;
        if (pnmh->hwndFrom != hwndList)
          break;

        switch (pnmh->code)
        {
          case LVN_GETDISPINFO:
            {
              LVITEM *pItem = &((NMLVDISPINFO*)lParam)->item;
              const FINDALLROW *pRow;
              if (!(pItem->mask & LVIF_TEXT) || pItem->iItem < 0 || pItem->iItem >= cRows)
                break;
              pRow = &pRows[pItem->iItem];
              switch (pItem->iSubItem)
              {
                case 0:
                  // The name it has now
                  if (lstrlen(pRow->pDoc->szCurFile))
                    StrCpyN(pItem->pszText,PathFindFileName(pRow->pDoc->szCurFile),pItem->cchTextMax);
                  else
                    GetString(IDS_UNTITLED,pItem->pszText,pItem->cchTextMax);
                  break;
                case 1:
                  {
                    WCHAR wch[32];
                    wsprintf(wch,L"%i",pRow->iLine + 1);
                    StrCpyN(pItem->pszText,wch,pItem->cchTextMax);
                  }
                  break;
                default:
                  pItem->pszText = (pRow->pszText) ? pRow->pszText : L"";
                  break;
              }
            }
            break;

          case NM_DBLCLK:
            if (((LPNMITEMACTIVATE)lParam)->iItem >= 0)
              FindAll_Jump(((LPNMITEMACTIVATE)lParam)->iItem,TRUE);
            break;

          case NM_RETURN:
            FindAll_Jump(ListView_GetNextItem(hwndList,-1,LVNI_FOCUSED),TRUE);
            break;

          // Space shows the match, and the list keeps the focus
          case LVN_KEYDOWN:
            if (((LPNMLVKEYDOWN)lParam)->wVKey == VK_SPACE)
              FindAll_Jump(ListView_GetNextItem(hwndList,-1,LVNI_FOCUSED),FALSE);
            break;
        }
      }
      return 0;
  }

  return DefWindowProc(hwnd,umsg,wParam,lParam);
}


//=============================================================================
//
//  FindAll_ApplyColorMode() - After a switch between light and dark mode
//
void FindAll_ApplyColorMode()
{
  if (!hwndList)
    return;
  DarkMode_ApplyToListView(hwndList);
  DarkMode_ApplyToControl(hwndClose,L"DarkMode_Explorer");
  if (hwndFindAll)
    RedrawWindow(hwndFindAll,NULL,NULL,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}


//=============================================================================
//
//  FindAll_Create() - The panel is hidden until there are results
//
BOOL FindAll_Create(HWND hwndParent,HINSTANCE hInstance)
{
  WNDCLASS wc;

  ZeroMemory(&wc,sizeof(wc));
  wc.lpfnWndProc = FindAll_WndProc;
  wc.hInstance = hInstance;
  wc.hCursor = LoadCursor(NULL,IDC_ARROW);
  wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
  wc.lpszClassName = wchFindAllClass;
  if (!RegisterClass(&wc))
    return(FALSE);

  hwndFindAll = CreateWindowEx(
                  0,
                  wchFindAllClass,
                  NULL,
                  WS_CHILD|WS_CLIPSIBLINGS|WS_CLIPCHILDREN,
                  0,0,0,0,
                  hwndParent,
                  (HMENU)IDC_FINDALLPANEL,
                  hInstance,
                  NULL);

  return(hwndFindAll != NULL);
}


///   End of FindAll.c   \\\
