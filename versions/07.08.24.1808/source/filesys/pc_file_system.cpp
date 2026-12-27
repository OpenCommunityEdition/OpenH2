/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "filesys/pc_file_system.h"

#include "cseries/system_headers.h"

#include <shlobj.h>
#include <shlwapi.h>
#include <string.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE "..\\filesys\\pc_file_system.cpp"

/* ---------- known folders */

/* What the program uses of ShObjIdl.h and KnownFolders.h of the Windows Vista SDK: the SDK that is set up is older. */

typedef GUID KNOWNFOLDERID;

enum
{
	KF_FLAG_CREATE = 0x00008000
};

struct __declspec(uuid("3AA7AF7E-9B36-420c-A8E3-F77D4674A488")) __declspec(novtable) IKnownFolder : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE GetId(KNOWNFOLDERID *id) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetCategory(long *category) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetShellItem(DWORD flags, REFIID riid, void **item) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetPath(DWORD flags, LPWSTR *path) = 0;
};

struct __declspec(uuid("8BE2D872-86AA-4d47-B776-32CCA40C7018")) __declspec(novtable) IKnownFolderManager : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE FolderIdFromCsidl(int csidl, KNOWNFOLDERID *id) = 0;
	virtual HRESULT STDMETHODCALLTYPE FolderIdToCsidl(KNOWNFOLDERID const &id, int *csidl) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetFolderIds(KNOWNFOLDERID **ids, UINT *count) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetFolder(KNOWNFOLDERID const &id, IKnownFolder **folder) = 0;
};

template<typename T> void **IID_PPV_ARGS_Helper(T **pp)
{
	static_cast<IUnknown *>(*pp);
	return reinterpret_cast<void **>(pp);
}

#define IID_PPV_ARGS(ppType) __uuidof(**(ppType)), IID_PPV_ARGS_Helper(ppType)

extern "C" __declspec(selectany) GUID const CLSID_KnownFolderManager = { 0x4df0c730, 0xdf9d, 0x4ae3, { 0x91, 0x53, 0xaa, 0x6b, 0x82, 0xe9, 0x79, 0x5a } };
extern "C" __declspec(selectany) GUID const FOLDERID_LocalAppData = { 0xf1b32785, 0x6fba, 0x4fcf, { 0x9d, 0x55, 0x7b, 0x8e, 0x7f, 0x15, 0x70, 0x91 } };
extern "C" __declspec(selectany) GUID const FOLDERID_SavedGames = { 0x4c5c32ff, 0xbb9d, 0x43b0, { 0xb5, 0xb4, 0x2d, 0x72, 0xe5, 0x4e, 0xaa, 0xa4 } };
extern "C" __declspec(selectany) GUID const FOLDERID_UsersFiles = { 0xf3ce0f7c, 0x4901, 0x4acc, { 0x86, 0x48, 0xd5, 0xd4, 0x4b, 0x04, 0xef, 0x8f } };

/* ---------- types */

/* the names of the structure and its members are ours */
struct s_file_type_folder
{
	KNOWNFOLDERID const &known_folder_id;            /* Windows Vista */
	int csidl;                                       /* where the known folder cannot be had */
	wchar_t const *folder;
};

/* ---------- globals */

static s_file_type_folder g_file_type_folders[k_file_type_count] =
{
	{ FOLDERID_LocalAppData, CSIDL_LOCAL_APPDATA, L"Microsoft\\Halo 2\\Saved Games" },
	{ FOLDERID_LocalAppData, CSIDL_LOCAL_APPDATA, L"Microsoft\\Halo 2\\Maps" },
	{ FOLDERID_LocalAppData, CSIDL_LOCAL_APPDATA, L"Microsoft\\Halo 2\\Secondary" },
	{ FOLDERID_SavedGames, CSIDL_PERSONAL, L"Halo 2" },
	{ FOLDERID_UsersFiles, CSIDL_PERSONAL, L"My Games\\Halo 2\\Maps" },
	{ FOLDERID_UsersFiles, CSIDL_PERSONAL, L"My Games\\Halo 2" },
	{ FOLDERID_UsersFiles, CSIDL_PERSONAL, L"My Games\\Halo 2\\Screenshots" },
	{ FOLDERID_UsersFiles, CSIDL_PERSONAL, L"My Games\\Halo 2\\Maps\\Data Files" }
};

/* ---------- code */

