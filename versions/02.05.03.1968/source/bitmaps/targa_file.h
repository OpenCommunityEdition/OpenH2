#ifndef __TARGA_FILE_H__
#define __TARGA_FILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_tga_image_type_none = 0,
	_tga_image_type_uncompressed_color_mapped,
	_tga_image_type_uncompressed_true_color,
	_tga_image_type_uncompressed_black_and_white
};

enum
{
	/* the lower bits are the number of bits of the alpha channel */
	_tga_image_descriptor_horizontal_orientation_bit = 4,
	_tga_image_descriptor_vertical_orientation_bit
};

/* ---------- forward declarations */

struct bitmap_data;
struct file_reference;

/* ---------- types */

#pragma pack(push, 1)
struct tga_header
{
	byte id_length;
	byte color_map_type;
	byte image_type;
	word first_color_map_entry_index;
	word color_map_length;
	byte color_map_entry_size;
	word x_origin;
	word y_origin;
	word width;
	word height;
	byte depth;
	byte image_descriptor;
};
#pragma pack(pop)

/* ---------- prototypes */

bitmap_data *targa_import(file_reference *file);

#endif // __TARGA_FILE_H__
