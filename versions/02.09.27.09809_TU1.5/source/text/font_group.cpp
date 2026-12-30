/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "interface/damaged_media.h"
#include "main/game_preferences.h"
#include "memory/static_arrays.h"
#include "tag_files/files.h"
#include "text/font_cache.h"
#include "text/font_fallback.h"
#include "text/font_group.h"

#ifdef OPENH2_NATIVE
/* port: use the mounted disc and utility files for the original font reads. */
#include "xbox/files.h"
#include "xbox/font_files.h"
#include <string.h>
using namespace xbox;
#else
#include <xtl.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\text\\font_group.cpp"

enum
{
	k_maximum_font_name = 31,
	k_maximum_font_table_size = 2048,
	k_font_file_public_header_offset = 0x200,
	k_default_font_line_height_pixels = 10
};

/* A pixel has 12 bits of color, and an alpha of which only the upper 3 bits are kept. */
enum
{
	k_font_pixel_color_mask = 0xFFF,
	k_font_pixel_alpha_shift = 13,
	k_font_pixel_alpha_mask = 0x7,
	k_font_pixel_transparent = 0x0,
	k_font_pixel_opaque = 0x7,
	k_font_pixel_opaque_alpha = (k_font_pixel_opaque << k_font_pixel_alpha_shift) | ((k_font_pixel_opaque & 1) << (k_font_pixel_alpha_shift - 1))
};

/* The upper 2 bits of a packed byte. */
enum e_font_character_pack_mode
{
	/* The lower 6 bits are the length of the run. A transparent run of no length is a new color. */
	_font_character_pack_rle_0 = 0,
	_font_character_pack_rle_1,

	/* a pixel, and a short run after it */
	_font_character_pack_single,

	/* two pixels */
	_font_character_pack_double,

	k_font_character_pack_mode_shift = 6,
	k_font_character_pack_mode_mask = 0x3,
	k_font_character_pack_run_length_mask = 0x3F
};

/* The run after a single pixel: its length and its alpha. */
enum e_pack_single_extra
{
	_pack_single_extra_normal = 0,
	_pack_single_extra_4_7,
	_pack_single_extra_3_7,
	_pack_single_extra_2_7,
	_pack_single_extra_5_0,
	_pack_single_extra_4_0,
	_pack_single_extra_3_0,
	_pack_single_extra_2_0
};

/* ---------- types */

struct s_font_header_global
{
	s_font_header public_header;
	s_file_handle file;
	bool volatile loading_finished;
	bool loading_started;
	long task_id;
};

struct font_load_task
{
	e_font_index font;
	long unused;
	char filename[k_maximum_font_name + 1];
};

/* ---------- prototypes */

static char *get_font_table_name(char *font_table_name, long size);
static bool cache_files_copy_fonts(void);
static e_language get_font_table_language(void);
static void get_dvd_font_directory(s_file_reference *file_reference);
static void get_hard_drive_font_directory(s_file_reference *file_reference);
static long get_font_file_references(char const *text, s_file_reference const *directory, s_file_reference *references, long maximum_reference_count);
static bool get_font_modification_date(s_file_last_modification_date *modification_date);
static bool read_font_table(s_file_reference *file, long size, char *text);
static void font_load(e_font_index font, char const *filename, bool blocking);
static e_async_completion font_load_callback(s_async_task *in_task);
static s_font_header const *font_get_header_internal(e_font_index internal_index);
static byte encode_pixel(word character);
static long get_run_length(word pen_color, word *src, long max, bool valid_encoding_only);
static word decode_pixel(word pen_color, byte quantized_pixel);

/* ---------- globals */

char const *k_hard_drive_font_directory = "z:\\fonts\\";
char const *k_dvd_font_directory = "d:\\maps\\fonts\\";

static e_language g_font_table_language = _language_invalid;
static e_font_index g_font_indices[k_public_font_id_count];
static s_font_header_global font_header_globals[k_maximum_font_index_count];
static bool g_fonts_initialized;

/* ---------- code */

void font_initialize_emergancy(void)
{
	font_cache_flush();

	for (long font = 0; font < NUMBEROF(g_font_indices); font++)
	{
		g_font_indices[font] = _font_index_fallback;
	}
}

#ifdef OPENH2_NATIVE
/* port: the utility copy stores a terminator inside the async read limit.
   Check both the public IDs and the distinct files before loading. */
static bool font_table_valid(char const *text, unsigned long length)
{
	if (!length || length >= k_maximum_font_table_size - 1 || memchr(text, 0, length))
		return false;

	char buffer[k_maximum_font_table_size];
	csmemcpy(buffer, text, length);
	buffer[length] = 0;
	char const *names[k_maximum_font_index_count];
	long files = 0;
	long count = 0;
	csstrtok_data data;
	for (char *name = csstrtok(buffer, "\t\n\r ", true, &data); name; name = csstrtok(NULL, "\t\n\r ", true, &data))
	{
		if (++count > k_public_font_id_count || strlen(name) > k_maximum_font_name ||
			strpbrk(name, ":/\\") || !strcmp(name, ".") || !strcmp(name, ".."))
			return false;

		long index = 0;
		while (index < files && csstricmp(name, names[index]))
			index++;
		if (index == files)
		{
			if (files == k_maximum_font_index_count)
				return false;
			names[files++] = name;
		}
		else if (strcmp(name, names[index]))
		{
			/* The copy loop folds case. The font ID lookup compares exact names. */
			return false;
		}
	}
	return count != 0;
}

