#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "../cseries/async.h"

#undef memset
extern "C" void *memset(void *, int, size_t);
#define csmemset memset
#include "cache/cache_files.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "interface/damaged_media.h"
#include "main/game_preferences.h"
#include "memory/static_arrays.h"
#include "tag_files/files.h"
#include "text/font_cache.h"
#include "text/font_fallback.h"
#include "text/font_group.h"

#include "cseries/system_headers.h"

enum { FILE_FLAG_RANDOM_ACCESS = 0x10000000, FILE_BEGIN = 0 };
extern "C" __declspec(dllimport) DWORD SetFilePointer(HANDLE, long, long *, DWORD);

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\text\\font_group.cpp"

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
	k_font_pixel_opaque = 0x7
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
	bool volatile loading_started;
	long task_id;
};

struct font_load_task
{
	e_font_index font;
	long unused;
	char filename[k_maximum_font_name + 1];
};

/* ---------- prototypes */

void font_load(e_font_index font, char const *filename, bool blocking);
void font_header_validate(s_font_header *header);
e_async_completion font_load_callback(s_async_task *in_task);
s_font_header const *font_get_header_internal(e_font_index internal_index);
word decode_pixel(word pen_color, byte quantized_pixel);
byte encode_pixel(word character);
long get_run_length(word pen_color, word *src, long max, bool valid_encoding_only);

char *get_font_table_name(char *font_table_name, long size);
e_language get_current_text_language(void);
char const *shell_get_data_directory(void);
void *shell_get_game_engine(void);

struct s_font_game_engine
{
#define FONT_ENGINE_SLOT(n) virtual void unknown_##n() = 0
#define FONT_ENGINE_SLOTS(n) \
	FONT_ENGINE_SLOT(n##0); FONT_ENGINE_SLOT(n##1); FONT_ENGINE_SLOT(n##2); FONT_ENGINE_SLOT(n##3); FONT_ENGINE_SLOT(n##4); \
	FONT_ENGINE_SLOT(n##5); FONT_ENGINE_SLOT(n##6); FONT_ENGINE_SLOT(n##7); FONT_ENGINE_SLOT(n##8); FONT_ENGINE_SLOT(n##9)
	FONT_ENGINE_SLOTS(0);
	FONT_ENGINE_SLOTS(1);
	FONT_ENGINE_SLOTS(2);
	FONT_ENGINE_SLOTS(3);
	FONT_ENGINE_SLOT(40);
	FONT_ENGINE_SLOT(41);
	FONT_ENGINE_SLOT(42);
	FONT_ENGINE_SLOT(43);
	FONT_ENGINE_SLOT(44);
	FONT_ENGINE_SLOT(45);
	FONT_ENGINE_SLOT(46);
	FONT_ENGINE_SLOT(47);
	virtual void resolve_path(long kind, char *path, long capacity) = 0;
#undef FONT_ENGINE_SLOTS
#undef FONT_ENGINE_SLOT
};

static void resolve_font_path(c_static_string<256> &path)
{
	s_font_game_engine *engine = static_cast<s_font_game_engine *>(shell_get_game_engine());
	if (engine)
		engine->resolve_path(5, (char *)path.get_string(), 256);
}

extern void (*g_async_profile_begin)(char const *);
extern void (*g_async_profile_end)();

class c_async_profile_scope
{
public:
	c_async_profile_scope(char const *name)
	{
		if (g_async_profile_begin)
		{
			g_async_profile_begin(name);
		}
	}

	~c_async_profile_scope()
	{
		if (g_async_profile_end)
		{
			g_async_profile_end();
		}
	}
};

/* ---------- globals */

char const *k_hard_drive_font_directory = "h2_fonts\\";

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

void font_initialize(void)
{
	for (long font = 0; font < NUMBEROF(g_font_indices); font++)
	{
		g_font_indices[font] = _font_index_fallback;
	}

	if (!g_fonts_initialized)
	{
		csmemset(font_header_globals, 0, sizeof(font_header_globals));

		c_static_string<256> full_file_name;
		char font_table_name[256];
		bool volatile done;
		bool volatile async_success;
		char buffer[k_maximum_font_table_size];
		unsigned long volatile file_size;

		get_font_table_name(font_table_name, sizeof(font_table_name));
		full_file_name.set(shell_get_data_directory());
		full_file_name.append(k_hard_drive_font_directory);
		full_file_name.append(font_table_name);
		resolve_font_path(full_file_name);
		async_read_entire_file(full_file_name, buffer, sizeof(buffer) - 1, &file_size, _async_category_text, _async_priority_blocking_generic, &async_success, &done);
		async_yield_until_done_attributed(&done, false, _yield_for_font_cache);

		if (async_success)
		{
			char *font_name;
			long font_table_index = 0;
			e_font_index internal_font_index = _first_font_index;
			csstrtok_data data;
			char *font_name_table[k_public_font_id_count] = { NULL };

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
						internal_font_index++;
					}

					font_table_index++;
				}
			}
		}
		else
		{
			match_vwarn(THIS_FILE, 428, false, "NO FONTS (or you need to set your working directory!) - failed to load maps\\fonts\\font_table.txt");
		}

