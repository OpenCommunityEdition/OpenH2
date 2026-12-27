/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/file_finder.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/shell_helpers.h"
#include "guerilla/tag_utilities.h"
#include "tag_files/tag_groups.h"

#include <afxdlgs.h>
#include <atlbase.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\file_finder.cpp";

#define SOURCE_FILE ".\\file_finder.cpp"

/* ---------- types */

class shell_folder_filter : public IFolderFilter
{
public:
	shell_folder_filter(bool find_directory, CString filter) :
		m_reference_count(0),
		m_find_directory(find_directory),
		m_filter(filter)
	{
	}

	STDMETHOD(QueryInterface)(REFIID interface_id, void** object)
	{
		if (IsEqualGUID(interface_id, IID_IUnknown) || IsEqualGUID(interface_id, IID_IFolderFilter))
		{
			*object = this;
			return S_OK;
		}

		return E_NOTIMPL;
	}

	STDMETHOD_(ULONG, AddRef)()
	{
		return ++m_reference_count;
	}

	STDMETHOD_(ULONG, Release)()
	{
		ULONG reference_count = --m_reference_count;

		if (m_reference_count == 0)
		{
			delete this;
		}

		return reference_count;
	}

	STDMETHOD(ShouldShow)(IShellFolder* folder, LPCITEMIDLIST folder_id_list, LPCITEMIDLIST item_id_list)
	{
		HRESULT result = S_OK;

		if (!m_find_directory)
		{
			CString full_path = shell_path_from_pidl(folder, item_id_list);

			result = PathIsDirectory(full_path) || path_matches_path_filter(m_find_directory, full_path, m_filter) ? S_OK : S_FALSE;
		}

		return result;
	}

	STDMETHOD(GetEnumFlags)(IShellFolder* folder, LPCITEMIDLIST folder_id_list, HWND* window, DWORD* flags)
	{
		*flags = SHCONTF_FOLDERS | SHCONTF_NONFOLDERS;
		return S_OK;
	}

private:
	ULONG m_reference_count;
	bool m_find_directory;
	CString m_filter;
};

/* ---------- code */

file_finder::file_finder(bool find_directory, CString root_directory, CString filter) :
	m_find_directory(find_directory),
	m_initialized(false),
	m_root_directory(root_directory),
	m_filter(filter)
{
	if (!m_find_directory)
	{
		csstrtok_native_wide_data data; // guerilla calls the version for the native __wchar_t
		CString temp = m_filter;
		LPTSTR filters = temp.GetBuffer(temp.GetLength() + 1);

		m_file_filter = (LPCTSTR)csstrtok((__wchar_t*)filters, (__wchar_t const*)_T("|"), false, &data);
		m_path_filter = (LPCTSTR)csstrtok(NULL, (__wchar_t const*)_T("|"), false, &data);
		m_error_message = (LPCTSTR)csstrtok(NULL, (__wchar_t const*)_T("|"), false, &data);
		temp.ReleaseBuffer();

		if (m_path_filter.GetLength())
		{
			m_filter = m_path_filter;
		}
		else
		{
			m_filter = m_file_filter;
		}
	}
}

file_finder::file_finder(unsigned long const* group_tags, long group_tag_count) :
	m_find_directory(false),
	m_root_directory(get_root_directory() + _T("\\tags"))
{
	for (long index = 0; index < group_tag_count; index++)
	{
		m_filter += _T("*.");
		m_filter += tag_group_get_name(group_tags[index]);
		m_filter += _T(";");
	}

	m_filter.TrimRight(';');
}

int CALLBACK file_finder::SHBrowseThunk(HWND window, UINT message, LPARAM parameter, LPARAM data)
{
	return ((file_finder*)data)->SHBrowseCallbackProc(window, message, parameter);
}

int file_finder::SHBrowseCallbackProc(HWND window, UINT message, LPARAM parameter)
{
	switch (message)
	{
		case BFFM_SELCHANGED:
		{
			LPCITEMIDLIST id_list = (LPCITEMIDLIST)parameter;
			CString path;

			SHGetPathFromIDList(id_list, path.GetBuffer(MAX_PATH + 1));
			path.ReleaseBuffer();
			SendMessage(window, BFFM_ENABLEOK, 0, path_matches_path_filter(m_find_directory, path, m_filter) ? TRUE : FALSE);
			break;
		}

		case BFFM_INITIALIZED:
		{
			CString full_path = m_root_directory;

			PathAppend(full_path.GetBuffer(MAX_PATH + 1), m_relative_path);
			full_path.ReleaseBuffer();

			LPITEMIDLIST id_list = shell_pidl_from_full_path(full_path);
			SendMessage(window, BFFM_SETEXPANDED, FALSE, (LPARAM)id_list);
			SendMessage(window, BFFM_SETSELECTION, FALSE, (LPARAM)id_list);
			shell_free_memory(id_list);
			m_initialized = true;
			break;
		}

		case BFFM_IUNKNOWN:
		{
			if (!m_find_directory)
			{
				CComQIPtr<IFolderFilterSite> shell_filter_site((IUnknown*)parameter);

				if (shell_filter_site)
				{
					IFolderFilter* filter = match_debug_new(203) shell_folder_filter(m_find_directory, m_filter);

					filter->AddRef();
					shell_filter_site->SetFilter(filter);
				}
				else if (!m_initialized)
				{
					match_vwarn(SOURCE_FILE, 212, false, NULL);
				}
			}
			break;
		}
	}

	return 0;
}

