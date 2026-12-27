#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "filesys/pc_file_system.h"
#include "saved_games/saved_game_windows.h"
#include "filesys/pc_save_game.h"
#include "memory/static_arrays.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

#undef memcpy
#undef memmove
#undef memset

#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define GENERIC_WRITE 0x40000000
#define CREATE_ALWAYS 2
#define OPEN_ALWAYS 4
#define ERROR_FILE_EXISTS 80
#define ERROR_INVALID_PARAMETER 87
#define ERROR_NOT_ENOUGH_MEMORY 8

struct WIN32_FILE_ATTRIBUTE_DATA
{
	DWORD dwFileAttributes;
	FILETIME ftCreationTime;
	FILETIME ftLastAccessTime;
	FILETIME ftLastWriteTime;
	DWORD nFileSizeHigh;
	DWORD nFileSizeLow;
};

extern "C"
{
	__declspec(dllimport) HANDLE WINAPI CreateFileW(wchar_t const *, DWORD, DWORD, _SECURITY_ATTRIBUTES *, DWORD, DWORD, HANDLE);
	__declspec(dllimport) BOOL WINAPI GetFileAttributesExW(wchar_t const *, DWORD, void *);
	__declspec(dllimport) BOOL WINAPI WriteFile(HANDLE, void const *, DWORD, DWORD *, _OVERLAPPED *);
	__declspec(dllimport) BOOL WINAPI DeleteFileW(wchar_t const *);
	__declspec(dllimport) BOOL WINAPI RemoveDirectoryW(wchar_t const *);
	__declspec(dllimport) BOOL WINAPI FindClose(HANDLE);
	__declspec(dllimport) HANDLE WINAPI FindFirstFileW(wchar_t const *, WIN32_FIND_DATAW *);
	__declspec(dllimport) BOOL WINAPI FindNextFileW(HANDLE, WIN32_FIND_DATAW *);
	__declspec(dllimport) BOOL WINAPI SetFileAttributesW(wchar_t const *, DWORD);
	__declspec(dllimport) int iswdigit(unsigned short);
	int swscanf_s(wchar_t const *, wchar_t const *, ...);
}

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\filesys\\pc_save_game.cpp"

/* the names in the assertions are the program's */
enum
{
	save_game_max_name = 128,
	k_max_save_game_fs_slot = 32768,
	k_save_game_node_allocation_count = 16,
	k_save_game_document_string_length = 1024
};

enum e_save_game_node_flags
{
	_save_game_node_valid_bit = 0,
	_save_game_node_corrupt_bit,                     /* its directory has no usable metadata */
	k_save_game_node_flag_count
};

/* ---------- types */

/* The functions of the Xbox for saved games, on a directory with one folder for each saved game (S0000000, S0000001 ...); its name is in a file in that folder.
Except for the locals and the names in the assertions, the names in this file are ours. */

struct s_save_game_metadata
{
	wchar_t name[save_game_max_name];
};

struct s_save_game_node
{
	c_flags_no_init<e_save_game_node_flags, unsigned char, k_save_game_node_flag_count> flags;
	long file_system_slot;
	s_save_game_metadata metadata;
};

struct s_save_game_index
{
	long count;
	long allocated_count;
	s_save_game_node nodes[1];
};

struct s_save_game_find
{
	long next_node_index;
	s_save_game_index *game_index;
};

#pragma pack(push, 1)

/* The header of the files that the Games Explorer of Windows Vista shows: RICH_GAME_MEDIA_HEADER in its SDK. */
struct s_rich_game_media_header
{
	DWORD dwMagicNumber;
	DWORD dwHeaderVersion;
	DWORD dwHeaderSize;
	LARGE_INTEGER liThumbnailOffset;
	DWORD dwThumbnailSize;
	GUID guidGameId;
	WCHAR szGameName[k_save_game_document_string_length];
	WCHAR szSaveName[k_save_game_document_string_length];
	WCHAR szLevelName[k_save_game_document_string_length];
	WCHAR szComments[k_save_game_document_string_length];
};

