/* ---------- headers */

#include "tag_files/files.h"
#include "files/dvd.h"
#include "files/player_storage.h"
#include "files/utility_drive.h"

#include <stdexcept>

static_assert(sizeof(s_file_last_modification_date) == sizeof(Uint64));

/* ---------- private code */

static bool font_directory(char const *path)
{
	return !SDL_strcasecmp(path, "z:\\fonts\\") || !SDL_strcasecmp(path, "z:\\fonts");
}

/* ---------- public code */

bool file_exists(s_file_reference const *file)
{
	char path[k_maximum_filename_length];
	file_reference_get_fullpath(file, path);
	if (font_directory(path))
		return utility_font_directory;
	if (utility_saved_games_directory(path))
		return true;
	if (!SDL_strncasecmp(path, "u:", 2))
	{
#ifndef OPENH2_VERIFY_SEP27
		return player_profile_exists(path) || player_variant_exists(path);
#else
		return player_profile_exists(path);
#endif
	}
	s_utility_font *font = utility_font_find(path);
	return font ? font->present : dvd_find_file(path) != NULL;
}

bool file_create(s_file_reference *file)
{
	char path[k_maximum_filename_length];
	file_reference_get_fullpath(file, path);
	if (!SDL_strncasecmp(path, "u:", 2))
		return player_profile_create(path);
	if (utility_font_directory || !utility_fonts[0].file || !font_directory(path))
		return false;
	utility_font_directory = true;
	return true;
}

bool file_delete(s_file_reference *file)
{
	char path[k_maximum_filename_length];
	s_utility_font *font = utility_font_find(file_reference_get_fullpath(file, path));
	if (!font || !font->present || font->busy || !utility_file_resize(font->file, 0))
		return false;
	font->present = false;
	font->size = 0;
	return true;
}

void get_current_file_time(s_file_last_modification_date *date)
{
	SDL_Time now;
	Uint32 time[2];
	if (!SDL_GetCurrentTime(&now))
		throw std::runtime_error(SDL_GetError());
	SDL_TimeToWindows(now, time, time + 1);
	csmemcpy(date, time, sizeof(time));
}

/* XDVDFS supplies one creation time for the volume. */
bool file_get_last_modification_date(s_file_reference const *file, s_file_last_modification_date *date)
{
	char path[k_maximum_filename_length];
	if (!dvd_find_file(file_reference_get_fullpath(file, path)))
		return false;
	Uint64 value = dvd_creation_date();
	memcpy(date, &value, sizeof(value));
	return true;
}

int file_compare_last_modification_dates(s_file_last_modification_date const *a, s_file_last_modification_date const *b)
{
	Uint64 left, right;
	memcpy(&left, a, sizeof(left));
	memcpy(&right, b, sizeof(right));
	return (left > right) - (left < right);
}

/* Enumerate only the mounted files, never the host directory. */
void find_files_start(s_find_file_data *search, unsigned long flags, s_file_reference const *directory)
{
	char path[k_maximum_filename_length];
	if (!flags && utility_font_directory && font_directory(file_reference_get_fullpath(directory, path)))
		search->data[0] = 0;
	else
		find_files_end(search);
}

bool find_files_next(s_find_file_data *search, s_file_reference *file, s_file_last_modification_date *date)
{
	while ((unsigned char)search->data[0] < SDL_arraysize(utility_fonts))
	{
		s_utility_font const &font = utility_fonts[(unsigned char)search->data[0]++];
		if (font.present)
		{
			file_reference_create_from_path(file, "z:\\fonts\\", true);
			file_reference_set_name(file, font.name);
			if (date)
				memset(date, 0, sizeof(*date));
			return true;
		}
	}
	return false;
}

void find_files_end(s_find_file_data *search)
{
	search->data[0] = SDL_arraysize(utility_fonts);
}
