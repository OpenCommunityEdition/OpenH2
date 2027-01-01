/* ---------- headers */

#include "player_storage.h"
#include "dvd.h"
#include "utility_drive.h"
#include "saved_games/saved_game_files.h"
#include "text/unicode.h"
#include "xbox/saved_games.h"
#include "xbox/saved_game_io.h"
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
	bool incomplete;
};

#ifndef OPENH2_VERIFY_SEP27
/* Keep the verified originals open from the first copy through removal. */
struct s_stored_save
{
	char *dashboard;
	char *record;
	char *companion;
	FILE *entry;
	FILE *input;
	FILE *extra;
};

static s_stored_save original_save;
#endif

/* One creation or rename owns the unpublished slot on the mounted drive. */
struct s_new_save
{
	xbox::XGAME_FIND_DATA save;
	char *path;
	FILE *file;
#ifndef OPENH2_VERIFY_SEP27
	char const *variant;
	char *image;
	char *auxilary;
	FILE *checkpoint;
#endif
};

#ifndef OPENH2_VERIFY_SEP27
/* Only one campaign writer may own the mounted player drive between
   worker callbacks. Keep the previous file locked until publication. */
struct s_campaign_write
{
	char *path;
	char *temporary;
	FILE *file;
	FILE *previous;
};

static s_campaign_write campaign;
#endif

static s_new_save new_save;
static char *player_root;
static FILE *player_lock;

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

bool is_player_profile_path(char const *path)
{
	return path && !SDL_strncasecmp(path, "u:\\", 3) && SDL_strlen(path + 3) == k_id_length + sizeof("\\profile") - 1 &&
		!SDL_strcasecmp(path + 3 + k_id_length, "\\profile") && valid_id(path + 3);
}

static char *profile_path(char const *path)
{
	return is_player_profile_path(path) ? save_path(path + 3, "profile") : NULL;
}

#ifndef OPENH2_VERIFY_SEP27
static bool save_file_missing(char const *id, char const *leaf)
{
	char *path = save_path(id, leaf);
	bool missing = path && private_file_missing(path);
	SDL_free(path);
	return missing;
}

/* TU probes each file type by name. Only use the engine's canonical
   leaf on disk, even for a case-insensitive match on the player drive. */
static char const *player_file_leaf(char const *path)
{
	if (!path || SDL_strncasecmp(path, "u:\\", 3) || SDL_strlen(path + 3) <= k_id_length ||
		path[3 + k_id_length] != '\\' || !valid_id(path + 3))
		return NULL;
	return path + 3 + k_id_length + 1;
}

static char const *variant_file_name(char const *path)
{
	char const *leaf = player_file_leaf(path);
	if (!leaf)
		return NULL;
	for (long i = k_first_game_variant_saved_game_file_type; i <= k_last_game_variant_saved_game_file_type; i++)
	{
		char const *name = saved_game_file_get_file_name((e_saved_game_file_type)i);
		if (!SDL_strcasecmp(leaf, name))
			return name;
	}
	return NULL;
}

bool is_player_playlist_path(char const *path)
{
	char const *leaf = player_file_leaf(path);
	return leaf && !SDL_strcasecmp(leaf, saved_game_file_get_file_name(_saved_game_file_type_playlist));
}

static char *player_game_file_path(char const *path)
{
	char const *leaf = is_player_playlist_path(path) ? saved_game_file_get_file_name(_saved_game_file_type_playlist) :
		variant_file_name(path);
	return leaf ? save_path(path + 3, leaf) : NULL;
}
#endif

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

/* Read one bounded, terminated UTF-16LE name from the opened entry. */
static bool read_dashboard_name(FILE *file, xbox::XGAME_FIND_DATA *data)
{
	size_t bytes = fread(data->szSaveGameName, 1, sizeof(data->szSaveGameName), file);
	return fgetc(file) == EOF && !ferror(file) && valid_dashboard_name(data->szSaveGameName, bytes);
}

