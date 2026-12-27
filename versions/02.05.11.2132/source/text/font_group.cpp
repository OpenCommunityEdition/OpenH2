/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "memory/async_cache.h"
#include "memory/lra_cache.h"
#include "tag_files/files.h"
#include "text/font_group.h"
#include "text/unicode.h"

#include "cseries/cseries_platform.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\text\\font_group.cpp"

enum
{
	MAXIMUM_FONT_NAME = 31,
	MAXIMUM_FONT_TABLE_SIZE = 2048,
	MAXIMUM_CACHED_CHARACTERS = 128,
	MAXIMUM_PACKED_CHARACTER_SIZE = 1024,
	FONT_PIXELS_CACHE_SIZE = 4096
};

enum
{
	MAXIMUM_ASCII_CHARACTER = 127,
	MAXIMUM_UTF_16 = 0xFFFF,
	MAXIMUM_UTF_32 = 0x10FFFF,
	UTF32_BITS = 21,

	FIRST_SUPPLEMENTARY_CHARACTER = 0x10000,
	FIRST_HIGH_SURROGATE = 0xD800,
	LAST_HIGH_SURROGATE = 0xDBFF,
	FIRST_LOW_SURROGATE = 0xDC00,
	LAST_LOW_SURROGATE = 0xDFFF,
	SURROGATE_BITS = 10
};

/* the steps in which a character is loaded */
enum
{
	_character_load_state_index = 0,
	_character_load_state_character,
	_character_load_state_pixels,
	_character_load_state_done
};

/* Of the alpha of a pixel only the upper 3 bits are kept. */
enum
{
	FONT_PIXEL_ALPHA_SHIFT = 5,
	FONT_PIXEL_ALPHA_MASK = 0x7,
	FONT_PIXEL_TRANSPARENT = 0x0,
	FONT_PIXEL_OPAQUE = 0x7
};

/* The upper 2 bits of a packed byte. */
enum e_font_character_pack_mode
{
	/* The lower 6 bits are the length of the run. */
	_font_character_pack_rle_0 = 0,
	_font_character_pack_rle_1,

	/* a pixel, and a short run after it */
	_font_character_pack_single,

	/* two pixels */
	_font_character_pack_double,

	FONT_CHARACTER_PACK_MODE_SHIFT = 6,
	FONT_CHARACTER_PACK_MODE_MASK = 0x3,
	FONT_CHARACTER_PACK_RUN_LENGTH_MASK = 0x3F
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

struct font_header_global
{
	font_header public_header;
	file_handle file;
	bool volatile loading_finished;
	bool loading_started;
	long task_id;
};

struct font_character_global
{
	font_character public_character;
	void *compressed_pixels;
	font_hardware_hook hardware_hook;
};

struct font_load_task
{
	long font;
	char const *map_directory;
	char filename[MAXIMUM_FONT_NAME + 1];
};

struct font_character_load_parameters
{
	long font;
	long character;
	font_character_global *font_character;
	long character_index;
	long state;
};

/* ---------- prototypes */

static void font_load(internal_font_id font, char const *filename, bool blocking);
static async_completion font_load_callback(async_task *in_task);
static async_completion font_character_service_request(async_task *in_task);
static font_header *font_get_header_internal(internal_font_id internal_id);
static long font_character_get_key(font_header *header, utf32 character);
static internal_font_id font_header_get_id(font_header *header);
static utf32 font_character_find_cache_character_from_icon_character(font_header *header, utf32 character);
static byte encode_pixel(byte pixel);
static long get_run_length(byte *src, long max, bool valid_encoding_only);
static byte decode_pixel(byte quantized_pixel);

/* ---------- globals */

static font_header_global font_header_globals[MAXIMUM_LOADED_FONTS];
static internal_font_id font_indices[PUBLIC_FONT_ID_COUNT];

lra_cache *font_pixels_cache;
async_cache *font_character_cache;

/* ---------- code */

void font_character_allocate_pixels(void *reference, void *data)
{
	font_character_global *character = (font_character_global *)reference;

	character->compressed_pixels = data;
}

void font_character_deallocate_pixels(void *reference)
{
	font_character_global *character = (font_character_global *)reference;

	character->compressed_pixels = NULL;
}

void font_initialize(void)
{
	char const *map_directory;
	char font_table_file_name[256];
	char buffer[MAXIMUM_FONT_TABLE_SIZE];
	bool volatile success;
	unsigned long volatile file_size;
	bool volatile done;

	csmemset(font_header_globals, 0, sizeof(font_header_globals));

	map_directory = cache_files_map_directory();
	sprintf(font_table_file_name, "%sfonts\\font_table.txt", map_directory);
	async_read_entire_file(font_table_file_name, buffer, sizeof(buffer) - 1, &file_size, _async_category_none, _async_priority_generic_blocking, &success, &done);
	async_yield_until_done_attributed(&done, false, _yield_for_font_cache);

	if (success)
	{
		long font_table_index = 0;
		long internal_font_index = 0;
		char *font_name_table[PUBLIC_FONT_ID_COUNT] = { NULL };
		csstrtok_data data;
		char *font_name;

		file_size = MIN(file_size, sizeof(buffer) - 1);
		buffer[file_size] = '\0';

		for (font_name = csstrtok(buffer, "\t\n\r ", true, &data); font_name; font_name = csstrtok(NULL, "\t\n\r ", true, &data))
		{
			char *name = font_name;
			long duplicate_index = NONE;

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
				font_indices[font_table_index] = font_indices[duplicate_index];
			}
			else
			{
				font_indices[font_table_index] = (internal_font_id)internal_font_index;
				font_load((internal_font_id)internal_font_index, name, false);
				internal_font_index++;
			}

			font_table_index++;
		}
	}
	else
	{
		match_vwarn(THIS_FILE, 179, false, "NO FONTS (or you need to set your working directory!) - failed to load maps\\fonts\\font_table.txt");
	}

