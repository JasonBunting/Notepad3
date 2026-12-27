/******************************************************************************
*
*
* Notepad3
*
* OpenDlg.cpp
*   The Open dialog box for one or more files. It uses IFileOpenDialog, since
*   GetOpenFileName() with OFN_ALLOWMULTISELECT rejects a typed or pasted path
*   that contains spaces, unless it is put in quotes.
*
* See License.txt for details about distribution and modification.
*
*
******************************************************************************/
#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include "OpenDlg.h"


//=============================================================================
//
//  OpenDlg_SelectFiles() - lpszFilter and lpszDefExt as for OPENFILENAME
//
//  Returns the full paths, each terminated by a null character, with an empty
//  string at the end. Free with LocalFree(). NULL if nothing was selected.
//
extern "C" LPWSTR OpenDlg_SelectFiles(HWND hwnd,LPCWSTR lpszInitialDir,LPCWSTR lpszFilter,LPCWSTR lpszDefExt)
{
  IFileOpenDialog *pDlg = NULL;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&pDlg))))
    return NULL;

  DWORD dwOptions = 0;
  pDlg->GetOptions(&dwOptions);
  pDlg->SetOptions(dwOptions | FOS_ALLOWMULTISELECT | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST |
    FOS_PATHMUSTEXIST | FOS_DONTADDTORECENT | FOS_SHAREAWARE);

  std::vector<COMDLG_FILTERSPEC> filters;
  for (LPCWSTR p = lpszFilter; p && *p; ) {
    COMDLG_FILTERSPEC spec;
    spec.pszName = p;
    p += lstrlenW(p) + 1;
    if (!*p)
      break;
    spec.pszSpec = p;
    p += lstrlenW(p) + 1;
    filters.push_back(spec);
  }
  if (!filters.empty())
    pDlg->SetFileTypes((UINT)filters.size(),filters.data());
  if (lpszDefExt && *lpszDefExt)
    pDlg->SetDefaultExtension(lpszDefExt);

  IShellItem *pFolder = NULL;
  if (lpszInitialDir && *lpszInitialDir &&
      SUCCEEDED(SHCreateItemFromParsingName(lpszInitialDir,NULL,IID_PPV_ARGS(&pFolder)))) {
    pDlg->SetFolder(pFolder);
    pFolder->Release();
  }

  std::wstring list;
  IShellItemArray *pItems = NULL;
  if (SUCCEEDED(pDlg->Show(hwnd)) && SUCCEEDED(pDlg->GetResults(&pItems))) {
    DWORD cItems = 0;
    pItems->GetCount(&cItems);
    for (DWORD i = 0; i < cItems; i++) {
      IShellItem *pItem = NULL;
      if (FAILED(pItems->GetItemAt(i,&pItem)))
        continue;
      LPWSTR lpszPath = NULL;
      if (SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH,&lpszPath))) {
        list += lpszPath;
        list += L'\0';
        CoTaskMemFree(lpszPath);
      }
      pItem->Release();
    }
    pItems->Release();
  }
  pDlg->Release();

  if (list.empty())
    return NULL;
  // LPTR clears the memory, which ends the list with an empty string
  LPWSTR lpList = (LPWSTR)LocalAlloc(LPTR,(list.size() + 1) * sizeof(WCHAR));
  if (lpList)
    CopyMemory(lpList,list.data(),list.size() * sizeof(WCHAR));
  return lpList;
}


///   End of OpenDlg.cpp   ///