static bool read_dashboard_name(char const *id, xbox::XGAME_FIND_DATA *data)
{
	char *path = save_path(id, "name");
	FILE *file = path ? private_file_open_read(path) : NULL;
	SDL_free(path);
	if (!file)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot open private dashboard name %.*s.name", k_id_length, id);
		return false;
	}
	bool valid = read_dashboard_name(file, data);
	if (fclose(file) || !valid)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Invalid UTF-16 dashboard name %.*s.name", k_id_length, id);
		return false;
	}
	return true;
}

static SDL_EnumerationResult SDLCALL collect_save(void *context, char const *, char const *name)
{
	s_save_search *search = (s_save_search *)context;
	if (SDL_strlen(name) == k_id_length + sizeof(".name") - 1 &&
		!SDL_strcmp(name + k_id_length, ".name") && valid_id(name))
	{
		if (search->count == SDL_arraysize(search->ids))
		{
			search->incomplete = true;
			return SDL_ENUM_SUCCESS;
		}
		SDL_memcpy(search->ids[search->count++], name, k_id_length);
	}
	return SDL_ENUM_CONTINUE;
}

static int SDLCALL compare_ids(void const *a, void const *b)
{
	return SDL_memcmp(a, b, k_id_length);
}

static s_save_search *find_saves(void)
{
	s_save_search *search = (s_save_search *)SDL_calloc(1, sizeof(s_save_search));
	if (search && !SDL_EnumerateDirectory(player_root, collect_save, search))
	{
		SDL_free(search);
		return NULL;
	}
	return search;
}

static bool lock_player_storage(void)
{
	if (player_lock)
		return true;
	char *name;
	if (!player_root || SDL_asprintf(&name, "%s/player.lock", player_root) < 0)
		return false;
	player_lock = private_file_lock(name);
	SDL_free(name);
	return player_lock != NULL;
}

#ifndef OPENH2_VERIFY_SEP27
static bool valid_variant_image(unsigned char (&image)[4096])
{
	/* The retail executable contains one exact copy of the TU dashboard image. */
	static Uint8 const sha256[32] =
	{
		0x84, 0x89, 0xA8, 0x00, 0xCD, 0x9B, 0x7D, 0x9A, 0x40, 0xEC, 0x0B, 0x06, 0x08, 0xCD, 0xDA, 0x62,
		0xF0, 0x92, 0x11, 0xF8, 0x90, 0x73, 0xD8, 0x83, 0x17, 0xA2, 0xA8, 0x46, 0x1B, 0x9C, 0x87, 0x36
	};
	return dvd_resource_matches(image, sizeof(image), sha256);
}

static void close_save(s_stored_save &save)
{
	if (save.entry)
		fclose(save.entry);
	if (save.input)
		fclose(save.input);
	if (save.extra)
		fclose(save.extra);
	SDL_free(save.dashboard);
	SDL_free(save.record);
	SDL_free(save.companion);
	save = {};
}

static bool open_save_for_delete(s_stored_save &save, char const *path, wchar_t const *name, char const *variant)
{
	save.dashboard = save_path(path + 3, "name");
	save.record = save_path(path + 3, variant ? variant : "profile");
	save.companion = save_path(path + 3, variant ? "SaveImage.xbx" : "auxilary.bin");
	save.entry = save.dashboard ? private_file_open_for_delete(save.dashboard) : NULL;
	save.input = save.record ? private_file_open_for_delete(save.record) : NULL;
	bool missing = save.companion && private_file_missing(save.companion);
	if (save.companion && !missing)
		save.extra = private_file_open_for_delete(save.companion);
	if (variant && save.extra)
	{
		unsigned char image[4096];
		if (fread(image, 1, sizeof(image), save.extra) != sizeof(image) || fgetc(save.extra) != EOF ||
			ferror(save.extra) || !valid_variant_image(image))
			return false;
	}

	xbox::XGAME_FIND_DATA dashboard;
	return save.entry && save.input && read_dashboard_name(save.entry, &dashboard) &&
		!ustrncmp(name, dashboard.szSaveGameName, SDL_arraysize(dashboard.szSaveGameName)) &&
		(missing || save.extra);
}

