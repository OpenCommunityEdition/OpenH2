/* ---------- headers */

#include "player_storage.h"
#include "utility_drive.h"
#include "saved_games/saved_game_files.h"
#include "xbox/saved_games.h"
#include <SDL3/SDL.h>

/* ---------- types */

/* U:\<id>\ must fit the engine's 20-byte directory. Host names stay
   flat so a save cannot redirect a read through a nested directory. */
enum { k_id_length = 12 };
static_assert(sizeof(wchar_t) == 2);
static_assert(sizeof(xbox::XGAME_FIND_DATA::szSaveGameDirectory) == sizeof(s_enumerated_saved_game_file::directory_path));

struct s_save_search
{
	char ids[k_maximum_enumerated_saved_game_files_any_type_per_memory_unit][k_id_length + 1];
	long count;
	long next;
};

static char *player_root;

/* ---------- private code */

static bool valid_id(char const *id)
{
	for (int i = 0; i < k_id_length; i++)
		if (!SDL_isdigit(id[i]) && !(id[i] >= 'A' && id[i] <= 'F'))
			return false;
	return true;
}

static char *save_path(char const *id, char const *extension)
{
	char *name;
	if (!player_root || !valid_id(id) ||
		SDL_asprintf(&name, "%s/%.*s.%s", player_root, k_id_length, id, extension) < 0)
		return NULL;
	return name;
}

static char *profile_path(char const *path)
{
	if (!path || SDL_strncasecmp(path, "u:\\", 3) || SDL_strlen(path + 3) != k_id_length + sizeof("\\profile") - 1 ||
		SDL_strcasecmp(path + 3 + k_id_length, "\\profile"))
		return NULL;
	return save_path(path + 3, "profile");
}

static bool valid_dashboard_name(wchar_t const *name, size_t bytes)
{
	if (bytes < 2 * sizeof(*name) || bytes % sizeof(*name))
		return false;
	size_t end = bytes / sizeof(*name) - 1;
	for (size_t i = 0; i < end; i++)
	{
		if (!name[i] || (name[i] >= 0xDC00 && name[i] <= 0xDFFF))
			return false;
		if (name[i] >= 0xD800 && name[i] <= 0xDBFF)
		{
			i++;
			if (i == end || name[i] < 0xDC00 || name[i] > 0xDFFF)
				return false;
		}
	}
	return !name[end];
}

static SDL_EnumerationResult SDLCALL collect_save(void *context, char const *, char const *name)
{
	s_save_search *search = (s_save_search *)context;
	if (SDL_strlen(name) == k_id_length + sizeof(".name") - 1 &&
		!SDL_strcmp(name + k_id_length, ".name") && valid_id(name))
	{
		SDL_memcpy(search->ids[search->count++], name, k_id_length);
		if (search->count == SDL_arraysize(search->ids))
			return SDL_ENUM_SUCCESS;
	}
	return SDL_ENUM_CONTINUE;
}

static int SDLCALL compare_ids(void const *a, void const *b)
{
	return SDL_memcmp(a, b, k_id_length);
}

/* ---------- public code */

bool player_storage_mount(char const *directory)
{
	if (!directory || !*directory)
		return true;
	if (player_root || !private_directory_valid(directory))
		return SDL_SetError("Expected a private player directory");
	player_root = SDL_strdup(directory);
	return player_root != NULL;
}

void player_storage_unmount(void)
{
	SDL_free(player_root);
	player_root = NULL;
}

FILE *player_profile_open(char const *path)
{
	char *name = profile_path(path);
	FILE *file = name ? private_file_open_read(name) : NULL;
	SDL_free(name);
	return file;
}

bool player_profile_exists(char const *path)
{
	char *name = profile_path(path);
	bool exists = name && private_file_exists(name);
	SDL_free(name);
	return exists;
}

namespace xbox
{
HANDLE XFindFirstSaveGame(char const *root, XGAME_FIND_DATA *data)
{
	if (!player_root || SDL_strcasecmp(root, "u:\\"))
		return INVALID_HANDLE_VALUE;
	s_save_search *search = (s_save_search *)SDL_calloc(1, sizeof(s_save_search));
	if (!search)
		return INVALID_HANDLE_VALUE;
	if (SDL_EnumerateDirectory(player_root, collect_save, search))
	{
		/* Enumeration order supplies the low part of each profile index. */
		SDL_qsort(search->ids, search->count, sizeof(search->ids[0]), compare_ids);
		if (XFindNextSaveGame(search, data))
			return search;
	}
	XFindClose(search);
	return INVALID_HANDLE_VALUE;
}

BOOL XFindNextSaveGame(HANDLE handle, XGAME_FIND_DATA *data)
{
	s_save_search *search = (s_save_search *)handle;
	while (search->next < search->count)
	{
		char const *name = search->ids[search->next++];
		char *path = save_path(name, "name");
		FILE *file = path ? private_file_open_read(path) : NULL;
		SDL_free(path);
		if (!file)
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot open private dashboard name %s.name", name);
			continue;
		}
		/* One bounded, terminated UTF-16LE dashboard name. The worker
		   reads the profile itself only when a caller requests it. */
		size_t bytes = fread(data->szSaveGameName, 1, sizeof(data->szSaveGameName), file);
		bool valid = fgetc(file) == EOF && !ferror(file) && valid_dashboard_name(data->szSaveGameName, bytes);
		if (fclose(file) || !valid)
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Invalid UTF-16 dashboard name %s.name", name);
			continue;
		}
		SDL_snprintf(data->szSaveGameDirectory, sizeof(data->szSaveGameDirectory), "u:\\%s\\", name);
		return true;
	}
	return false;
}

BOOL XFindClose(HANDLE handle)
{
	SDL_free(handle);
	return true;
}
}
