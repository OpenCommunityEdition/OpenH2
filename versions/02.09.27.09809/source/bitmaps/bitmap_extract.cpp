/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>
#include "bitmaps/bitmap_drawing.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_palettes.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_quantitize.h"
#include "bitmaps/tiff_file.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/data_compress.h"
#include "memory/texture_page.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\bitmaps\\bitmap_extract.cpp"

enum
{
	MAXIMUM_TEMPORARY_BITMAPS = 1024,
	MAXIMUM_NUMBER_OF_TEXTURE_PAGES = 32,
	MINIMUM_SPRITE_TEXTURE_PAGE_DIMENSION = 32,
	MAXIMUM_SPRITE_TEXTURE_PAGE_DIMENSION = 512,
	BITMAP_MAXIMUM_SPRITE_PAGE_MIPMAP_COUNT = 2
};

enum
{
	_row_state_searching = 0,
	_row_state_in_bitmap,
	_row_state_done
};

/* ---------- types */

struct extracted_bitmap
{
	bitmap_data *bitmap;
	short sequence_index;
	short sprite_index;
	short texture_page_index;
	long texture_index;
};

/* Where a face lies in the cross of a cube map without a plate, and in which directions its pixels go. */
struct cube_map_face_source
{
	short x_block;
	short y_block;
	short x_edge;
	short y_edge;
	short x_column_delta;
	short y_column_delta;
	short x_row_delta;
	short y_row_delta;
};

/* Apart from s_extract_data: a pointer to a member of that one is taken, and the code of extract_bitmap shows that
cl knew the count could not change through a pointer. Halo 2 Vista (August 2007) has the pointer and the count at the same
place in front of extract_data, but shows no names: those of this struct and of its members are made up; cl orders the
statics of a file by their names, and this one lands in front of extract_data as in the original. */
struct s_temporary_bitmap_list
{
	extracted_bitmap *bitmaps;
	short count;
};

struct s_extract_data
{
	pixel32 background_color;
	pixel32 sequence_divider_color;
	pixel32 dummy_space_color;
	bool valid_plate;
	bool no_sequence_dividers;
	bitmap_group *group;
	bitmap_data *plate;
	char const *debug_plate_name;
	bitmap_group_sequence *sequence;
	short sequence_index;
	short bitmap_index;
};

/* ---------- prototypes */

static void preprocess_plate();
static bool extract_no_plate();
static short extract_find_row_bottom(short *top_reference);
static void extract_verify_unbroken_horizontal_border(short bottom);
static bool extract_bitmaps_in_row(short top, short bottom);
static bool extract_plate();
static bool extract_plateless_cube_map(bitmap_data const *bitmap);
static bool extract_bitmap(rectangle2d const *bounds);
static bool extract_adjust_bounds(rectangle2d const *bounds, rectangle2d *adjusted_bounds_reference);
static short extract_get_bitmap_format(bitmap_data const *bitmap);
static short extract_bitmap_to_group(bitmap_data const *bitmap);
static void extract_mipmaps_to_bitmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, long flags);
static void extract_pixels_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index);
void extract_pixels_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
static void build_texture_pages_by_sequence(texture_page **texture_pages, short *texture_page_count, short page_size, short spacing);
static bool process_3d_bitmaps();
static bool process_cube_maps();
static bool process_sprites();

/* ---------- globals */

static s_temporary_bitmap_list temporary_bitmap_list;
static s_extract_data extract_data;

/* ---------- public code */

bool bitmaps_extract_from_plate(bitmap_data const *plate, bitmap_group *group, char const *debug_plate_name)
{
	unsigned long compressed_plate_size;
	void *compressed_plate;
	bool success;

	match_assert(THIS_FILE, 130, bitmap_verify(plate, TRUE));
	match_assert(THIS_FILE, 131, group);

	compressed_plate_size = bitmap_get_pixel_data_size(plate);
	group->import_width = plate->width;
	group->import_height = plate->height;
	tag_data_resize(&group->import_bitmap, compressed_plate_size);

	if (group->import_bitmap.address)
	{
		if (data_compress(
			bitmap_mipmap_address(plate, 0),
			compressed_plate_size,
			group->import_bitmap.address,
			&compressed_plate_size,
			compressed_plate_size))
		{
			compressed_plate = debug_realloc(group->import_bitmap.address, compressed_plate_size, 0, THIS_FILE, 146, NULL, NULL, NULL);

			if (compressed_plate)
			{
				group->import_bitmap.address = compressed_plate;
				group->import_bitmap.size = compressed_plate_size;
				success = bitmaps_extract(group, debug_plate_name);
			}
			else
			{
				error(_error_silent, "### ERROR extract: failed to realloc color plate");
				success = false;
			}
		}
		else
		{
			error(_error_silent, "### ERROR extract: failed to compress color plate");
			success = false;
		}
	}
	else
	{
		error(_error_silent, "### ERROR extract: failed to allocate temporary buffer");
		success = false;
	}

	return success;
}

bool bitmaps_extract(bitmap_group *group, char const *debug_plate_name)
{
	unsigned long decompressed_plate_size;
	bool valid_plate;
	bool success = true;

	match_assert(THIS_FILE, 182, group);
	match_assert(THIS_FILE, 183, group->type >=0 && group->type <NUMBER_OF_BITMAP_GROUP_TYPES);
	match_assert(THIS_FILE, 184, group->format>=0 && group->format<NUMBER_OF_BITMAP_GROUP_FORMATS);
	match_assert(THIS_FILE, 185, group->usage >=0 && group->usage <NUMBER_OF_BITMAP_GROUP_USAGES);

	temporary_bitmap_list.count = 0;
	temporary_bitmap_list.bitmaps = (extracted_bitmap *)match_malloc(THIS_FILE, 188, MAXIMUM_TEMPORARY_BITMAPS * sizeof(*temporary_bitmap_list.bitmaps));

	if (!temporary_bitmap_list.bitmaps)
	{
		error(_error_silent, "### ERROR extract: failed to allocate bitmap array");
		success = false;
	}

	if (!success ||
		!tag_block_resize(&group->bitmaps, 0) ||
		!tag_block_resize(&group->sequences, 0) ||
		!tag_data_resize(&group->pixel_data, 0))
	{
		error(_error_silent, "### ERROR extract: failed to resize bitmap group tags to zero");
		success = false;
	}
	else
	{
		extract_data.sequence = NULL;
		extract_data.sequence_index = NONE;
		extract_data.group = group;
		extract_data.plate = bitmap_2d_new(group->import_width, group->import_height, 0, _bitmap_format_a8r8g8b8, 0);

		if (extract_data.plate)
		{
			decompressed_plate_size = data_decompressed_size(group->import_bitmap.address, group->import_bitmap.size);
			match_assert(THIS_FILE, 260, decompressed_plate_size==sizeof(pixel32)*group->import_width*group->import_height);

			if (data_decompress(
				group->import_bitmap.address,
				group->import_bitmap.size,
				bitmap_mipmap_address(extract_data.plate, 0),
				&decompressed_plate_size,
				decompressed_plate_size))
			{
				preprocess_plate();
				valid_plate = extract_data.valid_plate;
				extract_data.debug_plate_name = debug_plate_name;

				if (valid_plate)
				{
					success = extract_plate();
				}
				else
				{
					success = extract_no_plate();
				}

				bitmap_delete(extract_data.plate);
			}
			else
			{
				error(_error_silent, "### ERROR extract: failed to decompress color plate");
				success = false;
			}
		}
		else
		{
			error(_error_silent, "### ERROR extract: failed to allocate color plate");
			success = false;
		}
	}

	if (success)
	{
		switch (extract_data.group->type)
		{
		case _bitmap_group_type_2d_textures:
		case _bitmap_group_type_interface_bitmaps:
			break;
		case _bitmap_group_type_3d_textures:
			success = process_3d_bitmaps();
			break;
		case _bitmap_group_type_cube_maps:
			success = process_cube_maps();
			break;
		case _bitmap_group_type_sprites:
			success = process_sprites();
			break;
		default:
			match_vassert(THIS_FILE, 311, false, "### ERROR unsupported bitmap group type");
			break;
		}
	}

	if (temporary_bitmap_list.bitmaps)
	{
		match_free(THIS_FILE, 317, temporary_bitmap_list.bitmaps);
	}

	return success;
}

static void preprocess_plate()
{
	if (extract_data.plate->width >= 3)
	{
		short x;

		extract_data.valid_plate = true;
		extract_data.no_sequence_dividers = false;
		extract_data.background_color = PIXEL32_RGB_BITS(*(pixel32 *)bitmap_2d_address(extract_data.plate, 0, 0, 0));
		extract_data.sequence_divider_color = PIXEL32_RGB_BITS(*(pixel32 *)bitmap_2d_address(extract_data.plate, 1, 0, 0));
		extract_data.dummy_space_color = PIXEL32_RGB_BITS(*(pixel32 *)bitmap_2d_address(extract_data.plate, 2, 0, 0));

		if (extract_data.dummy_space_color == extract_data.sequence_divider_color &&
			extract_data.sequence_divider_color != PIXEL32_FROM_ARGB(0, 0, 0, 255))
		{
			extract_data.valid_plate = false;
		}

		if (extract_data.background_color == extract_data.sequence_divider_color)
		{
			extract_data.dummy_space_color = PIXEL32_FROM_ARGB(0, 0, 255, 255);
			extract_data.no_sequence_dividers = true;
		}

		for (x = 3; x < extract_data.plate->width; x++)
		{
			pixel32 top_color = PIXEL32_RGB_BITS(*(pixel32 *)bitmap_2d_address(extract_data.plate, x, 0, 0));
			pixel32 bottom_color = PIXEL32_RGB_BITS(*(pixel32 *)bitmap_2d_address(extract_data.plate, x, 1, 0));

			if (top_color != extract_data.background_color && bottom_color != extract_data.sequence_divider_color)
			{
				extract_data.valid_plate = false;
			}
		}
	}
	else
	{
		extract_data.valid_plate = false;
		extract_data.no_sequence_dividers = false;
	}

	if (!extract_data.valid_plate)
	{
		extract_data.dummy_space_color = PIXEL32_ALPHA_MASK;
		extract_data.sequence_divider_color = PIXEL32_ALPHA_MASK;
		extract_data.background_color = PIXEL32_ALPHA_MASK;
	}

	return;
}