static bool remove_save(s_stored_save &save)
{
	/* Hide the name first. An interruption can leave unlisted files,
	   just as it can before the first save publishes its dashboard name. */
	return private_file_delete(save.dashboard, save.entry) &&
		(!save.extra || private_file_delete(save.companion, save.extra)) &&
		private_file_delete(save.record, save.input);
}
#endif

static void discard_new_save(void)
{
#ifndef OPENH2_VERIFY_SEP27
	if (new_save.image && !SDL_RemovePath(new_save.image))
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot discard unpublished save image: %s", SDL_GetError());
	SDL_free(new_save.image);
	close_save(original_save);
	if (new_save.checkpoint)
		fclose(new_save.checkpoint);
	if (new_save.auxilary && !SDL_RemovePath(new_save.auxilary))
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot discard unpublished campaign: %s", SDL_GetError());
	SDL_free(new_save.auxilary);
#endif
	if (new_save.file)
		fclose(new_save.file);
	if (new_save.path && !SDL_RemovePath(new_save.path))
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot discard unpublished save: %s", SDL_GetError());
	SDL_free(new_save.path);
	new_save = {};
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
	discard_new_save();
	if (player_lock)
		fclose(player_lock);
	player_lock = NULL;
	SDL_free(player_root);
	player_root = NULL;
}

bool player_save_create(char const *path)
{
	c_dvd_lock lock;
#ifndef OPENH2_VERIFY_SEP27
	char const *variant = variant_file_name(path);
	char *name = variant ? save_path(path + 3, variant) : profile_path(path);
#else
	char *name = profile_path(path);
#endif
	if (!name)
		return false;
	if (!new_save.path && !SDL_strncmp(path + 3, new_save.save.szSaveGameDirectory + 3, k_id_length))
	{
		new_save.file = private_file_create(name);
		if (new_save.file)
		{
			new_save.path = name;
#ifndef OPENH2_VERIFY_SEP27
			new_save.variant = variant;
#endif
			return true;
		}
	}
	SDL_free(name);
	return false;
}

static e_player_save_result replace_saved_game(char const *id, char const *name, void const *data, size_t size,
	bool (*verify)(FILE *, void const *, wchar_t const *))
{
	/* Windows needs the destination closed for replacement. Keep
	   the writer lock across validation, close and rename. */
	FILE *previous = private_file_open_read(name);
	if (!previous)
		return _player_save_unavailable;
	xbox::XGAME_FIND_DATA save;
	bool found = read_dashboard_name(id, &save);
	bool valid = found && verify(previous, data, save.szSaveGameName);
	if (fclose(previous) || !found)
		return _player_save_unavailable;
	if (!valid)
		return _player_save_damaged;
	return private_file_publish(name, data, size, true) ? _player_save_written : _player_save_write_failed;
}

static e_player_save_result publish_saved_game(char const *id, char const *leaf, void const *data, size_t size,
	bool (*verify)(FILE *file, void const *data, wchar_t const *dashboard))
{
	/* The worker holds the DVD lock for the whole callback. Publish the
	   dashboard entry last so enumeration cannot see a partial save. */
	if (!lock_player_storage())
		return _player_save_unavailable;
	char *name = save_path(id, leaf);
	if (!name)
		return _player_save_unavailable;
	e_player_save_result result;
	if (new_save.file && !SDL_strcmp(name, new_save.path))
	{
		FILE *file = new_save.file;
		new_save.file = NULL;
		bool written = fwrite(data, 1, size, file) == size && utility_file_flush(file);
#ifndef OPENH2_VERIFY_SEP27
		if (new_save.variant)
			written = written && new_save.image && verify(NULL, data, new_save.save.szSaveGameName);
		else if (new_save.checkpoint)
		{
			bool flushed = utility_file_flush(new_save.checkpoint);
			if (fclose(new_save.checkpoint) || !flushed)
				written = false;
			new_save.checkpoint = NULL;
		}
		else
		{
			/* A new profile must never inherit a previous campaign. */
			written = written && save_file_missing(id, "auxilary.bin");
		}
#endif
		char *dashboard = save_path(id, "name");
		wchar_t const *display = new_save.save.szSaveGameName;
		result = _player_save_write_failed;
		if (!fclose(file) && written && dashboard &&
			private_file_publish(dashboard, display, (ustrlen(display) + 1) * sizeof(*display), false))
		{
#ifndef OPENH2_VERIFY_SEP27
			SDL_free(new_save.image);
			SDL_free(new_save.auxilary);
#endif
			SDL_free(new_save.path);
			new_save = {};
			result = _player_save_written;
		}
		SDL_free(dashboard);
	}
	else
		result = replace_saved_game(id, name, data, size, verify);
	SDL_free(name);
	return result;
}