/* port: the character records follow the complete index, then the packed pixels. */
static bool font_file_valid(s_font_header const &header, unsigned long size)
{
	if (size == INVALID_FILE_SIZE || (unsigned long)header.version != k_font_version ||
		header.character_count <= 0 || header.character_count >= MEG ||
		header.total_packed_character_size <= 0 || header.total_packed_character_size >= 128 * MEG ||
		header.kerning_pair_count < 0 || header.kerning_pair_count > k_font_maximum_number_of_kerning_pairs)
		return false;
	unsigned long const characters = 0x40400; /* k_font_file_characters_offset in font_cache.cpp */
	unsigned long pixels = characters + header.character_count * sizeof(s_font_character);
	return pixels <= size && (unsigned long)header.total_packed_character_size <= size - pixels;
}

/* port: blocking loads own their file until shutdown or a later load fails. */
static void font_close_files(void)
{
	for (long index = 0; index < NUMBEROF(font_header_globals); index++)
	{
		s_font_header_global *header = &font_header_globals[index];
		if (header->loading_started && file_handle_is_valid(header->file))
			CloseHandle(header->file.handle);
	}
	for (long index = 0; index < NUMBEROF(g_font_indices); index++)
		g_font_indices[index] = _font_index_fallback;
	g_fonts_initialized = false;
}

/* port: an interrupted shell can skip font_dispose. The next disc may have a different table. */
void font_reset(void)
{
	/* port: the worker has joined even if the shell skipped font_dispose. */
	font_cache_delete();
	font_close_files();
	csmemset(font_header_globals, 0, sizeof(font_header_globals));
	g_font_table_language = _language_invalid;
	font_files_reset();
}

/* port: keep the fallback cache usable if the host returns from a media error. */
static void font_load_failed(void)
{
	font_close_files();
	csmemset(font_header_globals, 0, sizeof(font_header_globals));
	font_invalidate_cached_fonts();
	damaged_media_halt_and_display_error();
	font_cache_new();
}
#endif

void font_initialize(void)
{
	bool success = true;

	for (long font = 0; font < NUMBEROF(g_font_indices); font++)
	{
		g_font_indices[font] = _font_index_fallback;
	}

	if (!g_fonts_initialized)
	{
		csmemset(font_header_globals, 0, sizeof(font_header_globals));

		success = cache_files_copy_fonts();
		if (!success)
		{
#ifdef OPENH2_NATIVE
			/* port: never use an older table after copy failure. */
			font_load_failed();
			return;
#else
			damaged_media_halt_and_display_error();
#endif
		}

		c_static_string<256> full_file_name;
		char font_table_name[256];
		char buffer[k_maximum_font_table_size];
		bool volatile async_success;
		unsigned long volatile file_size;
		bool volatile done;

		get_font_table_name(font_table_name, sizeof(font_table_name));
		full_file_name.set(k_hard_drive_font_directory);
		full_file_name.append(font_table_name);
		async_read_entire_file(full_file_name, buffer, sizeof(buffer) - 1, &file_size, _async_category_text, _async_priority_blocking_generic, &async_success, &done);
		async_yield_until_done_attributed(&done, false, _yield_for_font_cache);

#ifdef OPENH2_NATIVE
		/* port: the utility copy includes the terminator and the read can be truncated. */
		if (!async_success || !file_size || file_size > sizeof(buffer) - 1 ||
			buffer[file_size - 1] || !font_table_valid(buffer, file_size - 1) || !font_table_matches(buffer, file_size))
		{
			font_load_failed();
			return;
		}
#endif
		if (async_success)
		{
			long font_table_index = 0;
			e_font_index internal_font_index = _first_font_index;
			char *font_name_table[k_public_font_id_count] = { NULL };
			csstrtok_data data;
			char *font_name;

			file_size = MIN(file_size, sizeof(buffer) - 1);
			buffer[file_size] = '\0';

			for (font_name = csstrtok(buffer, "\t\n\r ", true, &data); font_name; font_name = csstrtok(NULL, "\t\n\r ", true, &data))
			{
				char *name = font_name;
				long duplicate_index = NONE;

				if (font_table_index < k_public_font_id_count)
				{
					font_name_table[font_table_index] = name;

					for (long index = 0; index < font_table_index; index++)
					{
						if (strcmp(name, font_name_table[index]) == 0)
						{
							duplicate_index = index;
							break;
						}
					}

					if (duplicate_index != NONE)
					{
						g_font_indices[font_table_index] = g_font_indices[duplicate_index];
					}
					else
					{
						g_font_indices[font_table_index] = internal_font_index;
						font_load(internal_font_index, name, true);
#ifdef OPENH2_NATIVE
						/* port: discard partial font assignments after a failed blocking read. */
						if (!font_header_globals[internal_font_index].loading_started ||
							!font_header_matches(internal_font_index, &font_header_globals[internal_font_index].public_header))
						{
							font_load_failed();
							return;
						}
#endif
						internal_font_index++;
					}

					font_table_index++;
				}
			}
		}
		else
		{
			match_vwarn(THIS_FILE, 601, false, "NO FONTS (or you need to set your working directory!) - failed to load maps\\fonts\\font_table.txt");
		}

		g_fonts_initialized = true;
	}

	font_cache_new();
}