#pragma pack(pop)

/* ---------- prototypes */

static void save_game_get_file_system_name(long slot, wchar_t *name, long name_size);
static unsigned long save_game_index_new(s_save_game_index **game_index);
static unsigned long save_game_index_build(s_save_game_index **game_index);
static size_t save_game_index_get_size(unsigned long node_count);
static long save_game_get_slot_from_file_system_name(wchar_t const *name);
static bool save_game_file_system_name_is_valid(wchar_t const *name);
static unsigned long save_game_index_grow(s_save_game_index **game_index, long node_count);
static unsigned long save_game_index_add(s_save_game_index *game_index, wchar_t const *save_game_name, s_save_game_node **out_node);
static s_save_game_node *save_game_index_find(s_save_game_index *game_index, wchar_t const *save_game_name);
static void save_game_delete_directory_contents(wchar_t const *path);

/* ---------- globals */

static wchar_t const *g_save_game_metadata_file_name = L"savemeta.bin";

/* ---------- private code */

static bool append_path(wchar_t *path, wchar_t const *component)
{
	size_t length = wcslen(path);
	if (length + 1 >= MAX_PATH)
	{
		return false;
	}

	if (path[length - 1] != L'\\' && path[length - 1] != L'/')
	{
		path[length] = L'\\';
		path[length + 1] = 0;
	}

	return wcscat_s(path, MAX_PATH, component) == 0;
}


/* the part behind a colon, as the file that the Games Explorer shows */
void save_game_get_document_name(wchar_t const *save_game_name, wchar_t *document_name)
{
	wchar_t const *short_name = wcschr(save_game_name, ':');

	if (short_name)
	{
		short_name++;
		if (*short_name == ' ')
		{
			short_name++;
		}

		swprintf_s(document_name, MAX_PATH, L"%s.Halo2", short_name);
	}
	else
	{
		wcscpy_s(document_name, MAX_PATH, save_game_name);
	}
}

bool save_game_get_document_path(wchar_t const *save_game_name, wchar_t *out_path)
{
	wchar_t save_file_name[MAX_PATH];

	save_game_get_document_name(save_game_name, save_file_name);
	if (pc_file_system_get_path(_file_type_documents, save_file_name, out_path, false))
	{
		return true;
	}

	return false;
}

