/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/architect_directories.h"

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <new>

/* ---------- constants */

#define THIS_FILE "..\\architect\\architect_directories.cpp"

enum
{
	k_maximum_file_name_length = 256
};

/* ---------- globals */

static wchar_t *override_directory;
static wchar_t root_directory[MAX_PATH];

/* ---------- public code */

/* A file is looked for in the override directory, the personal directory, the current directory and the directory of the tools. */
bool architect_find_file(wchar_t const *file_name, wchar_t *full_path)
{
	bool found = false;
	wchar_t search_path[MAX_PATH];

	if (override_directory)
	{
		wcscpy_s(search_path, MAX_PATH, override_directory);
		wcscat_s(search_path, MAX_PATH, L"\\");
		wcscat_s(search_path, MAX_PATH, file_name);

		if (PathFileExistsW(search_path))
		{
			found = true;
			csstrnzcpy(full_path, search_path, k_maximum_file_name_length);
		}
	}

	if (!found && architect_get_personal_directory(search_path, MAX_PATH))
	{
		wcscat_s(search_path, MAX_PATH, L"\\");
		PathAppendW(search_path, file_name);

		if (PathFileExistsW(search_path))
		{
			found = true;
			csstrnzcpy(full_path, search_path, k_maximum_file_name_length);
		}
	}

	if (!found && GetCurrentDirectoryW(MAX_PATH, search_path))
	{
		wcscat_s(search_path, MAX_PATH, L"\\");
		PathAppendW(search_path, file_name);

		if (PathFileExistsW(search_path))
		{
			found = true;
			csstrnzcpy(full_path, search_path, k_maximum_file_name_length);
		}
	}

	if (!found && architect_get_tools_directory(search_path, MAX_PATH))
	{
		wcscat_s(search_path, MAX_PATH, L"\\");
		PathAppendW(search_path, file_name);

		if (PathFileExistsW(search_path))
		{
			found = true;
			csstrnzcpy(full_path, search_path, k_maximum_file_name_length);
		}
	}

	return found;
}

/* `path` may be the path of a file below tags or data: what is in front of them is taken. */
bool architect_set_override_directory(wchar_t const *path)
{
	bool success = false;

	if (path && wcslen(path) < MAX_PATH)
	{
		if (!override_directory)
		{
			override_directory = new wchar_t[MAX_PATH];
		}

		wchar_t const *subdirectory = wcsstr(path, L"\\tags\\");

		if (!subdirectory)
		{
			subdirectory = wcsstr(path, L"\\data\\");
		}

		if (subdirectory)
		{
			long length = wcslen(path) - wcslen(subdirectory);

			wcsncpy_s(override_directory, MAX_PATH, path, length);
			success = true;
		}
		else
		{
			wcscpy_s(override_directory, MAX_PATH, path);
			success = true;
		}
	}

	return success;
}

bool architect_get_override_directory(wchar_t *path, unsigned long const &size)
{
	if (override_directory && size == MAX_PATH)
	{
		wcscpy_s(path, MAX_PATH, override_directory);
		return true;
	}

	return false;
}

bool architect_dispose_override_directory(void)
{
	if (override_directory)
	{
		delete[] override_directory;
		override_directory = NULL;
		return true;
	}

	return false;
}

bool architect_get_personal_directory(wchar_t *path, unsigned long const &size)
{
	if (path)
	{
		SHGetFolderPathW(NULL, CSIDL_PERSONAL, NULL, 0, path);
		PathAppendW(path, L"Halo 2");

		if (!PathFileExistsW(path))
		{
			wchar_t personal_path[MAX_PATH];

			/* an original bug: personal_path is never used */
			wcscpy_s(personal_path, MAX_PATH, path);
			PathAppendW(personal_path, L"\\tags");
			SHCreateDirectoryExW(NULL, path, NULL);
			wcscpy_s(personal_path, MAX_PATH, path);
			PathAppendW(personal_path, L"\\maps");
			SHCreateDirectoryExW(NULL, path, NULL);
		}

		return true;
	}
	else
	{
		return false;
	}
}

wchar_t const *architect_personal_directory(void)
{
	static wchar_t personal_directory[MAX_PATH];

	architect_get_personal_directory(personal_directory, MAX_PATH);

	return personal_directory;
}

bool architect_get_tools_directory(wchar_t *path, unsigned long const &size)
{
	bool success = false;

	if (path)
	{
		HKEY key_handle;
		char const *key_name = "SOFTWARE\\Microsoft\\Halo 2";
		long result = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key_name, 0, KEY_QUERY_VALUE, &key_handle);

		if (result != ERROR_SUCCESS)
		{
			success = false;
			return success;
		}

		wchar_t *tools_path = NULL;
		DWORD tools_path_size;

		/* an original bug: the key is never closed */
		RegQueryValueExW(key_handle, L"tools_directory", NULL, NULL, (BYTE *)tools_path, &tools_path_size);

		if (tools_path_size > 0)
		{
			tools_path = new wchar_t[tools_path_size + 1];
			tools_path_size = (tools_path_size + 1) * sizeof(wchar_t);

			long query_result = RegQueryValueExW(key_handle, L"tools_directory", NULL, NULL, (BYTE *)tools_path, &tools_path_size);

			if (query_result != ERROR_SUCCESS)
			{
				success = false;
			}
			else if (tools_path_size < size)
			{
				if (tools_path_size / sizeof(wchar_t) > 1 && tools_path[tools_path_size / sizeof(wchar_t) - 2] == L'\\')
				{
					tools_path[tools_path_size / sizeof(wchar_t) - 2] = 0;
				}

				wcscpy_s(path, size, tools_path);
				success = true;
			}

			delete[] tools_path;
		}
		else
		{
			success = false;
		}
	}

	return success;
}

wchar_t const *architect_tools_directory(void)
{
	static wchar_t tools_directory[MAX_PATH];

	architect_get_tools_directory(tools_directory, MAX_PATH);

	return tools_directory;
}

bool architect_get_root_directory(wchar_t *path, unsigned long const &size)
{
	if (!root_directory[0])
	{
		architect_get_personal_directory(root_directory, MAX_PATH);
	}

	if (path && root_directory)
	{
		wcscpy_s(path, size, root_directory);
		return true;
	}

	return false;
}

bool architect_get_root_directory(char *path, unsigned long const &size)
{
	if (!root_directory[0])
	{
		architect_get_personal_directory(root_directory, MAX_PATH);
	}

	if (path && root_directory)
	{
		if (!WideCharToMultiByte(CP_UTF8, 0, root_directory, NONE, path, size, NULL, NULL))
		{
			match_assert(THIS_FILE, 303, false);
		}

		return true;
	}

	return false;
}

wchar_t const *architect_root_directory(void)
{
	if (root_directory)
	{
		return root_directory;
	}
	else
	{
		return L"";
	}
}

bool architect_set_root_directory(wchar_t const *path)
{
	bool success = false;

	if (path && wcslen(path) < MAX_PATH)
	{
		wchar_t const *subdirectory = wcsstr(path, L"\\tags\\");

		if (!subdirectory)
		{
			subdirectory = wcsstr(path, L"\\data\\");
		}

		if (subdirectory)
		{
			long length = wcslen(path) - wcslen(subdirectory);

			wcsncpy_s(root_directory, MAX_PATH, path, length);
			success = true;
		}
		else
		{
			wcscpy_s(root_directory, MAX_PATH, path);
			success = true;
		}
	}

	return success;
}