static bool extract_no_plate()
{
	rectangle2d bounds;
	bitmap_group *group = extract_data.group;
	bool success = true;

	if (group->format == _bitmap_group_format_compressed_color_key_transparency && extract_data.valid_plate)
	{
		error(_error_silent, "### ERROR extract: compressed color-key transparency format must use a valid plate");
		success = false;
	}
	else
	{
		switch (group->type)
		{
		case _bitmap_group_type_2d_textures:
		case _bitmap_group_type_cube_maps:
		case _bitmap_group_type_interface_bitmaps:
			{
				short plate_width;
				short plate_height;
				short sequence_index;

				bounds.y0 = 0;
				bounds.x0 = 0;
				plate_width = extract_data.plate->width;
				plate_height = extract_data.plate->height;
				bounds.x1 = plate_width;
				bounds.y1 = plate_height;
				sequence_index = (short)tag_block_add_element(&group->sequences);
				extract_data.sequence_index = sequence_index;
				extract_data.sequence = TAG_BLOCK_GET_ELEMENT(&extract_data.group->sequences, sequence_index, bitmap_group_sequence);
				extract_data.sequence->first_bitmap_index = NONE;
				extract_bitmap(&bounds);
				break;
			}
		case _bitmap_group_type_3d_textures:
			error(_error_silent, "### ERROR can't extract 3D textures without a valid plate");
			success = false;
			break;
		case _bitmap_group_type_sprites:
			error(_error_silent, "### ERROR can't extract sprites without a valid plate");
			success = false;
			break;
		default:
			match_vassert(THIS_FILE, 432, false, "### ERROR unsupported bitmap group type");
			break;
		}
	}

	return success;
}

static short extract_find_row_bottom(short *top_reference)
{
	short bottom;

	match_assert(THIS_FILE, 483, top_reference);

	if (extract_data.no_sequence_dividers)
	{
		bool found_bitmap_row = false;

		for (bottom = *top_reference; bottom < extract_data.plate->height; bottom++)
		{
			short x;
			bool row_has_data = false;

			for (x = 0; x < extract_data.plate->width; x++)
			{
				pixel32 color = PIXEL32_RGB_BITS(*(pixel32 *)bitmap_2d_address(extract_data.plate, x, bottom, 0));

				if (color != extract_data.background_color)
				{
					row_has_data = true;
				}
			}

			if (row_has_data)
			{
				found_bitmap_row = true;
			}
			else if (found_bitmap_row)
			{
				break;
			}
			else
			{
				*top_reference = bottom + 1;
			}
		}
	}
	else
	{
		bool found_background = false;

		for (bottom = *top_reference; bottom < extract_data.plate->height; bottom++)
		{
			pixel32 color = PIXEL32_RGB_BITS(*(pixel32 *)bitmap_2d_address(extract_data.plate, 0, bottom, 0));

			if (color == extract_data.background_color)
			{
				found_background = true;
			}
			else if (color == extract_data.sequence_divider_color && found_background)
			{
				break;
			}
			else
			{
				*top_reference = bottom + 1;
			}
		}
	}

	return bottom;
}

static void extract_verify_unbroken_horizontal_border(short bottom)
{
	if (bottom >= 0 && bottom < extract_data.plate->height)
	{
		short x;

		for (x = 0; x < extract_data.plate->width; x++)
		{
			if (PIXEL32_RGB_BITS(*(pixel32 *)bitmap_2d_address(extract_data.plate, x, bottom, 0)) != extract_data.sequence_divider_color)
			{
				error(_error_silent, "### WARNING horizontal border broken at (#%d,#%d)", x, bottom);
				break;
			}
		}
	}

	return;
}

static bool extract_bitmaps_in_row(short top, short bottom)
{
	short x;
	bool success = true;

	match_assert(THIS_FILE, 573, top>=0);
	match_assert(THIS_FILE, 574, bottom>=top);
	match_assert(THIS_FILE, 575, bottom<=extract_data.plate->height);

	x = 0;

	while (success && x < extract_data.plate->width)
	{
		rectangle2d bounds;
		short state = _row_state_searching;

		bounds.x0 = SHORT_MAX;
		bounds.y0 = top;
		bounds.x1 = SHORT_MIN;
		bounds.y1 = bottom;

		while (x < extract_data.plate->width && state != _row_state_done)
		{
			short y;
			bool found_bitmap = false;
			bool found_sequence_divider = false;

			for (y = top; y < bottom; y++)
			{
				pixel32 color = PIXEL32_RGB_BITS(*(pixel32 *)bitmap_2d_address(extract_data.plate, x, y, 0));

				if (color == extract_data.sequence_divider_color)
				{
					found_sequence_divider = true;
				}
				else if (color != extract_data.background_color)
				{
					found_bitmap = true;

					switch (state)
					{
					case _row_state_searching:
						state = _row_state_in_bitmap;
						bounds.x0 = x;
					case _row_state_in_bitmap:
						bounds.y0 = MIN(y, bounds.y0);
						bounds.y1 = MAX(y, bounds.y1);
						bounds.x1 = x;
						break;
					}
				}
			}

			if ((found_sequence_divider || extract_data.no_sequence_dividers) && !found_bitmap)
			{
				if (state == _row_state_in_bitmap)
				{
					state = _row_state_done;
				}
			}

			if (state == _row_state_in_bitmap && !found_bitmap)
			{
				state = _row_state_done;
			}

			x++;
		}

		if (state != _row_state_searching)
		{
			rectangle2d adjusted_bounds;

			bounds.x1++;
			bounds.y1++;
			adjusted_bounds = bounds;

			if (TEST_BIT(extract_data.group->flags, _bitmap_group_extract_sprites_filthy_bug_fix_bit))
			{
				short trim_y;

				for (trim_y = adjusted_bounds.y0; trim_y < adjusted_bounds.y1; trim_y++)
				{
					short trim_x;

					for (trim_x = adjusted_bounds.x0; trim_x < adjusted_bounds.x1; trim_x++)
					{
						pixel32 color = PIXEL32_RGB_BITS(*(pixel32 *)bitmap_2d_address(extract_data.plate, trim_x, trim_y, 0));

						if (color != extract_data.background_color)
						{
							break;
						}
					}

					if (trim_x < adjusted_bounds.x1)
					{
						break;
					}
				}

				adjusted_bounds.y0 = trim_y;

				for (trim_y = adjusted_bounds.y1 - 2; trim_y >= adjusted_bounds.y0; trim_y--)
				{
					short trim_x;

					for (trim_x = adjusted_bounds.x0; trim_x < adjusted_bounds.x1; trim_x++)
					{
						pixel32 color = PIXEL32_RGB_BITS(*(pixel32 *)bitmap_2d_address(extract_data.plate, trim_x, trim_y, 0));

						if (color != extract_data.background_color)
						{
							break;
						}
					}

					if (trim_x < adjusted_bounds.x1)
					{
						break;
					}
				}

				adjusted_bounds.y1 = trim_y + 1;
			}

			success = extract_bitmap(&adjusted_bounds);
		}
	}

	return success;
}

static bool extract_plate()
{
	bool success = true;
	short top = 1;

	while (success && top < extract_data.plate->height)
	{
		short bottom;
		short sequence_index;

		bottom = extract_find_row_bottom(&top);
		extract_verify_unbroken_horizontal_border(bottom);
		sequence_index = (short)tag_block_add_element(&extract_data.group->sequences);

		if (sequence_index != NONE)
		{
			extract_data.sequence_index = sequence_index;
			extract_data.sequence = TAG_BLOCK_GET_ELEMENT(&extract_data.group->sequences, sequence_index, bitmap_group_sequence);
			extract_data.sequence->first_bitmap_index = NONE;
			extract_data.sequence->bitmap_count = 0;
			success = extract_bitmaps_in_row(top, bottom);
			top = bottom + 1;
		}
		else
		{
			error(_error_silent, "### ERROR extract: failed to allocate sequence");
			success = false;
		}
	}

	return success;
}

static bool extract_plateless_cube_map(bitmap_data const *bitmap)
{
	short face_size;
	bool success = true;

	match_assert(THIS_FILE, 715, bitmap_verify(bitmap, TRUE));

	if (!(bitmap->width % 4) && bitmap->height >= 3 * (bitmap->width / 4) && !(bitmap->width & (bitmap->width - 1)))
	{
		face_size = bitmap->width / 4;

		if (temporary_bitmap_list.count + k_cube_map_faces_count <= MAXIMUM_TEMPORARY_BITMAPS)
		{
			short face_index;
			cube_map_face_source faces[k_cube_map_faces_count] =
			{
				{ 0, 1, 1, 0, 0, 1, -1, 0 },
				{ 1, 1, 1, 1, -1, 0, 0, -1 },
				{ 2, 1, 0, 1, 0, -1, 1, 0 },
				{ 3, 1, 0, 0, 1, 0, 0, 1 },
				{ 0, 0, 1, 0, 0, 1, -1, 0 },
				{ 0, 2, 1, 0, 0, 1, -1, 0 }
			};

			for (face_index = 0; face_index < NUMBEROF(faces); face_index++)
			{
				extracted_bitmap *temporary_bitmap = &temporary_bitmap_list.bitmaps[temporary_bitmap_list.count++];

				temporary_bitmap->bitmap = bitmap_2d_new(face_size, face_size, 0, _bitmap_format_a8r8g8b8, 0);

				if (temporary_bitmap->bitmap)
				{
					short y;

					for (y = 0; y < face_size; y++)
					{
						short x;
						short source_x = faces[face_index].x_block * face_size + faces[face_index].x_edge * (face_size - 1) + y * faces[face_index].x_row_delta;
						short source_y = faces[face_index].y_block * face_size + faces[face_index].y_edge * (face_size - 1) + y * faces[face_index].y_row_delta;

						for (x = 0; x < face_size; x++)
						{
							*(pixel32 *)bitmap_2d_address(temporary_bitmap->bitmap, x, y, 0) = *(pixel32 *)bitmap_2d_address(bitmap, source_x, source_y, 0);
							source_x += faces[face_index].x_column_delta;
							source_y += faces[face_index].y_column_delta;
						}
					}

					temporary_bitmap->sequence_index = extract_data.sequence_index;
					temporary_bitmap->sprite_index = NONE;
					temporary_bitmap->texture_page_index = NONE;
					temporary_bitmap->texture_index = NONE;
				}
				else
				{
					error(_error_silent, "### ERROR extract: failed to allocate temporary bitmap");
					success = false;
				}
			}
		}
		else
		{
			error(_error_silent, "### ERROR extract: can't handle more than (#%d) temporary bitmaps", MAXIMUM_TEMPORARY_BITMAPS);
			success = false;
		}
	}
	else
	{
		error(_error_silent, "### ERROR extract: plateless cube map had invalid dimensions #%dx#%d", bitmap->width, bitmap->height);
		success = false;
	}

	return success;
}