	font_pixels_cache = lra_new("font_pixels_cache", FONT_PIXELS_CACHE_SIZE, font_character_allocate_pixels, font_character_deallocate_pixels, NULL);
	match_assert(THIS_FILE, 184, font_pixels_cache);

	font_character_cache = async_cache_initialize("font character cache", sizeof(font_character_global), MAXIMUM_CACHED_CHARACTERS, _async_category_none, _async_priority_generic_blocking, _async_priority_predicted_resources,
		font_character_request_proc, font_character_service_request, font_character_unload_proc);
	match_assert(THIS_FILE, 196, font_character_cache);
}

void font_dispose(void)
{
	csmemset(font_header_globals, 0, sizeof(font_header_globals));

	async_cache_dispose(font_character_cache);
	font_character_cache = NULL;
	lra_dispose(font_pixels_cache);
	font_pixels_cache = NULL;
}

static void font_load(internal_font_id font, char const *filename, bool blocking)
{
	match_assert(THIS_FILE, 280, font >= 0);
	match_assert(THIS_FILE, 281, font < MAXIMUM_LOADED_FONTS);
	match_assert(THIS_FILE, 282, !font_header_globals[font].loading_started);
	match_assert(THIS_FILE, 283, !font_header_globals[font].loading_finished);

	font_header_global *header = &font_header_globals[font];
	async_priority priority = blocking ? _async_priority_generic_blocking : _async_priority_predicted_resources;
	font_load_task task;

	header->loading_started = true;
	csmemset(&task, 0, sizeof(task));
	match_assert(THIS_FILE, 293, strlen(filename) <= MAXIMUM_FONT_NAME);
	strncpy(task.filename, filename, MAXIMUM_FONT_NAME);
	task.font = font;
	task.map_directory = cache_files_map_directory();
	invalidate_file_handle(&header->file);
	header->task_id = async_task_add(priority, (async_task *)&task, _async_category_none, font_load_callback, &header->loading_finished);

	if (blocking)
	{
		async_yield_until_done_attributed(&header->loading_finished, false, _yield_for_font_cache);
		font_header_validate(&header->public_header);
	}
}

