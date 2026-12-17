/******************************************************************************
*
*
* Notepad3
*
* FindAll.h
*   Find All: every match of the search text, listed below the editor
*
* Based on Notepad2 4.2.25 by Florian Balmer.
* See Readme.txt for more information about the original source code.
*
* See License.txt for details about distribution and modification.
*
*
******************************************************************************/
#ifndef _FINDALL_H_
#define _FINDALL_H_


// Requires edit.h and document.h

extern HWND hwndFindAll;
extern int  iFindAllHeight;     // height of the panel in pixels, 0 for the default


BOOL FindAll_Create(HWND,HINSTANCE);
void FindAll_Run(LPCEDITFINDREPLACE);
void FindAll_Show(BOOL);
BOOL FindAll_IsShown();
BOOL FindAll_HasFocus();
int  FindAll_GetLayoutHeight(int);
void FindAll_DocClosed(const DOCUMENT*);
void FindAll_DocReset(const DOCUMENT*);   // its text was replaced as a whole
void FindAll_ApplyColorMode();


#endif


///   End of FindAll.h   \\\