static bool extract_bitmap(rectangle2d const *bounds)
{
	rectangle2d adjusted_bounds;
	bitmap_data *bitmap;
	short y;
	bool success = true;
	bool warned_about_dxt1_alpha = false;
	bool warned_about_zero_alpha = false;

	match_assert(THIS_FILE, 811, bounds);

	if (extract_adjust_bounds(bounds, &adjusted_bounds))
	{
		bitmap = bitmap_2d_new(adjusted_bounds.x1 - adjusted_bounds.x0, adjusted_bounds.y1 - adjusted_bounds.y0, 0, _bitmap_format_a8r8g8b8, 0);

		if (bitmap)
		{
			if (TEST_BIT(extract_data.group->flags, _bitmap_group_extract_sprites_filthy_bug_fix_bit))
			{
				bitmap->registration_point.x = bounds->x0 + bounds->x1 - 2 * adjusted_bounds.x0;
				bitmap->registration_point.y = bounds->y0 + bounds->y1 - 2 * adjusted_bounds.y0;
			}
			else
			{
				bitmap->registration_point.x = (bounds->x0 + bounds->x1) / 2 - adjusted_bounds.x0;
				bitmap->registration_point.y = (bounds->y0 + bounds->y1) / 2 - adjusted_bounds.y0;
			}

			for (y = adjusted_bounds.y0; y < adjusted_bounds.y1; y++)
			{
				short x;
				pixel32 *destination = (pixel32 *)bitmap_2d_address(bitmap, 0, y - adjusted_bounds.y0, 0);

				for (x = adjusted_bounds.x0; x < adjusted_bounds.x1; x++)
				{
					pixel32 color = *(pixel32 *)bitmap_2d_address(extract_data.plate, x, y, 0);

					if (extract_data.valid_plate)
					{
						pixel32 rgb = PIXEL32_RGB_BITS(color);

						if (rgb == extract_data.background_color ||
							rgb == extract_data.dummy_space_color ||
							rgb == extract_data.sequence_divider_color)
						{
							color = 0;
						}
					}

					if (extract_data.group->usage == _bitmap_group_usage_alpha_blend &&
						!PIXEL32_ALPHA_BITS(color) &&
						PIXEL32_RGB_BITS(color) &&
						!warned_about_zero_alpha)
					{
						error(_error_silent, "### WARNING usage set to alpha; non-zero color overlaps with zero-alpha");
						warned_about_zero_alpha = true;
					}

					if (extract_data.group->format == _bitmap_group_format_compressed_color_key_transparency &&
						(extract_data.group->usage == _bitmap_group_usage_default ||
						extract_data.group->usage == _bitmap_group_usage_detail_map ||
						extract_data.group->usage == _bitmap_group_usage_height_map))
					{
						if (PIXEL32_ALPHA(color) != 0 && PIXEL32_ALPHA(color) != ALPHA_ONE && !warned_about_dxt1_alpha)
						{
							error(_error_silent, "### WARNING bitmap with greater than 1-bit alpha being compressed as DXT1");
							warned_about_dxt1_alpha = true;
						}

						if (!PIXEL32_ALPHA(color) && (PIXEL32_RGB_BITS(color) == extract_data.dummy_space_color || !extract_data.valid_plate))
						{
							color = 0;
						}
						else
						{
							color |= PIXEL32_ALPHA_MASK;
						}
					}

					if ((extract_data.group->format == _bitmap_group_format_compressed_color_key_transparency ||
						extract_data.group->format == _bitmap_group_format_compressed_explicit_alpha ||
						extract_data.group->format == _bitmap_group_format_compressed_interpolated_alpha) &&
						extract_data.group->type == _bitmap_group_type_interface_bitmaps)
					{
						match_vassert(THIS_FILE, 907, false, "### ERROR interface/linear bitmap cannot be DXT-compressed");
					}

					destination[x - adjusted_bounds.x0] = color;
				}
			}

			if (extract_data.group->type == _bitmap_group_type_2d_textures ||
				extract_data.group->type == _bitmap_group_type_interface_bitmaps)
			{
				short bitmap_index = extract_bitmap_to_group(bitmap);

				if (bitmap_index != NONE)
				{
					if (extract_data.sequence->first_bitmap_index == NONE)
					{
						extract_data.sequence->first_bitmap_index = bitmap_index;
						extract_data.sequence->bitmap_count = 0;
					}

					extract_data.sequence->bitmap_count++;
				}

				bitmap_delete(bitmap);
			}
			else if (!extract_data.valid_plate)
			{
				if (extract_data.group->type == _bitmap_group_type_cube_maps)
				{
					extract_plateless_cube_map(bitmap);
				}
				else
				{
					error(_error_silent, "### ERROR extract: tried to extract non-2d textures without a valid place but they weren't cube maps and/or EXTRACT_PLATELESS_CUBE_MAPS aren't allowed");
					success = false;
				}

				bitmap_delete(bitmap);
			}
			else if (temporary_bitmap_list.count < MAXIMUM_TEMPORARY_BITMAPS)
			{
				extracted_bitmap *temporary_bitmap = &temporary_bitmap_list.bitmaps[temporary_bitmap_list.count++];

				temporary_bitmap->bitmap = bitmap;
				temporary_bitmap->sequence_index = extract_data.sequence_index;
				temporary_bitmap->sprite_index = NONE;
				temporary_bitmap->texture_page_index = NONE;
				temporary_bitmap->texture_index = NONE;

				if (extract_data.group->type == _bitmap_group_type_sprites)
				{
					short sprite_index = (short)tag_block_add_element(&extract_data.sequence->sprites);

					if (sprite_index != NONE)
					{
						bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&extract_data.sequence->sprites, sprite_index, bitmap_group_sprite);

						sprite->bitmap_index = NONE;

						if (TEST_BIT(extract_data.group->flags, _bitmap_group_extract_sprites_filthy_bug_fix_bit))
						{
							sprite->registration_point.x = (real)bitmap->registration_point.x * 0.5f;
							sprite->registration_point.y = (real)bitmap->registration_point.y * 0.5f;
						}
						else
						{
							sprite->registration_point.x = (real)bitmap->registration_point.x;
							sprite->registration_point.y = (real)bitmap->registration_point.y;
						}

						temporary_bitmap->sprite_index = sprite_index;
					}
					else
					{
						error(_error_silent, "### ERROR extract: failed to add sprite to sequence");
						success = false;
					}
				}
			}
			else
			{
				error(_error_silent, "### ERROR extract: can't handle more than (#%d) temporary bitmaps", MAXIMUM_TEMPORARY_BITMAPS);
				success = false;
			}
		}
		else
		{
			error(_error_silent, "### ERROR extract: failed to allocate temporary bitmap");
			success = false;
		}
	}
	else
	{
		error(_error_silent, "### WARNING skipped a bitmap which contained no data");
	}

	return success;
}

static bool extract_adjust_bounds(rectangle2d const *bounds, rectangle2d *adjusted_bounds_reference)
{
	short y;
	bool found_data = false;

	match_assert(THIS_FILE, 1027, bounds);
	match_assert(THIS_FILE, 1028, adjusted_bounds_reference);

	adjusted_bounds_reference->y0 = SHORT_MAX;
	adjusted_bounds_reference->x0 = SHORT_MAX;
	adjusted_bounds_reference->y1 = SHORT_MIN;
	adjusted_bounds_reference->x1 = SHORT_MIN;

	for (y = bounds->y0; y < bounds->y1; y++)
	{
		short x;

		for (x = bounds->x0; x < bounds->x1; x++)
		{
			if (x >= 0 && x < extract_data.plate->width && y >= 0 && y < extract_data.plate->height)
			{
				pixel32 color = *(pixel32 *)bitmap_2d_address(extract_data.plate, x, y, 0);
				pixel32 rgb = PIXEL32_RGB_BITS(color);
				bool contains_data = true;

				if (extract_data.valid_plate)
				{
					if (rgb == extract_data.background_color ||
						rgb == extract_data.sequence_divider_color ||
						rgb == extract_data.dummy_space_color)
					{
						contains_data = false;
					}
					else if (extract_data.group->usage == _bitmap_group_usage_alpha_blend && !PIXEL32_ALPHA_BITS(color))
					{
						contains_data = false;
					}
				}

				if (contains_data)
				{
					adjusted_bounds_reference->x0 = MIN(x, adjusted_bounds_reference->x0);
					adjusted_bounds_reference->y0 = MIN(y, adjusted_bounds_reference->y0);
					adjusted_bounds_reference->x1 = MAX(x, adjusted_bounds_reference->x1);
					adjusted_bounds_reference->y1 = MAX(y, adjusted_bounds_reference->y1);
					found_data = true;
				}
			}
		}
	}

	adjusted_bounds_reference->x1++;
	adjusted_bounds_reference->y1++;

	return found_data;
}