e_player_save_result player_profile_publish(char const *path, void const *data, size_t size,
	bool (*verify)(FILE *, void const *, wchar_t const *))
{
	if (!is_player_profile_path(path))
		return _player_save_unavailable;
	return publish_saved_game(path + 3, "profile", data, size, verify);
}

#ifndef OPENH2_VERIFY_SEP27
static bool pending_save_matches(char const *variant)
{
	return !SDL_strcmp(variant ? variant : "profile", new_save.variant ? new_save.variant : "profile");
}

bool player_save_delete(char const *path, wchar_t const *name, bool (*verify)(FILE *, wchar_t const *, FILE *, char const *))
{
	c_dvd_lock lock;
	char const *variant = variant_file_name(path);
	if ((!variant && !is_player_profile_path(path)) || campaign.file || !lock_player_storage())
		return false;

	/* A failed first save owns only its unpublished slot. */
	if (new_save.path)
	{
		if (!pending_save_matches(variant) ||
			SDL_strncmp(path + 3, new_save.save.szSaveGameDirectory + 3, k_id_length) ||
			ustricmp(name, new_save.save.szSaveGameName))
			return false;
		discard_new_save();
		return true;
	}

	s_stored_save save = {};
	bool deleted = open_save_for_delete(save, path, name, variant) &&
		verify(save.input, name, save.extra, variant) && remove_save(save);
	close_save(save);
	return deleted;
}

bool player_save_begin_rename(char const *path, wchar_t const *name, unsigned long size,
	xbox::HANDLE *source, xbox::HANDLE *destination, bool (*verify)(FILE *, wchar_t const *, FILE *, char const *))
{
	/* The TU worker holds the drive lock during each callback. Keep the
	   files exclusive across retries, including an empty reservation. */
	char const *variant = variant_file_name(path);
	if ((!variant && !is_player_profile_path(path)) || !new_save.file || !pending_save_matches(variant) ||
		original_save.entry || campaign.file || !open_save_for_delete(original_save, path, name, variant) ||
		!verify(original_save.input, name, original_save.extra, variant))
		return false;
	/* TU has already written the replacement image. Only profiles copy campaign data. */
	if (variant || !original_save.extra)
		return true;

	char *copy = save_path(new_save.save.szSaveGameDirectory + 3, "auxilary.bin");
	new_save.checkpoint = copy ? private_file_create(copy) : NULL;
	if (!new_save.checkpoint)
	{
		SDL_free(copy);
		return false;
	}
	new_save.auxilary = copy;
	*source = xbox::player_profile_copy_handle(original_save.extra, size, false);
	*destination = xbox::player_profile_copy_handle(new_save.checkpoint, size, true);
	return *source != xbox::INVALID_HANDLE_VALUE && *destination != xbox::INVALID_HANDLE_VALUE;
}

bool player_save_finish_rename(void)
{
	bool deleted = original_save.entry && !new_save.path && remove_save(original_save);
	close_save(original_save);
	return deleted;
}
#endif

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