static char *get_font_table_name(char *font_table_name, long size)
{
	c_static_string<256> name;
	char const *table_name = "font_table";
	char const *extension = ".txt";
	char const *language_suffix = get_current_language_suffix();

	if (g_font_table_language != _language_english)
	{
		name.set(table_name);
		if (*language_suffix)
		{
			name.append("_");
			name.append(language_suffix);
		}
		name.append(extension);

		if (g_font_table_language == _language_invalid)
		{
			c_static_string<256> path;
			s_file_reference file_reference;

			path.set(k_dvd_font_directory);
			path.append(name.get_string());
			file_reference_create_from_path(&file_reference, path.get_string(), false);

			if (file_exists(&file_reference))
			{
				g_font_table_language = get_current_language();
			}
			else
			{
				g_font_table_language = _language_english;
			}
		}
	}

	if (g_font_table_language == _language_english)
	{
		name.set(table_name);
		name.append(extension);
	}

	csstrnzcpy(font_table_name, name.get_string(), size);

	return font_table_name;
}

static bool cache_files_copy_fonts(void)
{
	bool success = true;
	s_file_reference dvd_font_directory;
	s_file_last_modification_date font_modification_date;
	s_file_reference dvd_font_table_reference;
	char font_table_name[256];
	s_file_last_modification_date last_modification_date;
	bool copy_fonts;
	s_file_reference hard_drive_font_directory;
	e_language last_font_language;

	get_dvd_font_directory(&dvd_font_directory);
	get_hard_drive_font_directory(&hard_drive_font_directory);
	file_reference_copy(&dvd_font_table_reference, &dvd_font_directory);
	get_font_table_name(font_table_name, sizeof(font_table_name));
	file_reference_set_name(&dvd_font_table_reference, font_table_name);

	success = get_font_modification_date(&font_modification_date);
	if (!success)
	{
		goto cleanup;
	}

	global_preferences_get_last_fonts_modification_date(&last_modification_date);
	last_font_language = global_preferences_get_last_font_language();
	copy_fonts = file_compare_last_modification_dates(&last_modification_date, &font_modification_date) != 0;
	copy_fonts = copy_fonts || last_font_language != get_font_table_language();
#ifdef OPENH2_NATIVE
	/* port: a desktop cache can be removed separately from the preferences. */
	copy_fonts = copy_fonts || !font_files_cached();
#endif

	if (copy_fonts)
	{
		char font_table_buffer[k_maximum_font_table_size];
		s_file_reference dvd_font_files[k_public_font_id_count];
		s_file_reference hard_drive_font_files[k_public_font_id_count];
		long copy_count;
		long hard_drive_font_file_count;

		font_invalidate_cached_fonts();
		global_preferences_flush();

		success = read_font_table(&dvd_font_table_reference, sizeof(font_table_buffer), font_table_buffer);
		if (!success)
		{
			goto cleanup;
		}

		copy_count = get_font_file_references(font_table_buffer, &dvd_font_directory, dvd_font_files, NUMBEROF(dvd_font_files));
		hard_drive_font_file_count = get_font_file_references(font_table_buffer, &hard_drive_font_directory, hard_drive_font_files, NUMBEROF(hard_drive_font_files));
		match_assert(THIS_FILE, 384, copy_count == hard_drive_font_file_count);

		if (file_exists(&hard_drive_font_directory))
		{
			s_file_reference old_files[k_public_font_id_count];
			long old_file_count = find_files(0, &hard_drive_font_directory, NUMBEROF(old_files), old_files);

			for (long index = 0; index < old_file_count; index++)
			{
				bool deleted = file_delete(&old_files[index]);

				match_assert(THIS_FILE, 396, deleted);
			}
		}
		else
		{
			file_create(&hard_drive_font_directory);
		}

		{
			c_static_string<256> font_table_path;
			s_file_reference file_reference;
			char hard_drive_font_table_name[256];
			s_file_handle file_handle;
			long bytes_written;
			bool done;

			get_font_table_name(hard_drive_font_table_name, sizeof(hard_drive_font_table_name));
			font_table_path.set(k_hard_drive_font_directory);
			font_table_path.append(hard_drive_font_table_name);
			file_reference_create_from_path(&file_reference, font_table_path.get_string(), false);
			async_create_file_from_reference_blocking(&file_reference, FLAG(_permission_write_bit), _open_disposition_create_new, FLAG(_file_flag_sequential_scan_bit), _async_category_text, &file_handle);

			match_assert(THIS_FILE, 426, strlen("") == 0);
			async_write_position(file_handle, font_table_buffer, strlen(font_table_buffer) + 1, 0, _async_category_text, _async_priority_blocking_generic, &bytes_written, &done);
			async_yield_until_done_attributed(&done, false, _yield_for_font_cache);
			async_flush_file_blocking(file_handle, _async_category_text);
			async_close_file(file_handle, _async_category_text, _async_priority_blocking_generic, &done);
			async_yield_until_done_attributed(&done, false, _yield_for_font_cache);
		}

		for (long index = 0; index < copy_count; index++)
		{
			s_file_handle source_file;
			s_file_handle destination_file;
			bool done;

			async_create_file_from_reference_blocking(&dvd_font_files[index], FLAG(_permission_read_bit), _open_disposition_open_existing, FLAG(_file_flag_sequential_scan_bit), _async_category_text, &source_file);
			success = file_handle_is_valid(source_file);
			if (!success)
			{
				goto cleanup;
			}

			async_create_file_from_reference_blocking(&hard_drive_font_files[index], FLAG(_permission_write_bit), _open_disposition_create_new, FLAG(_file_flag_sequential_scan_bit), _async_category_text, &destination_file);
			success = file_handle_is_valid(destination_file);
			if (!success)
			{
				goto cleanup;
			}

			success = async_copy_file_from_existing_file_blocking(source_file, destination_file, _async_category_text);
			if (!success)
			{
				goto cleanup;
			}

			async_flush_file_blocking(destination_file, _async_category_text);
			async_close_file(source_file, _async_category_text, _async_priority_blocking_generic, &done);
			async_yield_until_done_attributed(&done, false, _yield_for_font_cache);
			async_close_file(destination_file, _async_category_text, _async_priority_blocking_generic, &done);
			async_yield_until_done_attributed(&done, false, _yield_for_font_cache);
		}

#ifdef OPENH2_NATIVE
		/* port: publish the new date only after the host has the complete set. */
		success = font_files_cached();
		if (!success)
			goto cleanup;
#endif
		global_preferences_set_last_font_language(get_font_table_language());
		global_preferences_set_last_fonts_modification_date(&font_modification_date);
	}

cleanup:
	if (!success)
	{
		font_invalidate_cached_fonts();
		global_preferences_flush();
	}

	return success;
}