static short extract_get_bitmap_format(bitmap_data const *bitmap)
{
	pixel32 *pixels;
	pixel32 first_pixel;
	long pixel_count;
	long pixel_index;
	short format = NONE;
	short alpha_bits = 0;
	short color_bits = 0;
	bool channels_differ = false;
	bool transparent_pixels_have_color = false;

	match_assert(THIS_FILE, 1078, bitmap_verify(bitmap, TRUE));

	pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
	first_pixel = *pixels;
	pixel_count = bitmap_get_pixel_count(bitmap);

	for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
	{
		pixel32 pixel = pixels[pixel_index];

		switch (PIXEL32_ALPHA(pixel))
		{
		case 0:
			if (PIXEL32_ALPHA_BITS(first_pixel) == PIXEL32_ALPHA_MASK)
			{
				alpha_bits = MAX(alpha_bits, 1);
			}
			break;
		case ALPHA_ONE:
			if (!PIXEL32_ALPHA_BITS(first_pixel))
			{
				alpha_bits = MAX(alpha_bits, 1);
			}
			break;
		default:
			alpha_bits = ALPHA_BITS;
			break;
		}

		switch (PIXEL32_RED(pixel))
		{
		case 0:
			if (PIXEL32_RED(first_pixel) == PIXEL32_COMPONENT_MASK)
			{
				if (color_bits <= 1)
				{
					color_bits = 1;
				}
			}
			break;
		case PIXEL32_COMPONENT_MASK:
			if (!PIXEL32_RED(first_pixel))
			{
				if (color_bits <= 1)
				{
					color_bits = 1;
				}
			}
			break;
		default:
			color_bits = PIXEL32_COMPONENT_BITS;
			break;
		}

		if (PIXEL32_ALPHA(pixel) != PIXEL32_RED(pixel))
		{
			channels_differ = true;
		}

		if (PIXEL32_ALPHA(pixel) != ALPHA_ONE && PIXEL32_RGB_BITS(pixel))
		{
			transparent_pixels_have_color = true;
		}
	}

	switch (extract_data.group->format)
	{
	case _bitmap_group_format_compressed_color_key_transparency:
	case _bitmap_group_format_compressed_explicit_alpha:
		format = alpha_bits > 1 || transparent_pixels_have_color ? _bitmap_format_dxt3 : _bitmap_format_dxt1;
		break;
	case _bitmap_group_format_compressed_interpolated_alpha:
		format = alpha_bits > 1 || transparent_pixels_have_color ? _bitmap_format_dxt5 : _bitmap_format_dxt1;
		break;
	case _bitmap_group_format_16bit_color:
		if (alpha_bits == 0)
		{
			format = _bitmap_format_r5g6b5;
		}
		else if (alpha_bits == 1)
		{
			format = _bitmap_format_a1r5g5b5;
		}
		else
		{
			format = _bitmap_format_a4r4g4b4;
		}
		break;
	case _bitmap_group_format_32bit_color:
		format = alpha_bits == 0 ? _bitmap_format_x8r8g8b8 : _bitmap_format_a8r8g8b8;
		break;
	case _bitmap_group_format_monochrome:
		if (alpha_bits == 0)
		{
			format = _bitmap_format_y8;
		}
		else if (color_bits == 0)
		{
			format = _bitmap_format_a8;
		}
		else
		{
			format = channels_differ ? _bitmap_format_a8y8 : _bitmap_format_ay8;
		}
		break;
	default:
		match_vassert(THIS_FILE, 1153, false, "### ERROR extract: unsupported bitmap group format");
	}

	if (extract_data.group->type == _bitmap_group_type_interface_bitmaps)
	{
		switch (format)
		{
		case _bitmap_format_a1r5g5b5:
			format = _bitmap_format_a4r4g4b4;
			break;
		case _bitmap_format_x8r8g8b8:
			format = _bitmap_format_a8r8g8b8;
			break;
		}
	}

	if (extract_data.group->force_format != _bitmap_group_force_format_default)
	{
		switch (extract_data.group->force_format)
		{
		case _bitmap_group_force_format_g8b8:
			format = _bitmap_format_g8b8;
			break;
		case _bitmap_group_force_format_dxt1:
			format = _bitmap_format_dxt1;
			break;
		case _bitmap_group_force_format_dxt3:
			format = _bitmap_format_dxt3;
			break;
		case _bitmap_group_force_format_dxt5:
			format = _bitmap_format_dxt5;
			break;
		case _bitmap_group_force_format_ay8:
			format = _bitmap_format_ay8;
			break;
		case _bitmap_group_force_format_a4r4g4b4:
			format = _bitmap_format_a4r4g4b4;
			break;
		default:
			match_unreachable(THIS_FILE, 1178);
		}
	}
	else
	{
		if (extract_data.group->usage == _bitmap_group_usage_height_map ||
			extract_data.group->usage == _bitmap_group_usage_vector_map)
		{
			if (!TEST_BIT(extract_data.group->flags, _bitmap_group_disable_vector_compression_bit))
			{
				format = _bitmap_format_p8_bump;
			}
		}
		else
		{
			switch (extract_data.group->usage)
			{
			case _bitmap_group_usage_height_map_g8b8:
				format = _bitmap_format_g8b8;
				break;
			case _bitmap_group_usage_height_map_a8l8:
				format = _bitmap_format_a8y8;
				break;
			case _bitmap_group_usage_embm:
				format = _bitmap_format_v8u8;
				break;
			}
		}
	}

	return format;
}

/* Goes from a pixel in steps until one that is background, or one that is not. The last pixel of the bitmap is background.
   With 'rewind', it goes back from there to the upper left corner. */
static bool extract_find_mipmap_edge(bitmap_data const *bitmap, bool find_background, bool rewind, long x, long y, long step_x, long step_y, long *found_x, long *found_y)
{
	match_assert(THIS_FILE, 1221, bitmap_verify(bitmap, TRUE));

	pixel32 background_color = *(pixel32 *)bitmap_2d_address(bitmap, bitmap->width - 1, bitmap->height - 1, 0);
	bool found = false;

	match_assert(THIS_FILE, 1226, found_x);
	match_assert(THIS_FILE, 1227, found_y);

	while (x >= 0 && x < bitmap->width && y >= 0 && y < bitmap->height)
	{
		pixel32 pixel = *(pixel32 *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

		if ((pixel == background_color) == find_background)
		{
			if (rewind)
			{
				while (x > 0 && *(pixel32 *)bitmap_2d_address(bitmap, (short)(x - 1), (short)y, 0) != background_color)
				{
					x--;
				}

				/* an original bug: the column is y instead of x */
				while (y > 0 && *(pixel32 *)bitmap_2d_address(bitmap, (short)y, (short)(y - 1), 0) != background_color)
				{
					y--;
				}
			}

			*found_x = x;
			*found_y = y;
			found = true;
			break;
		}
		else
		{
			x += step_x;
			y += step_y;
		}
	}

	if (!found && find_background)
	{
		*found_x = x;
		*found_y = y;
		found = true;
	}

	return found;
}

/* The mipmaps are below each other in the source, with background between them; the code for mipmaps beside each other is
   switched off by a constant. This form of the function is inferred from the unoptimized tools of Halo 2 Vista (August 2007),
   with their names mipmap_origin_x, mipmap_origin_y, transparent_x, transparent_y, new_origin_x and new_origin_y. */
static long extract_mipmap_chain(bitmap_data const *source_bitmap, bitmap_data **mipmap_chain)
{
	bool const vertical = true;
	long mipmap_origin_x = 0;
	long mipmap_origin_y = 0;
	long width = 0;
	long height = 0;
	long mipmap_chain_count = 0;
	bool success = true;

	match_assert(THIS_FILE, 1284, source_bitmap);
	match_assert(THIS_FILE, 1285, mipmap_chain);

	success = extract_find_mipmap_edge(source_bitmap, false, true, mipmap_origin_x, mipmap_origin_y, 1, 1, &mipmap_origin_x, &mipmap_origin_y);

	long x0;
	long x1 = 0;
	long y0;
	long y1 = 0;

	extract_find_mipmap_edge(source_bitmap, true, false, mipmap_origin_x, mipmap_origin_y, 1, 0, &x1, &y0);
	extract_find_mipmap_edge(source_bitmap, true, false, mipmap_origin_x, mipmap_origin_y, 0, 1, &x0, &y1);

	match_assert(THIS_FILE, 1327, x1>0 && y1>0);

	width = x1 - mipmap_origin_x;
	height = y1 - mipmap_origin_y;

	while (success && ((width >> mipmap_chain_count) > 0 || (height >> mipmap_chain_count) > 0))
	{
		long transparent_x = mipmap_origin_x;
		long transparent_y = mipmap_origin_y;
		long mipmap_width = MAX(1, width >> mipmap_chain_count);
		long mipmap_height = MAX(1, height >> mipmap_chain_count);

		success = false;

		if (extract_find_mipmap_edge(source_bitmap, true, false, mipmap_origin_x + (vertical ? mipmap_width - 1 : 0), mipmap_origin_y + (vertical ? 0 : mipmap_height - 1), 0, 1, &transparent_x, &transparent_y))
		{
			long found_width = mipmap_width;
			long found_height = mipmap_height;

			if (vertical)
			{
				found_height = transparent_y - mipmap_origin_y;
			}
			else
			{
				found_width = transparent_x - mipmap_origin_x;
			}

			if (mipmap_width == found_width &&
				mipmap_height == found_height &&
				mipmap_origin_x >= 0 &&
				mipmap_origin_x + mipmap_width <= source_bitmap->width &&
				mipmap_origin_y >= 0 &&
				mipmap_origin_y + mipmap_height <= source_bitmap->height)
			{
				bitmap_data *mipmap_bitmap = bitmap_2d_new((short)mipmap_width, (short)mipmap_height, 0, _bitmap_format_a8r8g8b8, 0);

				if (mipmap_bitmap && mipmap_bitmap->base_address)
				{
					long new_origin_x = mipmap_origin_x;
					long new_origin_y = mipmap_origin_y;
					long x;
					long y;

					mipmap_chain[mipmap_chain_count++] = mipmap_bitmap;
					success = true;

					for (y = 0; y < mipmap_height; y++)
					{
						for (x = 0; x < mipmap_width; x++)
						{
							*(pixel32 *)bitmap_2d_address(mipmap_bitmap, (short)x, (short)y, 0) = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)(mipmap_origin_x + x), (short)(mipmap_origin_y + y), 0);
						}
					}

					if (transparent_x < source_bitmap->width &&
						transparent_y < source_bitmap->height &&
						extract_find_mipmap_edge(source_bitmap, false, false, vertical ? mipmap_origin_x : transparent_x, vertical ? transparent_y : mipmap_origin_y, 0, 1, &new_origin_x, &new_origin_y))
					{
						mipmap_origin_x = new_origin_x;
						mipmap_origin_y = new_origin_y;
					}
					else
					{
						break;
					}
				}
			}
			else
			{
				error(_error_silent, "### terminating mipmap chain early ...");
			}
		}
		else
		{
			error(_error_silent, "### terminating mipmap chain early ...");
		}
	}

	return mipmap_chain_count;
}

