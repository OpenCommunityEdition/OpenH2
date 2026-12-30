/* ---------- headers */

#include "xbox/files.h"
#include "files/dvd.h"
#include "files/player_storage.h"
#include "xbox/preferences.h"
#include "files/utility_drive.h"
#include "cache/retail.h"

/* ---------- types */

namespace xbox
{
enum e_utility_file_type
{
	_utility_file_none,
	_utility_file_font,
	_utility_file_map,
	_utility_file_preferences,
	_utility_file_game_state,
	_utility_file_auxilary,
	_utility_file_profile_copy
};

struct s_open_file
{
	s_open_file *next;
	HANDLE handle;
	s_dvd_file const *file;
	FILE *cache;
	unsigned long capacity;
	unsigned long size;
	unsigned long position;
	bool shared;
	e_utility_file_type type;
	bool failed;
	s_utility_font *font;
	bool writable;
};

/* ---------- globals */

/* The game holds a four-byte token. Never reuse it on close or remount. */
static s_open_file *open_files;
static unsigned long next_handle = 1;
static thread_local unsigned long last_error;

/* ---------- private code */

static s_open_file *get_file(HANDLE handle)
{
	for (s_open_file *entry = open_files; entry; entry = entry->next)
		if (entry->handle == handle)
			return entry;
	SetLastError(ERROR_INVALID_HANDLE);
	return NULL;
}

static HANDLE add_file(s_dvd_file const *file, FILE *cache, unsigned long capacity, unsigned long size,
	bool shared, e_utility_file_type type, s_utility_font *font = NULL, bool writable = false)
{
	if (next_handle == (unsigned long)INVALID_HANDLE_VALUE)
	{
		SetLastError(ERROR_INVALID_HANDLE);
		return INVALID_HANDLE_VALUE;
	}
	s_open_file *entry = (s_open_file *)SDL_malloc(sizeof(*entry));
	if (!entry)
	{
		SetLastError(ERROR_NOT_ENOUGH_MEMORY);
		return INVALID_HANDLE_VALUE;
	}
	*entry = { open_files, (HANDLE)next_handle++, file, cache, capacity, size, 0, shared, type, false, font, writable };
	open_files = entry;
	return entry->handle;
}

/* ---------- public code */

unsigned long GetLastError(void)
{
	return last_error;
}

void SetLastError(unsigned long error)
{
	last_error = error;
}

HANDLE CreateFileA(char const *path, unsigned long access, unsigned long share_mode, void *security,
	unsigned long disposition, unsigned long flags, HANDLE template_file)
{
	if (access == (GENERIC_READ | GENERIC_WRITE) && disposition == OPEN_ALWAYS &&
		!share_mode && !security && !template_file)
	{
		c_dvd_lock lock;
		unsigned long capacity, size;
		FILE *cache;
		e_utility_file_type type;
		if (flags == FILE_FLAG_NO_BUFFERING)
		{
			type = _utility_file_map;
			cache = utility_file_open(path, &capacity, &size);
		}
		else if (flags == FILE_FLAG_SEQUENTIAL_SCAN && path && !SDL_strcasecmp(path, "z:\\preferences.dat"))
		{
			type = _utility_file_preferences;
			capacity = k_global_preferences_file_size;
			cache = utility_preferences_open(&size);
		}
		else
		{
			type = _utility_file_game_state;
			cache = !flags ? utility_game_state_open(path, &capacity, &size) : NULL;
		}
		if (!cache)
		{
			SetLastError(ERROR_ACCESS_DENIED);
			return INVALID_HANDLE_VALUE;
		}
		HANDLE handle = add_file(NULL, cache, capacity, size, false, type, NULL, true);
		if (handle == INVALID_HANDLE_VALUE)
			utility_file_close(cache);
		return handle;
	}
#if defined(OPENH2_NATIVE) && !defined(OPENH2_VERIFY_SEP27)
	/* TU uses OPEN_ALWAYS even for reads. A missing campaign must stay missing. */
	if (path && !SDL_strncasecmp(path, "u:", 2) && access == GENERIC_READ && disposition == OPEN_ALWAYS &&
		!share_mode && !security && !flags && !template_file)
	{
		c_dvd_lock lock;
		unsigned long size;
		FILE *file = player_auxilary_open(path, &size);
		if (!file)
		{
			SetLastError(ERROR_FILE_NOT_FOUND);
			return INVALID_HANDLE_VALUE;
		}
		HANDLE handle = add_file(NULL, file, size, size, false, _utility_file_auxilary);
		if (handle == INVALID_HANDLE_VALUE)
			fclose(file);
		return handle;
	}
#endif
	if (path && !SDL_strncasecmp(path, "z:\\fonts\\", 9))
	{
		c_dvd_lock lock;
		s_utility_font *font = utility_font_find(path);
		bool create = access == GENERIC_WRITE && disposition == CREATE_NEW && !share_mode &&
			flags == FILE_FLAG_SEQUENTIAL_SCAN;
		bool read = access == GENERIC_READ && disposition == OPEN_EXISTING && !(share_mode & ~FILE_SHARE_READ) &&
			(flags == FILE_FLAG_RANDOM_ACCESS || flags == FILE_ATTRIBUTE_NORMAL);
		if (!font || font->busy || font->failed || security || template_file || (font->present ? !read : !create))
		{
			SetLastError(ERROR_ACCESS_DENIED);
			return INVALID_HANDLE_VALUE;
		}
		HANDLE handle = add_file(NULL, font->file, font->capacity, font->size, false, _utility_file_font, font, create);
		if (handle != INVALID_HANDLE_VALUE)
		{
			font->busy = true;
			font->present = true;
		}
		return handle;
	}
	if (access != GENERIC_READ || disposition != OPEN_EXISTING || security || template_file ||
		(share_mode & ~FILE_SHARE_READ) || (flags & ~(FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS |
			FILE_FLAG_SEQUENTIAL_SCAN | FILE_FLAG_NO_BUFFERING)))
	{
		SetLastError(ERROR_ACCESS_DENIED);
		return INVALID_HANDLE_VALUE;
	}
	if (!path || !path[0] || path[1] != ':' || (path[2] != '\\' && path[2] != '/'))
	{
		SetLastError(ERROR_INVALID_NAME);
		return INVALID_HANDLE_VALUE;
	}
	if (path[0] != 'D' && path[0] != 'd')
	{
		SetLastError(ERROR_INVALID_DRIVE);
		return INVALID_HANDLE_VALUE;
	}

	c_dvd_lock lock;
	s_dvd_file const *file = dvd_find_file(path);
	if (!file)
	{
		SetLastError(ERROR_FILE_NOT_FOUND);
		return INVALID_HANDLE_VALUE;
	}
	for (s_open_file *entry = open_files; entry; entry = entry->next)
	{
		if (entry->file == file && (!entry->shared || !share_mode))
		{
			SetLastError(ERROR_SHARING_VIOLATION);
			return INVALID_HANDLE_VALUE;
		}
	}

	return add_file(file, NULL, file->size, file->size, share_mode != 0, _utility_file_none);
}

BOOL CreateDirectoryA(char const *, void *)
{
	/* The utility drive is flat. Guest paths cannot create host directories. */
	SetLastError(ERROR_ACCESS_DENIED);
	return false;
}

BOOL DeleteFileA(char const *path)
{
	c_dvd_lock lock;
	if (utility_file_delete(path))
		return true;
	SetLastError(ERROR_ACCESS_DENIED);
	return false;
}

BOOL SetEndOfFile(HANDLE handle)
{
	c_dvd_lock lock;
	s_open_file *entry = get_file(handle);
	if (!entry)
		return false;
	if (!entry->writable || entry->font)
	{
		SetLastError(ERROR_ACCESS_DENIED);
		return false;
	}
	if (entry->failed || !utility_file_resize(entry->cache, entry->position))
	{
		if (entry->type == _utility_file_game_state)
		{
			entry->failed = true;
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot resize temporary game state file");
		}
		SetLastError(ERROR_WRITE_FAULT);
		return false;
	}
	entry->size = entry->position;
	return true;
}

void close_dvd_files(void)
{
	while (open_files)
		CloseHandle(open_files->handle);
	utility_drives_unmount();
}

static BOOL close_file(HANDLE handle, bool commit)
{
#if !defined(OPENH2_NATIVE) || defined(OPENH2_VERIFY_SEP27)
	(void)commit;
#endif
	c_dvd_lock lock;
	for (s_open_file **link = &open_files; *link; link = &(*link)->next)
	{
		s_open_file *entry = *link;
		if (entry->handle == handle)
		{
			*link = entry->next;
			bool success = true;
			if (entry->font)
			{
				entry->font->busy = false;
				entry->font->size = entry->size;
				entry->font->failed = entry->failed;
			}
#if defined(OPENH2_NATIVE) && !defined(OPENH2_VERIFY_SEP27)
			else if (entry->type == _utility_file_auxilary && entry->writable)
				success = player_auxilary_finish(entry->cache, commit && !entry->failed && entry->size == entry->capacity);
#endif
			else if (entry->cache && entry->type != _utility_file_profile_copy)
				success = utility_file_close(entry->cache);
			SDL_free(entry);
			if (!success)
				SetLastError(ERROR_WRITE_FAULT);
			return success;
		}
	}
	SetLastError(ERROR_INVALID_HANDLE);
	return false;
}

BOOL CloseHandle(HANDLE handle)
{
	return close_file(handle, false);
}

#if defined(OPENH2_NATIVE) && !defined(OPENH2_VERIFY_SEP27)
/* The rename owns both streams until the profile is published or discarded. */
HANDLE player_profile_copy_handle(FILE *file, unsigned long size, bool writable)
{
	return add_file(NULL, file, size, writable ? 0 : size, false, _utility_file_profile_copy, NULL, writable);
}

HANDLE player_auxilary_write_handle(FILE *file, unsigned long capacity)
{
	return add_file(NULL, file, capacity, 0, false, _utility_file_auxilary, NULL, true);
}

BOOL close_auxilary_write(HANDLE handle, bool commit)
{
	return close_file(handle, commit);
}
#endif

unsigned long GetFileSize(HANDLE handle, unsigned long *high)
{
	c_dvd_lock lock;
	s_open_file *entry = get_file(handle);
	if (!entry)
		return INVALID_FILE_SIZE;
	if (high)
		*high = 0;
	return entry->size;
}

unsigned long SetFilePointer(HANDLE handle, long distance, long *high, unsigned long method)
{
	c_dvd_lock lock;
	s_open_file *entry = get_file(handle);
	if (!entry)
		return INVALID_SET_FILE_POINTER;

	Sint64 delta = high ? Sint64(*high) * 0x100000000LL + (unsigned long)distance : distance;
	Sint64 base = 0;
	if (method == FILE_CURRENT)
		base = entry->position;
	else if (method == FILE_END)
		base = entry->size;

	/* Bound the signed displacement before adding it to the cursor. */
	if (method > FILE_END || delta < -base || delta > entry->capacity - base ||
		base + delta == INVALID_SET_FILE_POINTER)
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return INVALID_SET_FILE_POINTER;
	}
	if (high)
		*high = 0;
	entry->position = (unsigned long)(base + delta);
	return entry->position;
}