bool save_game_document_create(wchar_t const *save_game_name)
{
	wchar_t out_path[MAX_PATH] = { 0 };

	if (save_game_get_document_path(save_game_name, out_path))
	{
		HANDLE file = CreateFileW(out_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

		if (file != INVALID_HANDLE_VALUE)
		{
			DWORD dwWritten;
			s_rich_game_media_header savedHeader;
			DWORD thumbnail_size;

			memset(&savedHeader, 0, sizeof(savedHeader));
			savedHeader.dwMagicNumber = 'HMGR';
			savedHeader.dwHeaderVersion = 1;
			savedHeader.dwHeaderSize = sizeof(savedHeader);
			thumbnail_size = 0;
			savedHeader.liThumbnailOffset.QuadPart = 0;
			savedHeader.dwThumbnailSize = thumbnail_size;
			savedHeader.guidGameId.Data1 = 0x8236d2e9;
			savedHeader.guidGameId.Data2 = 0x2528;
			savedHeader.guidGameId.Data3 = 0x4c5c;
			savedHeader.guidGameId.Data4[0] = 0xab;
			savedHeader.guidGameId.Data4[1] = 0xa3;
			savedHeader.guidGameId.Data4[2] = 0xe0;
			savedHeader.guidGameId.Data4[3] = 0xb8;
			savedHeader.guidGameId.Data4[4] = 0xb6;
			savedHeader.guidGameId.Data4[5] = 0x57;
			savedHeader.guidGameId.Data4[6] = 0xa2;
			savedHeader.guidGameId.Data4[7] = 0x97;
			wcscpy_s(savedHeader.szGameName, NUMBEROF(savedHeader.szGameName), L"Halo 2");
			wcscpy_s(savedHeader.szSaveName, NUMBEROF(savedHeader.szSaveName), save_game_name);
			wcscpy_s(savedHeader.szLevelName, NUMBEROF(savedHeader.szLevelName), L"");
			wcscpy_s(savedHeader.szComments, NUMBEROF(savedHeader.szComments), L"");

			WriteFile(file, &savedHeader, sizeof(savedHeader), &dwWritten, NULL);
			CloseHandle(file);

			return true;
		}
	}

	return false;
}

bool save_game_document_delete(wchar_t const *save_game_name)
{
	wchar_t out_path[MAX_PATH] = { 0 };

	if (save_game_get_document_path(save_game_name, out_path))
	{
		DeleteFileW(out_path);
	}

	return true;
}

/* ---------- public code */

unsigned long XCreateSaveGame(char const *root_path_name, wchar_t const *save_game_name, unsigned long creation_disposition, unsigned long create_flags, wchar_t *path_buffer, unsigned int path_buffer_size)
{
	unsigned long result = ERROR_SUCCESS;
	s_save_game_node *match_node = NULL;
	s_save_game_index *game_index = NULL;

	if (wcslen(save_game_name) >= save_game_max_name)
	{
		match_vassert(THIS_FILE, 729, false, "Save game name is too long.");
		result = ERROR_INVALID_PARAMETER;
	}
	else if (path_buffer_size < MAX_PATH)
	{
		match_vassert(THIS_FILE, 734, false, "Output path is too short.");
		result = ERROR_INVALID_PARAMETER;
	}
	else
	{
		result = save_game_index_new(&game_index);
		match_vassert(THIS_FILE, 743, result == ERROR_SUCCESS, "Failed to generate save game index!");
		if (result == ERROR_SUCCESS)
		{
			match_node = save_game_index_find(game_index, save_game_name);
			if (!match_node)
			{
				result = ERROR_FILE_NOT_FOUND;
			}

			switch (creation_disposition)
			{
			case CREATE_NEW:
				if (result == ERROR_SUCCESS)
				{
					result = ERROR_FILE_EXISTS;
				}
				else if (result == ERROR_FILE_NOT_FOUND)
				{
					result = save_game_index_add(game_index, save_game_name, &match_node);
					save_game_document_create(save_game_name);
				}
				break;
			case OPEN_EXISTING:
				break;
			case OPEN_ALWAYS:
				if (result == ERROR_FILE_NOT_FOUND)
				{
					result = save_game_index_add(game_index, save_game_name, &match_node);
				}
				break;
			default:
				match_unreachable(THIS_FILE, 778);
			}
		}
	}

	if (result == ERROR_SUCCESS)
	{
		wchar_t file_name[MAX_PATH];

		save_game_get_file_system_name(match_node->file_system_slot, file_name, NUMBEROF(file_name));
		if (!pc_file_system_get_path(_file_type_saved_games, file_name, path_buffer, true))
		{
			result = ERROR_INVALID_PARAMETER;
		}
	}

	match_free(THIS_FILE, 799, game_index);

	return result;
}

static void save_game_get_file_system_name(long slot, wchar_t *name, long name_size)
{
	match_assert(THIS_FILE, 92, slot >= 0 && slot < k_max_save_game_fs_slot);

	swprintf_s(name, name_size, L"S%07d", slot);
}

static unsigned long save_game_index_new(s_save_game_index **game_index)
{
	return save_game_index_build(game_index);
}

static unsigned long save_game_index_build(s_save_game_index **game_index)
{
	unsigned long result = ERROR_SUCCESS;
	wchar_t root_path[MAX_PATH];
	wchar_t file_path[MAX_PATH];
	HANDLE find_handle;
	WIN32_FIND_DATAW find_data;
	s_save_game_index *working_header;

	working_header = (s_save_game_index *)match_malloc(THIS_FILE, 224, save_game_index_get_size(k_save_game_node_allocation_count));
	if (!working_header)
	{
		match_vassert(THIS_FILE, 228, false, "Out of memory building save game index");
		result = ERROR_NOT_ENOUGH_MEMORY;
	}

	if (result == ERROR_SUCCESS)
	{
		memset(working_header, 0, save_game_index_get_size(k_save_game_node_allocation_count));
		working_header->allocated_count = k_save_game_node_allocation_count;

		if (!pc_file_system_get_path(_file_type_saved_games, NULL, root_path, true))
		{
			match_vassert(THIS_FILE, 239, false, "Could not determine save game path");
			result = ERROR_INVALID_PARAMETER;
		}
	}

	if (result == ERROR_SUCCESS)
	{
		wcscpy_s(file_path, NUMBEROF(file_path), root_path);
		if (!append_path(file_path, L"*.*"))
		{
			match_vassert(THIS_FILE, 249, false, "Save game path too long.");
			result = ERROR_INVALID_PARAMETER;
		}
	}

	if (result == ERROR_SUCCESS)
	{
		find_handle = FindFirstFileW(file_path, &find_data);
		if (find_handle != INVALID_HANDLE_VALUE)
		{
			do
			{
				if (TEST_MASK(find_data.dwFileAttributes, FILE_ATTRIBUTE_DIRECTORY) && save_game_file_system_name_is_valid(find_data.cFileName))
				{
					bool metadata_valid = false;

					wcscpy_s(file_path, NUMBEROF(file_path), root_path);
					if (!append_path(file_path, find_data.cFileName) || !append_path(file_path, g_save_game_metadata_file_name))
					{
						match_vassert(THIS_FILE, 273, false, "Path too long looking for save game metadata -- save ignored.");
					}
					else
					{
						HANDLE file = CreateFileW(file_path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);

						if (file != INVALID_HANDLE_VALUE)
						{
							WIN32_FILE_ATTRIBUTE_DATA attributes;
							GetFileAttributesExW(file_path, 0, &attributes);
							if (attributes.nFileSizeLow != sizeof(s_save_game_metadata))
							{
								match_vassert(THIS_FILE, 285, false, "Save game metadata size mismatch; corrupt and ignored.");
							}
							else
							{
								s_save_game_metadata metadata;
								DWORD bytes_read;

								if (!ReadFile(file, &metadata, sizeof(metadata), &bytes_read, NULL) || bytes_read != sizeof(metadata))
								{
									match_vassert(THIS_FILE, 295, false, "Failed to read save game metadata -- save ignored.");
								}
								else
								{
									result = save_game_index_grow(&working_header, working_header->count + 1);
									if (result != ERROR_SUCCESS)
									{
										break;
									}

									working_header->nodes[working_header->count].metadata = metadata;
									working_header->nodes[working_header->count].file_system_slot = save_game_get_slot_from_file_system_name(find_data.cFileName);
									working_header->nodes[working_header->count].flags.set(_save_game_node_valid_bit, true);
									working_header->count++;
									metadata_valid = true;
								}
							}

							CloseHandle(file);
						}
					}

					if (!metadata_valid)
					{
						result = save_game_index_grow(&working_header, working_header->count + 1);
						if (result != ERROR_SUCCESS)
						{
							break;
						}

						working_header->nodes[working_header->count].file_system_slot = save_game_get_slot_from_file_system_name(find_data.cFileName);
						working_header->nodes[working_header->count].flags.set(_save_game_node_valid_bit, true);
						working_header->nodes[working_header->count].flags.set(_save_game_node_corrupt_bit, true);
						working_header->count++;
					}
				}
			}
			while (FindNextFileW(find_handle, &find_data));

			FindClose(find_handle);
		}
	}

	if (result != ERROR_SUCCESS)
	{
		match_free(THIS_FILE, 348, working_header);
		working_header = NULL;
	}

	*game_index = working_header;

	return result;
}

static size_t save_game_index_get_size(unsigned long node_count)
{
	return sizeof(s_save_game_index) + (node_count > 1 ? (node_count - 1) * sizeof(s_save_game_node) : 0);
}

static long save_game_get_slot_from_file_system_name(wchar_t const *name)
{
	long slot;

	if (*name != 'S')
	{
		return NONE;
	}

	slot = 0;
	name++;
	if (swscanf_s(name, L"%d", &slot) != 1)
	{
		return NONE;
	}

	match_assert(THIS_FILE, 116, slot >= 0 && slot < k_max_save_game_fs_slot);

	return slot;
}

static bool save_game_file_system_name_is_valid(wchar_t const *name)
{
	bool valid = wcslen(name) == 8;

	valid = valid && name[0] == 'S';
	for (long character_index = 1; valid && character_index < 8; character_index++)
	{
		valid = valid && iswdigit(name[character_index]);
	}

	return valid;
}

static unsigned long save_game_index_grow(s_save_game_index **game_index, long node_count)
{
	unsigned long result = ERROR_SUCCESS;
	s_save_game_index *old_index = *game_index;

	node_count++;
	if (node_count > old_index->allocated_count)
	{
		s_save_game_index *new_index;
		long old_allocation_size = save_game_index_get_size(old_index->allocated_count);
		long new_allocation_size;

		node_count = (node_count + k_save_game_node_allocation_count - 1) & ~(k_save_game_node_allocation_count - 1);
		new_allocation_size = save_game_index_get_size(node_count);
		match_assert(THIS_FILE, 186, new_allocation_size > old_allocation_size);

		new_index = (s_save_game_index *)match_malloc(THIS_FILE, 188, new_allocation_size);
		if (!new_index)
		{
			match_vassert(THIS_FILE, 192, false, "Out of memory building save game index.");
			result = ERROR_NOT_ENOUGH_MEMORY;
		}
		else
		{
			memcpy(new_index, old_index, old_allocation_size);
			memset((byte *)new_index + old_allocation_size, 0, new_allocation_size - old_allocation_size);
			match_free(THIS_FILE, 200, old_index);
			*game_index = new_index;
			new_index->allocated_count = node_count;
		}
	}

	return result;
}

static unsigned long save_game_index_add(s_save_game_index *game_index, wchar_t const *save_game_name, s_save_game_node **out_node)
{
	s_save_game_node *new_node = NULL;
	unsigned long result = ERROR_SUCCESS;
	long slot = NONE;
	long i;
	long j;
	byte bitmask[k_max_save_game_fs_slot / 8];

	/* the first number that no folder has */
	memset(bitmask, 0, sizeof(bitmask));
	for (i = 0; i < game_index->count; i++)
	{
		s_save_game_node *local_node = &game_index->nodes[i];

		if (local_node->flags.test(_save_game_node_valid_bit))
		{
			match_assert(THIS_FILE, 398, local_node->file_system_slot >= 0 && local_node->file_system_slot <= k_max_save_game_fs_slot);
			bitmask[local_node->file_system_slot / 8] |= 1 << (local_node->file_system_slot % 8);
		}
	}

	for (i = 0; i < sizeof(bitmask); i++)
	{
		if (bitmask[i] != 0xFF)
		{
			for (j = 0; j < 8; j++)
			{
				if (bitmask[i] & (1 << j))
				{
					continue;
				}

				break;
			}

			match_assert(THIS_FILE, 417, j < 8);
			slot = i * 8 + j;
			break;
		}
	}

	if (slot == NONE)
	{
		match_vassert(THIS_FILE, 425, false, "No more save game slots.");
		new_node = NULL;
	}
	else
	{
		wchar_t file_name[MAX_PATH];
		wchar_t file_path[MAX_PATH];

		match_assert(THIS_FILE, 430, wcslen(save_game_name) < save_game_max_name);
		wcscpy_s(game_index->nodes[game_index->count].metadata.name, save_game_name);
		game_index->nodes[game_index->count].file_system_slot = slot;
		game_index->nodes[game_index->count].flags.set(_save_game_node_valid_bit, true);

		save_game_get_file_system_name(slot, file_name, NUMBEROF(file_name));
		if (pc_file_system_get_path(_file_type_saved_games, file_name, file_path, true))
		{
			if (!append_path(file_path, g_save_game_metadata_file_name))
			{
				match_vassert(THIS_FILE, 447, false, "Save game name too long.");
			}
			else
			{
				HANDLE file = CreateFileW(file_path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_FLAG_SEQUENTIAL_SCAN, NULL);

				if (file == INVALID_HANDLE_VALUE)
				{
					match_vassert(THIS_FILE, 456, false, "Could not create metadata.bin");
				}
				else
				{
					DWORD bytes_written;

					if (!WriteFile(file, &game_index->nodes[game_index->count].metadata, sizeof(s_save_game_metadata), &bytes_written, NULL))
					{
						match_vassert(THIS_FILE, 468, false, "Could not write metadata.bin");
					}
					else
					{
						new_node = &game_index->nodes[game_index->count];
					}

					CloseHandle(file);
					if (!new_node)
					{
						DeleteFileW(file_path);
					}
				}
			}
		}

		if (new_node)
		{
			game_index->count++;
		}
		else
		{
			memset(&game_index->nodes[game_index->count], 0, sizeof(s_save_game_node));
		}
	}

	*out_node = new_node;

	return result;
}

static s_save_game_node *save_game_index_find(s_save_game_index *game_index, wchar_t const *save_game_name)
{
	long node_index;
	s_save_game_node *result = NULL;

	for (node_index = 0; node_index < game_index->count; node_index++)
	{
		s_save_game_node *node = &game_index->nodes[node_index];

		if (node->flags.test(_save_game_node_valid_bit) && !node->flags.test(_save_game_node_corrupt_bit) && wcscmp(node->metadata.name, save_game_name) == 0)
		{
			result = node;
			break;
		}
	}

	return result;
}

HANDLE XFindFirstSaveGame(char const *root_path_name, XGAME_FIND_DATA *find_game_data)
{
	s_save_game_find *find = (s_save_game_find *)match_malloc(THIS_FILE, 812, sizeof(s_save_game_find));

	if (find)
	{
		if (save_game_index_new(&find->game_index) != ERROR_SUCCESS)
		{
			match_free(THIS_FILE, 817, find);
			find = NULL;
		}
		else
		{
			find->next_node_index = 0;
			if (!XFindNextSaveGame(find, find_game_data))
			{
				match_free(THIS_FILE, 825, find->game_index);
				match_free(THIS_FILE, 826, find);
				find = NULL;
			}
		}
	}

	return find ? find : INVALID_HANDLE_VALUE;
}

BOOL XFindNextSaveGame(HANDLE find_game, XGAME_FIND_DATA *find_game_data)
{
	BOOL result = FALSE;
	s_save_game_find *find = (s_save_game_find *)find_game;

	while (find->next_node_index < find->game_index->count)
	{
		s_save_game_node *node = &find->game_index->nodes[find->next_node_index];

		if (node->flags.test(_save_game_node_valid_bit) && !node->flags.test(_save_game_node_corrupt_bit))
		{
			wchar_t file_name[MAX_PATH];

			wcscpy_s(find_game_data->szSaveGameName, node->metadata.name);
			save_game_get_file_system_name(node->file_system_slot, file_name, NUMBEROF(file_name));
			if (!pc_file_system_get_path(_file_type_saved_games, file_name, find_game_data->szSaveGameDirectory, true))
			{
				result = FALSE;
			}
			else
			{
				wchar_t directory_path[MAX_PATH];
				size_t directory_path_length;
				HANDLE find_handle;

				wcscpy_s(directory_path, find_game_data->szSaveGameDirectory);
				directory_path_length = wcslen(directory_path);
				if (directory_path_length == 0)
				{
					match_vassert(THIS_FILE, 874, false, "Empty dir path in XFindNextSaveGame?");
				}
				else
				{
					directory_path_length--;
					if (directory_path[directory_path_length] == '\\')
					{
						directory_path[directory_path_length] = 0;
					}
				}

				find_handle = FindFirstFileW(directory_path, &find_game_data->wfd);
				if (find_handle == INVALID_HANDLE_VALUE)
				{
					result = FALSE;
				}
				else
				{
					FindClose(find_handle);
					result = TRUE;
				}
			}

			find->next_node_index++;
			break;
		}

		find->next_node_index++;
	}

	if (!result)
	{
		memset(find_game_data, 0, sizeof(XGAME_FIND_DATA));
	}

	return result;
}

BOOL XFindClose(HANDLE find_game)
{
	s_save_game_find *find = (s_save_game_find *)find_game;

	if (find_game && find_game != INVALID_HANDLE_VALUE)
	{
		match_free(THIS_FILE, 920, find->game_index);
		match_free(THIS_FILE, 921, find);
	}

	return TRUE;
}

unsigned long XDeleteSaveGame(char const *root_path_name, wchar_t const *save_game_name)
{
	unsigned long result = ERROR_SUCCESS;
	s_save_game_node *node = NULL;
	s_save_game_index *game_index = NULL;
	wchar_t file_name[MAX_PATH];
	wchar_t out_path[MAX_PATH];

	result = save_game_index_new(&game_index);
	if (result == ERROR_SUCCESS)
	{
		node = save_game_index_find(game_index, save_game_name);
		if (!node)
		{
			result = ERROR_FILE_NOT_FOUND;
		}
		else
		{
			save_game_get_file_system_name(node->file_system_slot, file_name, NUMBEROF(file_name));
			if (!pc_file_system_get_path(_file_type_saved_games, file_name, out_path, true))
			{
				result = ERROR_INVALID_PARAMETER;
			}
		}
	}

	if (result == ERROR_SUCCESS)
	{
		long node_index = node - game_index->nodes;

		game_index->count--;
		if (node_index < game_index->count)
		{
			memmove(&game_index->nodes[node_index], &game_index->nodes[node_index + 1], (game_index->count - node_index) * sizeof(s_save_game_node));
		}
	}

	if (result == ERROR_SUCCESS)
	{
		save_game_delete_directory_contents(out_path);
		RemoveDirectoryW(out_path);
	}

	if (result == ERROR_SUCCESS)
	{
		save_game_document_delete(save_game_name);
	}

	return result;
}

static void save_game_delete_directory_contents(wchar_t const *path)
{
	wchar_t file_path[MAX_PATH];

	match_assert(THIS_FILE, 538, wcslen(path) < MAX_PATH);

	wcscpy_s(file_path, NUMBEROF(file_path), path);
	if (!append_path(file_path, L"*.*"))
	{
		match_vassert(THIS_FILE, 543, false, "Path overflow deleting save game");
	}
	else
	{
		HANDLE find_handle;
		WIN32_FIND_DATAW find_data;

		find_handle = FindFirstFileW(file_path, &find_data);
		if (find_handle != INVALID_HANDLE_VALUE)
		{
			do
			{
				wcscpy_s(file_path, NUMBEROF(file_path), path);
				if (!append_path(file_path, find_data.cFileName))
				{
					match_vassert(THIS_FILE, 556, false, "Path overflow deleting save game");
				}
				else if (find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
				{
					if (find_data.cFileName[0] == '.' && (find_data.cFileName[1] == 0 || (find_data.cFileName[1] == '.' && find_data.cFileName[2] == 0)))
					{
						continue;
					}

					save_game_delete_directory_contents(file_path);
					SetFileAttributesW(file_path, FILE_ATTRIBUTE_NORMAL);
					if (!RemoveDirectoryW(file_path))
					{
						match_vassert(THIS_FILE, 575, false, "Failed to remove directory while deleting save game");
					}
				}
				else
				{
					SetFileAttributesW(file_path, FILE_ATTRIBUTE_NORMAL);
					if (!DeleteFileW(file_path))
					{
						match_vassert(THIS_FILE, 584, false, "Failed to remove file while deleting save game");
					}
				}
			}
			while (FindNextFileW(find_handle, &find_data));

			FindClose(find_handle);
		}
	}
}
