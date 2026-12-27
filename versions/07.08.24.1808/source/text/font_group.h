#ifndef __FONT_GROUP_H__
#define __FONT_GROUP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"

/* ---------- constants */

enum
{
	k_font_version = 0xF0000001,
	k_font_maximum_kerned_character = 255,
	k_font_maximum_number_of_kerning_pairs = 96,
	k_font_character_maximum_bitmap_width = 256,
	k_font_character_maximum_bitmap_height = 128,
	k_font_maximum_packed_byte_count = 8192
};

enum e_font_id
{
	_font_id_fallback = -2,
	_invalid_font = NONE,
	_terminal_font = 0,
	_body_text_font,
	_title_font,
	_super_large_font,
	_large_body_text_font,
	_split_screen_hud_message_font,
	_full_screen_hud_message_font,
	_english_body_text_font,
	_hud_number_font,
	_subtitle_font,
	_main_menu_font,
	_text_chat_font,
	k_public_font_id_count
};

/* A font file: several font ids can share one. */
enum e_font_index
{
	_font_index_fallback = -2,
	_font_index_none = NONE,
	_first_font_index = 0,
	k_maximum_font_index_count = 10
};

/* ---------- types */

/* Sorted by first character, then by second character. */
struct s_kerning_pair
{
	byte first_character;
	byte second_character;
	short offset;
};

struct s_font_header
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
	s_kerning_pair kerning_pairs[k_font_maximum_number_of_kerning_pairs];

	/* the characters that are the first of a kerning pair */
	unsigned long character_has_kerning_pair[BIT_VECTOR_SIZE_IN_LONGS(k_font_maximum_kerned_character + 1)];
};

struct s_font_character
{
	short character_width;
	unsigned short packed_size;
	short bitmap_width;
	short bitmap_height;
	short initial_offset;
	short bitmap_origin_y;
	long pixel_address;
};

inline ENUM_POSTFIX_INCREMENT(e_font_index)

/* ---------- prototypes */

void font_initialize(void);
void font_dispose(void);
s_font_header const *font_get_header(e_font_id font);
short font_get_kerning_pair_offset(s_font_header const *header, unsigned long first_character, unsigned long second_character);
long font_pack_character_pixels(long size, unsigned short *in_src, void *in_dst);
long font_unpack_character_pixels(long size, void *in_src, unsigned short *in_dst);
e_font_index font_get_font_index(e_font_id font);
s_file_handle font_index_get_file(e_font_index font_index);
void font_idle(void);
void font_invalidate_cached_fonts(void);
void font_header_validate(s_font_header *header);
void font_character_validate(s_font_character *character);
long font_get_line_height(e_font_id font);
void font_initialize_emergancy(void);

#endif // __FONT_GROUP_H__
