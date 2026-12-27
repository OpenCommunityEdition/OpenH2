#ifndef __FONT_GROUP_H__
#define __FONT_GROUP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"
#include "text/unicode.h"

/* ---------- constants */

enum
{
	FONT_VERSION = 0xF0000001,
	MAXIMUM_KERNED_CHARACTER = 255,
	MAXIMUM_KERNING_PAIRS = 96
};

/* A font file: a header, the index of every character, and the characters. */
enum
{
	k_font_file_public_header_offset = 0x200,
	FONT_FILE_CHARACTER_INDICES_OFFSET = 0x400,
	FONT_FILE_CHARACTERS_OFFSET = 0x40400
};

/* the font files that are loaded: several fonts can have the same */
enum internal_font_id
{
	_invalid_internal_font = NONE,
	MAXIMUM_LOADED_FONTS = 10
};

enum font_id
{
	_invalid_font = NONE,
	_terminal_font = 0,
	_body_text_font,
	_title_font,
	_super_large_font,
	_large_body_text_font,
	_split_screen_hud_message_font,
	PUBLIC_FONT_ID_COUNT
};

/* ---------- types */

/* Sorted by first character, then by second character. */
struct kerning_pair
{
	byte first_character;
	byte second_character;
	short offset;
};

struct font_header
{
	long version;
	short ascending_height;
	short descending_height;
	short leading_height;
	short leading_width;
	long character_count;
	long maximum_packed_character_size;
	long maximum_unpacked_character_size;
	long total_packed_character_size;
	long total_unpacked_character_size;
	long kerning_pair_count;
	kerning_pair kerning_pairs[MAXIMUM_KERNING_PAIRS];

	/* the characters that are the first of a kerning pair */
	unsigned long kerned_first_characters[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_KERNED_CHARACTER + 1)];
};

/* What the rasterizer keeps with a character: its place in the hardware character cache. */
struct font_hardware_hook
{
	long hardware_character_index;
	font_hardware_hook **hardware_character_reference;
};

/* As it is in the font file. */
struct font_character
{
	short character_width;
	word packed_size;
	short bitmap_width;
	short bitmap_height;
	short bitmap_origin_x;
	short bitmap_origin_y;
	long pixel_address;
};

/* ---------- forward declarations */

struct async_cache;
struct async_task;
struct lra_cache;

/* ---------- prototypes */

void font_initialize(void);
void font_dispose(void);
void font_character_allocate_pixels(void *reference, void *data);
void font_character_deallocate_pixels(void *reference);
void font_character_request_proc(long block_index, void *block, async_task *task);
void font_character_unload_proc(long block_index, void *block);
void font_get_character_pixels(font_header *header, font_character *character, void *buffer, long *buffer_size);
font_hardware_hook *font_character_get_hardware_hook(font_character *character);
font_header *font_get_header(font_id font);
long font_get_line_height(font_id font, bool include_leading);
short font_get_kerning_pair_offset(font_header *header, unsigned long first_character, unsigned long second_character);
utf32 const_utf16_to_utf32(wchar_t const *src, wchar_t const **next);
long utf32_to_utf16(utf32 character, wchar_t *dst, long size);
utf32 utf16_to_utf32(wchar_t *src, wchar_t **next);
font_character *font_character_load(font_header *header, utf32 character);
font_character *font_character_precache(font_header *header, utf32 character);
font_character *font_character_loaded(font_header *header, utf32 character);
long font_pack_character_pixels(long size, void *in_src, void *in_dst);
long font_unpack_character_pixels(long size, void *in_src, void *in_dst);
void font_header_validate(font_header *header);
void font_character_validate(font_character *character);

/* ---------- globals */

extern lra_cache *font_pixels_cache;
extern async_cache *font_character_cache;

#endif // __FONT_GROUP_H__