static async_completion font_load_callback(async_task *in_task)
{
	font_load_task *task = (font_load_task *)in_task;
	long font = task->font;
	char const *file_name = task->filename;
	char const *map_directory = task->map_directory;
	font_header_global *header = &font_header_globals[font];
	bool done = false;

	match_assert(THIS_FILE, 232, sizeof(font_load_task) == sizeof(async_task));

	if (!file_handle_is_valid(header->file))
	{
		char full_file_name[256];
#ifdef _XBOX
		unsigned long share_mode = 0;
#else
		unsigned long share_mode = FILE_SHARE_READ;
#endif // _XBOX

		sprintf(full_file_name, "%sfonts\\%s", map_directory, file_name);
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
		match_assert(THIS_FILE, 258, new_position == k_font_file_public_header_offset);

		success = ReadFile(header->file.handle, &header->public_header, sizeof(header->public_header), &bytes_read, NULL);
		match_assert(THIS_FILE, 264, success);
		match_assert(THIS_FILE, 265, bytes_read == sizeof(header->public_header));

		font_header_validate(&header->public_header);
		done = true;
	}

	return done ? _async_completion_done : _async_completion_retry;
}

static async_completion font_character_service_request(async_task *in_task)
{
	bool failed = false;
	async_completion callback_status;
	font_character_load_parameters *parameters = (font_character_load_parameters *)in_task;

	match_assert(THIS_FILE, 347, parameters->font >= 0);
	match_assert(THIS_FILE, 348, parameters->font < MAXIMUM_LOADED_FONTS);

	font_header_global *header = &font_header_globals[parameters->font];

	match_assert(THIS_FILE, 352, header->loading_finished);

	if (parameters->state == _character_load_state_index)
	{
		unsigned long new_position = SetFilePointer(header->file.handle, FONT_FILE_CHARACTER_INDICES_OFFSET + parameters->character * sizeof(long), NULL, FILE_BEGIN);
		unsigned long bytes_read;
		BOOL success = ReadFile(header->file.handle, &parameters->character_index, sizeof(parameters->character_index), &bytes_read, NULL);

		if (!success || bytes_read != sizeof(parameters->character_index))
		{
			failed = true;
			goto cleanup;
		}

		parameters->state++;
		callback_status = _async_completion_retry;
	}
	else if (parameters->state == _character_load_state_character)
	{
		unsigned long new_position = SetFilePointer(header->file.handle, FONT_FILE_CHARACTERS_OFFSET + parameters->character_index * sizeof(font_character), NULL, FILE_BEGIN);
		unsigned long bytes_read;
		BOOL success = ReadFile(header->file.handle, parameters->font_character, sizeof(font_character), &bytes_read, NULL);

		if (!success || bytes_read != sizeof(font_character))
		{
			failed = true;
			goto cleanup;
		}

		font_character_validate(&parameters->font_character->public_character);
		parameters->state++;
		callback_status = _async_completion_retry;
	}
	else if (parameters->state == _character_load_state_pixels)
	{
		if (parameters->font_character->compressed_pixels)
		{
			unsigned long new_position = SetFilePointer(header->file.handle, parameters->font_character->public_character.pixel_address, NULL, FILE_BEGIN);
			unsigned long bytes_read;
			BOOL success = ReadFile(header->file.handle, parameters->font_character->compressed_pixels, parameters->font_character->public_character.packed_size, &bytes_read, NULL);

			if (!success || bytes_read != parameters->font_character->public_character.packed_size)
			{
				failed = true;
				goto cleanup;
			}
		}

		parameters->state++;
		callback_status = _async_completion_defer;
	}
	else if (parameters->state == _character_load_state_done)
	{
		lra_unlock(font_pixels_cache, parameters->font_character->compressed_pixels);
		parameters->state++;
		callback_status = _async_completion_done;
	}

cleanup:
	if (failed)
	{
		parameters->state = _character_load_state_done;
		callback_status = _async_completion_defer;
	}

	return callback_status;
}

void font_character_request_proc(long block_index, void *block, async_task *task)
{
	long font_index = block_index >> UTF32_BITS;
	word utf16_character = (word)(block_index & MAXIMUM_UTF_16);
	font_header *public_header = font_get_header_internal((internal_font_id)font_index);
	font_header_global *font_header = (font_header_global *)public_header;
	font_character_global *new_character = (font_character_global *)block;
	font_character_load_parameters *parameters;

	match_assert(THIS_FILE, 455, font_header->loading_finished);

	csmemset(new_character, 0, sizeof(*new_character));
	new_character->hardware_hook.hardware_character_index = NONE;

	parameters = (font_character_load_parameters *)task;
	csmemset(parameters, 0, sizeof(*task));
	parameters->font = font_index;
	parameters->character = utf16_character;
	parameters->font_character = new_character;
	parameters->state = _character_load_state_index;

	new_character->compressed_pixels = NULL;
	new_character->compressed_pixels = lra_allocate(font_pixels_cache, public_header->maximum_packed_character_size, new_character);
	if (new_character->compressed_pixels)
	{
		lra_lock(font_pixels_cache, new_character->compressed_pixels);
	}
}