static short extract_bitmap_to_group(bitmap_data const *bitmap)
{
	bitmap_data *mipmap_chain[16];
	long width = bitmap->width;
	long height = bitmap->height;
	long depth = bitmap->depth;
	short format;
	short mipmap_count;
	short bitmap_index;

	match_assert(THIS_FILE, 1449, bitmap_verify(bitmap, TRUE));

	csmemset(mipmap_chain, 0, sizeof(mipmap_chain));
	format = extract_get_bitmap_format(bitmap);

	if (extract_data.group->type == _bitmap_group_type_interface_bitmaps ||
		extract_data.group->usage == _bitmap_group_usage_light_map)
	{
		mipmap_count = 0;
	}
	else
	{
		if (TEST_BIT(extract_data.group->flags, _bitmap_group_import_mipmap_chains_bit))
		{
			long mipmap_chain_count = extract_mipmap_chain(bitmap, mipmap_chain);

			mipmap_count = (short)(mipmap_chain_count - 1);

			if (mipmap_chain_count > 0)
			{
				width = mipmap_chain[0]->width;
				height = mipmap_chain[0]->height;
				mipmap_count = MIN(mipmap_count, (short)floor_log2(MAX(width, height)));
			}
			else
			{
				width = 0;
				height = 0;
			}
		}
		else
		{
			mipmap_count = bitmap_get_max_mipmap_count(bitmap);
			if (extract_data.group->type == _bitmap_group_type_sprites)
			{
				mipmap_count = MIN(BITMAP_MAXIMUM_SPRITE_PAGE_MIPMAP_COUNT, mipmap_count);
			}
		}

		if (extract_data.group->mipmap_count > 0)
		{
			mipmap_count = MIN(extract_data.group->mipmap_count - 1, mipmap_count);
		}
	}

	bitmap_index = bitmap_group_add_bitmap(
		extract_data.group,
		(short)width,
		(short)height,
		(short)depth,
		bitmap->type,
		format,
		mipmap_count);
	extract_data.bitmap_index = bitmap_index;

	if (bitmap_index != NONE)
	{
		bitmap_data *destination_bitmap = TAG_BLOCK_GET_ELEMENT(&extract_data.group->bitmaps, bitmap_index, bitmap_data);

		if (TEST_BIT(extract_data.group->flags, _bitmap_group_import_mipmap_chains_bit))
		{
			long mipmap_index;

			destination_bitmap->registration_point.x = (short)(width / 2);
			destination_bitmap->registration_point.y = (short)(height / 2);

			for (mipmap_index = 0; mipmap_index < mipmap_count + 1; mipmap_index++)
			{
				match_assert(THIS_FILE, 1524, mipmap_index<NUMBEROF(mipmap_chain));
				match_assert(THIS_FILE, 1525, mipmap_chain[mipmap_index] && mipmap_chain[mipmap_index]->base_address);

				extract_pixels_to_mipmap(mipmap_chain[mipmap_index], destination_bitmap, (short)mipmap_index);
				bitmap_delete(mipmap_chain[mipmap_index]);
				mipmap_chain[mipmap_index] = NULL;
			}

			printf(
				"mipmap chain created: #%dx#%d, #%d mipmaps, %s, %dK-bytes\r\n",
				destination_bitmap->width,
				destination_bitmap->height,
				mipmap_count + 1,
				bitmap_format_get_string(destination_bitmap->format),
				bitmap_get_pixel_data_size(destination_bitmap) / 1024);
		}
		else
		{
			bitmap_data *working_bitmap = bitmap_clone(bitmap);

			if (TEST_BIT(extract_data.group->flags, _bitmap_group_extract_sprites_filthy_bug_fix_bit))
			{
				destination_bitmap->registration_point.x = (bitmap->registration_point.x + 1) / 2;
				destination_bitmap->registration_point.y = (bitmap->registration_point.y + 1) / 2;
			}
			else
			{
				destination_bitmap->registration_point = bitmap->registration_point;
			}

			if (working_bitmap && working_bitmap->base_address)
			{
				if (extract_data.group->smoothing_filter_size > 0.0f && !TEST_BIT(extract_data.group->flags, _bitmap_group_import_mipmap_chains_bit))
				{
					switch (extract_data.group->type)
					{
					case _bitmap_group_type_2d_textures:
					case _bitmap_group_type_3d_textures:
					case _bitmap_group_type_cube_maps:
						bitmap_smooth(working_bitmap, extract_data.group->smoothing_filter_size);
						break;
					case _bitmap_group_type_sprites:
						error(_error_silent, "### WARNING tried to smooth a sprite group");
						break;
					case _bitmap_group_type_interface_bitmaps:
						error(_error_silent, "### WARNING tried to smooth an interface-bitmap group");
						break;
					default:
						match_vassert(THIS_FILE, 1579, false, "### ERROR unsupported bitmap group type");
						break;
					}
				}

				extract_mipmaps_to_bitmap(working_bitmap, destination_bitmap, extract_data.group->flags);

				if (destination_bitmap->type == _bitmap_type_3d)
				{
					printf(
						"bitmap created: #%dx#%dx#%d, %s, %dK-bytes\r\n",
						destination_bitmap->width,
						destination_bitmap->height,
						destination_bitmap->depth,
						bitmap_format_get_string(destination_bitmap->format),
						bitmap_get_pixel_data_size(destination_bitmap) / 1024);
				}
				else
				{
					printf(
						"bitmap created: #%dx#%d, %s, %dK-bytes\r\n",
						destination_bitmap->width,
						destination_bitmap->height,
						bitmap_format_get_string(destination_bitmap->format),
						bitmap_get_pixel_data_size(destination_bitmap) / 1024);
				}
			}

			bitmap_delete(working_bitmap);
		}
	}

	return bitmap_index;
}

bitmap_data *extract_build_debug_plate(bitmap_data const *bitmap, bool alpha_to_rgb, bool include_mipmaps, bool border, long flags)
{
	bitmap_data *converted_bitmap = NULL;
	bitmap_data *debug_bitmap = NULL;

	switch (bitmap->type)
	{
	case _bitmap_type_2d:
		converted_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, bitmap->mipmap_count, _bitmap_format_a8r8g8b8, 0);
		break;
	case _bitmap_type_3d:
		converted_bitmap = bitmap_3d_new(bitmap->width, bitmap->height, bitmap->depth, bitmap->mipmap_count, _bitmap_format_a8r8g8b8, 0);
		break;
	case _bitmap_type_cube_map:
		converted_bitmap = bitmap_cube_map_new(bitmap->width, bitmap->mipmap_count, _bitmap_format_a8r8g8b8, 0);
		break;
	default:
		match_vassert(THIS_FILE, 1657, false, "### ERROR unsupported bitmap type");
		break;
	}

	if (converted_bitmap && converted_bitmap->base_address)
	{
		short debug_width;
		short debug_height;

		for (short mipmap_index = 0; mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			bitmap_data *mipmap_bitmap = NULL;
			short width = MAX(1, bitmap->width >> mipmap_index);
			short height = MAX(1, bitmap->height >> mipmap_index);
			short depth = MAX(1, bitmap->depth >> mipmap_index);

			switch (bitmap->type)
			{
			case _bitmap_type_2d:
				mipmap_bitmap = bitmap_2d_new(width, height, 0, _bitmap_format_a8r8g8b8, 0);
				break;
			case _bitmap_type_3d:
				mipmap_bitmap = bitmap_3d_new(width, height, depth, 0, _bitmap_format_a8r8g8b8, 0);
				break;
			case _bitmap_type_cube_map:
				mipmap_bitmap = bitmap_cube_map_new(width, 0, _bitmap_format_a8r8g8b8, 0);
				break;
			default:
				match_vassert(THIS_FILE, 1702, false, "### ERROR unsupported bitmap type");
				break;
			}

			if (mipmap_bitmap && mipmap_bitmap->base_address)
			{
				extract_pixels_from_mipmap(bitmap, mipmap_bitmap, mipmap_index);
				extract_pixels_to_mipmap(mipmap_bitmap, converted_bitmap, mipmap_index);
			}

			bitmap_delete(mipmap_bitmap);
		}

		short column_count;
		short row_count = 1;

		switch (converted_bitmap->type)
		{
		case _bitmap_type_2d:
			column_count = 1;
			break;
		case _bitmap_type_3d:
			column_count = converted_bitmap->depth;
			break;
		case _bitmap_type_cube_map:
			/* the four sides in a row, the top above and the bottom below the first of them */
			column_count = 4;
			row_count = 3;
			break;
		default:
			match_vassert(THIS_FILE, 1745, false, "### ERROR unsupported bitmap type");
			break;
		}

		if (border)
		{
			debug_width = (converted_bitmap->width + 3) * column_count + 3;
			debug_height = converted_bitmap->height * row_count + 8;
		}
		else
		{
			debug_width = converted_bitmap->width * column_count;
			debug_height = converted_bitmap->height * row_count;
		}

		if (include_mipmaps)
		{
			for (short mipmap_index = 1; mipmap_index <= converted_bitmap->mipmap_count; mipmap_index++)
			{
				debug_height += ((converted_bitmap->height * row_count) >> mipmap_index) + (border ? 4 : 0);
			}
		}

		debug_bitmap = bitmap_2d_new(debug_width, debug_height, 0, _bitmap_format_a8r8g8b8, 0);

		if (debug_bitmap && debug_bitmap->base_address)
		{
			long pixel_index;
			short destination_y = border ? 4 : 0;
			pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(debug_bitmap, 0);
			long pixel_count = bitmap_get_pixel_count(debug_bitmap);

			for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
			{
				pixels[pixel_index] = PIXEL32_FROM_ARGB(0, 0, 0, 255);
			}

			for (short mipmap_index = 0; mipmap_index <= (include_mipmaps ? converted_bitmap->mipmap_count : 0); mipmap_index++)
			{
				short destination_x = border ? 3 : 0;
				bitmap_data *slice_bitmap = bitmap_2d_new(
					MAX(1, converted_bitmap->width >> mipmap_index),
					MAX(1, converted_bitmap->height >> mipmap_index),
					0,
					_bitmap_format_a8r8g8b8, 0);

				if (slice_bitmap && slice_bitmap->base_address)
				{
					short mipmap_slice_count;
					short slice_index;

					switch (converted_bitmap->type)
					{
					case _bitmap_type_2d:
						mipmap_slice_count = 1;
						break;
					case _bitmap_type_3d:
						mipmap_slice_count = MAX(1, converted_bitmap->depth >> mipmap_index);
						break;
					case _bitmap_type_cube_map:
						mipmap_slice_count = k_cube_map_faces_count;
						break;
					default:
						match_vassert(THIS_FILE, 1815, false, "### ERROR unsupported bitmap type");
						break;
					}

					for (slice_index = 0; slice_index < mipmap_slice_count; slice_index++)
					{
						point2d destination_point;
						long face_index = slice_index;

						if (converted_bitmap->type == _bitmap_type_cube_map)
						{
							long const t[k_cube_map_faces_count] =
							{
								_cube_map_positive_z,
								_cube_map_positive_x,
								_cube_map_negative_x,
								_cube_map_positive_y,
								_cube_map_negative_y,
								_cube_map_negative_z
							};

							face_index = t[slice_index];
						}

						switch (converted_bitmap->type)
						{
						case _bitmap_type_2d:
							csmemcpy(
								bitmap_mipmap_address(slice_bitmap, 0),
								bitmap_mipmap_address(converted_bitmap, mipmap_index),
								bitmap_get_pixel_data_size(slice_bitmap));
							break;
						case _bitmap_type_3d:
							csmemcpy(
								bitmap_mipmap_address(slice_bitmap, 0),
								bitmap_3d_address(converted_bitmap, 0, 0, slice_index, mipmap_index),
								bitmap_get_pixel_data_size(slice_bitmap));
							break;
						case _bitmap_type_cube_map:
							csmemcpy(
								bitmap_mipmap_address(slice_bitmap, 0),
								bitmap_cube_map_address(converted_bitmap, 0, 0, (short)face_index, mipmap_index),
								bitmap_get_pixel_data_size(slice_bitmap));
							break;
						default:
							match_vassert(THIS_FILE, 1851, false, "### ERROR unsupported bitmap type");
							break;
						}

						/* turn the faces so that they fit to each other */
						if (converted_bitmap->type == _bitmap_type_cube_map)
						{
							if (face_index == _cube_map_positive_z || face_index == _cube_map_positive_x || face_index == _cube_map_negative_z)
							{
								bitmap_data *rotated_bitmap = bitmap_2d_new(MAX(1, slice_bitmap->width), MAX(1, slice_bitmap->height), 0, _bitmap_format_a8r8g8b8, 0);

								for (long y = 0; y < slice_bitmap->height; y++)
								{
									for (long x = 0; x < slice_bitmap->width; x++)
									{
										pixel32 *source_pixel = (pixel32 *)bitmap_2d_address(slice_bitmap, (short)y, (short)(slice_bitmap->width - x - 1), 0);
										pixel32 *destination_pixel = (pixel32 *)bitmap_2d_address(rotated_bitmap, (short)x, (short)y, 0);

										*destination_pixel = *source_pixel;
									}
								}

								csmemcpy(slice_bitmap->base_address, rotated_bitmap->base_address, slice_bitmap->width * slice_bitmap->height * sizeof(pixel32));
								bitmap_delete(rotated_bitmap);
							}
							else if (face_index == _cube_map_positive_y)
							{
								bitmap_data *rotated_bitmap = bitmap_2d_new(MAX(1, slice_bitmap->width), MAX(1, slice_bitmap->height), 0, _bitmap_format_a8r8g8b8, 0);

								for (long y = 0; y < slice_bitmap->height; y++)
								{
									for (long x = 0; x < slice_bitmap->width; x++)
									{
										pixel32 *source_pixel = (pixel32 *)bitmap_2d_address(slice_bitmap, (short)x, (short)y, 0);
										pixel32 *destination_pixel = (pixel32 *)bitmap_2d_address(rotated_bitmap, (short)y, (short)(slice_bitmap->width - x - 1), 0);

										*destination_pixel = *source_pixel;
									}
								}

								csmemcpy(slice_bitmap->base_address, rotated_bitmap->base_address, slice_bitmap->width * slice_bitmap->height * sizeof(pixel32));
								bitmap_delete(rotated_bitmap);
							}
							else if (face_index == _cube_map_negative_x)
							{
								bitmap_data *rotated_bitmap = bitmap_2d_new(MAX(1, slice_bitmap->width), MAX(1, slice_bitmap->height), 0, _bitmap_format_a8r8g8b8, 0);

								for (long y = 0; y < slice_bitmap->height; y++)
								{
									for (long x = 0; x < slice_bitmap->width; x++)
									{
										pixel32 *source_pixel = (pixel32 *)bitmap_2d_address(slice_bitmap, (short)(slice_bitmap->width - x - 1), (short)(slice_bitmap->width - y - 1), 0);
										pixel32 *destination_pixel = (pixel32 *)bitmap_2d_address(rotated_bitmap, (short)x, (short)y, 0);

										*destination_pixel = *source_pixel;
									}
								}

								csmemcpy(slice_bitmap->base_address, rotated_bitmap->base_address, slice_bitmap->width * slice_bitmap->height * sizeof(pixel32));
								bitmap_delete(rotated_bitmap);
							}
						}

						set_point2d(&destination_point, destination_x, destination_y);
						bitmap_copy(debug_bitmap, &destination_point, NULL, slice_bitmap, NULL, PIXEL32_FROM_ARGB(255, 255, 255, 255), 0);

						if (converted_bitmap->type != _bitmap_type_cube_map)
						{
							destination_x += (converted_bitmap->width >> mipmap_index) + (border ? 3 : 0);
						}
						else
						{
							switch (slice_index)
							{
							case 0:
								destination_y += converted_bitmap->height >> mipmap_index;
								destination_x = border ? 3 : 0;
								break;
							case 1:
							case 2:
							case 3:
								destination_x += converted_bitmap->width >> mipmap_index;
								break;
							case 4:
								destination_y += converted_bitmap->height >> mipmap_index;
								destination_x = border ? 3 : 0;
								break;
							case 5:
								break;
							default:
								match_unreachable(THIS_FILE, 1958);
								break;
							}
						}
					}
				}
				else
				{
					error(_error_silent, "### ERROR failed to allocate debug slice bitmap");
				}

				bitmap_delete(slice_bitmap);
				destination_y += (converted_bitmap->height >> mipmap_index) + (border ? 4 : 0);
			}
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate debug plate bitmap");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate debug bitmap");
	}

	if (debug_bitmap && debug_bitmap->base_address && alpha_to_rgb)
	{
		bitmap_alpha_to_rgb(debug_bitmap);
	}

	bitmap_delete(converted_bitmap);

	return debug_bitmap;
}

