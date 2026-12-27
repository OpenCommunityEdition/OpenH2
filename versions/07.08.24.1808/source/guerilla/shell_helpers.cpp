/* ---------- headers */

#include "stdafx.h"
#include "guerilla/shell_helpers.h"
#include "cseries/cseries.h"

#include <atlbase.h>
#include <comutil.h>
#include <shlwapi.h>

/* ---------- code */

bool path_matches_path_filter(bool directory, CString path, CString filter)
{
	bool matches = true;

	if (directory)
	{
		csstrtok_native_wide_data data; // guerilla calls the version for the native __wchar_t
		CString temp(filter);
		wchar_t path_buffer[MAX_PATH + 1];
		wchar_t* string = temp.GetBuffer(temp.GetLength() + 1);

		for (__wchar_t* token = csstrtok((__wchar_t*)string, (__wchar_t const*)L"|", false, &data); token && *token; token = csstrtok(NULL, (__wchar_t const*)L"|", false, &data))
		{
			csstrnzcpy(path_buffer, path, NUMBEROF(path_buffer));
			PathAppend(path_buffer, (wchar_t const*)token);
			path_buffer[MAX_PATH] = 0;
			matches = PathFileExists(path_buffer) != FALSE;
			if (matches)
			{
				break;
			}
		}
		temp.ReleaseBuffer();
	}
	else
	{
		matches = filter.IsEmpty() || PathMatchSpec(path, filter);
	}

	return matches;
}

void shell_free_memory(void* memory)
{
	CComPtr<IMalloc> shell_malloc;

	if (SHGetMalloc(&shell_malloc) == S_OK)
	{
		shell_malloc->Free(memory);
	}
}

CString shell_path_from_pidl(IShellFolder* folder, LPCITEMIDLIST pidl)
{
	CString retval;

	if (folder)
	{
		STRRET str;

		folder->GetDisplayNameOf(pidl, SHGDN_FORPARSING, &str);
		switch (str.uType)
		{
		case STRRET_CSTR:
			retval = str.cStr;
			break;
		case STRRET_WSTR:
			retval = str.pOleStr;
			shell_free_memory(str.pOleStr);
			break;
		}
	}

	return retval;
}

LPITEMIDLIST shell_pidl_from_full_path(CString path)
{
	LPITEMIDLIST pidl = NULL;

	if (!path.IsEmpty())
	{
		CComPtr<IShellFolder> shell_desktop;

		if (SHGetDesktopFolder(&shell_desktop) == S_OK)
		{
			_bstr_t full_path_wide_string(path.AllocSysString());

			shell_desktop->ParseDisplayName(NULL, NULL, full_path_wide_string, NULL, &pidl, NULL);
		}
	}

	return pidl;
}
