/* ---------- headers */

#include "dvd.h"
#include "xbox/files.h"

/* ---------- constants */

enum
{
	k_sector_size = 2048,
	k_maximum_entries = 4096,
	k_maximum_directories = 256
};

/* ---------- types */

struct s_dvd
{
	SDL_Mutex *mutex;
	SDL_IOStream *stream;
	Sint64 size;
	Sint64 partition;
	Uint64 creation_date;
	long file_count;
	long directory_count;
	s_dvd_file files[k_maximum_entries];
	s_dvd_file directories[k_maximum_directories];
};

/* ---------- globals */

static s_dvd *dvd;

/* ---------- private code */

static bool read_at(Sint64 position, void *buffer, Uint32 size)
{
	if (position + size > dvd->size || SDL_SeekIO(dvd->stream, position, SDL_IO_SEEK_SET) != position ||
		SDL_ReadIO(dvd->stream, buffer, size) != size)
		return SDL_SetError("Short DVD read at %" SDL_PRIs64, position);
	return true;
}

static bool valid_extent(s_dvd_file const &file, s_dvd_file const &other)
{
	if (!SDL_strcasecmp(file.path, other.path))
		return false;
	return !file.size || !other.size || file.offset >= other.offset + other.size ||
		file.offset + file.size <= other.offset;
}

static bool add_entry(s_dvd_file &file, Uint32 sector, bool directory)
{
	file.offset = dvd->partition + Sint64(sector) * k_sector_size;
	if (file.offset + file.size > dvd->size ||
		(file.size && file.offset < dvd->partition + 33 * k_sector_size &&
		 file.offset + file.size > dvd->partition + 32 * k_sector_size))
		return SDL_SetError("Invalid DVD extent for %s", file.path);
	if (dvd->file_count + dvd->directory_count >= k_maximum_entries)
		return SDL_SetError("Too many DVD entries");

	for (long i = 0; i < dvd->directory_count; i++)
		if (!valid_extent(file, dvd->directories[i]))
			return SDL_SetError("Repeated DVD directory or overlapping extent for %s", file.path);
	for (long i = 0; i < dvd->file_count; i++)
		if (!valid_extent(file, dvd->files[i]))
			return SDL_SetError("Duplicate DVD path or overlapping extent for %s", file.path);

	if (directory)
	{
		if (dvd->directory_count >= k_maximum_directories || !file.size || file.size > 1024 * 1024)
			return SDL_SetError("Invalid DVD directory size or count for %s", file.path);
		dvd->directories[dvd->directory_count++] = file;
	}
	else
		dvd->files[dvd->file_count++] = file;
	return true;
}

static bool read_directory(s_dvd_file const &directory, Uint8 *table)
{
	if (!read_at(directory.offset, table, directory.size))
		return false;

	/* XDVDFS child links count four-byte words from the start of this directory. */
	Uint16 pending[k_maximum_entries] = {};
	bool occupied[65536] = {};
	long count = 1;
	while (count)
	{
		Uint16 word = pending[--count];
		Uint32 offset = word * 4;
		if (offset + 14 > directory.size)
			return SDL_SetError("Invalid DVD directory tree in %s", directory.path);
		Uint8 const *entry = table + offset;
		Uint32 length = entry[13];
		size_t prefix = SDL_strlen(directory.path);
		if (!length || offset + 14 + length > directory.size || prefix + 1 + length >= sizeof(s_dvd_file::path))
			return SDL_SetError("Invalid DVD filename length in %s", directory.path);
		for (Uint32 i = word; i < SDL_arraysize(occupied) && i * 4 < offset + 14 + length; i++)
		{
			if (occupied[i])
				return SDL_SetError("Repeated or overlapping DVD directory entry in %s", directory.path);
			occupied[i] = true;
		}
		Uint16 children[2];
		Uint32 sector;
		s_dvd_file file = {};
		SDL_memcpy(children, entry, sizeof(children));
		SDL_memcpy(&sector, entry + 4, 4);
		SDL_memcpy(&file.size, entry + 8, 4);
		for (Uint16 child : children)
		{
			if (child)
			{
				if (count >= k_maximum_entries)
					return SDL_SetError("Too many DVD directory links");
				pending[count++] = child;
			}
		}

		SDL_memcpy(file.path, directory.path, prefix);
		file.path[prefix] = '\\';
		char *name = file.path + prefix + 1;
		for (Uint32 i = 0; i < length; i++)
		{
			Uint8 c = entry[14 + i];
			if (c < 32 || c >= 127 || c == '/' || c == '\\' || c == ':')
				return SDL_SetError("Invalid DVD filename in %s", directory.path);
			name[i] = char(c);
		}
		if (!SDL_strcmp(name, ".") || !SDL_strcmp(name, ".."))
			return SDL_SetError("Invalid DVD path in %s", directory.path);
		if (!add_entry(file, sector, (entry[12] & 0x10) != 0))
			return false;
	}
	return true;
}

