/* ---------- headers */

#include "cseries/cseries.h"
#include "text/font_group.h"
#include "xbox/font_files.h"
#include "files/dvd.h"
#include "files/utility_drive.h"

/* ---------- constants */

static_assert(SDL_arraysize(utility_fonts) == 1 + k_maximum_font_index_count);
static_assert(sizeof(s_font_header) == 452);

/* sep27 text/font_group.cpp */
enum
{
	k_maximum_font_table_size = 2048,
	k_font_file_public_header_offset = 0x200
};

/* ---------- private code */

static s_dvd_file const *dvd_font(char const *name)
{
	if (!*name || strpbrk(name, ":/\\") || !strcmp(name, ".") || !strcmp(name, ".."))
		return NULL;
	char path[k_maximum_filename_length];
	if (SDL_snprintf(path, sizeof(path), "d:\\maps\\fonts\\%s", name) >= (int)sizeof(path))
		return NULL;
	return dvd_find_file(path);
}

/* ---------- public code */

/* The original copy loop folds case but the header loader compares exact
   names. Reject aliases before they can consume different indices. */
bool font_files_prepare(char const *table, char const *text)
{
	s_dvd_file const *source = dvd_font(table);
	if (!source || source->size != strlen(text) || !utility_font_prepare(0, table, source->size + 1))
		return false;
	char buffer[k_maximum_font_table_size];
	csstrnzcpy(buffer, text, sizeof(buffer));
	csstrtok_data data;
	long count = 0;
	long next = 1;
	for (char *name = csstrtok(buffer, "\t\n\r ", true, &data); name; name = csstrtok(NULL, "\t\n\r ", true, &data))
	{
		if (++count > k_public_font_id_count)
			return false;
		long index = 0;
		while (index < next && SDL_strcasecmp(utility_fonts[index].name, name))
			index++;
		if (!index || (index < next && strcmp(utility_fonts[index].name, name)))
			return false;
		if (index == next)
		{
			s_font_header header;
			source = dvd_font(name);
			if (!source || !dvd_read(source->path, k_font_file_public_header_offset, &header, sizeof(header)) ||
				(unsigned long)header.version != k_font_version || header.kerning_pair_count < 0 ||
				header.kerning_pair_count > k_font_maximum_number_of_kerning_pairs ||
				!utility_font_prepare(next, name, source->size))
				return false;
			next++;
		}
	}
	return count == k_public_font_id_count;
}

/* Compare the complete table including its added terminator, then each
   public header. Character data is read later by the font cache. */
bool font_files_cached(void)
{
	for (s_utility_font const &font : utility_fonts)
	{
		if (!font.file)
			break;
		if (!font.present || font.busy || font.failed || font.size != font.capacity)
			return false;
		bool table = &font == utility_fonts;
		unsigned long offset = table ? 0 : k_font_file_public_header_offset;
		unsigned long size = table ? font.size : sizeof(s_font_header);
		byte expected[k_maximum_font_table_size] = {};
		byte actual[sizeof(expected)];
		s_dvd_file const *source = dvd_font(font.name);
		unsigned long read_size = table ? size - 1 : size;
		if (!source || size > sizeof(expected) || !dvd_read(source->path, offset, expected, read_size) ||
			fseek(font.file, offset, SEEK_SET) || fread(actual, 1, size, font.file) != size ||
			memcmp(expected, actual, size))
			return false;
	}
	return utility_fonts[0].file != NULL;
}
