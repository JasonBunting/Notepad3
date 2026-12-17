/******************************************************************************
*
*
* Notepad3
*
* Preview.h
*   Markdown preview: MD4C turns the text into HTML, litehtml lays it out,
*   Direct2D and DirectWrite draw it
*
* See License.txt for details about distribution and modification.
*
*
******************************************************************************/
#ifndef _PREVIEW_H_
#define _PREVIEW_H_

#ifdef __cplusplus
extern "C" {
#endif


// Requires document.h

#define PREVIEW_SOURCE    0   // the editor only, the default
#define PREVIEW_SPLIT     1   // editor left, preview right
#define PREVIEW_RENDERED  2   // the preview only
#define PREVIEW_MODES     3

#define WM_PREVIEWFOCUS   (WM_USER+5)   // posted to the main window when the preview gets or loses the focus

extern HWND hwndPreview;
extern int  iPreviewSplit;    // width of the editor in Side by Side, percent
extern int  iPreviewZoom;     // text size of the preview, percent

BOOL Preview_Create(HWND,HINSTANCE);
void Preview_Layout(RECT*);
void Preview_DocSwitched();
BOOL Preview_IsAvailable(const DOCUMENT*);
void Preview_SetMode(int);
void Preview_CycleMode();
void Preview_InitMenu(HMENU);
void Preview_TextChanged(const DOCUMENT*);
void Preview_LexerChanged(DOCUMENT*);
void Preview_DocClosed(const DOCUMENT*);
void Preview_ApplyColorMode();
HWND Preview_GetFocusWindow();
BOOL Preview_HasFocus();
BOOL Preview_CanCopy();
void Preview_Copy();
void Preview_SelectAll();
void Preview_PreTranslate(MSG*);


#ifdef __cplusplus
}
#endif

#endif


///   End of Preview.h   ///