#ifndef OPENH2_VERIFY_SEP27
bool player_game_file_exists(char const *path)
{
	char *name = player_game_file_path(path);
	bool exists = name && private_file_exists(name);
	SDL_free(name);
	return exists;
}

bool is_player_variant_path(char const *path)
{
	return variant_file_name(path) != NULL;
}

FILE *player_game_file_open(char const *path)
{
	char *name = player_game_file_path(path);
	FILE *file = name ? private_file_open_read(name) : NULL;
	SDL_free(name);
	return file;
}

e_player_save_result player_variant_publish(char const *path, char const *leaf, void const *data, size_t size,
	bool (*verify)(FILE *, void const *, wchar_t const *))
{
	char const *expected = variant_file_name(path);
	if (!expected || SDL_strcmp(expected, leaf))
		return _player_save_unavailable;
	return publish_saved_game(path + 3, expected, data, size, verify);
}

bool write_game_variant_metadata_image(char const *path, e_saved_game_file_type type, byte const (&image)[4096])
{
	c_dvd_lock lock;
	if (!path || !new_save.file || !new_save.variant || new_save.image ||
		SDL_strcmp(new_save.variant, saved_game_file_get_file_name(type)))
		return false;
	char expected[sizeof(new_save.save.szSaveGameDirectory) + sizeof("SaveImage.xbx")];
	SDL_snprintf(expected, sizeof(expected), "%sSaveImage.xbx", new_save.save.szSaveGameDirectory);
	if (SDL_strcasecmp(path, expected))
		return false;
	char *name = save_path(path + 3, "SaveImage.xbx");
	if (!name || !private_file_publish(name, image, sizeof(image), false))
	{
		SDL_free(name);
		return false;
	}
	new_save.image = name;
	return true;
}

/* TU keeps the campaign in a companion file in the profile directory.
   Use its spelling on the virtual drive and the same flat ID on disk. */
static char *auxilary_path(char const *path)
{
	if (!path || SDL_strncasecmp(path, "u:\\", 3) || SDL_strlen(path + 3) != k_id_length + sizeof("\\auxilary.bin") - 1 ||
		SDL_strcasecmp(path + 3 + k_id_length, "\\auxilary.bin"))
		return NULL;
	char *name = save_path(path + 3, "name");
	char *record = save_path(path + 3, "profile");
	bool published = name && record && private_file_exists(name) && private_file_exists(record);
	SDL_free(record);
	SDL_free(name);
	return published ? save_path(path + 3, "auxilary.bin") : NULL;
}

FILE *player_auxilary_open(char const *path, unsigned long *size)
{
	char *name = auxilary_path(path);
	FILE *file = name ? private_file_open_read(name, size) : NULL;
	SDL_free(name);
	return file;
}

/* File length alone can leave a hole where the checkpoint must fit. */
static bool reserve_campaign(FILE *file, unsigned long size)
{
	static byte const zero[32768] = {};
	while (size)
	{
		unsigned long count = MIN(size, sizeof(zero));
		if (fwrite(zero, 1, count, file) != count)
			return false;
		size -= count;
	}
	return true;
}