static void extract_mipmaps_to_bitmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, long flags)
{
	short mipmap_index;

	match_assert(THIS_FILE, 2005, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2006, destination_bitmap);
	match_assert(THIS_FILE, 2007, destination_bitmap->base_address);
	match_assert(THIS_FILE, 2008, destination_bitmap->type==source_bitmap->type);
	match_assert(THIS_FILE, 2009, destination_bitmap->width==source_bitmap->width);
	match_assert(THIS_FILE, 2010, destination_bitmap->height==source_bitmap->height);
	match_assert(THIS_FILE, 2011, destination_bitmap->depth==source_bitmap->depth);

	for (mipmap_index = 0; mipmap_index <= destination_bitmap->mipmap_count; mipmap_index++)
	{
		bitmap_data *mipmap_bitmap;
		bool ignore_zero_alpha = extract_data.group->usage == _bitmap_group_usage_alpha_blend &&
			destination_bitmap->format != _bitmap_format_y8 &&
			destination_bitmap->format != _bitmap_format_r5g6b5 &&
			destination_bitmap->format != _bitmap_format_x8r8g8b8;

		if (destination_bitmap->mipmap_count)
		{
			real mipmap_fraction = (real)mipmap_index / destination_bitmap->mipmap_count;
			short alpha_bias = (short)floor(PIN(extract_data.group->alpha_bias, -1.0f, 1.0f) * mipmap_fraction * 255.0f + 0.5f);

			match_assert(THIS_FILE, 2035, alpha_bias>=-255 && alpha_bias<=255);

			mipmap_bitmap = bitmap_shrink(source_bitmap, (short)FLAG(mipmap_index), alpha_bias,
				extract_data.group->usage == _bitmap_group_usage_default ? 2.2f : 1.0f, ignore_zero_alpha, destination_bitmap->format == _bitmap_format_v8u8);
		}
		else
		{
			point2d dest_origin;
			rectangle2d dest_clip;
			rectangle2d source_clip;

			dest_origin.x = 0;
			dest_origin.y = 0;
			source_clip.x0 = dest_clip.x0 = 0;
			source_clip.y0 = dest_clip.y0 = 0;
			source_clip.x1 = dest_clip.x1 = source_bitmap->width;
			source_clip.y1 = dest_clip.y1 = source_bitmap->height;

			mipmap_bitmap = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, _bitmap_format_a8r8g8b8, 0);
			bitmap_copy(mipmap_bitmap, &dest_origin, &dest_clip, source_bitmap, &source_clip, PIXEL32_FROM_ARGB(255, 255, 255, 255), 0);
		}

		if (mipmap_bitmap && mipmap_bitmap->base_address)
		{
			if (TEST_BIT(extract_data.group->flags, _bitmap_group_convert_from_signed_bit))
			{
				bitmap_convert_signed_components(mipmap_bitmap);
			}

			bitmap_sharpen(mipmap_bitmap, extract_data.group->sharpen_amount);

			if (extract_data.group->usage == _bitmap_group_usage_detail_map ||
				extract_data.group->usage == _bitmap_group_usage_embm && extract_data.group->detail_fade != 0.0f ||
				extract_data.group->usage == _bitmap_group_usage_height_map && extract_data.group->detail_fade != 0.0f ||
				extract_data.group->usage == _bitmap_group_usage_height_map_blue_255 && extract_data.group->detail_fade != 0.0f ||
				extract_data.group->usage == _bitmap_group_usage_height_map_a8l8 && extract_data.group->detail_fade != 0.0f ||
				extract_data.group->usage == _bitmap_group_usage_height_map_g8b8 && extract_data.group->detail_fade != 0.0f ||
				extract_data.group->usage == _bitmap_group_usage_height_map_g8b8_with_alpha && extract_data.group->detail_fade != 0.0f)
			{
				real mipmap_count = destination_bitmap->mipmap_count;
				real detail_fade = extract_data.group->detail_fade;
				real fade_amount = PIN((real)mipmap_index / (mipmap_count * (1.0f - detail_fade) + detail_fade), 0.0f, 1.0f);

				if (TEST_BIT(extract_data.group->flags, _bitmap_group_invert_detail_fade_bit))
				{
					fade_amount = 1.0f - fade_amount;
				}

				bitmap_fade(mipmap_bitmap, PIXEL32_FROM_ARGB(255, 128, 128, 128), fade_amount, destination_bitmap->format == _bitmap_format_v8u8);
			}

			if (ignore_zero_alpha)
			{
				bitmap_alpha_bleed(mipmap_bitmap, 1);
			}

			if (extract_data.group->usage == _bitmap_group_usage_height_map ||
				extract_data.group->usage == _bitmap_group_usage_height_map_blue_255 ||
				extract_data.group->usage == _bitmap_group_usage_height_map_a8l8 ||
				extract_data.group->usage == _bitmap_group_usage_height_map_g8b8 ||
				extract_data.group->usage == _bitmap_group_usage_height_map_g8b8_with_alpha)
			{
				bitmap_height_map(
					mipmap_bitmap,
					TEST_BIT(extract_data.group->flags, _bitmap_group_use_sharp_bump_filter_bit),
					TEST_BIT(extract_data.group->flags, _bitmap_group_use_clamped_bump_filter_bit),
					extract_data.group->bump_height / (mipmap_bitmap->width * FLAG(mipmap_index)),
					extract_data.group->usage,
					TEST_BIT(extract_data.group->flags, _bitmap_group_swap_vector_axes_bit));
			}

			if (extract_data.group->usage == _bitmap_group_usage_vector_map)
			{
				bitmap_vector_map(mipmap_bitmap);
			}

			if (TEST_BIT(extract_data.group->flags, _bitmap_group_diffusion_dither_bit) &&
				extract_data.group->usage != _bitmap_group_usage_height_map &&
				extract_data.group->usage != _bitmap_group_usage_light_map &&
				extract_data.group->usage != _bitmap_group_usage_vector_map)
			{
				short const *bits_per_channel;

				switch (destination_bitmap->format)
				{
				case _bitmap_format_r5g6b5:
					bits_per_channel = bits_per_channel_r5g6b5;
					break;
				case _bitmap_format_a1r5g5b5:
					bits_per_channel = bits_per_channel_a1r5g5b5;
					break;
				case _bitmap_format_a4r4g4b4:
					bits_per_channel = bits_per_channel_a4r4g4b4;
					break;
				default:
					bits_per_channel = NULL;
					break;
				}

				bitmap_quantitize(mipmap_bitmap, bits_per_channel);
			}

			if (TEST_BIT(extract_data.group->flags, _bitmap_group_convert_to_signed_bit))
			{
				bitmap_convert_signed_components(mipmap_bitmap);
			}

			/* Every level gets a color of its own, to see which one is drawn. */
			if (extract_data.group->mipmap_count == NONE)
			{
				pixel32 k_mipmap_colors[] =
				{
					0xFFFF0000,
					0xFF00FF00,
					0xFF0000FF,
					0xFFFFFF00,
					0xFFFF00FF,
					0xFF00FFFF,
					0xFFFFFFFF,
					0xFF808080,
					0xFF000000
				};

				bitmap_fill(mipmap_bitmap, k_mipmap_colors[PIN(mipmap_index, 0, NUMBEROF(k_mipmap_colors) - 1)]);
			}

			extract_pixels_to_mipmap(mipmap_bitmap, destination_bitmap, mipmap_index);
			bitmap_delete(mipmap_bitmap);
		}
		else
		{
			error(_error_silent, "### ERROR extract: failed to allocate temporary bitmap");

			return;
		}
	}

	if (extract_data.debug_plate_name)
	{
		bitmap_data *debug_plate = extract_build_debug_plate(destination_bitmap, false, true, true, flags);

		if (debug_plate && debug_plate->base_address)
		{
			s_file_reference debug_file_reference;
			char filename[512];

			file_reference_create(&debug_file_reference, _file_reference_application_relative);
			file_reference_add_directory(&debug_file_reference, "data");
			file_reference_add_directory(&debug_file_reference, "bitmaps-debug");

			if (!file_exists(&debug_file_reference))
			{
				file_create(&debug_file_reference);
			}

			csnzprintf(filename, sizeof(filename), "%s(seq#%02d-id#%03d).tif", extract_data.debug_plate_name, extract_data.sequence_index, extract_data.bitmap_index);
			file_reference_set_name(&debug_file_reference, filename);
			tiff_export(&debug_file_reference, debug_plate);
		}

		bitmap_delete(debug_plate);
	}

	return;
}