void font_character_unload_proc(long block_index, void *block)
{
	font_character_global *character = (font_character_global *)block;
	font_hardware_hook **reference = character->hardware_hook.hardware_character_reference;

	if (reference)
	{
		*reference = NULL;
	}

	if (character->compressed_pixels)
	{
		match_assert(THIS_FILE, 496, !lra_is_locked(font_pixels_cache, character->compressed_pixels));
		lra_free(font_pixels_cache, character->compressed_pixels);
	}
}

void font_get_character_pixels(font_header *header, font_character *character, void *buffer, long *buffer_size)
{
	font_header_global *font_header = (font_header_global *)header;
	font_character_global *font_character = (font_character_global *)character;
	long bpp = 1;

	match_assert(THIS_FILE, 515, font_header != NULL);
	match_assert(THIS_FILE, 516, font_character != NULL);

	long unpacked_size = font_character->public_character.bitmap_height * font_character->public_character.bitmap_width;
	long packed_size = character->packed_size;

	match_assert(THIS_FILE, 522, buffer != NULL);
	match_assert(THIS_FILE, 523, buffer_size!=NULL);

	if (*buffer_size >= unpacked_size)
	{
		char packed_pixels[MAXIMUM_PACKED_CHARACTER_SIZE];
		void *pixels = NULL;

		if (font_character->compressed_pixels)
		{
			pixels = font_character->compressed_pixels;
		}
		else
		{
			long position = character->pixel_address;
			long volatile bytes_read;
			bool volatile done;

			async_read_position(font_header->file, packed_pixels, packed_size, position, _async_category_none, _async_priority_generic_blocking, &bytes_read, &done);
			async_yield_until_done_attributed(&done, true, _yield_for_font_cache);
			if (bytes_read == packed_size)
			{
				pixels = packed_pixels;
			}
		}

		if (pixels)
		{
			font_unpack_character_pixels(character->packed_size, pixels, buffer);
			*buffer_size = unpacked_size;
		}
		else
		{
			*buffer_size = NONE;
		}
	}
	else
	{
		*buffer_size = NONE;
	}
}

font_hardware_hook *font_character_get_hardware_hook(font_character *character)
{
	font_character_global *font_character = (font_character_global *)character;
	font_hardware_hook *hardware_hook = &font_character->hardware_hook;

	return hardware_hook;
}

static font_header *font_get_header_internal(internal_font_id internal_id)
{
	font_header_global *font_header_global = &font_header_globals[internal_id];
	font_header *header = NULL;

	match_assert(THIS_FILE, 587, internal_id >= 0);
	match_assert(THIS_FILE, 588, internal_id < MAXIMUM_LOADED_FONTS);

	if (font_header_global->loading_finished || font_header_global->loading_started)
	{
		if (!font_header_global->loading_finished)
		{
			async_task_change_priority(font_header_global->task_id, _async_priority_generic_blocking);
			async_yield_until_done_attributed(&font_header_global->loading_finished, false, _yield_for_font_cache);
		}
		header = &font_header_global->public_header;
	}

	return header;
}

font_header *font_get_header(font_id font)
{
	internal_font_id internal_id = font_indices[font];
	font_header *header = font_get_header_internal(internal_id);

	return header;
}

long font_get_line_height(font_id font, bool include_leading)
{
	font_header *header = font_get_header(font);
	long line_height = 0;

	if (header)
	{
		line_height = header->ascending_height + header->descending_height + header->leading_height;
	}

	return line_height;
}

