/* ---------- headers */

#include "xbox/files.h"
#include "files/dvd.h"

#include <map>

/* ---------- types */

namespace xbox
{
struct s_open_file
{
	s_dvd_file const *file;
	unsigned long position;
	bool shared;
};

/* ---------- globals */

/* The game holds a four-byte token. Never reuse it on close or remount. */
static std::map<unsigned long, s_open_file> open_files;
static unsigned long next_handle = 1;
static thread_local unsigned long last_error;

/* ---------- private code */

static s_open_file *get_file(HANDLE handle)
{
	auto entry = open_files.find((unsigned long)handle);
	if (entry != open_files.end())
		return &entry->second;
	SetLastError(ERROR_INVALID_HANDLE);
	return NULL;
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

	s_dvd_file const *file = dvd_find_file(path);
	if (!file)
	{
		SetLastError(ERROR_FILE_NOT_FOUND);
		return INVALID_HANDLE_VALUE;
	}
	for (auto const &entry : open_files)
	{
		if (entry.second.file == file && (!entry.second.shared || !share_mode))
		{
			SetLastError(ERROR_SHARING_VIOLATION);
			return INVALID_HANDLE_VALUE;
		}
	}

	if (next_handle == (unsigned long)INVALID_HANDLE_VALUE)
	{
		SetLastError(ERROR_INVALID_HANDLE);
		return INVALID_HANDLE_VALUE;
	}
	unsigned long handle = next_handle++;
	open_files.emplace(handle, s_open_file{file, 0, share_mode != 0});
	return (HANDLE)handle;
}

void close_dvd_files(void)
{
	open_files.clear();
}

BOOL CloseHandle(HANDLE handle)
{
	if (open_files.erase((unsigned long)handle))
		return true;
	SetLastError(ERROR_INVALID_HANDLE);
	return false;
}

unsigned long GetFileSize(HANDLE handle, unsigned long *high)
{
	s_open_file *entry = get_file(handle);
	if (!entry)
		return INVALID_FILE_SIZE;
	if (high)
		*high = 0;
	return entry->file->size;
}

unsigned long SetFilePointer(HANDLE handle, long distance, long *high, unsigned long method)
{
	s_open_file *entry = get_file(handle);
	if (!entry)
		return INVALID_SET_FILE_POINTER;

	Sint64 delta = high ? Sint64(*high) * 0x100000000LL + (unsigned long)distance : distance;
	Sint64 base = 0;
	if (method == FILE_CURRENT)
		base = entry->position;
	else if (method == FILE_END)
		base = entry->file->size;

	/* Bound the signed displacement before adding it to the cursor. */
	if (method > FILE_END || delta < -base || delta > entry->file->size - base ||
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

	/* sep27 decides whether a partial read at EOF satisfies the request. */
	unsigned long available = entry->file->size - entry->position;
	unsigned long size = count < available ? count : available;
	if (!dvd_read(entry->file->path, entry->position, buffer, size))
	{
		SetLastError(ERROR_READ_FAULT);
		return false;
	}
	*bytes_read = size;
	entry->position += size;
	return true;
}
}
