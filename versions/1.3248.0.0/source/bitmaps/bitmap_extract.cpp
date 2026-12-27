#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\bitmaps\\bitmap_extract.cpp"

enum
{
	/* tested in two places; its name is ours */
	PLATELESS_CUBE_MAPS_ALLOWED = TRUE,

	k_mipmap_chain_count = 16,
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
	point2d block;
	point2d edge;
	point2d column_delta;
	point2d row_delta;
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

bool extract_no_plate();
bool extract_bitmaps_in_row(short top, short bottom);
bool extract_plate();
bool extract_bitmap(rectangle2d const *bounds);
short extract_get_bitmap_format(bitmap_data const *bitmap);
short extract_bitmap_to_group(bitmap_data const *bitmap);
void extract_mipmaps_to_bitmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, long flags);
void extract_pixels_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
bool process_sprites();

/* ---------- globals */

static s_temporary_bitmap_list temporary_bitmap_list;
static s_extract_data extract_data;

/* ---------- public code */

bool bitmaps_extract_from_plate(bitmap_data const *plate, bitmap_group *group, char const *debug_plate_name);

bool bitmaps_extract(bitmap_group *group, char const *debug_plate_name);

bool extract_no_plate();

bool extract_bitmaps_in_row(short top, short bottom);

bool extract_plate();

bool extract_bitmap(rectangle2d const *bounds);

short extract_get_bitmap_format(bitmap_data const *bitmap);

/* Goes from a pixel in steps until one that is background, or one that is not. The last pixel of the bitmap is background.
   With 'rewind', it goes back from there to the upper left corner. */

/* The mipmaps are below each other in the source, with background between them; the code for mipmaps beside each other is
   switched off by a constant. This form of the function is inferred from the unoptimized tools of Halo 2 Vista (August 2007),
   with their names mipmap_origin_x, mipmap_origin_y, transparent_x, transparent_y, new_origin_x and new_origin_y. */

short extract_bitmap_to_group(bitmap_data const *bitmap);

void extract_mipmaps_to_bitmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, long flags);

void extract_pixels_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	match_assert(THIS_FILE, 2510, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 2511, destination_bitmap->width ==MAX(1, source_bitmap->width >>source_mipmap_index));
	match_assert(THIS_FILE, 2512, destination_bitmap->height==MAX(1, source_bitmap->height>>source_mipmap_index));
	match_assert(THIS_FILE, 2513, destination_bitmap->depth ==MAX(1, source_bitmap->depth >>source_mipmap_index));
	match_assert(THIS_FILE, 2515, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2516, source_bitmap->type==destination_bitmap->type);
	match_assert(THIS_FILE, 2517, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);

	if (TEST_BIT(source_bitmap->flags, _bitmap_compressed_bit))
	{
		bitmap_uncompress_from_mipmap(source_bitmap, destination_bitmap, source_mipmap_index);
	}
	else
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, source_mipmap_index);
		pixel32 *destination_pixels = (pixel32 *)bitmap_mipmap_address(destination_bitmap, 0);
		long pixel_count = bitmap_get_pixel_count(destination_bitmap);
		long pixel_index;

		for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
		{
			destination_pixels[pixel_index] = bitmap_format_to_a8r8g8b8(source_bitmap->format, source_pixels, pixel_index);
		}
	}

	return;
}

bool process_sprites();