short font_get_kerning_pair_offset(font_header *header, unsigned long first_character, unsigned long second_character)
{
	short offset = 0;

	match_assert(THIS_FILE, 637, header != NULL);

	if (first_character && second_character &&
		first_character <= MAXIMUM_KERNED_CHARACTER && second_character <= MAXIMUM_KERNED_CHARACTER &&
		BIT_VECTOR_TEST_FLAG(header->kerned_first_characters, first_character))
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

utf32 const_utf16_to_utf32(wchar_t const *src, wchar_t const **next)
{
	return utf16_to_utf32((wchar_t *)src, (wchar_t **)next);
}

/* Returns the count of characters written, 0 if there is no space. */
long utf32_to_utf16(utf32 character, wchar_t *dst, long size)
{
	long characters_written = 0;
	unsigned long U = character.character;

	if (U <= MAXIMUM_UTF_32)
	{
		if (U < FIRST_SUPPLEMENTARY_CHARACTER)
		{
			if (size > 0 && dst)
			{
				dst[characters_written] = (wchar_t)U;
				characters_written++;
			}
		}
		else
		{
			U -= FIRST_SUPPLEMENTARY_CHARACTER;

			unsigned long w1 = FIRST_HIGH_SURROGATE;
			unsigned long w2 = FIRST_LOW_SURROGATE;

			w1 |= (U >> SURROGATE_BITS) & MASK(SURROGATE_BITS);
			w2 |= U & MASK(SURROGATE_BITS);

			if (dst && size > 0)
			{
				dst[characters_written] = (wchar_t)w1;
				characters_written++;
				if (size > 1)
				{
					dst[characters_written] = (wchar_t)w2;
					characters_written++;
				}
			}
		}
	}

	return characters_written;
}

utf32 utf16_to_utf32(wchar_t *src, wchar_t **next)
{
	utf32 character;
	unsigned long w1;
	unsigned long w2;

	match_assert(THIS_FILE, 809, NULL != src);

	character.character = 0;
	w1 = src[0];

	if (w1 == 0)
	{
	}
	else if (w1 < FIRST_HIGH_SURROGATE || w1 > LAST_LOW_SURROGATE)
	{
		character.character = w1;
		src++;
	}
	else if (w1 < FIRST_HIGH_SURROGATE || w1 > LAST_HIGH_SURROGATE)
	{
		src++;
	}
	else
	{
		w2 = src[1];

		if (w2 < FIRST_LOW_SURROGATE || w2 > LAST_LOW_SURROGATE)
		{
			src++;
		}
		else
		{
			match_assert(THIS_FILE, 851, sizeof(w1) == 4);

			/* an original bug: this is a logical or, and the first supplementary character is not added */
			character.character = ((w1 & MASK(SURROGATE_BITS)) << SURROGATE_BITS) || (w2 & MASK(SURROGATE_BITS));
			src += 2;
		}
	}

	if (next)
	{
		*next = src;
	}

	return character;
}

font_character *font_character_load(font_header *header, utf32 character)
{
	if (character.character >= k_first_unicode_private_font_icon && character.character <= k_last_unicode_private_font_icon)
	{
		character = font_character_find_cache_character_from_icon_character(header, character);
	}

	long character_id = font_character_get_key(header, character);
	font_character *result = (font_character *)async_cache_block_load(font_character_cache, character_id);

	return result;
}

static long font_character_get_key(font_header *header, utf32 character)
{
	internal_font_id id = font_header_get_id(header);
	long block_index = (id << UTF32_BITS) | character.character;

	match_assert(THIS_FILE, 875, id == ((id << UTF32_BITS) >> UTF32_BITS));
	match_assert(THIS_FILE, 876, character.character <= MAXIMUM_UTF_32);

	return block_index;
}

static internal_font_id font_header_get_id(font_header *header)
{
	font_header_global *font_header = (font_header_global *)header;
	internal_font_id internal_id = (internal_font_id)(font_header - font_header_globals);

	return internal_id;
}

static utf32 font_character_find_cache_character_from_icon_character(font_header *header, utf32 character)
{
	return character;
}

font_character *font_character_precache(font_header *header, utf32 character)
{
	if (character.character >= k_first_unicode_private_font_icon && character.character <= k_last_unicode_private_font_icon)
	{
		character = font_character_find_cache_character_from_icon_character(header, character);
	}

	long character_id = font_character_get_key(header, character);
	font_character *result = (font_character *)async_cache_block_precache(font_character_cache, character_id);

	return result;
}

font_character *font_character_loaded(font_header *header, utf32 character)
{
	if (character.character >= k_first_unicode_private_font_icon && character.character <= k_last_unicode_private_font_icon)
	{
		character = font_character_find_cache_character_from_icon_character(header, character);
	}

	long character_id = font_character_get_key(header, character);
	font_character *result = (font_character *)async_cache_block_loaded(font_character_cache, character_id);

	return result;
}

/* Returns the packed size. With no destination it only measures. */
long font_pack_character_pixels(long size, void *in_src, void *in_dst)
{
	long characters_remaining = size;
	long packed_size = 0;
	byte *src = (byte *)in_src;
	byte *dst = (byte *)in_dst;

	while (characters_remaining > 0)
	{
		long characters_encoded = 0;
		long run_length = get_run_length(src, characters_remaining, true);
		long run_length_plus_one = characters_remaining > 1 ? get_run_length(src + 1, characters_remaining - 1, true) : 0;
		byte encoding = encode_pixel(*src);
		e_font_character_pack_mode pack_mode;
		e_pack_single_extra extra;

		match_assert(THIS_FILE, 1056, (run_length) <= characters_remaining);
		match_assert(THIS_FILE, 1057, (run_length_plus_one) <= (characters_remaining - 1));

		if (run_length >= 2)
		{
			pack_mode = encoding != FONT_PIXEL_TRANSPARENT ? _font_character_pack_rle_1 : _font_character_pack_rle_0;
			run_length = MIN(run_length, FONT_CHARACTER_PACK_RUN_LENGTH_MASK);
			if (dst)
			{
				*dst++ = (pack_mode << FONT_CHARACTER_PACK_MODE_SHIFT) | run_length;
			}
			packed_size++;
			characters_encoded = run_length;
		}
		else if (characters_remaining >= 2 && run_length_plus_one <= 1)
		{
			pack_mode = _font_character_pack_double;
			if (dst)
			{
				*dst++ = (pack_mode << FONT_CHARACTER_PACK_MODE_SHIFT) | (encode_pixel(src[0]) << 3) | encode_pixel(src[1]);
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
				if (encode_pixel(src[1]) == FONT_PIXEL_TRANSPARENT)
				{
					run_length_plus_one = MIN(run_length_plus_one, 5);
					switch (run_length_plus_one)
					{
					case 2: extra = _pack_single_extra_2_0; break;
					case 3: extra = _pack_single_extra_3_0; break;
					case 4: extra = _pack_single_extra_4_0; break;
					case 5: extra = _pack_single_extra_5_0; break;
					default: match_unreachable(THIS_FILE, 1103);
					}
				}
				else
				{
					match_assert(THIS_FILE, 1108, 0x7 == encode_pixel(src[1]));

					run_length_plus_one = MIN(run_length_plus_one, 4);
					switch (run_length_plus_one)
					{
					case 2: extra = _pack_single_extra_2_7; break;
					case 3: extra = _pack_single_extra_3_7; break;
					case 4: extra = _pack_single_extra_4_7; break;
					default: match_unreachable(THIS_FILE, 1117);
					}
				}
			}

			if (dst)
			{
				*dst++ = (pack_mode << FONT_CHARACTER_PACK_MODE_SHIFT) | ((encode_pixel(*src) & FONT_PIXEL_ALPHA_MASK) << 3) | extra;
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
				match_unreachable(THIS_FILE, 1156);
			}
		}

		match_assert(THIS_FILE, 1160, characters_encoded <= characters_remaining);
		characters_remaining -= characters_encoded;
		src += characters_encoded;

		{
			long unpacked_size = font_unpack_character_pixels(packed_size, in_dst, NULL);

			match_assert(THIS_FILE, 1169, unpacked_size == (size - characters_remaining));
		}
	}

	if (dst)
	{
		match_assert(THIS_FILE, 1176, packed_size == (((long) dst) - ((long) in_dst)));
	}

	return packed_size;
}

static byte encode_pixel(byte pixel)
{
	byte encoding = (pixel >> FONT_PIXEL_ALPHA_SHIFT) & FONT_PIXEL_ALPHA_MASK;

	return encoding;
}

static long get_run_length(byte *src, long max, bool valid_encoding_only)
{
	long run_length = 0;
	byte encoding = encode_pixel(*src);

	if (!valid_encoding_only || encoding == FONT_PIXEL_TRANSPARENT || encoding == FONT_PIXEL_OPAQUE)
	{
		while (encoding == encode_pixel(src[run_length]))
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
long font_unpack_character_pixels(long size, void *in_src, void *in_dst)
{
	long bytes_remaining = size;
	long unpacked_size = 0;
	byte *src = (byte *)in_src;
	byte *dst = (byte *)in_dst;

	while (bytes_remaining > 0)
	{
		long run_length;
		byte run_value;
		long bytes_decoded = 0;
		e_font_character_pack_mode pack_mode = (e_font_character_pack_mode)((*src >> FONT_CHARACTER_PACK_MODE_SHIFT) & FONT_CHARACTER_PACK_MODE_MASK);
		e_pack_single_extra extra;

		switch (pack_mode)
		{
		case _font_character_pack_rle_0:
		case _font_character_pack_rle_1:
			run_length = *src & FONT_CHARACTER_PACK_RUN_LENGTH_MASK;
			if (dst)
			{
				run_value = pack_mode == _font_character_pack_rle_0 ? 0 : UNSIGNED_CHAR_MAX;
				csmemset(dst, run_value, run_length);
				dst += run_length;
			}
			unpacked_size += run_length;
			bytes_decoded = 1;
			break;

		case _font_character_pack_double:
			if (dst)
			{
				*dst++ = decode_pixel((*src >> 3) & FONT_PIXEL_ALPHA_MASK);
				*dst++ = decode_pixel(*src & FONT_PIXEL_ALPHA_MASK);
			}
			unpacked_size += 2;
			bytes_decoded = 1;
			break;

		case _font_character_pack_single:
			if (dst)
			{
				*dst++ = decode_pixel((*src >> 3) & FONT_PIXEL_ALPHA_MASK);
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
				run_value = 0;
				break;
			case _pack_single_extra_4_7:
				run_length = 4;
				run_value = UNSIGNED_CHAR_MAX;
				break;
			case _pack_single_extra_2_0:
				run_length = 2;
				run_value = 0;
				break;
			case _pack_single_extra_2_7:
				run_length = 2;
				run_value = UNSIGNED_CHAR_MAX;
				break;
			case _pack_single_extra_3_0:
				run_length = 3;
				run_value = 0;
				break;
			case _pack_single_extra_3_7:
				run_length = 3;
				run_value = UNSIGNED_CHAR_MAX;
				break;
			case _pack_single_extra_4_0:
				run_length = 4;
				run_value = 0;
				break;
			default:
				match_unreachable(THIS_FILE, 1287);
			}

			if (run_length != 0 && dst)
			{
				csmemset(dst, run_value, run_length);
				dst += run_length;
			}
			unpacked_size += run_length;
			bytes_decoded = 1;
			break;

		default:
			match_unreachable(THIS_FILE, 1305);
		}

		bytes_remaining -= bytes_decoded;
		src += bytes_decoded;
	}

	if (dst)
	{
		match_assert(THIS_FILE, 1314, unpacked_size == (((long) dst) - ((long) in_dst)));
	}

	return unpacked_size;
}

static byte decode_pixel(byte quantized_pixel)
{
	byte pixel;

	match_assert(THIS_FILE, 981, quantized_pixel <= 0x7);

	pixel = (quantized_pixel << 5) | (quantized_pixel << 2) | (quantized_pixel >> 1);

	return pixel;
}

void font_header_validate(font_header *header)
{
	match_assert(THIS_FILE, 1326, FONT_VERSION == header->version);
	match_assert(THIS_FILE, 1327, header->total_packed_character_size > 0);
	match_assert(THIS_FILE, 1328, header->total_packed_character_size < (128 * MEG));

	match_assert(THIS_FILE, 1330, header->character_count > 0);
	match_assert(THIS_FILE, 1331, header->character_count < (1 * MEG));
}

void font_character_validate(font_character *character)
{
	match_assert(THIS_FILE, 1339, character->bitmap_height < 128);
	match_assert(THIS_FILE, 1340, character->bitmap_origin_x < 128);
	match_assert(THIS_FILE, 1341, character->bitmap_origin_y < 128);
	match_assert(THIS_FILE, 1342, character->bitmap_width < 128);
	match_assert(THIS_FILE, 1343, character->character_width < 128);

	match_assert(THIS_FILE, 1345, character->pixel_address >= 0);
	match_assert(THIS_FILE, 1346, character->pixel_address < (128 * MEG));
}
