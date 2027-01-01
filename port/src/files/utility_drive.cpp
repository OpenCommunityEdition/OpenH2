/* ---------- headers */

#ifdef __linux__
/* 32-bit hosts still encounter 64-bit inode numbers. */
#define _FILE_OFFSET_BITS 64
#endif

#include "utility_drive.h"
#include "dvd.h"
#include "xbox/preferences.h"
#include "xbox/memory_dump.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winioctl.h>
#include <fcntl.h>
#include <io.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#endif

/* ---------- types */

struct s_temporary_slot
{
	FILE *file;
	bool busy;
};

enum e_private_file_access
{
	_open_read_only,
	_create_new,
	_open_existing,
	_open_always,
	_open_for_delete
};

/* ---------- globals */

static char *root;
static FILE *drive_lock;
static bool secondary_mounted;
static s_utility_slot map_files[k_utility_slot_count];
/* A disc-only mount has six map slots and the two game state files. */
static s_temporary_slot temporary_slots[k_utility_slot_count + 2];
s_utility_font utility_fonts[k_utility_font_slot_count];
bool utility_font_directory;

/* ---------- private code */

static FILE *temporary_file(void)
{
#ifdef _WIN32
	FILE *file = NULL;
	tmpfile_s(&file);
	return file;
#else
	return tmpfile();
#endif
}

/* TU and sep27 also remove obsolete slots through 019 on both drives.
   Generate flat host names so guest input never provides a directory. */
static char *utility_path(char const *path)
{
	if (!root || !path || SDL_strlen(path) != 15)
		return NULL;

	int drive = SDL_tolower(path[0]);
	if (drive != 'z' && (drive != 'n' || !secondary_mounted))
		return NULL;
	if (path[1] != ':' || (path[2] != '\\' && path[2] != '/') ||
		SDL_strncasecmp(path + 3, "cache0", 6) || (path[9] != '0' && path[9] != '1') ||
		!SDL_isdigit(path[10]) || SDL_strcasecmp(path + 11, ".map"))
		return NULL;

	char *name = NULL;
	SDL_asprintf(&name, "%s/%c-cache0%c%c.map", root, drive, path[9], path[10]);
	return name;
}