static e_language get_font_table_language(void)
{
	if (g_font_table_language == _language_invalid)
	{
		char font_table_name[256];

		get_font_table_name(font_table_name, sizeof(font_table_name));
		match_assert(THIS_FILE, 126, g_font_table_language != _language_invalid);
	}

	return g_font_table_language;
}

static void get_dvd_font_directory(s_file_reference *file_reference)
{
	char path[256];

	csnzprintf(path, sizeof(path), "%sfonts\\", cache_files_map_directory());
	file_reference_create_from_path(file_reference, path, true);
}

static void get_hard_drive_font_directory(s_file_reference *file_reference)
{
	file_reference_create_from_path(file_reference, k_hard_drive_font_directory, true);
}

/* The font table lists a font file for every font id. The files that are listed twice are returned once. */
static long get_font_file_references(char const *text, s_file_reference const *directory, s_file_reference *references, long maximum_reference_count)
{
	long font_file_count = 0;
	csstrtok_data data;
	long const k_maximum_font_count = k_public_font_id_count;
	char *names[k_maximum_font_count];
	char buffer[k_maximum_font_table_size];

	match_assert(THIS_FILE, 190, strlen(text) < k_maximum_font_table_size);
	csstrnzcpy(buffer, text, sizeof(buffer));

	for (char *name = csstrtok(buffer, "\t\n\r ", true, &data); name; name = csstrtok(NULL, "\t\n\r ", true, &data))
	{
		bool duplicate = false;

		for (long index = 0; index < MIN(font_file_count, k_maximum_font_count); index++)
		{
			csstrnlwr(name, 256);
			if (strcmp(names[index], name) == 0)
			{
				match_assert(THIS_FILE, 203, !duplicate);
				duplicate = true;
			}
		}

		if (!duplicate && font_file_count < k_maximum_font_count)
		{
			names[font_file_count] = name;
			if (font_file_count < maximum_reference_count)
			{
				file_reference_copy(&references[font_file_count], directory);
				file_reference_set_name(&references[font_file_count], name);
			}
			font_file_count++;
		}
	}

	return font_file_count;
}