static void extract_pixels_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index)
{
	match_assert(THIS_FILE, 2264, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2265, source_bitmap->width ==MAX(1, destination_bitmap->width >>destination_mipmap_index));
	match_assert(THIS_FILE, 2266, source_bitmap->height==MAX(1, destination_bitmap->height>>destination_mipmap_index));
	match_assert(THIS_FILE, 2267, source_bitmap->depth ==MAX(1, destination_bitmap->depth >>destination_mipmap_index));
	match_assert(THIS_FILE, 2269, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2270, destination_bitmap->type==source_bitmap->type);
	match_assert(THIS_FILE, 2271, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2272, !TEST_BIT(destination_bitmap->flags, _bitmap_swizzled_bit));

	if (TEST_BIT(destination_bitmap->flags, _bitmap_compressed_bit))
	{
		pixel32 const *transparent_color;

		if (extract_data.valid_plate)
		{
			transparent_color = &extract_data.dummy_space_color;
		}
		else
		{
			transparent_color = NULL;
		}

		bitmap_compress_to_mipmap(
			source_bitmap,
			destination_bitmap,
			destination_mipmap_index,
			transparent_color);
	}
	else if (destination_bitmap->format == _bitmap_format_p8_bump)
	{
		bitmap_palettize(
			source_bitmap,
			true,
			false,
			global_vector_palette,
			destination_bitmap,
			destination_mipmap_index);
	}
	else
	{
		long pixel_index;
		pixel32 const *source_pixels = (pixel32 const *)bitmap_mipmap_address(source_bitmap, 0);
		void *destination_pixels = bitmap_mipmap_address(destination_bitmap, destination_mipmap_index);
		long pixel_count = bitmap_get_pixel_count(source_bitmap);

		for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
		{
			pixel32 pixel = source_pixels[pixel_index];

			switch (destination_bitmap->format)
			{
			case _bitmap_format_r5g6b5:
				((word *)destination_pixels)[pixel_index] = PIXEL32_TO_PIXEL16_565(pixel);
				break;
			case _bitmap_format_a1r5g5b5:
				((word *)destination_pixels)[pixel_index] = PIXEL32_TO_PIXEL16_1555(pixel);
				break;
			case _bitmap_format_a4r4g4b4:
				((word *)destination_pixels)[pixel_index] = PIXEL32_TO_PIXEL16_4444(pixel);
				break;
			case _bitmap_format_x8r8g8b8:
				((pixel32 *)destination_pixels)[pixel_index] = pixel | PIXEL32_ALPHA_MASK;
				break;
			case _bitmap_format_a8r8g8b8:
				((pixel32 *)destination_pixels)[pixel_index] = pixel;
				break;
			case _bitmap_format_a8:
				((byte *)destination_pixels)[pixel_index] = (byte)PIXEL32_ALPHA(pixel);
				break;
			case _bitmap_format_y8:
			case _bitmap_format_ay8:
				((byte *)destination_pixels)[pixel_index] = (byte)PIXEL32_RED(pixel);
				break;
			case _bitmap_format_a8y8:
				((word *)destination_pixels)[pixel_index] = PIXEL32_TO_PIXEL16_A8Y8(pixel);
				break;
			case _bitmap_format_v8u8:
				((word *)destination_pixels)[pixel_index] = (word)(PIXEL32_RED(pixel) | (PIXEL32_GREEN(pixel) << 8));
				break;
			case _bitmap_format_g8b8:
				((word *)destination_pixels)[pixel_index] = (word)(PIXEL32_BLUE(pixel) | (PIXEL32_GREEN(pixel) << 8));
				break;
			case _bitmap_format_p8_bump:
				match_unreachable(THIS_FILE, 2347);
				break;
			default:
				match_vassert(THIS_FILE, 2352, false, "### ERROR unsupported bitmap format");
				break;
			}
		}
	}

	return;
}

void extract_pixels_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	match_assert(THIS_FILE, 2366, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 2367, destination_bitmap->width ==MAX(1, source_bitmap->width >>source_mipmap_index));
	match_assert(THIS_FILE, 2368, destination_bitmap->height==MAX(1, source_bitmap->height>>source_mipmap_index));
	match_assert(THIS_FILE, 2369, destination_bitmap->depth ==MAX(1, source_bitmap->depth >>source_mipmap_index));
	match_assert(THIS_FILE, 2371, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2372, source_bitmap->type==destination_bitmap->type);
	match_assert(THIS_FILE, 2373, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);

	if (TEST_BIT(source_bitmap->flags, _bitmap_compressed_bit))
	{
		bitmap_uncompress_from_mipmap(source_bitmap, destination_bitmap, source_mipmap_index);
	}
	else
	{
		long pixel_index;
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, source_mipmap_index);
		pixel32 *destination_pixels = (pixel32 *)bitmap_mipmap_address(destination_bitmap, 0);
		long pixel_count = bitmap_get_pixel_count(destination_bitmap);

		for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
		{
			destination_pixels[pixel_index] = bitmap_format_to_a8r8g8b8(source_bitmap->format, source_pixels, pixel_index);
		}
	}

	return;
}

static void build_texture_pages_by_sequence(texture_page **texture_pages, short *texture_page_count, short page_size, short spacing)
{
	short sequence_index;
	short page_count = 0;
	short spanned_page_count = 1;

	for (sequence_index = 0; sequence_index < extract_data.group->sequences.count; sequence_index++)
	{
		bool page_complete;
		short first_temporary_bitmap_index = 0;
		short page_index = 0;

		do
		{
			texture_page *texture_page;
			bool new_page;
			short temporary_bitmap_index;

			if (page_index < page_count)
			{
				texture_page = texture_pages[page_index];
				new_page = false;
			}
			else if (page_count < MAXIMUM_NUMBER_OF_TEXTURE_PAGES)
			{
				texture_page = NULL;
				new_page = true;
			}
			else
			{
				break;
			}

			if (texture_page)
			{
				texture_page_textures_begin(texture_page);
			}

			page_complete = true;

			for (temporary_bitmap_index = first_temporary_bitmap_index; temporary_bitmap_index < temporary_bitmap_list.count; temporary_bitmap_index++)
			{
				extracted_bitmap *temporary_bitmap = &temporary_bitmap_list.bitmaps[temporary_bitmap_index];

				if (temporary_bitmap->sequence_index == sequence_index)
				{
					long texture_index;

					if (!texture_page)
					{
						short page_width = MAX(page_size, temporary_bitmap->bitmap->width);
						short page_height = MAX(page_size, temporary_bitmap->bitmap->height);

						page_width = (short)MIN(MAXIMUM_SPRITE_TEXTURE_PAGE_DIMENSION, ceiling_power2(page_width));
						page_height = (short)MIN(MAXIMUM_SPRITE_TEXTURE_PAGE_DIMENSION, ceiling_power2(page_height));
						texture_page = texture_page_new(0, page_width, page_height, spacing);

						if (!texture_page)
						{
							break;
						}

						texture_page_textures_begin(texture_page);
						texture_pages[page_count++] = texture_page;
					}

					texture_index = texture_page_texture_new(texture_page, temporary_bitmap->bitmap->width, temporary_bitmap->bitmap->height, true);

					if (texture_index != NONE)
					{
						temporary_bitmap->texture_page_index = page_index;
						temporary_bitmap->texture_index = texture_index;
					}
					else
					{
						if (new_page)
						{
							spanned_page_count++;
							first_temporary_bitmap_index = temporary_bitmap_index;
							texture_page_textures_end(texture_page);
						}
						else
						{
							texture_page_textures_cancel(texture_page);
						}

						page_complete = false;
						break;
					}
				}
			}

			if (texture_page && page_complete)
			{
				texture_page_textures_end(texture_page);
			}

			page_index++;
		}
		while (!page_complete);
	}

	for (sequence_index = 0; sequence_index < page_count; sequence_index++)
	{
		texture_page *texture_page = texture_pages[sequence_index];
		short width = texture_page->width;
		short height = texture_page->height;

		do
		{
			if (texture_page->width > texture_page->height)
			{
				width = texture_page->width >> 1;
			}
			else
			{
				height = texture_page->height >> 1;
			}
		}
		while (width >= MINIMUM_SPRITE_TEXTURE_PAGE_DIMENSION &&
			height >= MINIMUM_SPRITE_TEXTURE_PAGE_DIMENSION &&
			texture_page_resize(texture_page, width, height));

		do
		{
			width = texture_page->width >> 1;
		}
		while (width >= MINIMUM_SPRITE_TEXTURE_PAGE_DIMENSION && texture_page_resize(texture_page, width, texture_page->height));

		do
		{
			height = texture_page->height >> 1;
		}
		while (height >= MINIMUM_SPRITE_TEXTURE_PAGE_DIMENSION && texture_page_resize(texture_page, texture_page->width, height));
	}

	printf("sequences spanned %d texture pages\r\n", spanned_page_count);
	*texture_page_count = page_count;

	return;
}

