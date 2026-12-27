#ifndef __FONT_CACHE_H__
#define __FONT_CACHE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

enum e_font_cache_flags
{
	_font_cache_block_bit = 0,
	_font_cache_load_bit,
	k_font_cache_flag_count
};

enum e_character_data_index
{
	_character_data_index_none = NONE
};

/* ---------- forward declarations */

struct s_font_character;
struct utf32;

/* ---------- prototypes */

void font_cache_new(void);
void font_cache_delete(void);
void font_cache_debug_render(void);
void font_cache_idle_status_lines(void);
void font_cache_idle(void);
bool font_cache_get_pixels(e_character_data_index character_data_index, c_static_array<unsigned short, 32768> *pixel_buffer);
s_font_character const *font_cache_character_load(e_font_id font, utf32 character);
s_font_character const *font_cache_character_precache(e_font_id font, utf32 character);
s_font_character const *font_cache_cahracter_loaded(e_font_id font, utf32 character);
long character_data_get_hardware_block_index(e_character_data_index character_data_index);
void character_data_set_hardware_block_index(e_character_data_index character_data_index, long hardware_block_index);
e_character_data_index font_cache_get_character_data_index(e_font_id font, utf32 character);
s_font_character const *character_data_get_character(e_character_data_index character_data_index);
void font_cache_flush(void);
bool font_character_predict(e_font_id font, utf32 character);

/* ---------- globals */

extern bool g_font_cache_status;

#endif // __FONT_CACHE_H__