/* The date of the newest of the font table and the files it lists. */
static bool get_font_modification_date(s_file_last_modification_date *modification_date)
{
	s_file_reference dvd_font_directory;
	s_file_reference font_table_file;
	bool success;
	char font_table_name[256];

	match_assert(THIS_FILE, 237, modification_date != NULL);

	/* an original bug: this is the size of the pointer, so only half of the date is cleared */
	csmemset(modification_date, 0, sizeof(modification_date));
	get_dvd_font_directory(&dvd_font_directory);
	file_reference_copy(&font_table_file, &dvd_font_directory);
	get_font_table_name(font_table_name, sizeof(font_table_name));
	file_reference_set_name(&font_table_file, font_table_name);

	success = file_get_last_modification_date(&font_table_file, modification_date);
	if (success)
	{
		char text[k_maximum_font_table_size];

		success = read_font_table(&font_table_file, sizeof(text), text);
#ifdef OPENH2_NATIVE
		/* port: prepare the utility slots from the disc. Unlisted IDs keep their fallback. */
		if (success)
			success = font_files_prepare(font_table_name, text, true);
#endif
		if (success)
		{
			s_file_reference font_file_references[k_public_font_id_count];
			long font_file_count = get_font_file_references(text, &dvd_font_directory, font_file_references, NUMBEROF(font_file_references));

			for (long index = 0; index < font_file_count; index++)
			{
				s_file_last_modification_date file_modification_date;

				success = file_get_last_modification_date(&font_file_references[index], &file_modification_date);
				if (!success)
				{
					error(_error_silent, "failed to find a font referenced by the font_table");
					break;
				}

				if (file_compare_last_modification_dates(modification_date, &file_modification_date) < 0)
				{
					*modification_date = file_modification_date;
				}
			}
		}
	}

	return success;
}

static bool read_font_table(s_file_reference *file, long size, char *text)
{
	bool success = false;
	long bytes_read = 0;
	s_file_handle file_handle;

	async_create_file_from_reference_blocking(file, FLAG(_permission_read_bit), _open_disposition_open_existing, FLAG(_file_flag_sequential_scan_bit), _async_category_text, &file_handle);
	if (file_handle_is_valid(file_handle))
	{
		bool volatile done;

		async_read_position(file_handle, text, size, 0, _async_category_text, _async_priority_blocking_generic, &bytes_read, &done);
		async_yield_until_done_attributed(&done, false, _yield_for_font_cache);
		async_close_file(file_handle, _async_category_text, _async_priority_blocking_generic, &done);
		async_yield_until_done_attributed(&done, false, _yield_for_font_cache);

#ifdef OPENH2_NATIVE
		/* port: check the original table before terminating or using any file names. */
		if (bytes_read <= 0 || bytes_read >= size || !font_table_valid(text, bytes_read))
			return false;
#endif
		long last_character = MIN(bytes_read, size - 1);
		text[last_character] = '\0';
		success = bytes_read != 0;
	}

	return success;
}

void font_dispose(void)
{
#ifdef OPENH2_NATIVE
	/* port: pending text reads still own the cache buffers and completion flags. */
	async_yield_until_done_function(NULL, [](void *) { return !async_category_in_queue(_async_category_text); },
		false, _yield_for_font_cache);
#endif
	font_cache_delete();
#ifdef OPENH2_NATIVE
	/* port: release the opened font files before clearing their handles. */
	font_close_files();
#endif
	csmemset(font_header_globals, 0, sizeof(font_header_globals));
}

static void font_load(e_font_index font, char const *filename, bool blocking)
{
	match_assert(THIS_FILE, 687, font >= 0);
	match_assert(THIS_FILE, 688, font < k_maximum_font_index_count);
	match_assert(THIS_FILE, 689, !font_header_globals[font].loading_started);
	match_assert(THIS_FILE, 690, !font_header_globals[font].loading_finished);

	s_font_header_global *header = &font_header_globals[font];
	e_async_priority priority = blocking ? _async_priority_blocking_generic : _async_priority_important_non_blocking;
	font_load_task task;

	header->loading_started = true;
	csmemset(&task, 0, sizeof(task));
	match_assert(THIS_FILE, 700, strlen(filename) <= k_maximum_font_name);
	csstrnzcpy(task.filename, filename, sizeof(task.filename));
	task.font = font;
	invalidate_file_handle(&header->file);
	header->task_id = async_task_add(priority, (s_async_task *)&task, _async_category_text, font_load_callback, &header->loading_finished);

	if (blocking)
	{
		async_yield_until_done_attributed(&header->loading_finished, false, _yield_for_font_cache);
#ifdef OPENH2_NATIVE
		/* port: a failed worker request is complete but has no header. */
		if (!header->loading_started)
			return;
#endif
		font_header_validate(&header->public_header);

		if (header->public_header.version != k_font_version)
		{
			match_assert(THIS_FILE, 718, k_font_version == header->public_header.version);
			font_invalidate_cached_fonts();
		}
	}
}