#ifdef _WIN32
static wchar_t *wide_path(char const *name)
{
	return (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", name, SDL_strlen(name) + 1);
}

static bool private_file_valid(HANDLE handle)
{
	BY_HANDLE_FILE_INFORMATION info;
	return GetFileInformationByHandle(handle, &info) && info.nNumberOfLinks == 1 &&
		!(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}
#else
static bool private_file_valid(struct stat const &info)
{
	return S_ISREG(info.st_mode) && info.st_nlink == 1;
}
#endif

/* Keep the directory lock and each file exclusive. Never follow a link
   to the disc image, a save or another host file. */
static FILE *open_private_file(char const *name, e_private_file_access access)
{
	bool create = access == _open_always;
	bool read_only = access == _open_read_only;
	char const *mode = read_only ? "rb" : "r+b";
#ifdef _WIN32
	wchar_t *path = wide_path(name);
	if (!path)
		return NULL;
	HANDLE handle = CreateFileW(path, GENERIC_READ | (read_only ? 0 : GENERIC_WRITE) | (access == _open_for_delete ? DELETE : 0),
		0, NULL, access == _create_new ? CREATE_NEW : create ? OPEN_ALWAYS : OPEN_EXISTING,
		FILE_FLAG_OPEN_REPARSE_POINT, NULL);
	SDL_free(path);
	if (handle == INVALID_HANDLE_VALUE)
		return NULL;
	int fd = -1;
	if (private_file_valid(handle))
		fd = _open_osfhandle((intptr_t)handle, (read_only ? _O_RDONLY : _O_RDWR) | _O_BINARY);
	FILE *file = NULL;
	if (fd == -1)
		CloseHandle(handle);
	else
	{
		file = _fdopen(fd, mode);
		if (!file)
			_close(fd);
	}
#else
	int flags = access == _create_new ? O_CREAT | O_EXCL : create ? O_CREAT : 0;
	int fd = open(name, (read_only ? O_RDONLY : O_RDWR) | flags | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, 0600);
	if (fd == -1)
		return NULL;
	struct stat info;
	FILE *file = NULL;
	if (!fstat(fd, &info) && private_file_valid(info) && !flock(fd, LOCK_EX | LOCK_NB))
		file = fdopen(fd, mode);
	if (!file)
		close(fd);
#endif
	if (file && setvbuf(file, NULL, _IONBF, 0))
	{
		fclose(file);
		file = NULL;
	}
	if (!file && access == _create_new)
		SDL_RemovePath(name);
	return file;
}

/* ---------- public code */

/* Enumeration must not compete with the worker's exclusive data handle.
   The actual read checks the opened file again before transferring data. */
bool private_file_exists(char const *name)
{
#ifdef _WIN32
	wchar_t *path = wide_path(name);
	if (!path)
		return false;
	HANDLE handle = CreateFileW(path, 0, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
	SDL_free(path);
	if (handle == INVALID_HANDLE_VALUE)
		return false;
	bool valid = private_file_valid(handle);
	CloseHandle(handle);
	return valid;
#else
	struct stat info;
	return !lstat(name, &info) && private_file_valid(info);
#endif
}

/* An inaccessible entry cannot be treated as an unused save slot. */
bool private_file_missing(char const *name)
{
#ifdef _WIN32
	wchar_t *path = wide_path(name);
	if (!path)
		return false;
	bool missing = GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND;
	SDL_free(path);
	return missing;
#else
	struct stat info;
	return lstat(name, &info) == -1 && errno == ENOENT;
#endif
}

FILE *private_file_open_read(char const *name)
{
	return open_private_file(name, _open_read_only);
}

FILE *private_file_lock(char const *name)
{
	return open_private_file(name, _open_always);
}

FILE *private_file_create(char const *name)
{
	return open_private_file(name, _create_new);
}

FILE *private_file_open_for_delete(char const *name)
{
	return open_private_file(name, _open_for_delete);
}

/* Keep the checked file open until the directory entry is removed. */
bool private_file_delete(char const *name, FILE *file)
{
#ifdef _WIN32
	(void)name; /* Windows removes the opened file by handle. */
	HANDLE handle = (HANDLE)_get_osfhandle(_fileno(file));
	FILE_DISPOSITION_INFO info = { TRUE };
	return SetFileInformationByHandle(handle, FileDispositionInfo, &info, sizeof(info)) != FALSE;
#else
	struct stat opened, current;
	return !fstat(fileno(file), &opened) && !lstat(name, &current) && private_file_valid(current) &&
		opened.st_dev == current.st_dev && opened.st_ino == current.st_ino && unlink(name) == 0;
#endif
}

#ifdef OPENH2_TEST_PROFILE_PUBLISH
void test_before_profile_publish(bool replace);
#endif

FILE *private_file_stage(char const *name, char **temporary)
{
#ifdef OPENH2_TEST_PROFILE_PUBLISH
	/* Repeat the first clock value after each interrupted worker. */
	unsigned long long suffix = 0;
#else
	unsigned long long suffix = SDL_GetTicksNS();
#endif
	/* Ticks restart with the process. Skip abandoned files without
	   opening them for writing or searching the directory indefinitely. */
	enum { k_maximum_staging_attempts = 16 };
	for (long attempt = 0; attempt < k_maximum_staging_attempts; attempt++, suffix++)
	{
		if (SDL_asprintf(temporary, "%s.%llu.tmp", name, suffix) < 0)
			return NULL;
		FILE *file = private_file_create(*temporary);
		if (file)
			return file;
		bool occupied = private_file_exists(*temporary);
		SDL_free(*temporary);
		*temporary = NULL;
		if (!occupied)
			break;
	}
	return NULL;
}

/* Keep the previous file until the whole replacement has reached disk.
   A new file must never overwrite another save. */
bool private_file_finish(char const *name, char *temporary, FILE *file, bool replace, bool commit)
{
	bool published = false;
	bool written = commit && utility_file_flush(file);
	if (!fclose(file) && written)
	{
#ifdef OPENH2_TEST_PROFILE_PUBLISH
		test_before_profile_publish(replace);
#endif
#ifdef _WIN32
		wchar_t *from = wide_path(temporary);
		wchar_t *to = wide_path(name);
		published = from && to && MoveFileExW(from, to, MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0));
		SDL_free(from);
		SDL_free(to);
#else
		published = renameat2(AT_FDCWD, temporary, AT_FDCWD, name, replace ? 0 : RENAME_NOREPLACE) == 0;
#endif
	}
	if (!published)
		SDL_RemovePath(temporary);
	SDL_free(temporary);
	return published;
}

bool private_file_publish(char const *name, void const *data, size_t size, bool replace)
{
	char *temporary;
	FILE *file = private_file_stage(name, &temporary);
	return file && private_file_finish(name, temporary, file, replace, fwrite(data, 1, size, file) == size);
}

bool private_disk_space(char const *directory, unsigned long *cluster_size, unsigned long long *available,
	unsigned long long *total, unsigned long long *free_bytes)
{
#ifdef _WIN32
	wchar_t *path = wide_path(directory);
	ULARGE_INTEGER bytes, capacity, unused;
	wchar_t volume[MAX_PATH];
	DWORD sectors, sector_size, free_clusters, clusters;
	bool success = path && GetDiskFreeSpaceExW(path, &bytes, &capacity, &unused) &&
		GetVolumePathNameW(path, volume, MAX_PATH) &&
		GetDiskFreeSpaceW(volume, &sectors, &sector_size, &free_clusters, &clusters);
	SDL_free(path);
	if (!success)
		return false;
	*cluster_size = sectors * sector_size;
	*available = bytes.QuadPart;
	*total = capacity.QuadPart;
	*free_bytes = unused.QuadPart;
#else
	struct statvfs info;
	if (statvfs(directory, &info))
		return false;
	*cluster_size = info.f_frsize;
	*available = (unsigned long long)info.f_bavail * info.f_frsize;
	*total = (unsigned long long)info.f_blocks * info.f_frsize;
	*free_bytes = (unsigned long long)info.f_bfree * info.f_frsize;
#endif
	return true;
}

bool private_directory_valid(char const *directory)
{
#ifdef _WIN32
	wchar_t *path = wide_path(directory);
	if (!path)
		return false;
	DWORD attributes = GetFileAttributesW(path);
	SDL_free(path);
	return (attributes & FILE_ATTRIBUTE_DIRECTORY) && !(attributes & FILE_ATTRIBUTE_REPARSE_POINT);
#else
	struct stat info;
	return !lstat(directory, &info) && S_ISDIR(info.st_mode);
#endif
}

bool utility_drives_mount(char const *directory, s_utility_slot const (&slots)[k_utility_slot_count])
{
	if (root || map_files[0].path[0] || !dvd_file_count())
		return false;
	if (!directory || !directory[0])
	{
		/* Temporary slots belong to this disc mount, including between opens. */
		SDL_memcpy(map_files, slots, sizeof(map_files));
		return true;
	}
	if (!private_directory_valid(directory))
		return SDL_SetError("Expected a private utility directory");

	char *name = NULL;
	if (SDL_asprintf(&name, "%s/cache.lock", directory) < 0)
		return false;
	drive_lock = private_file_lock(name);
	SDL_free(name);
	if (!drive_lock)
		return SDL_SetError("Cannot lock the utility drive directory");

	root = SDL_strdup(directory);
	if (!root)
	{
		utility_drives_unmount();
		return false;
	}
	SDL_memcpy(map_files, slots, sizeof(map_files));
	return true;
}

bool XMountSecondaryUtilityDrive(void)
{
	secondary_mounted = root != NULL;
	return secondary_mounted;
}

/* The mounted N: drive supplies the saved-game index directory. Player
   files themselves live on U: and never resolve under the utility root. */
bool utility_saved_games_directory(char const *path)
{
	return secondary_mounted && (!SDL_strcasecmp(path, "n:\\sgf") || !SDL_strcasecmp(path, "n:\\sgf\\"));
}

void utility_drives_unmount(void)
{
	utility_font_directory = false;
	for (s_utility_font &font : utility_fonts)
	{
		if (font.file)
			fclose(font.file);
		font = {};
	}
	for (s_temporary_slot &slot : temporary_slots)
	{
		if (slot.file)
			fclose(slot.file);
		slot = {};
	}
	SDL_memset(map_files, 0, sizeof(map_files));
	secondary_mounted = false;
	if (drive_lock)
		fclose(drive_lock);
	drive_lock = NULL;
	SDL_free(root);
	root = NULL;
}

static FILE *open_utility_file(char const *leaf, e_private_file_access access)
{
	char *name = NULL;
	if (!root || SDL_asprintf(&name, "%s/%s", root, leaf) < 0)
		return NULL;
	FILE *file = open_private_file(name, access);
	SDL_free(name);
	return file;
}

FILE *utility_heap_dump_open(bool append)
{
	FILE *file = open_utility_file("heap_dump.txt", _open_always);
	if (file && (append ? fseek(file, 0, SEEK_END) != 0 : !utility_file_resize(file, 0)))
	{
		fclose(file);
		return NULL;
	}
	return file;
}

FILE *utility_key_open(bool create)
{
	return open_utility_file("preferences.key", create ? _open_always : _open_existing);
}

static FILE *measure_file(FILE *file, unsigned long *size)
{
	if (file)
	{
		long length = fseek(file, 0, SEEK_END) ? -1 : ftell(file);
		if (length < 0)
		{
			fclose(file);
			return NULL;
		}
		*size = length;
	}
	return file;
}

FILE *private_file_open_read(char const *name, unsigned long *size)
{
	return measure_file(private_file_open_read(name), size);
}

/* Only the slot number enters a host path. Keep each file locked until
   unmount, including between the worker's copy and the header read. */
bool utility_font_prepare(long index, char const *name, unsigned long capacity)
{
	if ((unsigned long)index >= SDL_arraysize(utility_fonts) || !capacity || capacity > SDL_MAX_SINT32)
		return false;
	s_utility_font &font = utility_fonts[index];
	if (font.file || SDL_strlcpy(font.name, name, sizeof(font.name)) >= sizeof(font.name))
		return SDL_SetError("Invalid name or duplicate font slot %ld", index);
	char leaf[32];
	SDL_snprintf(leaf, sizeof(leaf), "z-font%02ld.dat", index);
	FILE *file = root ? open_utility_file(leaf, _open_always) : temporary_file();
	font.file = measure_file(file, &font.size);
	if (!font.file)
		return SDL_SetError("Cannot open %s", leaf);
	font.capacity = capacity;
	font.present = font.size != 0;
	if (font.present)
		utility_font_directory = true;
	return true;
}

s_utility_font *utility_font_find(char const *path)
{
	if (utility_font_directory && path && !SDL_strncasecmp(path, "z:\\fonts\\", 9))
		for (s_utility_font &font : utility_fonts)
			if (font.file && !SDL_strcasecmp(font.name, path + 9))
				return &font;
	return NULL;
}

FILE *utility_preferences_open(unsigned long *size)
{
	FILE *file = measure_file(open_utility_file("z-preferences.dat", _open_always), size);
	/* A short record belongs to the game's recovery path. Never truncate
	   a larger file to fit the native preference record. */
	if (file && *size > k_global_preferences_file_size)
	{
		fclose(file);
		return NULL;
	}
	return file;
}

static FILE *open_temporary_slot(long index, unsigned long *size)
{
	s_temporary_slot &slot = temporary_slots[index];
	if (slot.busy)
		return NULL;
	slot.file = measure_file(slot.file ? slot.file : temporary_file(), size);
	slot.busy = slot.file != NULL;
	return slot.file;
}

FILE *utility_game_state_open(char const *path, unsigned long *capacity, unsigned long *size)
{
	if (!path || !map_files[0].path[0] || (root && !secondary_mounted))
		return NULL;

	/* Only the two temporary files from game_state_create_or_open_file belong on N. */
	long index;
	if (!SDL_strcasecmp(path, "n:\\savegame0.bin"))
		index = 0;
	else if (!SDL_strcasecmp(path, "n:\\savegame1.bin"))
		index = 1;
	else
		return NULL;

	*capacity = 0x40B000;
	if (!root)
		return open_temporary_slot(k_utility_slot_count + index, size);

	char const *leaf = index ? "n-savegame1.bin" : "n-savegame0.bin";
	FILE *file = measure_file(open_utility_file(leaf, _open_always), size);
	if (file && *size > *capacity)
	{
		/* The shell resizes every open slot. Never truncate an unexpected file. */
		fclose(file);
		file = NULL;
	}
	if (!file)
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot open temporary game state file %s", leaf);
	return file;
}

static long utility_map_index(char const *path)
{
	if (path && SDL_strlen(path) == 15 && path[1] == ':' && (path[2] == '\\' || path[2] == '/'))
	{
		for (long i = 0; i < k_utility_slot_count; i++)
		{
			s_utility_slot const &slot = map_files[i];
			if (slot.path[0] && slot.path[0] == SDL_tolower(path[0]) && !SDL_strcasecmp(slot.path + 3, path + 3))
				return i;
		}
	}
	return -1;
}

FILE *utility_file_open(char const *path, unsigned long *capacity, unsigned long *size)
{
	long index = utility_map_index(path);
	if (index < 0)
		return NULL;
	*capacity = map_files[index].capacity;
	if (!root)
		return open_temporary_slot(index, size);

	char *name = utility_path(path);
	if (!name)
		return NULL;
	FILE *file = open_private_file(name, _open_always);
	SDL_free(name);
	return measure_file(file, size);
}

bool utility_file_close(FILE *file)
{
	if (!root)
	{
		for (s_temporary_slot &slot : temporary_slots)
		{
			if (slot.file == file)
			{
				slot.busy = false;
				if (!fseek(file, 0, SEEK_SET))
					return true;
				fclose(file);
				slot.file = NULL;
				return false;
			}
		}
	}
	return !fclose(file);
}

bool utility_file_delete(char const *path)
{
	if (!root)
	{
		long index = utility_map_index(path);
		if (index < 0)
			return false;
		s_temporary_slot &slot = temporary_slots[index];
		if (!slot.file || slot.busy)
			return false;
		bool deleted = !fclose(slot.file);
		slot.file = NULL;
		return deleted;
	}

	char *name = utility_path(path);
	if (!name)
		return false;
	bool deleted = false;
	FILE *file = private_file_open_for_delete(name);
	if (file)
	{
		deleted = private_file_delete(name, file);
		fclose(file);
	}
	SDL_free(name);
	return deleted;
}

bool utility_file_resize(FILE *file, unsigned long size)
{
	if (fflush(file))
		return false;
#ifdef _WIN32
	HANDLE handle = (HANDLE)_get_osfhandle(_fileno(file));
	DWORD returned;
	DeviceIoControl(handle, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, &returned, NULL);
	FILE_END_OF_FILE_INFO info;
	info.EndOfFile.QuadPart = size;
	return SetFileInformationByHandle(handle, FileEndOfFileInfo, &info, sizeof(info)) != FALSE;
#else
	return ftruncate(fileno(file), size) == 0;
#endif
}

bool utility_file_flush(FILE *file)
{
	if (fflush(file))
		return false;
#ifdef _WIN32
	return _commit(_fileno(file)) == 0;
#else
	return fsync(fileno(file)) == 0;
#endif
}
