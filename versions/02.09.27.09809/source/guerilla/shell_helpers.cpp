/* ---------- headers */

#include "stdafx.h"
#include "guerilla/shell_helpers.h"
#include "cseries/cseries.h"

#include <atlbase.h>
#include <comutil.h>
#include <shlwapi.h>

/* ---------- code */

void shell_free_memory(void* memory)
{
	CComPtr<IMalloc> shell_malloc;

	SHGetMalloc(&shell_malloc);
	shell_malloc->Free(memory);
}

bool path_matches_path_filter(bool directory, CString path, CString filter)
{
	bool matches = true;

	if (directory)
	{
		CString temp = filter;
		csstrtok_data data;

		for (char* token = csstrtok(temp.GetBuffer(temp.GetLength() + 1), "|", false, &data); token && *token; token = csstrtok(NULL, "|", false, &data))
		{
			char path_buffer[MAX_PATH + 1];

			csstrnzcpy(path_buffer, path, sizeof(path_buffer));
			PathAppend(path_buffer, token);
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

LPITEMIDLIST shell_pidl_from_full_path(CString path)
{
	LPITEMIDLIST pidl = NULL;

	if (!path.IsEmpty())
	{
		CComPtr<IShellFolder> shell_desktop;

		SHGetDesktopFolder(&shell_desktop);

		_bstr_t full_path_wide_string(path.AllocSysString());

		shell_desktop->ParseDisplayName(NULL, NULL, full_path_wide_string, NULL, &pidl, NULL);
	}

	return pidl;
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
		case STRRET_WSTR:
			retval = str.pOleStr;
			shell_free_memory(str.pOleStr);
			break;
		case STRRET_CSTR:
			retval = str.cStr;
			break;
		}
	}

	return retval;
}