static e_async_completion font_load_callback(s_async_task *in_task)
{
	font_load_task *task = (font_load_task *)in_task;
	e_font_index font = task->font;
	char const *file_name = task->filename;
	s_font_header_global *header = &font_header_globals[font];
	bool done = false;

	match_assert(THIS_FILE, 639, sizeof(font_load_task) == sizeof(async_task));

	if (!file_handle_is_valid(header->file))
	{
		char full_file_name[256];
		unsigned long share_mode = 0;

		csnzprintf(full_file_name, sizeof(full_file_name), "%s%s", k_hard_drive_font_directory, file_name);
		header->file.handle = CreateFile(full_file_name, GENERIC_READ, share_mode, NULL, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, NULL);
		if (!file_handle_is_valid(header->file))
		{
			header->loading_started = false;
			done = true;
		}
	}
	else
	{
		unsigned long new_position;
		unsigned long bytes_read;
		BOOL success;

		new_position = SetFilePointer(header->file.handle, k_font_file_public_header_offset, NULL, FILE_BEGIN);
#ifdef OPENH2_NATIVE
		/* port: publish only a complete header backed by the opened file. */
		s_font_header candidate;
		success = new_position == k_font_file_public_header_offset &&
			ReadFile(header->file.handle, &candidate, sizeof(candidate), &bytes_read, NULL);
		if (!success || bytes_read != sizeof(candidate) || !font_file_valid(candidate, GetFileSize(header->file.handle, NULL)))
		{
			CloseHandle(header->file.handle);
			invalidate_file_handle(&header->file);
			header->loading_started = false;
			return _async_completion_done;
		}
		header->public_header = candidate;
#else
		match_assert(THIS_FILE, 665, new_position == k_font_file_public_header_offset);

		success = ReadFile(header->file.handle, &header->public_header, sizeof(header->public_header), &bytes_read, NULL);
#endif
		match_assert(THIS_FILE, 671, success);
		match_assert(THIS_FILE, 672, bytes_read == sizeof(header->public_header));

		font_header_validate(&header->public_header);
		done = true;
	}

	return done ? _async_completion_done : _async_completion_retry;
}

s_font_header const *font_get_header(e_font_id font)
{
	e_font_index internal_index = g_font_indices[font];
	s_font_header const *header = font_get_header_internal(internal_index);

	return header;
}

static s_font_header const *font_get_header_internal(e_font_index internal_index)
{
	s_font_header_global *font_header_global = &font_header_globals[internal_index];
	s_font_header const *header = NULL;

	if (internal_index >= 0 && internal_index < k_maximum_font_index_count)
	{
		if (font_header_global->loading_finished || font_header_global->loading_started)
		{
			if (!font_header_global->loading_finished)
			{
				async_task_change_priority(font_header_global->task_id, _async_priority_blocking_generic);
				async_yield_until_done_attributed(&font_header_global->loading_finished, false, _yield_for_font_cache);
			}
			header = &font_header_global->public_header;
		}
	}
	else if (internal_index == _font_index_fallback)
	{
		header = k_fallback_font_header;
	}

	return header;
}

long font_get_line_height(e_font_id font)
{
	s_font_header const *header = font_get_header(font);
	long line_height = k_default_font_line_height_pixels;

	if (header)
	{
		line_height = header->ascending_height + header->descending_height + header->leading_height;
	}

	return line_height;
}

short font_get_kerning_pair_offset(s_font_header const *header, unsigned long first_character, unsigned long second_character)
{
	short offset = 0;

	if (header && first_character && second_character &&
		first_character <= k_font_maximum_kerned_character && second_character <= k_font_maximum_kerned_character &&
		BIT_VECTOR_TEST_FLAG(header->character_has_kerning_pair, first_character))
	{
		long kerning_pair_index = 0;

		do
		{
			if (header->kerning_pairs[kerning_pair_index].first_character < first_character)
			{
				kerning_pair_index++;
			}
			else
			{
				if (header->kerning_pairs[kerning_pair_index].first_character == first_character)
				{
					do
					{
						if (header->kerning_pairs[kerning_pair_index].second_character < second_character)
						{
							kerning_pair_index++;
						}
						else
						{
							if (header->kerning_pairs[kerning_pair_index].second_character == second_character)
							{
								offset = header->kerning_pairs[kerning_pair_index].offset;
							}
							break;
						}
					} while (kerning_pair_index < header->kerning_pair_count && header->kerning_pairs[kerning_pair_index].first_character == first_character);
				}
				break;
			}
		} while (kerning_pair_index < header->kerning_pair_count);
	}

	return offset;
}