BOOL ReadFile(HANDLE handle, void *buffer, unsigned long count, unsigned long *bytes_read, void *overlapped)
{
	c_dvd_lock lock;
	if (bytes_read)
		*bytes_read = 0;
	if (!bytes_read || !buffer || overlapped)
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return false;
	}
	s_open_file *entry = get_file(handle);
	if (!entry)
		return false;

	if (entry->font && entry->writable)
	{
		SetLastError(ERROR_ACCESS_DENIED);
		return false;
	}
	/* The caller decides whether a partial read at EOF satisfies the request. */
	unsigned long available = entry->position < entry->size ? entry->size - entry->position : 0;
	unsigned long size = count < available ? count : available;
	if (entry->cache)
	{
		if (!entry->failed && !fseek(entry->cache, entry->position, SEEK_SET))
		{
			*bytes_read = fread(buffer, 1, size, entry->cache);
			if (entry->type == _utility_file_map && !entry->position && !retail_cache_header_safe(buffer, *bytes_read))
			{
				*bytes_read = 0;
				SetLastError(ERROR_READ_FAULT);
				return false;
			}
			entry->position += *bytes_read;
			if (*bytes_read == size)
				return true;
		}
		/* The game writes defaults after a short read. A failed host
		   transfer must not let that write or resize destroy the file. */
		if (entry->type == _utility_file_preferences)
		{
			entry->failed = true;
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot read z-preferences.dat, preserving existing file");
		}
		SetLastError(ERROR_READ_FAULT);
		return false;
	}
	if (!dvd_read(entry->file->path, entry->position, buffer, size))
	{
		SetLastError(ERROR_READ_FAULT);
		return false;
	}
	*bytes_read = size;
	entry->position += size;
	return true;
}