xbox::HANDLE player_auxilary_create(char const *path, unsigned long capacity, bool reserve,
	bool (*verify)(FILE *profile, wchar_t const *name, FILE *previous))
{
	c_dvd_lock lock;
	if (campaign.file || original_save.entry || !lock_player_storage())
		return xbox::INVALID_HANDLE_VALUE;
	bool existing = reserve && xbox::GetFileAttributes(path) != NONE;
	if (reserve)
	{
		/* A checkpoint needs its own staging space while the previous
		   record or the initial reservation remains on disk. */
		unsigned long cluster;
		unsigned long long available, total, free_bytes;
		if (!private_disk_space(player_root, &cluster, &available, &total, &free_bytes) || !cluster)
			return xbox::INVALID_HANDLE_VALUE;
		unsigned long long clusters = (capacity + (unsigned long long)cluster - 1) / cluster;
		if (available / cluster < clusters * (existing ? 1 : 2))
			return xbox::INVALID_HANDLE_VALUE;
	}
	if (existing)
	{
		/* Let TU check the length without opening a replacement. */
		xbox::HANDLE handle = xbox::CreateFileA(path, xbox::GENERIC_READ, 0, NULL, xbox::OPEN_ALWAYS, 0, NULL);
		if (handle != xbox::INVALID_HANDLE_VALUE && xbox::GetFileSize(handle, NULL) < capacity)
		{
			xbox::CloseHandle(handle);
			return xbox::INVALID_HANDLE_VALUE;
		}
		return handle;
	}
	char *name = auxilary_path(path);
	if (!name)
		return xbox::INVALID_HANDLE_VALUE;

	xbox::XGAME_FIND_DATA save;
	char *record = save_path(path + 3, "profile");
	FILE *profile = record ? private_file_open_read(record) : NULL;
	SDL_free(record);
	bool replace = private_file_exists(name);
	FILE *previous = replace ? private_file_open_read(name) : NULL;
	bool valid = profile && read_dashboard_name(path + 3, &save) &&
		(!replace || (!reserve && previous)) && verify(profile, save.szSaveGameName, previous);
	if (profile && fclose(profile))
		valid = false;

	char *temporary;
	FILE *file = valid ? private_file_stage(name, &temporary) : NULL;
	if (!file)
	{
		if (previous)
			fclose(previous);
		SDL_free(name);
		return xbox::INVALID_HANDLE_VALUE;
	}
	campaign = { name, temporary, file, previous };
	xbox::HANDLE handle = xbox::INVALID_HANDLE_VALUE;
	if (!reserve || reserve_campaign(file, capacity))
		handle = xbox::player_auxilary_write_handle(file, capacity);
	if (handle == xbox::INVALID_HANDLE_VALUE)
		player_auxilary_finish(file, false);
	return handle;
}

bool player_auxilary_finish(FILE *file, bool commit)
{
	if (!file || file != campaign.file)
		return false;
	bool replace = campaign.previous != NULL;
	if (replace && fclose(campaign.previous))
		commit = false;
	bool written = private_file_finish(campaign.path, campaign.temporary, file, replace, commit);
	SDL_free(campaign.path);
	campaign = {};
	return written;
}
#endif