/* Nonempty input needs a writable destination. The packer decodes its output to check the pixel count. */
long font_pack_character_pixels(long size, word *in_src, void *in_dst)
{
	short pen_color = k_font_pixel_color_mask;
	long characters_remaining = size;
	long packed_size = 0;
	word *src = in_src;
	byte *dst = (byte *)in_dst;

	while (characters_remaining > 0)
	{
		long characters_encoded = 0;
		long run_length = get_run_length(pen_color, src, characters_remaining, true);
		long run_length_plus_one = characters_remaining > 1 ? get_run_length(pen_color, src + 1, characters_remaining - 1, true) : 0;
		byte encoding = encode_pixel(*src);
		bool has_color = pen_color != (*src & k_font_pixel_color_mask);
		e_font_character_pack_mode pack_mode;
		e_pack_single_extra extra;

		if (characters_remaining > 1 && !has_color)
		{
			has_color = pen_color != (src[1] & k_font_pixel_color_mask);
		}

		match_assert(THIS_FILE, 987, (run_length) <= characters_remaining);
		match_assert(THIS_FILE, 988, (run_length_plus_one) <= (characters_remaining - 1));

		if (has_color)
		{
			pen_color = *src & k_font_pixel_color_mask;
			pack_mode = _font_character_pack_rle_0;
			*dst++ = pack_mode << k_font_character_pack_mode_shift;
			*dst++ = (*src & 0xFF00) >> 8;
			*dst++ = *src & 0xFF;
			packed_size += 3;
			characters_encoded = 1;
		}
		else if (run_length >= 2)
		{
			pack_mode = encoding != k_font_pixel_transparent ? _font_character_pack_rle_1 : _font_character_pack_rle_0;
			run_length = MIN(run_length, k_font_character_pack_run_length_mask);
			if (dst)
			{
				*dst++ = (pack_mode << k_font_character_pack_mode_shift) | run_length;
			}
			packed_size++;
			characters_encoded = run_length;
		}
		else if (characters_remaining >= 2 && run_length_plus_one <= 1)
		{
			pack_mode = _font_character_pack_double;
			if (dst)
			{
				*dst++ = (pack_mode << k_font_character_pack_mode_shift) | (encode_pixel(src[0]) << 3) | encode_pixel(src[1]);
			}
			packed_size++;
			characters_encoded = 2;
		}
		else
		{
			pack_mode = _font_character_pack_single;
			extra = _pack_single_extra_normal;

			if (run_length_plus_one >= 2)
			{
				if (encode_pixel(src[1]) == k_font_pixel_transparent)
				{
					run_length_plus_one = MIN(run_length_plus_one, 5);
					switch (run_length_plus_one)
					{
					case 2: extra = _pack_single_extra_2_0; break;
					case 3: extra = _pack_single_extra_3_0; break;
					case 4: extra = _pack_single_extra_4_0; break;
					case 5: extra = _pack_single_extra_5_0; break;
					default: match_unreachable(THIS_FILE, 1045); break;
					}
				}
				else
				{
					match_assert(THIS_FILE, 1050, 0x7 == encode_pixel(src[1]));

					run_length_plus_one = MIN(run_length_plus_one, 4);
					switch (run_length_plus_one)
					{
					case 2: extra = _pack_single_extra_2_7; break;
					case 3: extra = _pack_single_extra_3_7; break;
					case 4: extra = _pack_single_extra_4_7; break;
					default: match_unreachable(THIS_FILE, 1059);
					}
				}
			}

			if (dst)
			{
				*dst++ = (pack_mode << k_font_character_pack_mode_shift) | ((encode_pixel(*src) & k_font_pixel_alpha_mask) << 3) | extra;
			}
			packed_size++;

			switch (extra)
			{
			case _pack_single_extra_normal:
				characters_encoded = 1;
				break;
			case _pack_single_extra_2_7:
			case _pack_single_extra_2_0:
				characters_encoded = 3;
				break;
			case _pack_single_extra_3_7:
			case _pack_single_extra_3_0:
				characters_encoded = 4;
				break;
			case _pack_single_extra_4_7:
			case _pack_single_extra_4_0:
				characters_encoded = 5;
				break;
			case _pack_single_extra_5_0:
				characters_encoded = 6;
				break;
			default:
				match_unreachable(THIS_FILE, 1098);
				break;
			}
		}

		match_assert(THIS_FILE, 1102, characters_encoded <= characters_remaining);
		characters_remaining -= characters_encoded;
		src += characters_encoded;

		{
			long unpacked_size = font_unpack_character_pixels(packed_size, in_dst, NULL);

			match_assert(THIS_FILE, 1111, unpacked_size == (size - characters_remaining));
		}
	}

	if (dst)
	{
		match_assert(THIS_FILE, 1118, packed_size == (((long) dst) - ((long) in_dst)));
	}

	return packed_size;
}

static byte encode_pixel(word character)
{
	byte encoding = (character >> k_font_pixel_alpha_shift) & k_font_pixel_alpha_mask;

	return encoding;
}

static long get_run_length(word pen_color, word *src, long max, bool valid_encoding_only)
{
	long run_length = 0;
	byte encoding = encode_pixel(*src);

	if (!valid_encoding_only || encoding == k_font_pixel_transparent || encoding == k_font_pixel_opaque)
	{
		while (encoding == encode_pixel(src[run_length]) && (src[run_length] & k_font_pixel_color_mask) == pen_color)
		{
			run_length++;

			if (run_length == max)
			{
				break;
			}
		}
	}

	return run_length;
}