static bool process_3d_bitmaps()
{
	bool success = true;
	short first_temporary_bitmap_index = 0;

	while (success && first_temporary_bitmap_index < temporary_bitmap_list.count)
	{
		extracted_bitmap *first_temporary_bitmap = &temporary_bitmap_list.bitmaps[first_temporary_bitmap_index];
		short sequence_index = first_temporary_bitmap->sequence_index;
		short width = first_temporary_bitmap->bitmap->width;
		short height = first_temporary_bitmap->bitmap->height;
		short slice_count = 0;
		bool incompatible_slices = false;

		while (!incompatible_slices && temporary_bitmap_list.bitmaps[first_temporary_bitmap_index + slice_count].sequence_index == sequence_index)
		{
			bitmap_data *slice_bitmap = temporary_bitmap_list.bitmaps[first_temporary_bitmap_index + slice_count].bitmap;

			if (slice_bitmap->width != width || slice_bitmap->height != height)
			{
				incompatible_slices = true;
			}

			slice_count++;
		}

		if (incompatible_slices)
		{
			error(_error_silent, "### WARNING skipping 3D texture with incompatible slices");
		}
		else if (slice_count & (slice_count - 1))
		{
			error(_error_silent, "### WARNING skipping 3D texture with non power-of-two slice count");
		}
		else
		{
			bitmap_data *bitmap = bitmap_3d_new(width, height, slice_count, 0, _bitmap_format_a8r8g8b8, 0);

			if (bitmap && bitmap->base_address)
			{
				short slice_index;
				short bitmap_index;

				for (slice_index = 0; slice_index < slice_count; slice_index++)
				{
					bitmap_3d_slice_insert(temporary_bitmap_list.bitmaps[first_temporary_bitmap_index + slice_index].bitmap, bitmap, 0, slice_index);
				}

				extract_data.sequence_index = sequence_index;
				bitmap_index = extract_bitmap_to_group(bitmap);

				if (bitmap_index != NONE)
				{
					bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&extract_data.group->sequences, sequence_index, bitmap_group_sequence);

					if (sequence->first_bitmap_index == NONE)
					{
						sequence->first_bitmap_index = bitmap_index;
						sequence->bitmap_count = 1;
					}
					else
					{
						sequence->bitmap_count++;
					}
				}
			}
			else
			{
				error(_error_silent, "### ERROR extract: failed to allocate temporary bitmap");
				success = false;
			}

			bitmap_delete(bitmap);
		}

		first_temporary_bitmap_index += slice_count;
	}

	return success;
}

static bool process_cube_maps()
{
	short sequence_index;
	short temporary_bitmap_index;
	bool success = true;
	bitmap_data *temporary_bitmap = NULL;
	short face_index = 0;

	for (temporary_bitmap_index = 0; success && temporary_bitmap_index < temporary_bitmap_list.count; temporary_bitmap_index++)
	{
		extracted_bitmap *face = &temporary_bitmap_list.bitmaps[temporary_bitmap_index];
		bool skip_cube_map = false;

		if (face_index == 0)
		{
			match_assert(THIS_FILE, 2524, !temporary_bitmap);

			if (face->bitmap->width == face->bitmap->height)
			{
				temporary_bitmap = bitmap_cube_map_new(face->bitmap->width, 0, _bitmap_format_a8r8g8b8, 0);
				sequence_index = face->sequence_index;
			}
			else
			{
				error(_error_silent, "### WARNING skipping cube map with non-square faces");
				skip_cube_map = true;
			}
		}

		if (temporary_bitmap && temporary_bitmap->base_address)
		{
			if (face->sequence_index == sequence_index)
			{
				if (face->bitmap->width == temporary_bitmap->width && face->bitmap->height == temporary_bitmap->height)
				{
					bitmap_cube_map_face_insert(face->bitmap, temporary_bitmap, 0, face_index);
					face_index++;
				}
				else
				{
					error(_error_silent, "### WARNING skipping cube map with incompatible-size faces");
					skip_cube_map = true;
				}
			}
			else
			{
				error(_error_silent, "### WARNING skipping cube map which spanned sequence");
				skip_cube_map = true;
			}

			if (skip_cube_map)
			{
				bitmap_delete(temporary_bitmap);
				face_index = 0;
			}
		}
		else if (!skip_cube_map)
		{
			error(_error_silent, "### ERROR extract: failed to create temporary bitmap");
			success = false;
		}

		if (success && face_index == k_cube_map_faces_count)
		{
			short bitmap_index = extract_bitmap_to_group(temporary_bitmap);

			if (bitmap_index != NONE)
			{
				bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&extract_data.group->sequences, sequence_index, bitmap_group_sequence);

				if (sequence->first_bitmap_index == NONE)
				{
					sequence->first_bitmap_index = bitmap_index;
					sequence->bitmap_count = 0;
				}

				sequence->bitmap_count++;
			}

			bitmap_delete(temporary_bitmap);
			temporary_bitmap = NULL;
			face_index = 0;
		}

		bitmap_delete(face->bitmap);
	}

	if (temporary_bitmap)
	{
		if (success)
		{
			error(_error_silent, "### WARNING skipping cube map with less than six faces");
		}

		bitmap_delete(temporary_bitmap);
	}

	return success;
}

static bool process_sprites()
{
	texture_page *texture_pages[MAXIMUM_NUMBER_OF_TEXTURE_PAGES];
	short texture_page_count;
	short temporary_bitmap_index;
	short page_index;
	bool success = true;
	short spacing = extract_data.group->mipmap_count == 1 ? 1 : 4;
	pixel32 sprite_usage_background_colors[k_bitmap_group_sprite_usage_count] =
	{
		PIXEL32_FROM_ARGB(0, 0, 0, 0),			// blend_add_sub_max
		PIXEL32_FROM_ARGB(255, 255, 255, 255),	// mul_min
		PIXEL32_FROM_ARGB(127, 127, 127, 127)	// double_multiply
	};
	short maximum_sprite_dimension;

	if (extract_data.group->sprite_spacing)
	{
		spacing = extract_data.group->sprite_spacing;
	}

	maximum_sprite_dimension = 2 * (MAXIMUM_SPRITE_TEXTURE_PAGE_DIMENSION - spacing);

	for (temporary_bitmap_index = 0; success && temporary_bitmap_index < temporary_bitmap_list.count; temporary_bitmap_index++)
	{
		extracted_bitmap *temporary_bitmap = &temporary_bitmap_list.bitmaps[temporary_bitmap_index];

		if (temporary_bitmap->bitmap &&
			(temporary_bitmap->bitmap->width > maximum_sprite_dimension || temporary_bitmap->bitmap->height > maximum_sprite_dimension))
		{
			match_vassert(THIS_FILE, 2662, false, "### ERROR one or more sprites do not fit in the requested page size");
			success = false;
		}
	}

	if (success)
	{
		if (TEST_BIT(extract_data.group->flags, _bitmap_group_uniform_sprite_sequences_bit))
		{
			match_vassert(THIS_FILE, 2675, false, "### ERROR hey - don't even try it! (uniform sprite sequences)\ndon't fucking swim in that septic tank with your mouth open like that");
		}

		build_texture_pages_by_sequence(texture_pages, &texture_page_count, 1024, spacing);
	}

	for (page_index = 0; success && page_index < texture_page_count; page_index++)
	{
		texture_page *texture_page = texture_pages[page_index];
		bitmap_data *page_bitmap = bitmap_2d_new(texture_page->width, texture_page->height, 0, _bitmap_format_a8r8g8b8, 0);

		if (page_bitmap && page_bitmap->base_address)
		{
			bitmap_fill(page_bitmap, sprite_usage_background_colors[extract_data.group->sprite_usage]);

			for (temporary_bitmap_index = 0; success && temporary_bitmap_index < temporary_bitmap_list.count; temporary_bitmap_index++)
			{
				extracted_bitmap *temporary_bitmap = &temporary_bitmap_list.bitmaps[temporary_bitmap_index];
				bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&extract_data.group->sequences, temporary_bitmap->sequence_index, bitmap_group_sequence);
				bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, temporary_bitmap->sprite_index, bitmap_group_sprite);

				if (temporary_bitmap->texture_page_index == page_index)
				{
					point2d origin;
					texture_page_texture *texture = texture_page_texture_get(texture_page, temporary_bitmap->texture_index);
					short sprite_spacing = spacing;

					if (!TEST_BIT(extract_data.group->flags, _bitmap_group_extract_sprites_filthy_bug_fix_bit) &&
						texture_page->textures->actual_count == 1)
					{
						sprite_spacing = 0;
					}

					sprite->bitmap_index = page_index;
					sprite->registration_point.x = (sprite_spacing + sprite->registration_point.x) / texture_page->width;
					sprite->registration_point.y = (sprite_spacing + sprite->registration_point.y) / texture_page->height;
					sprite->bounds.x0 = (real)(texture->x - sprite_spacing) / texture_page->width;
					sprite->bounds.y0 = (real)(texture->y - sprite_spacing) / texture_page->height;
					sprite->bounds.x1 = (real)(texture->x + texture->width + sprite_spacing) / texture_page->width;
					sprite->bounds.y1 = (real)(texture->y + texture->height + sprite_spacing) / texture_page->height;

					if (sequence->first_bitmap_index == NONE)
					{
						sequence->first_bitmap_index = page_index;
						sequence->bitmap_count = 1;
					}
					else
					{
						sequence->bitmap_count = page_index - sequence->first_bitmap_index;
					}

					origin.x = texture->x;
					origin.y = texture->y;
					bitmap_copy(page_bitmap, &origin, NULL, temporary_bitmap->bitmap, NULL, PIXEL32_FROM_ARGB(255, 255, 255, 255), 0);
					bitmap_delete(temporary_bitmap->bitmap);
				}
			}

			if (extract_bitmap_to_group(page_bitmap) != NONE)
			{
				bitmap_delete(page_bitmap);
			}
		}
		else
		{
			error(_error_silent, "### ERROR extract_sprite: failed to allocate texture page bitmap");
			success = false;
		}

		printf(
			"texture page created #%dx#%d (%3.2f%% used)\r\n",
			texture_page->width,
			texture_page->height,
			texture_page_fraction_used(texture_page, true) * 100.0f);
		texture_page_delete(texture_page);
	}

	return success;
}

bitmap_data *bitmap_convert_to_a8r8g8b8(bitmap_data const *source_bitmap, short mipmap_index)
{
	bitmap_data *bitmap = NULL;

	match_assert(THIS_FILE, 3060, source_bitmap);
	match_assert(THIS_FILE, 3061, source_bitmap->base_address);

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		bitmap = bitmap_2d_new(
			bitmap_mipmap_get_width(source_bitmap, mipmap_index),
			bitmap_mipmap_get_height(source_bitmap, mipmap_index),
			0,
			_bitmap_format_a8r8g8b8, 0);
		break;
	case _bitmap_type_3d:
		bitmap = bitmap_3d_new(
			bitmap_mipmap_get_width(source_bitmap, mipmap_index),
			bitmap_mipmap_get_height(source_bitmap, mipmap_index),
			bitmap_mipmap_get_depth(source_bitmap, mipmap_index),
			0,
			_bitmap_format_a8r8g8b8, 0);
		break;
	case _bitmap_type_cube_map:
		bitmap = bitmap_cube_map_new(bitmap_mipmap_get_width(source_bitmap, mipmap_index), 0, _bitmap_format_a8r8g8b8, 0);
		break;
	default:
		match_vassert(THIS_FILE, 3091, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 3092);
		break;
	}

	if (bitmap && bitmap->base_address)
	{
		extract_pixels_from_mipmap(source_bitmap, bitmap, mipmap_index);
	}

	return bitmap;
}