		g_fonts_initialized = true;
	}

	font_cache_new();
}

char *get_font_table_name(char *font_table_name, long size)
{
	c_static_string<256> name;
	char const *table_name = "font_table";
	char const *extension = ".txt";
	char const *language_suffix = get_language_suffix(get_current_text_language());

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
			s_file_reference file_reference;
			c_static_string<256> path;

			path.set(shell_get_data_directory());
			path.append(k_hard_drive_font_directory);
			path.append(name.get_string());
			resolve_font_path(path);
			file_reference_create_from_path(&file_reference, path.get_string(), false);

			if (file_exists(&file_reference))
			{
				g_font_table_language = get_current_text_language();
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

void font_dispose(void)
{
	font_cache_delete();
	for (unsigned long i = 0; i < NUMBEROF(font_header_globals); i++)
	{
		HANDLE handle = font_header_globals[i].file.handle;
		if (handle && handle != (void *)NONE)
			CloseHandle(handle);
	}
	csmemset(font_header_globals, 0, sizeof(font_header_globals));
}

void font_load(e_font_index font, char const *filename, bool blocking)
{
	match_assert(THIS_FILE, 525, font >= 0);
	match_assert(THIS_FILE, 526, font < k_maximum_font_index_count);
	match_assert(THIS_FILE, 527, !font_header_globals[font].loading_started);
	match_assert(THIS_FILE, 528, !font_header_globals[font].loading_finished);

	s_font_header_global *header = &font_header_globals[font];
	font_load_task task;
	e_async_priority priority = blocking ? _async_priority_blocking_generic : _async_priority_important_non_blocking;

	header->loading_started = true;
	csmemset(&task, 0, sizeof(task));
	match_assert(THIS_FILE, 538, strlen(filename) <= k_maximum_font_name);
	csstrnzcpy(task.filename, filename, sizeof(task.filename));
	task.font = font;
	invalidate_file_handle(&header->file);
	header->task_id = async_task_add(priority, (s_async_task *)&task, _async_category_text, font_load_callback, "font_load", &header->loading_finished);

	if (blocking)
	{
		async_yield_until_done_attributed(&header->loading_finished, false, _yield_for_font_cache);

		font_header_validate(&header->public_header);

		if (header->public_header.version != k_font_version)
		{
			match_assert(THIS_FILE, 556, k_font_version == header->public_header.version);
			font_invalidate_cached_fonts();
		}
	}
}

s_font_header const *font_get_header(e_font_id font)
{
	e_font_index internal_index = g_font_indices[font];
	s_font_header const *header = font_get_header_internal(internal_index);

	return header;
}

s_font_header const *font_get_header_internal(e_font_index internal_index)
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
		BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 650, header->character_has_kerning_pair), first_character))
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

/* Returns the packed size. A color change writes to dst unconditionally. */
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
		e_font_character_pack_mode pack_mode;
		e_pack_single_extra extra;
		bool has_color = pen_color != (*src & k_font_pixel_color_mask);

		if (characters_remaining > 1 && !has_color)
		{
			has_color = pen_color != (src[1] & k_font_pixel_color_mask);
		}

		match_assert(THIS_FILE, 832, (run_length) <= characters_remaining);
		match_assert(THIS_FILE, 833, (run_length_plus_one) <= (characters_remaining - 1));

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
			pack_mode = _font_character_pack_rle_0;
			if (encoding > k_font_pixel_transparent)
				pack_mode = _font_character_pack_rle_1;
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
					default: match_unreachable(THIS_FILE, 890); break;
					}
				}
				else
				{
					match_assert(THIS_FILE, 895, 0x7 == encode_pixel(src[1]));

					run_length_plus_one = MIN(run_length_plus_one, 4);
					switch (run_length_plus_one)
					{
					case 2: extra = _pack_single_extra_2_7; break;
					case 3: extra = _pack_single_extra_3_7; break;
					case 4: extra = _pack_single_extra_4_7; break;
					default: match_unreachable(THIS_FILE, 904);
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
				match_unreachable(THIS_FILE, 943);
				break;
			}
		}

		match_assert(THIS_FILE, 947, characters_encoded <= characters_remaining);
		characters_remaining -= characters_encoded;
		src += characters_encoded;

		{
			long unpacked_size = font_unpack_character_pixels(packed_size, in_dst, NULL);

			match_assert(THIS_FILE, 956, unpacked_size == (size - characters_remaining));
		}
	}

	if (dst)
	{
		match_assert(THIS_FILE, 963, packed_size == (((ptrdiff_t) dst) - ((ptrdiff_t) in_dst)));
	}

	return packed_size;
}

byte encode_pixel(word character)
{
	byte encoding = (character >> k_font_pixel_alpha_shift) & k_font_pixel_alpha_mask;

	return encoding;
}

