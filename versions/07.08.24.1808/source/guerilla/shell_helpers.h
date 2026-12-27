#ifndef __SHELL_HELPERS_H__
#define __SHELL_HELPERS_H__
#pragma once

/* ---------- headers */

#include <shlobj.h>

/* ---------- prototypes */

void shell_free_memory(void* memory);
bool path_matches_path_filter(bool directory, CString path, CString filter);
LPITEMIDLIST shell_pidl_from_full_path(CString path);
CString shell_path_from_pidl(IShellFolder* folder, LPCITEMIDLIST pidl);

#endif // __SHELL_HELPERS_H__
