/******************************************************************************
*
*
* Notepad3
*
* Tabs.h
*   List of open documents, and the tab strip showing it
*
* Based on Notepad2 4.2.25 by Florian Balmer.
* See Readme.txt for more information about the original source code.
*
* See License.txt for details about distribution and modification.
*
*
******************************************************************************/
#ifndef _TABS_H_
#define _TABS_H_


// Requires document.h

// Sent by the tab strip to its parent, lParam is the LPDOCUMENT to close
#define WM_CLOSETAB (WM_USER+3)

extern HWND hwndTabBar;


//==== Open documents, in tab order ===========================================
int       Doc_GetCount();
DOCUMENT *Doc_Get(int);
int       Doc_GetIndex(const DOCUMENT*);
DOCUMENT *Doc_FromEdit(HWND);
DOCUMENT *Doc_FromFile(LPCWSTR);
BOOL      Doc_IsModified(const DOCUMENT*);

// Inconsistent line endings
BOOL      Doc_HasMixedEOLs(DOCUMENT*);
void      Doc_TrackEOLs(DOCUMENT*,const struct SCNotification*);

// Activation history, 0 is the most recently active document
DOCUMENT *Doc_GetRecent(int);
int       Doc_GetRecentIndex(const DOCUMENT*);
void      Doc_SetRecent(DOCUMENT*);

// Adds or removes the document and its tab, but doesn't create or free it
BOOL      Doc_Add(DOCUMENT*);
void      Doc_Remove(DOCUMENT*);

// Moves a document and its tab to an index in the tab order
BOOL      Doc_Move(DOCUMENT*,int);


//==== Tab strip ==============================================================
BOOL      TabBar_Create(HWND,HINSTANCE);
int       TabBar_GetHeight();
void      TabBar_Select(const DOCUMENT*);
void      TabBar_Update(const DOCUMENT*);
void      TabBar_DrawItem(LPDRAWITEMSTRUCT);
BOOL      TabBar_NeedText(LPNMHDR);


#endif


///   End of Tabs.h   \\\
