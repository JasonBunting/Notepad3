/******************************************************************************
*
*
* Notepad3
*
* DarkMode.h
*   Dark mode for the main window, its controls and the menus
*
* See License.txt for details about distribution and modification.
*
*
******************************************************************************/


// The Color Mode setting
#define COLORMODE_LIGHT   0
#define COLORMODE_DARK    1
#define COLORMODE_SYSTEM  2   // follows the Windows app mode

extern int iColorMode;

void     DarkMode_Init();
BOOL     DarkMode_IsActive();
BOOL     DarkMode_Update();
BOOL     DarkMode_IsColorSchemeChange(LPARAM);
void     DarkMode_ApplyToMainWindow(HWND,BOOL);
void     DarkMode_ApplyToControl(HWND,LPCWSTR);
void     DarkMode_ApplyToListView(HWND);
COLORREF DarkMode_GetSysColor(int);
HBRUSH   DarkMode_GetSysColorBrush(int);
BOOL     DarkMode_MainWndProc(HWND,UINT,WPARAM,LPARAM,LRESULT*);
void     DarkMode_SubclassBars(HWND,HWND);
LRESULT  DarkMode_ToolbarCustomDraw(LPNMTBCUSTOMDRAW);


// End of DarkMode.h
