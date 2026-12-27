/* ---------- headers */

#include "retail.h"
#include "files/dvd.h"
#include "files/utility_drive.h"
#include <stddef.h>
#include <string.h>

/* ---------- types */

/* Only the fields used for startup. See TU 1.5 Debug s_cache_file_header. */
#pragma pack(push, 4)
struct s_retail_cache_header
{
	char header_signature[4];
	long version;
	long size;
	long compressed_file_padding;
	long tags_offset;
	long tags_header_size;
	long tag_data_size;
	long total_tags_size;
	char path[256];
	char build_number[32];
	short scenario_type;
	Uint8 unused142[0x32];
	Uint8 shared_map_usage[3];
	Uint8 pad177;
	Uint64 creation_date;
	Uint64 shared_creation_dates[3];
	char name[32];
	Uint8 unused1B8[0x644];
	char footer_signature[4];
};
#pragma pack(pop)

static_assert(sizeof(s_retail_cache_header) == 2048);
static_assert(offsetof(s_retail_cache_header, build_number) == 0x120);
static_assert(offsetof(s_retail_cache_header, shared_map_usage) == 0x174);
static_assert(offsetof(s_retail_cache_header, shared_creation_dates) == 0x180);

/* ---------- private code */

static bool verify_title(void)
{
	s_dvd_file const *file = dvd_find_file("D:\\default.xbe");
	if (!file)
		return false;
	Uint32 header[0x14C / 4];
	if (!dvd_read(file->path, 0, header, sizeof(header)))
		return false;
	Uint32 base = header[0x104 / 4];
	Uint32 size = header[0x108 / 4];
	Uint32 address = header[0x118 / 4];
	Uint32 offset = address - base;
	if (SDL_memcmp(header, "XBEH", 4) || size > file->size || address < base ||
		offset < sizeof(header) || offset > size || size - offset < 0xB0)
		return SDL_SetError("Invalid default.xbe certificate range");
	Uint32 certificate[3];
	if (!dvd_read(file->path, offset, certificate, sizeof(certificate)))
		return false;
	if (certificate[0] < 0xB0 || certificate[0] > size - offset || certificate[2] != 0x4D530064)
		return SDL_SetError("Invalid Halo 2 title certificate");
	return true;
}

/* TU 1.5 Debug cache_files_windows.cpp, indexed by e_scenario_type. */
static constexpr long maximum_sizes[] = { 0x11800000, 0x5000000, 0x5000000, 0xB400000, 0x20800000 };

static bool read_header(s_dvd_file const &file, s_retail_cache_header *header)
{
	static char const build[] = "02.09.27.09809";
	if (!dvd_read(file.path, 0, header, sizeof(*header)))
		return false;
	if (SDL_memcmp(header->header_signature, "daeh", 4) || SDL_memcmp(header->footer_signature, "toof", 4) ||
		header->version != 8 || SDL_memcmp(header->build_number, build, sizeof(build)) ||
		!memchr(header->name, 0, sizeof(header->name)))
		return SDL_SetError("Invalid cache header or incompatible build in %s", file.path);
	short type = header->scenario_type;
	if (type < 0 || type >= (short)SDL_arraysize(maximum_sizes) || header->size <= 0 ||
		header->size > maximum_sizes[type] || Uint32(header->size) != file.size)
		return SDL_SetError("Invalid scenario type or cache size in %s", file.path);
	if (header->tags_offset < long(sizeof(*header)) || header->tags_header_size < 32 ||
		header->tag_data_size < 0 ||
		Sint64(header->tags_offset) + header->tags_header_size + header->tag_data_size > header->size)
		return SDL_SetError("Invalid tag extent in %s", file.path);
	char signature[4];
	if (!dvd_read(file.path, header->tags_offset + 28, signature, sizeof(signature)))
		return false;
	if (SDL_memcmp(signature, "sgat", 4))
		return SDL_SetError("Invalid tags signature in %s", file.path);
	return true;
}

/* ---------- public code */

bool retail_mount_utility_drives(char const *directory)
{
	/* g_map_file_table puts both shared maps on Z: and the remaining four on N:. */
	static s_utility_slot const slots[] = {
		{ "z:\\cache000.map", maximum_sizes[3] }, { "z:\\cache001.map", maximum_sizes[4] },
		{ "n:\\cache002.map", maximum_sizes[2] }, { "n:\\cache003.map", maximum_sizes[1] },
		{ "n:\\cache004.map", maximum_sizes[0] }, { "n:\\cache005.map", maximum_sizes[0] }
	};
	return utility_drives_mount(directory, slots);
}

/* Persistent headers reach the game's string functions and bool array
   before we can trust either. Leave cache validity to the game. */
bool retail_cache_header_safe(void const *buffer, unsigned long size)
{
	if (size < sizeof(s_retail_cache_header))
		return true;
	s_retail_cache_header header;
	SDL_memcpy(&header, buffer, sizeof(header));
	for (Uint8 usage : header.shared_map_usage)
		if (usage > 1)
			return false;
	return memchr(header.path, 0, sizeof(header.path)) && memchr(header.name, 0, sizeof(header.name));
}

bool retail_verify(long *cache_count, long *shared_count)
{
	static char const *const shared_paths[] = {
		"D:\\maps\\mainmenu.map", "D:\\maps\\shared.map", "D:\\maps\\single_player_shared.map"
	};
	if (!verify_title())
		return false;

	Uint64 creation_dates[3];
	for (long i = 0; i < 3; i++)
	{
		if (!dvd_read(shared_paths[i], offsetof(s_retail_cache_header, creation_date), &creation_dates[i], 8))
			return false;
	}

	*cache_count = *shared_count = 0;
	for (long i = 0; i < dvd_file_count(); i++)
	{
		s_dvd_file const *file = dvd_get_file(i);
		if (SDL_strncasecmp(file->path, "D:\\maps\\", 8) ||
			SDL_strcasecmp(file->path + SDL_strlen(file->path) - 4, ".map"))
			continue;
		s_retail_cache_header header;
		if (!read_header(*file, &header))
			return false;
		(*cache_count)++;
		for (long j = 0; j < 3; j++)
		{
			if (!SDL_strcasecmp(file->path, shared_paths[j]) && header.scenario_type != 2 + j)
				return SDL_SetError("Wrong shared cache type in %s", file->path);
			if (!header.shared_map_usage[j])
				continue;
			if (header.shared_map_usage[j] != 1 || header.shared_creation_dates[j] != creation_dates[j])
				return SDL_SetError("Invalid shared reference from %s to %s", file->path, shared_paths[j]);
			(*shared_count)++;
		}
	}
	return true;
}
