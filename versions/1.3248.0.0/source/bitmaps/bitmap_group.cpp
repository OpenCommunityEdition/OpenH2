#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"

#ifdef TAG_BUILD
#include "cache/cache_file_dynamic.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "tag_files/tag_defaults.h"
#include "tag_files/tag_field_values.h"
#include "geometry/geometry_block.h"
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\bitmaps\\bitmap_group.cpp"

#ifdef TAG_BUILD

enum
{
	k_bitmap_sync_scratch_space_size = 2 * MEG
};

/* ---------- structures */

/* The bitmaps of the first version, before the texture cache had several sizes of each. */
struct bitmap_data_v1
{
	unsigned long signature;
	short width;
	short height;
	short depth;
	short type;
	short format;
	word flags;
	point2d registration_point;
	short mipmap_count;
	short pad;
	long pixels_offset;
	long unused[5];
};

struct s_bitmap_cache_usage_definition
{
	e_bitmap_cache_usage usage;
	byte lod_bias;
};

/* ---------- prototypes */

static bool postprocess_bitmap(long tag_index, void *data, bool editing);
static e_bitmap_cache_usage bitmap_group_get_cache_usage(long bitmap_group_index, bitmap_data const *bitmap);
static byte bitmap_get_lod_bias(long tag_index, bitmap_data const *bitmap);
static void delete_bitmap(tag_block *bitmaps_block, long bitmap_index);
bool load_old_bitmap(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_address, tag_field const *new_fields, long new_count, long new_element_size, void *new_address);
static bool postprocess_bitmap_group(long bitmap_group_index, bool editing);
static bool postprocess_bitmap_group_for_sync(long bitmap_group_index, c_tag_file_cache_writer *resources);
static bool write_bitmap_for_sync(void *context, long bitmap_group_index, bitmap_data *bitmap);
static e_add_resource_result write_bitmap_pixels_for_sync(void *context, void const *data, long size, long *offset);
static bool postprocess_bitmap_pixels(long bitmap_group_index, bitmap_data *bitmap, bool load, void *context, bool (*load_function)(void *context, long bitmap_group_index, bitmap_data *bitmap));
static short bitmap_group_add_bitmap_internal(struct bitmap_group *group, short width, short height, short depth, long type, long format, short mipmap_count, bool allocate_pixels);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_bitmap_reference, BITMAP_GROUP_TAG);

TAG_REFERENCE_DEFINITION(global_bitmap_reference_optional, BITMAP_GROUP_TAG);

#endif

/* ---------- public code */

bitmap_data *bitmap_group_try_and_get_bitmap(long bitmap_group_index, short bitmap_index)
{
	struct bitmap_group *local_bitmap_group = bitmap_group_get(bitmap_group_index);
	bitmap_data *bitmap = NULL;

	if (local_bitmap_group && VALID_INDEX(bitmap_index, local_bitmap_group->bitmaps.count))
	{
		bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1491, local_bitmap_group)->bitmaps, bitmap_index, bitmap_data);
	}

	return bitmap;
}

#ifdef TAG_BUILD

#endif

long bitmap_group_get_bitmap_index_from_sequence(long bitmap_group_index, short sequence_index, short frame_index)
{
	long bitmap_index = NONE;

	if (bitmap_group_index != NONE)
	{
		match_assert(THIS_FILE, 1590, sequence_index>=0 && frame_index>=0);

		struct bitmap_group *group = bitmap_group_get(bitmap_group_index);

		if (group)
		{
			if (group->sequences.count > 0)
			{
				bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1550, group)->sequences, sequence_index % group->sequences.count, bitmap_group_sequence);

				if (sequence->bitmap_count > 0)
				{
					bitmap_index = sequence->first_bitmap_index + frame_index % sequence->bitmap_count;
				}
				else if (sequence->sprites.count != 0)
				{
					bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1558, sequence)->sprites, frame_index, bitmap_group_sprite);

					bitmap_index = sprite->bitmap_index;
				}

				if (bitmap_index == NONE)
				{
					bitmap_index = frame_index;
				}
			}
			else
			{
				bitmap_index = 0;
			}
		}
	}

	return bitmap_index;
}

bitmap_data *bitmap_group_get_bitmap_from_sequence(long bitmap_group_index, short sequence_index, short frame_index)
{
	bitmap_data *bitmap = NULL;
	long bitmap_index = bitmap_group_get_bitmap_index_from_sequence(bitmap_group_index, sequence_index, frame_index);

	if (bitmap_index != NONE)
	{
		struct bitmap_group *group = bitmap_group_get(bitmap_group_index);

		if (VALID_INDEX(bitmap_index, group->bitmaps.count))
		{
			bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1594, group)->bitmaps, bitmap_index, bitmap_data);
		}
	}

	return bitmap;
}