namespace xbox
{
#ifndef OPENH2_VERIFY_SEP27
unsigned long GetFileAttributes(char const *path)
{
	c_dvd_lock lock;
	char *name = auxilary_path(path);
	bool exists = name && private_file_exists(name);
	SDL_free(name);
	if (!exists)
		SetLastError(ERROR_FILE_NOT_FOUND);
	return exists ? FILE_ATTRIBUTE_NORMAL : (unsigned long)NONE;
}

bool read_game_variant_metadata_image(unsigned char (&image)[4096])
{
	if (!dvd_read("D:\\default.xbe", 0x444B18, image, sizeof(image)))
		return false;
	return valid_variant_image(image) ||
		SDL_SetError("Cannot verify the game variant image in default.xbe");
}
#endif

DWORD XCreateSaveGame(char const *root, wchar_t const *name, DWORD disposition, DWORD flags, char *directory, DWORD size)
{
	c_dvd_lock lock;
	if (!player_root || SDL_strcasecmp(root, "u:\\") || flags || size < sizeof(new_save.save.szSaveGameDirectory) ||
		(disposition != CREATE_NEW && disposition != OPEN_EXISTING))
		return ERROR_INVALID_PARAMETER;
	size_t length = ustrnlen(name, SDL_arraysize(new_save.save.szSaveGameName));
	if (length >= SDL_arraysize(new_save.save.szSaveGameName) ||
		!valid_dashboard_name(name, (length + 1) * sizeof(*name)))
		return ERROR_INVALID_NAME;
	if (disposition == CREATE_NEW && (new_save.save.szSaveGameName[0] || !lock_player_storage()))
		return ERROR_ACCESS_DENIED;

	/* Discovery can skip an unreadable entry, but it cannot establish
	   uniqueness if any dashboard name was missed. */
	s_save_search *search = find_saves();
	if (!search)
		return ERROR_ACCESS_DENIED;
	XGAME_FIND_DATA save;
	while (XFindNextSaveGame(search, &save))
	{
		if (!ustricmp(name, save.szSaveGameName))
		{
			XFindClose(search);
			SDL_strlcpy(directory, save.szSaveGameDirectory, size);
			return disposition == OPEN_EXISTING ? ERROR_SUCCESS : ERROR_ACCESS_DENIED;
		}
	}
	bool incomplete = search->incomplete || search->count == SDL_arraysize(search->ids);
	XFindClose(search);
	if (incomplete)
		return ERROR_ACCESS_DENIED;
	if (disposition == OPEN_EXISTING)
		return ERROR_FILE_NOT_FOUND;

	/* A partial slot may contain only the dashboard name. Reusing it
	   would make a new record visible before its first write. */
	SDL_snprintf(directory, size, "u:\\%08X%04X\\", SDL_rand_bits(), SDL_rand_bits() & 0xFFFF);
#ifndef OPENH2_VERIFY_SEP27
	char const *id = directory + 3;
	if (!save_file_missing(id, "name") || !save_file_missing(id, "SaveImage.xbx") || !save_file_missing(id, "auxilary.bin"))
		return ERROR_ACCESS_DENIED;
	for (long i = 0; i < k_number_of_saved_game_file_types; i++)
		if (!save_file_missing(id, saved_game_file_get_file_name((e_saved_game_file_type)i)))
			return ERROR_ACCESS_DENIED;
#endif
	SDL_strlcpy(new_save.save.szSaveGameDirectory, directory, sizeof(new_save.save.szSaveGameDirectory));
	SDL_memcpy(new_save.save.szSaveGameName, name, (length + 1) * sizeof(*name));
	return ERROR_SUCCESS;
}

DWORD XDeleteSaveGame(char const *root, wchar_t const *name)
{
	c_dvd_lock lock;
	/* Only roll back an incomplete creation. Published saves are never
	   removed by display name. */
	if (SDL_strcasecmp(root, "u:\\") || !new_save.save.szSaveGameName[0] ||
		ustricmp(new_save.save.szSaveGameName, name))
		return ERROR_ACCESS_DENIED;
	discard_new_save();
	return ERROR_SUCCESS;
}

DWORD XGetDiskClusterSize(char const *root)
{
	unsigned long cluster;
	unsigned long long available, total, free_bytes;
	return player_root && !SDL_strcasecmp(root, "u:\\") &&
		private_disk_space(player_root, &cluster, &available, &total, &free_bytes) ? cluster : 0;
}

BOOL GetDiskFreeSpaceEx(char const *root, ULARGE_INTEGER *available, ULARGE_INTEGER *total, ULARGE_INTEGER *free_bytes)
{
	unsigned long cluster;
	return player_root && !SDL_strcasecmp(root, "u:\\") &&
		private_disk_space(player_root, &cluster, &available->QuadPart, &total->QuadPart, &free_bytes->QuadPart);
}

HANDLE XFindFirstSaveGame(char const *root, XGAME_FIND_DATA *data)
{
	if (!player_root || SDL_strcasecmp(root, "u:\\"))
		return INVALID_HANDLE_VALUE;
	s_save_search *search = find_saves();
	if (!search)
		return INVALID_HANDLE_VALUE;
	/* Enumeration order supplies the low part of each profile index. */
	SDL_qsort(search->ids, search->count, sizeof(search->ids[0]), compare_ids);
	if (XFindNextSaveGame(search, data))
		return search;
	XFindClose(search);
	return INVALID_HANDLE_VALUE;
}

BOOL XFindNextSaveGame(HANDLE handle, XGAME_FIND_DATA *data)
{
	s_save_search *search = (s_save_search *)handle;
	while (search->next < search->count)
	{
		char const *name = search->ids[search->next++];
		if (!read_dashboard_name(name, data))
		{
			search->incomplete = true;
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
