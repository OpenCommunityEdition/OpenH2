/* ---------- headers */

#include "cseries/cseries.h"
#include "text/font_group.h"
#include "xbox/font_files.h"
#include "files/dvd.h"
#include "files/utility_drive.h"

/* ---------- constants */

static_assert(SDL_arraysize(utility_fonts) == 1 + k_maximum_font_index_count);
static_assert(sizeof(s_font_header) == 452);
static_assert(sizeof(s_font_character) == 16);

/* TU and sep27 text/font_group.cpp and text/font_cache.cpp */
enum
{
	k_maximum_font_table_size = 2048,
	k_font_file_public_header_offset = 0x200,
	k_font_file_header_size = 1024,
	k_font_file_character_index_count = 65536,
	k_font_file_characters_offset = k_font_file_header_size + k_font_file_character_index_count * sizeof(long)
};

/* ---------- globals */

/* Keep the validated bytes until the worker has finished loading the group. */
static char dvd_font_table[k_maximum_font_table_size];
static s_font_header dvd_font_headers[k_maximum_font_index_count];
static long dvd_font_count;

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

static bool font_header_valid(s_font_header const &header, unsigned long size)
{
	/* font_header_validate supplies the count and packed size limits.
	   Check both before computing the end of the character records. */
	if ((unsigned long)header.version != k_font_version ||
		header.character_count <= 0 || header.character_count >= MEG ||
		header.total_packed_character_size <= 0 || header.total_packed_character_size >= 128 * MEG ||
		header.kerning_pair_count < 0 || header.kerning_pair_count > k_font_maximum_number_of_kerning_pairs)
		return false;
	unsigned long pixels = k_font_file_characters_offset + header.character_count * sizeof(s_font_character);
	return pixels <= size && (unsigned long)header.total_packed_character_size <= size - pixels;
}

/* ---------- public code */

void font_files_reset(void)
{
	dvd_font_count = 0;
	memset(dvd_font_table, 0, sizeof(dvd_font_table));
	memset(dvd_font_headers, 0, sizeof(dvd_font_headers));
}

/* The original copy loop folds case but the header loader compares exact
   names. Reject aliases before they can consume different indices. */
bool font_files_prepare(char const *table, char const *text, bool allow_missing_ids)
{
	s_dvd_file const *source = dvd_font(table);
	if (!source || source->size >= sizeof(dvd_font_table) || source->size != strlen(text))
		return SDL_SetError("Invalid font table length in %s", table);
	if (!utility_font_prepare(0, table, source->size + 1))
		return false;
	memcpy(dvd_font_table, text, source->size + 1);
	char buffer[k_maximum_font_table_size];
	csstrnzcpy(buffer, text, sizeof(buffer));
	csstrtok_data data;
	long count = 0;
	long next = 1;
	for (char *name = csstrtok(buffer, "\t\n\r ", true, &data); name; name = csstrtok(NULL, "\t\n\r ", true, &data))
	{
		if (++count > k_public_font_id_count)
			return SDL_SetError("Too many font IDs in %s", table);
		long index = 0;
		while (index < next && SDL_strcasecmp(utility_fonts[index].name, name))
			index++;
		if (!index || (index < next && strcmp(utility_fonts[index].name, name)))
			return SDL_SetError("Conflicting file names in %s", table);
		if (index < next)
			continue;
		if (next > k_maximum_font_index_count)
			return SDL_SetError("Too many distinct fonts in %s", table);
		s_font_header &header = dvd_font_headers[next - 1];
		source = dvd_font(name);
		if (!source || !dvd_read(source->path, k_font_file_public_header_offset, &header, sizeof(header)) ||
			!font_header_valid(header, source->size))
			return SDL_SetError("Missing or invalid font at ID %ld in %s", count - 1, table);
		if (!utility_font_prepare(next, name, source->size))
			return false;
		next++;
	}
	if (!count || (!allow_missing_ids && count != k_public_font_id_count))
		return SDL_SetError("Missing font IDs in %s", table);
	dvd_font_count = next - 1;
	return true;
}

bool font_table_matches(char const *text, unsigned long size)
{
	return size && size == utility_fonts[0].capacity && size <= sizeof(dvd_font_table) &&
		!memcmp(text, dvd_font_table, size);
}

bool font_header_matches(long index, s_font_header const *header)
{
	return index >= 0 && index < dvd_font_count &&
		!memcmp(header, &dvd_font_headers[index], sizeof(*header));
}

/* Compare the complete table including its added terminator, then each
   public header. Character data is read later by the font cache. */
bool font_files_cached(void)
{
	for (long slot = 0; slot <= dvd_font_count; slot++)
	{
		s_utility_font const &font = utility_fonts[slot];
		if (!font.file || !font.present || font.busy || font.failed || font.size != font.capacity)
			return false;
		byte actual[k_maximum_font_table_size];
		void const *expected = slot ? (void const *)&dvd_font_headers[slot - 1] : dvd_font_table;
		long offset = slot ? k_font_file_public_header_offset : 0;
		unsigned long size = slot ? sizeof(s_font_header) : font.size;
		if (size > sizeof(actual) || fseek(font.file, offset, SEEK_SET) ||
			fread(actual, 1, size, font.file) != size || memcmp(actual, expected, size))
			return false;
	}
	return dvd_font_count > 0;
}
