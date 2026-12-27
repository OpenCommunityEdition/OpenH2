#ifndef __TEXTURE_PAGE_H__
#define __TEXTURE_PAGE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct s_data_array;

struct texture_page_texture
{
	short identifier;
	bool sorted;
	short x;
	short y;
	short width;
	short height;
};

struct texture_page
{
	bool contains_unsorted_textures;
	unsigned long user_data;
	short width;
	short height;
	word spacing;
	long texture_pixel_count;
	long used_pixel_count;
	s_data_array *textures;
};

/* ---------- prototypes */

texture_page *texture_page_new(unsigned long user_data, short page_width, short page_height, short spacing);
void texture_page_delete(texture_page *texture_page);
void texture_page_textures_begin(texture_page *texture_page);
long texture_page_texture_new(texture_page *texture_page, short width, short height, bool immediate);
void texture_page_texture_delete(texture_page *texture_page, long texture_index);
void texture_page_textures_cancel(texture_page *texture_page);
bool texture_page_textures_end(texture_page *texture_page);
texture_page_texture *texture_page_texture_get(texture_page *texture_page, long texture_index);
bool texture_page_resize(texture_page *texture_page, short width, short height);
real texture_page_fraction_used(texture_page const *texture_page, bool sorted_only);

#endif // __TEXTURE_PAGE_H__