/* Returns the count of pixels. With no destination it only counts. */
long font_unpack_character_pixels(long size, void *in_src, word *in_dst)
{
	long bytes_remaining = size;
	long unpacked_size = 0;
	byte *src = (byte *)in_src;
	word *dst = in_dst;
	word pen_color = k_font_pixel_color_mask;

	while (bytes_remaining > 0)
	{
		long run_length = 0;
		word run_value = 0;
		long bytes_decoded = 0;
		e_font_character_pack_mode pack_mode = (e_font_character_pack_mode)((*src >> k_font_character_pack_mode_shift) & k_font_character_pack_mode_mask);
		e_pack_single_extra extra;

		switch (pack_mode)
		{
		case _font_character_pack_rle_0:
		case _font_character_pack_rle_1:
			if ((run_length = *src & k_font_character_pack_run_length_mask) == 0 && pack_mode == _font_character_pack_rle_0)
			{
#ifdef OPENH2_NATIVE
				/* port: a colour change needs the complete word after its control byte. */
				if (bytes_remaining < 3)
					return NONE;
#endif
				word src_hi = src[1] << 8;
				word src_low = src[2];

				pen_color = (src_hi | src_low) & k_font_pixel_color_mask;
				if (dst)
				{
					*dst++ = src_hi | src_low;
				}
				unpacked_size++;
				bytes_decoded = 3;
			}
			else
			{
				if (dst)
				{
					run_value = decode_pixel(pen_color, pack_mode == _font_character_pack_rle_0 ? k_font_pixel_transparent : k_font_pixel_opaque);
					for (long index = 0; index < run_length; index++)
					{
						dst[index] = run_value;
					}
					dst += run_length;
				}
				unpacked_size += run_length;
				bytes_decoded = 1;
			}
			break;

		case _font_character_pack_double:
			if (dst)
			{
				*dst++ = decode_pixel(pen_color, (*src >> 3) & k_font_pixel_alpha_mask);
				*dst++ = decode_pixel(pen_color, *src & k_font_pixel_alpha_mask);
			}
			unpacked_size += 2;
			bytes_decoded = 1;
			break;

		case _font_character_pack_single:
			if (dst)
			{
				*dst++ = decode_pixel(pen_color, (*src >> 3) & k_font_pixel_alpha_mask);
			}
			unpacked_size++;

			extra = (e_pack_single_extra)(*src & 0x7);
			switch (extra)
			{
			case _pack_single_extra_normal:
				run_length = 0;
				break;
			case _pack_single_extra_5_0:
				run_length = 5;
				run_value = pen_color;
				break;
			case _pack_single_extra_4_7:
				run_length = 4;
				run_value = pen_color | k_font_pixel_opaque_alpha;
				break;
			case _pack_single_extra_2_0:
				run_length = 2;
				run_value = pen_color;
				break;
			case _pack_single_extra_2_7:
				run_length = 2;
				run_value = pen_color | k_font_pixel_opaque_alpha;
				break;
			case _pack_single_extra_3_0:
				run_length = 3;
				run_value = pen_color;
				break;
			case _pack_single_extra_3_7:
				run_length = 3;
				run_value = pen_color | k_font_pixel_opaque_alpha;
				break;
			case _pack_single_extra_4_0:
				run_length = 4;
				run_value = pen_color;
				break;
			default:
				match_unreachable(THIS_FILE, 1245);
				break;
			}

			if (run_length != 0 && dst)
			{
				for (long index = 0; index < run_length; index++)
				{
					dst[index] = run_value;
				}
				dst += run_length;
			}
			unpacked_size += run_length;
			bytes_decoded = 1;
			break;

		default:
			match_unreachable(THIS_FILE, 1266);
		}

		bytes_remaining -= bytes_decoded;
		src += bytes_decoded;
	}

	if (dst)
	{
		match_assert(THIS_FILE, 1275, unpacked_size == (dst - in_dst));
	}

	return unpacked_size;
}

static word decode_pixel(word pen_color, byte quantized_pixel)
{
	long pixel = quantized_pixel;
	word result = (pixel << k_font_pixel_alpha_shift) | ((pixel & 1) << (k_font_pixel_alpha_shift - 1)) | pen_color;

	match_assert(THIS_FILE, 909, quantized_pixel <= 0x7);

	return result;
}

e_font_index font_get_font_index(e_font_id font)
{
	e_font_index internal_index = g_font_indices[font];

	return internal_index;
}

s_file_handle font_index_get_file(e_font_index font_index)
{
	s_font_header const *header = font_get_header_internal(font_index);
	s_file_handle file;

	invalidate_file_handle(&file);
	if (header)
	{
		file = font_header_globals[font_index].file;
	}

	return file;
}

void font_idle(void)
{
	font_cache_idle();
}

void font_invalidate_cached_fonts(void)
{
	if (global_preferences_get_last_font_language() != _language_invalid)
	{
		global_preferences_set_last_font_language(_language_invalid);
		global_preferences_flush();
	}
}

void font_header_validate(s_font_header *header)
{
	match_assert(THIS_FILE, 1330, k_font_version == header->version);
	match_assert(THIS_FILE, 1331, header->total_packed_character_size > 0);
	match_assert(THIS_FILE, 1332, header->total_packed_character_size < (128 * MEG));

	match_assert(THIS_FILE, 1334, header->character_count > 0);
	match_assert(THIS_FILE, 1335, header->character_count < (1 * MEG));
}

void font_character_validate(s_font_character *character)
{
	match_assert(THIS_FILE, 1343, character->bitmap_width < k_font_character_maximum_bitmap_width);
	match_assert(THIS_FILE, 1344, character->bitmap_height < k_font_character_maximum_bitmap_height);

	match_assert(THIS_FILE, 1346, character->initial_offset < 128);
	match_assert(THIS_FILE, 1347, character->bitmap_origin_y < 128);
	match_assert(THIS_FILE, 1348, character->character_width < 128);
	match_assert(THIS_FILE, 1349, character->pixel_address >= 0);
	match_assert(THIS_FILE, 1350, character->pixel_address < (128 * MEG));
}
