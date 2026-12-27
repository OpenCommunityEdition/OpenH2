#ifndef __FONT_FALLBACK_H__
#define __FONT_FALLBACK_H__
#pragma once

/* ---------- headers */

#include "text/font_group.h"

/* ---------- prototypes */

long fallback_read(void *buffer, unsigned long offset, long count);

/* ---------- globals */

extern byte const k_fallback_font_data[];
extern long const k_fallback_font_character_count;
extern char const *k_fallback_font_name;
extern s_font_header const *k_fallback_font_header;
extern long const *k_fallback_font_remap_table;
extern s_font_character const *k_fallback_font_characters;
extern byte const *k_fallback_font_pixel_base;

#endif // __FONT_FALLBACK_H__