static bool read_volume(void)
{
	static char const magic[] = "MICROSOFT*XBOX*MEDIA";
	static Sint64 const partitions[] = { 0, 0x18300000 };
	Uint8 header[k_sector_size];
	for (Sint64 partition : partitions)
	{
		Sint64 descriptor = partition + 32 * k_sector_size;
		if (descriptor + k_sector_size > dvd->size)
			continue;
		if (!read_at(descriptor, header, sizeof(header)))
			return false;
		if (SDL_memcmp(header, magic, 20) || SDL_memcmp(header + k_sector_size - 20, magic, 20))
			continue;

		dvd->partition = partition;
		Uint32 sector;
		s_dvd_file root = { "D:", 0, 0 };
		SDL_memcpy(&sector, header + 20, 4);
		SDL_memcpy(&root.size, header + 24, 4);
		SDL_memcpy(&dvd->creation_date, header + 28, sizeof(dvd->creation_date));
		if (!add_entry(root, sector, true))
			return false;
		for (long i = 0; i < dvd->directory_count; i++)
		{
			s_dvd_file const &directory = dvd->directories[i];
			Uint8 *table = (Uint8 *)SDL_malloc(directory.size);
			bool success = table && read_directory(directory, table);
			SDL_free(table);
			if (!success)
				return false;
		}
		return true;
	}
	return SDL_SetError("Missing XDVDFS volume descriptor");
}

/* ---------- public code */

c_dvd_lock::c_dvd_lock() : mutex(dvd ? dvd->mutex : NULL)
{
	if (mutex)
		SDL_LockMutex(mutex);
}

c_dvd_lock::~c_dvd_lock()
{
	if (mutex)
		SDL_UnlockMutex(mutex);
}

bool dvd_open(char const *image)
{
	if (dvd)
		return SDL_SetError("DVD already open");
	SDL_PathInfo info;
	if (!image || !SDL_GetPathInfo(image, &info) || info.type != SDL_PATHTYPE_FILE)
		return SDL_SetError("Expected a local DVD image file");
	dvd = (s_dvd *)SDL_calloc(1, sizeof(s_dvd));
	if (!dvd)
		return false;
	dvd->mutex = SDL_CreateMutex();
	if (dvd->mutex)
		dvd->stream = SDL_IOFromFile(image, "rb");
	if (dvd->stream)
	{
		dvd->size = SDL_GetIOSize(dvd->stream);
		if (dvd->size >= 0 && read_volume())
			return true;
	}
	dvd_close();
	return false;
}

void dvd_close(void)
{
	xbox::close_dvd_files();
	if (dvd && dvd->stream)
		SDL_CloseIO(dvd->stream);
	if (dvd)
		SDL_DestroyMutex(dvd->mutex);
	SDL_free(dvd);
	dvd = NULL;
}

long dvd_file_count(void)
{
	return dvd ? dvd->file_count : 0;
}

Uint64 dvd_creation_date(void)
{
	return dvd ? dvd->creation_date : 0;
}

s_dvd_file const *dvd_get_file(long index)
{
	return index >= 0 && index < dvd_file_count() ? &dvd->files[index] : NULL;
}

s_dvd_file const *dvd_find_file(char const *path)
{
	char name[sizeof(s_dvd_file::path)];
	if (!dvd || !path || SDL_strlcpy(name, path, sizeof(name)) >= sizeof(name))
	{
		SDL_SetError("Invalid DVD path or no image open");
		return NULL;
	}
	for (char *c = name; *c; c++)
	{
		if (Uint8(*c) >= 127)
		{
			SDL_SetError("Expected an ASCII DVD path");
			return NULL;
		}
		if (*c == '/')
			*c = '\\';
	}

	for (long i = 0; i < dvd->file_count; i++)
		if (!SDL_strcasecmp(dvd->files[i].path, name))
			return &dvd->files[i];
	SDL_SetError("Missing DVD file %s", name);
	return NULL;
}

bool dvd_read(char const *path, Uint32 offset, void *buffer, Uint32 size)
{
	c_dvd_lock lock;
	s_dvd_file const *file = dvd_find_file(path);
	if (!file)
		return false;
	if (!buffer || offset > file->size || size > file->size - offset)
		return SDL_SetError("Invalid read range for %s", path);
	return !size || read_at(file->offset + offset, buffer, size);
}