long get_run_length(word pen_color, word *src, long max, bool valid_encoding_only)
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
				run_value = decode_pixel(pen_color, k_font_pixel_transparent);
				break;
			case _pack_single_extra_4_7:
				run_length = 4;
				run_value = decode_pixel(pen_color, k_font_pixel_opaque);
				break;
			case _pack_single_extra_2_0:
				run_length = 2;
				run_value = decode_pixel(pen_color, k_font_pixel_transparent);
				break;
			case _pack_single_extra_2_7:
				run_length = 2;
				run_value = decode_pixel(pen_color, k_font_pixel_opaque);
				break;
			case _pack_single_extra_3_0:
				run_length = 3;
				run_value = decode_pixel(pen_color, k_font_pixel_transparent);
				break;
			case _pack_single_extra_3_7:
				run_length = 3;
				run_value = decode_pixel(pen_color, k_font_pixel_opaque);
				break;
			case _pack_single_extra_4_0:
				run_length = 4;
				run_value = decode_pixel(pen_color, k_font_pixel_transparent);
				break;
			default:
				match_unreachable(THIS_FILE, 1091);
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
			match_unreachable(THIS_FILE, 1112);
		}

		bytes_remaining -= bytes_decoded;
		src += bytes_decoded;
	}

	if (dst)
	{
		match_assert(THIS_FILE, 1121, unpacked_size == (dst - in_dst));
	}

	return unpacked_size;
}

word decode_pixel(word pen_color, byte quantized_pixel)
{
	long pixel = quantized_pixel;
	word result = (pixel << k_font_pixel_alpha_shift) | ((pixel & 1) << (k_font_pixel_alpha_shift - 1)) | pen_color;

	match_assert(THIS_FILE, 754, quantized_pixel <= 0x7);

	return result;
}

e_font_index font_get_font_index(e_font_id font)
{
	e_font_index internal_index = g_font_indices[font];

	return internal_index;
}

s_file_handle font_index_get_file(e_font_index font_index)
{
	s_file_handle result;
	s_font_header const *header = font_get_header_internal(font_index);

	invalidate_file_handle(&result);
	if (header)
	{
		match_assert(THIS_FILE, 1145, IN_RANGE(font_index, 0, k_maximum_font_index_count-1));
		result = font_header_globals[font_index].file;
	}

	return result;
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
	match_assert(THIS_FILE, 1178, k_font_version == header->version);
	match_assert(THIS_FILE, 1179, header->total_packed_character_size > 0);
	match_assert(THIS_FILE, 1180, header->total_packed_character_size < (128 * MEG));

	match_assert(THIS_FILE, 1182, header->character_count > 0);
	match_assert(THIS_FILE, 1183, header->character_count < (1 * MEG));
}

void font_character_validate(s_font_character *character)
{
	match_assert(THIS_FILE, 1191, character->bitmap_width < k_font_character_maximum_bitmap_width);
	match_assert(THIS_FILE, 1192, character->bitmap_height < k_font_character_maximum_bitmap_height);

	match_assert(THIS_FILE, 1194, character->initial_offset < k_font_character_maximum_bitmap_width);
	match_assert(THIS_FILE, 1195, character->bitmap_origin_y < k_font_character_maximum_bitmap_height);
	match_assert(THIS_FILE, 1196, character->character_width < k_font_character_maximum_bitmap_width);
	match_assert(THIS_FILE, 1197, character->pixel_address >= 0);
	match_assert(THIS_FILE, 1198, character->pixel_address < (128 * MEG));
}

extern real new_hud_scale;

long font_get_scaled_line_height(e_font_id font)
{
	return (long)(font_get_line_height(font) * new_hud_scale);
}

e_async_completion font_load_callback(s_async_task *in_task)
{
	c_async_profile_scope scope("font_load_callback");
	font_load_task *task = (font_load_task *)in_task;
	e_font_index font = task->font;
	char const *file_name = task->filename;
	s_font_header_global *header = &font_header_globals[font];
	bool done = false;

	if (!file_handle_is_valid(header->file))
	{
		unsigned long share_mode = FILE_SHARE_READ;
		char full_file_name[256];

		csnzprintf(full_file_name, sizeof(full_file_name), sizeof(full_file_name), "%s%s%s", shell_get_data_directory(), k_hard_drive_font_directory, file_name);
		header->file.handle = CreateFileA(full_file_name, GENERIC_READ, share_mode, NULL, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, NULL);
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
		match_assert(THIS_FILE, 503, new_position == k_font_file_public_header_offset);

		success = ReadFile(header->file.handle, &header->public_header, sizeof(header->public_header), &bytes_read, NULL);
		match_assert(THIS_FILE, 509, success);
		match_assert(THIS_FILE, 510, bytes_read == sizeof(header->public_header));

		font_header_validate(&header->public_header);
		done = true;
	}

	return done ? _async_completion_done : _async_completion_retry;
}