bool pc_file_system_get_path(e_file_type type, wchar_t const *file_name, wchar_t *full_path, bool append_separator)
{
	bool success = true;
	HRESULT result;
	long start_at;

	match_assert(THIS_FILE, 72, ((unsigned)type) < k_file_type_count);

	{
		IKnownFolderManager *pManager = NULL;
		bool uninitialize = false;
		success = false;
		IKnownFolder *pFolder = NULL;

		result = CoInitialize(NULL);
		if (result == S_OK)
		{
			uninitialize = true;
		}

		if (SUCCEEDED(result))
		{
			result = CoCreateInstance(CLSID_KnownFolderManager, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pManager));
			if (SUCCEEDED(result))
			{
				result = pManager->GetFolder(g_file_type_folders[type].known_folder_id, &pFolder);
				if (SUCCEEDED(result))
				{
					LPWSTR wstrPathInCoTaskMem = NULL;

					result = pFolder->GetPath(KF_FLAG_CREATE, &wstrPathInCoTaskMem);
					if (SUCCEEDED(result))
					{
						if (wcscpy_s(full_path, MAX_PATH, wstrPathInCoTaskMem) == 0)
						{
							success = true;
						}

						CoTaskMemFree(wstrPathInCoTaskMem);
					}

					pFolder->Release();
					pFolder = NULL;
				}

				pManager->Release();
				pManager = NULL;
			}
		}

		if (uninitialize)
		{
			CoUninitialize();
		}
	}

	if (!success)
	{
		success = true;
		result = SHGetFolderPathW(NULL, g_file_type_folders[type].csidl, NULL, SHGFP_TYPE_CURRENT, full_path);
		if (FAILED(result))
		{
			error(_error_silent, "SHGetFolderPathW returned %08X, cs_idl %d", result, g_file_type_folders[type].csidl);
			match_vassert(THIS_FILE, 124, false, "SHGetFolderPath failed!");
			success = false;
		}
	}

	if (success)
	{
		start_at = wcslen(full_path);
		if (!PathAppendW(full_path, g_file_type_folders[type].folder))
		{
			match_vassert(THIS_FILE, 136, false, "Folder would be too long.");
			success = false;
		}
	}

	if (success && file_name)
	{
		if (!PathAppendW(full_path, file_name))
		{
			match_vassert(THIS_FILE, 146, false, "Folder would be too long.");
			success = false;
		}
	}

	if (success && append_separator)
	{
		unsigned int length = wcslen(full_path);

		if (length != 0 && full_path[length - 1] != '\\')
		{
			if (length > MAX_PATH - 1)
			{
				match_vassert(THIS_FILE, 160, false, "Folder would be too long.");
				success = false;
			}

			full_path[length++] = '\\';
			full_path[length] = 0;
		}
	}

	if (success)
	{
		unsigned int length = wcslen(full_path);

		for (wchar_t *character = full_path; *character && character - full_path < length; character++)
		{
			if (*character == '/')
			{
				*character = '\\';
			}
		}
	}

	/* creates the directories below the folder of the system */
	if (success)
	{
		if (start_at >= MAX_PATH)
		{
			match_vassert(THIS_FILE, 184, false, "Folder would be too long.");
			success = false;
		}

		if (full_path[start_at] == '\\')
		{
			start_at++;
		}

		for (;;)
		{
			wchar_t *separator = wcschr(&full_path[start_at], '\\');

			if (!separator)
			{
				break;
			}

			*separator = 0;
			if (!CreateDirectoryW(full_path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
			{
				match_vassert(THIS_FILE, 206, false, "Failed to create directory hierarchy");
				success = false;
				break;
			}

			*separator = '\\';
			separator++;
			start_at = separator - full_path;
		}
	}

	return success;
}

bool pc_file_system_get_root(e_file_type type, wchar_t *root_path)
{
	bool success = true;
	HRESULT result;

	match_assert(THIS_FILE, 232, ((unsigned)type) < k_file_type_count);

	result = SHGetFolderPathW(NULL, g_file_type_folders[type].csidl, NULL, SHGFP_TYPE_CURRENT, root_path);
	if (FAILED(result))
	{
		match_vassert(THIS_FILE, 238, false, "SHGetFolderPath failed!");
		success = false;
	}

	if (success)
	{
		if (root_path[1] == ':')
		{
			root_path[3] = 0;
		}
		else if (root_path[0] == '\\' && root_path[1] == '\\')
		{
			/* a network share: behind the name of the server and that of the share */
			long separator_index;
			wchar_t *separator = &root_path[2];

			for (separator_index = 0; separator && separator_index < 2; separator_index++)
			{
				separator = wcschr(separator, '\\');
			}

			if (separator)
			{
				separator++;
				*separator = 0;
			}
			else
			{
				success = false;
			}
		}
		else
		{
			success = false;
		}
	}

	match_vassert(THIS_FILE, 269, success, "Invalid path from SHGetFolderPath");

	return success;
}
