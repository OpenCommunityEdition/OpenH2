/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\bitmaps\\bitmap_group.cpp"

/* ---------- public code */

bitmap_data *bitmap_group_try_and_get_bitmap(long bitmap_group_index, short bitmap_index)
{
	bitmap_group const *bitmap_group = bitmap_group_get(bitmap_group_index);
	bitmap_data *bitmap = NULL;

	if (bitmap_group && VALID_INDEX(bitmap_index, bitmap_group->bitmaps.count))
	{
		bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
	}

	return bitmap;
}

real_rectangle2d const *bitmap_group_get_bounding_rect_from_sequence(long bitmap_group_index, short sequence_index, short frame_index)
{
	real_rectangle2d const *bitmap_rect = NULL;

	if (bitmap_group_index != NONE)
	{
		match_assert(THIS_FILE, 1122, sequence_index>=0 && frame_index>=0);

		bitmap_group const *group = bitmap_group_get(bitmap_group_index);

		if (group)
		{
			if (group->sequences.count > 0)
			{
				bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index % group->sequences.count, bitmap_group_sequence);

				if (sequence->sprites.count != 0)
				{
					bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame_index % sequence->sprites.count, bitmap_group_sprite);

					bitmap_rect = &sprite->bounds;
				}
			}
		}
	}

	return bitmap_rect;
}

long bitmap_group_get_bitmap_index_from_sequence(long bitmap_group_index, short sequence_index, short frame_index)
{
	long bitmap_index = NONE;

	if (bitmap_group_index != NONE)
	{
		match_assert(THIS_FILE, 1155, sequence_index>=0 && frame_index>=0);

		bitmap_group const *group = bitmap_group_get(bitmap_group_index);

		if (group)
		{
			if (group->sequences.count > 0)
			{
				bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index % group->sequences.count, bitmap_group_sequence);

				if (sequence->bitmap_count > 0)
				{
					bitmap_index = sequence->first_bitmap_index + frame_index % sequence->bitmap_count;
				}
				else if (sequence->sprites.count != 0)
				{
					bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame_index, bitmap_group_sprite);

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
		bitmap_group const *group = bitmap_group_get(bitmap_group_index);

		if (VALID_INDEX(bitmap_index, group->bitmaps.count))
		{
			bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);
		}
	}

	return bitmap;
}