BOOL WriteFile(HANDLE handle, void const *buffer, unsigned long count, unsigned long *bytes_written, void *overlapped)
{
	c_dvd_lock lock;
	if (bytes_written)
		*bytes_written = 0;
	s_open_file *entry = get_file(handle);
	if (!entry)
		return false;
	if (!entry->writable)
	{
		SetLastError(ERROR_ACCESS_DENIED);
		return false;
	}
	if (!bytes_written || !buffer || overlapped || count > entry->capacity - entry->position)
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return false;
	}
	if (!entry->failed && !fseek(entry->cache, entry->position, SEEK_SET))
	{
		*bytes_written = fwrite(buffer, 1, count, entry->cache);
		entry->position += *bytes_written;
		if (entry->size < entry->position)
			entry->size = entry->position;
		if (*bytes_written == count)
			return true;
	}
	entry->failed = true;
	SetLastError(ERROR_WRITE_FAULT);
	return false;
}

BOOL FlushFileBuffers(HANDLE handle)
{
	c_dvd_lock lock;
	s_open_file *entry = get_file(handle);
	if (!entry)
		return false;
	if (!entry->cache || entry->type == _utility_file_auxilary)
	{
		SetLastError(ERROR_ACCESS_DENIED);
		return false;
	}
	if (!entry->failed && utility_file_flush(entry->cache))
		return true;
	/* sep27 ignores the flush result. Don't let a later header write
	   publish a slot whose data could not be flushed. */
	entry->failed = true;
	SetLastError(ERROR_WRITE_FAULT);
	return false;
}
}
