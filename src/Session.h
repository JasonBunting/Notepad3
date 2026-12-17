/******************************************************************************
*
*
* Notepad3
*
* Session.h
*   Keeps the open tabs and their unsaved text on disk
*
* Based on Notepad2 4.2.25 by Florian Balmer.
* See Readme.txt for more information about the original source code.
*
* See License.txt for details about distribution and modification.
*
*
******************************************************************************/
#ifndef _SESSION_H_
#define _SESSION_H_


// Requires document.h

// Posted to the main window to show what could not be restored
#define WM_SESSIONNOTE (WM_USER+4)

#define ID_SESSIONTIMER 0xA002

// Values of the window property PROP_NOTEPAD3_TABS
#define WINDOW_NORMAL   1
#define WINDOW_SEPARATE 2  // explicitly opened without a session
#define WINDOW_SESSION  3  // owns a session


//==== Setup ==================================================================
void Session_Init(BOOL,BOOL);
BOOL Session_CanOwn();        // may own a session, if no other window does
int  Session_GetWindowKind();
BOOL Session_IsActive();      // this window saves its tabs
BOOL Session_IsOff();         // turned off in the settings
void Session_Enable(BOOL);


//==== Restoring ==============================================================
BOOL Session_Restore();
void Session_ShowNote();


//==== Saving =================================================================
void Session_Changed();              // tabs have changed, written soon
void Session_DocEdited(DOCUMENT*);   // text has changed, written after a while
void Session_DocRebased(DOCUMENT*);  // the file stamp has changed (saved, reloaded)
BOOL Session_Commit();               // write now, except for recently edited text
BOOL Session_Flush();                // write everything now
void Session_WarnFailed();           // tell why that failed
void Session_Discard();              // the user was asked about all unsaved text
void Session_Resume();               // Windows was not shut down after all
void Session_Close();

void GetFileStamp(LPCWSTR,LPFILESTAMP);


#endif


///   End of Session.h   \\\
