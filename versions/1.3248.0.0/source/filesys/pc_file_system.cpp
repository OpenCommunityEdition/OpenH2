#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "filesys/pc_file_system.h"

#include "cseries/system_headers.h"

#include "text/unicode.h"
#include "memory/static_arrays.h"
#include <string.h>
#include <wchar.h>
#include <stdarg.h>

#define STDMETHODCALLTYPE __stdcall
#define S_OK 0
#define CLSCTX_INPROC_SERVER 1
#define CSIDL_PERSONAL 5
#define CSIDL_LOCAL_APPDATA 28
#define SHGFP_TYPE_CURRENT 0
#define ERROR_ALREADY_EXISTS 183

extern "C"
{
	__declspec(dllimport) HRESULT WINAPI CoInitialize(void *);
	__declspec(dllimport) HRESULT WINAPI CoCreateInstance(GUID const &, IUnknown *, DWORD, REFIID, void **);
	__declspec(dllimport) void WINAPI CoTaskMemFree(void *);
	__declspec(dllimport) void WINAPI CoUninitialize(void);
	__declspec(dllimport) HRESULT WINAPI SHGetFolderPathW(HWND, int, HANDLE, DWORD, wchar_t *);
	__declspec(dllimport) BOOL WINAPI PathAppendW(wchar_t *, wchar_t const *);
	__declspec(dllimport) BOOL WINAPI CreateDirectoryW(wchar_t const *, _SECURITY_ATTRIBUTES *);
}

void *shell_get_game_engine(void);

// The MCC engine supplies a path through its vtable at offset 0x178.
struct s_file_game_engine
{
	struct s_vtable
	{
		void *unknown[0x178 / sizeof(void *)];
		bool (*get_path)(s_file_game_engine *, long, wchar_t *, long);
	} *vtable;

	bool get_path(long directory, wchar_t *path, long count)
	{
		return vtable->get_path(this, directory, path, count);
	}
};

// Inferred shared formatting helper.
struct c_string_builder
{
	char text[256];

	char const *get_string() const
	{
		return text;
	}

	c_string_builder(char const *format, ...)
	{
		text[0] = 0;
		va_list arguments;
		va_start(arguments, format);
		cvsnzprintf(text, sizeof(text), format, arguments);
		va_end(arguments);
	}
};

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\filesys\\pc_file_system.cpp"

/* ---------- known folders */

/* Subset of the Windows known folder interfaces used by the engine. */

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
	{ FOLDERID_LocalAppData, CSIDL_LOCAL_APPDATA, L"Microsoft\\MCCH2\\Saved Games" },
	{ FOLDERID_LocalAppData, CSIDL_LOCAL_APPDATA, L"Microsoft\\MCCH2\\Maps" },
	{ FOLDERID_LocalAppData, CSIDL_LOCAL_APPDATA, L"Microsoft\\MCCH2\\Secondary" },
	{ FOLDERID_SavedGames, CSIDL_PERSONAL, L"MCCH2" },
	{ FOLDERID_UsersFiles, CSIDL_PERSONAL, L"My Games\\MCCH2\\Maps" },
	{ FOLDERID_UsersFiles, CSIDL_PERSONAL, L"My Games\\MCCH2" },
	{ FOLDERID_UsersFiles, CSIDL_PERSONAL, L"My Games\\MCCH2\\Screenshots" },
	{ FOLDERID_UsersFiles, CSIDL_PERSONAL, L"My Games\\MCCH2\\Maps\\Data Files" }
};

template<typename t_type>
static t_type const &minimum(t_type const &left, t_type const &right)
{
	return left > right ? right : left;
}

template<long maximum_count>
static void copy_path(wchar_t *destination, long count, c_static_wchar_string<maximum_count> const &source)
{
	ustrnzcpy(destination, source, minimum<long>(count, maximum_count));
}

/* ---------- code */

bool pc_file_system_get_path(e_file_type type, wchar_t const *file_name, wchar_t *full_path, bool append_separator)
{
	bool success = true;
	HRESULT result;
	long start_at = NONE;

	match_assert(THIS_FILE, 77, VALID_INDEX(type, k_file_type_count));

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

		if (!shell_get_game_engine())
		{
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

			if (!success)
			{
				success = true;
				result = SHGetFolderPathW(NULL, g_file_type_folders[type].csidl, NULL, SHGFP_TYPE_CURRENT, full_path);
				if (FAILED(result))
				{
					error(_error_silent, "SHGetFolderPathW returned %08X, cs_idl %d", result, g_file_type_folders[type].csidl);
					match_vassert(THIS_FILE, 131, false, "SHGetFolderPath failed!");
					success = false;
				}
			}

			if (success)
			{
				start_at = (long)wcslen(full_path);
				if (!PathAppendW(full_path, g_file_type_folders[type].folder))
				{
					match_vassert(THIS_FILE, 143, false, "Folder would be too long.");
					success = false;
				}
			}
		}
		else
		{
			c_static_wchar_string<MAX_PATH> base_path;
			long directory = NONE;
			switch (type)
			{
			case _file_type_saved_games:
			case _file_type_secondary:
				directory = 2;
				break;
			case _file_type_documents:
				directory = 1;
				break;
			case _file_type_local_maps:
			case _file_type_maps:
			case _file_type_my_games:
			case _file_type_screenshots:
			case _file_type_map_data_files:
				match_vassert(THIS_FILE, 173, false, c_string_builder("Unexpected e_file_system_data_type(%d)", type).get_string());
				break;
			default:
				match_unreachable(THIS_FILE, 177);
			}
			if (directory != NONE &&
				((s_file_game_engine *)shell_get_game_engine())->get_path(directory, const_cast<wchar_t *>(base_path.get_string()), MAX_PATH))
			{
				copy_path(full_path, MAX_PATH, base_path);
				success = true;
				start_at = (long)wcslen(full_path);
			}
			else
			{
				success = false;
			}
		}
	}

	if (success && file_name)
	{
		if (!PathAppendW(full_path, file_name))
		{
			match_vassert(THIS_FILE, 199, false, "Folder would be too long.");
			success = false;
		}
	}

	if (success && append_separator)
	{
		size_t length = wcslen(full_path);

		if (length != 0 && full_path[length - 1] != '\\')
		{
			if (length > MAX_PATH - 1)
			{
				match_vassert(THIS_FILE, 213, false, "Folder would be too long.");
				success = false;
			}

			full_path[length++] = '\\';
			full_path[length] = 0;
		}
	}

	if (success)
	{
		size_t length = wcslen(full_path);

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
		if ((unsigned long)start_at > MAX_PATH - 1)
		{
			match_vassert(THIS_FILE, 237, false, "Folder would be too long.");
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
				match_vassert(THIS_FILE, 259, false, "Failed to create directory hierarchy");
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

	match_assert(THIS_FILE, 385, ((unsigned)type) < k_file_type_count);

	result = SHGetFolderPathW(NULL, g_file_type_folders[type].csidl, NULL, SHGFP_TYPE_CURRENT, root_path);
	if (FAILED(result))
	{
		match_vassert(THIS_FILE, 396, false, "SHGetFolderPath failed!");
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

	match_vassert(THIS_FILE, 428, success, "Invalid path from SHGetFolderPath");

	return success;
}