UINT_PTR CALLBACK file_finder::open_file_name_thunk(file_finder* finder, HWND window, UINT message, WPARAM word_parameter, LPARAM long_parameter)
{
	return finder->open_file_name_hook(window, message, word_parameter, long_parameter);
}

UINT_PTR file_finder::open_file_name_hook(HWND window, UINT message, WPARAM word_parameter, LPARAM long_parameter)
{
	switch (message)
	{
		case WM_NOTIFY:
		{
			OFNOTIFY* notify = (OFNOTIFY*)long_parameter;

			switch (notify->hdr.code)
			{
				case CDN_FILEOK:
				{
					CString file_name(notify->lpOFN->lpstrFile);
					bool valid = path_matches_path_filter(m_find_directory, file_name, m_path_filter);

					if (!valid)
					{
						CString error_message = m_error_message;

						if (error_message.IsEmpty())
						{
							error_message = c_string_resource(60).c_str();
						}

						AfxMessageBox(error_message);
						SetWindowLong(window, DWL_MSGRESULT, -1);
					}

					return !valid;
				}
			}
			break;
		}
	}

	return 0;
}

void file_finder::set_relative_path(CString relative_path)
{
	m_relative_path = relative_path;

	return;
}

CString file_finder::get_path() const
{
	return m_relative_path;
}

void file_finder::set_title(CString title)
{
	m_title = title;
}

bool file_finder::find()
{
	CString selected_path;

	if (m_find_directory || !m_root_directory.IsEmpty())
	{
		LPITEMIDLIST root = shell_pidl_from_full_path(m_root_directory);
		CString display_name = m_relative_path;
		BROWSEINFO bi;

		bi.hwndOwner = AfxGetMainWnd()->GetSafeHwnd();
		bi.pidlRoot = root;
		bi.lParam = (LPARAM)this;
		bi.pszDisplayName = display_name.GetBuffer(MAX_PATH + 1);
		bi.lpfn = SHBrowseThunk;

		if (m_title.IsEmpty())
		{
			bi.lpszTitle = (m_find_directory ? c_string_resource(61) : c_string_resource(62)).c_str();
		}
		else
		{
			bi.lpszTitle = m_title;
		}

		bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
		if (!m_find_directory)
		{
			bi.ulFlags |= BIF_BROWSEINCLUDEFILES;
		}

		LPITEMIDLIST selection = SHBrowseForFolder(&bi);
		display_name.ReleaseBuffer();

		SHGetPathFromIDList(selection, selected_path.GetBuffer(MAX_PATH + 1));
		selected_path.ReleaseBuffer();

		{
			CComPtr<IMalloc> shell_malloc;

			if (SHGetMalloc(&shell_malloc) == S_OK)
			{
				shell_malloc->Free(selection);
				shell_malloc->Free(root);
			}
		}
	}
	else
	{
		class custom_filter_file_dialog : public CFileDialog
		{
		public:
			custom_filter_file_dialog(CString file_name, CString file_filter, CString path_filter, CString error_message, CWnd* parent) :
				CFileDialog(TRUE, NULL, file_name, OFN_EXPLORER | OFN_ENABLESIZING | OFN_NOCHANGEDIR, file_filter, parent, 0),
				m_path_filter(path_filter),
				m_error_message(error_message)
			{
			}

		protected:
			virtual BOOL OnFileNameOK()
			{
				CString full_path_name = GetPathName();
				bool valid = path_matches_path_filter(false, full_path_name, m_path_filter);

				if (!valid)
				{
					CString error_message = m_error_message;

					if (error_message.IsEmpty())
					{
						error_message = c_string_resource(60).c_str();
					}

					AfxMessageBox(error_message);
				}

				return !valid;
			}

			CString m_path_filter;
			CString m_error_message;
		};

		CString ofn_file_filter;
		ofn_file_filter.Format(c_string_resource(63).c_str(), m_file_filter, m_file_filter);

		custom_filter_file_dialog open_file_dialog(m_relative_path, ofn_file_filter, m_path_filter, m_error_message, AfxGetMainWnd());
		CString temp_root_path = m_root_directory;

		open_file_dialog.GetOFN().lpstrInitialDir = temp_root_path.GetBuffer(0);
		int result = open_file_dialog.DoModal();
		temp_root_path.ReleaseBuffer();

		if (result)
		{
			selected_path = open_file_dialog.GetPathName();
		}
	}

	if (!selected_path.IsEmpty())
	{
		if (!m_root_directory.IsEmpty())
		{
			CString temp_path;
			BOOL success = PathRelativePathTo(temp_path.GetBuffer(MAX_PATH + 1), m_root_directory, FILE_ATTRIBUTE_DIRECTORY,
				selected_path, m_find_directory ? FILE_ATTRIBUTE_DIRECTORY : 0);
			temp_path.ReleaseBuffer();

			if (success)
			{
				CString true_relative_path;
				success = success && PathCanonicalize(true_relative_path.GetBuffer(MAX_PATH + 1), temp_path);
				true_relative_path.ReleaseBuffer();

				if (success && true_relative_path[0] != '.')
				{
					m_relative_path = true_relative_path;
				}
			}
		}
		else
		{
			m_relative_path = selected_path;
		}

		PathMakePretty(m_relative_path.GetBuffer(MAX_PATH));
		m_relative_path.ReleaseBuffer();
	}

	return !m_relative_path.IsEmpty();
}
