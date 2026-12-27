/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "interface/hud_definitions.h"
#include "interface/meter_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\architect\\tags\\interfacelib\\architect_meter_definitions.cpp"

/* ---------- definitions of other files */

extern tag_reference_definition global_bitmap_reference;

/* ---------- prototypes */

static bool meter_definition_postprocess(long tag_index, bool for_editing);
static bool meter_encode_stencil(bitmap_data *mask_bitmap, bitmap_data *levels_bitmap, byte *encoded_data, long *size);
static void byte_swap_meter_stencil_data(meter_definition *meter, void *address, long size);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_meter_reference, METER_DEFINITION_TAG);

TAG_FLAGS(meter_flags, 0)
{
	"none"
};

static tag_reference_definition meter_stencil_bitmaps_reference = { FLAG(_tag_reference_non_resolving_bit), BITMAP_GROUP_TAG, NULL };

TAG_ENUM(meter_interpolate_colors_enum, NUMBER_OF_METER_COLOR_INTERPOLATION_MODES)
{
	"linearly",
	"faster near empty",
	"faster near full",
	"through random noise"
};

TAG_ENUM(meter_anchor_colors_enum, NUMBER_OF_METER_COLOR_ANCHORS)
{
	"at both ends",
	"at empty",
	"at full"
};

static TAG_DATA_DEFINITION(meter_stencil_data_definition, 0, 0, MAXIMUM_METER_DEFINITION_ENCODED_STENCIL_SIZE, (byte_swap_tag_data_proc)byte_swap_meter_stencil_data, NULL);

TAG_GROUP(meter, METER_DEFINITION_TAG, METER_DEFINITION_VERSION, sizeof(struct meter_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, meter_definition_postprocess)
{
	{ _field_long_flags, "flags", &meter_flags },
	{ _field_tag_reference, "stencil bitmaps#two bitmaps specifying the mask and the meter levels", &meter_stencil_bitmaps_reference },
	{ _field_tag_reference, "source bitmap#optional bitmap to draw into the unmasked regions of the meter (modulated by the colors below)", &global_bitmap_reference },
	{ _field_short_integer, "stencil sequence index" },
	{ _field_short_integer, "source sequence index" },
	FIELD_PAD(16),
	FIELD_PAD(4),
	{ _field_enum, "interpolate colors...", &meter_interpolate_colors_enum },
	{ _field_enum, "anchor colors...", &meter_anchor_colors_enum },
	FIELD_PAD(8),
	{ _field_real_argb_color, "empty color" },
	{ _field_real_argb_color, "full color" },
	FIELD_PAD(20),
	{ _field_real, "unmask distance:meter units#fade from fully masked to fully unmasked this distance beyond full (and below empty)" },
	{ _field_real, "mask distance:meter units#fade from fully unmasked to fully masked this distance below full (and beyond empty)" },
	FIELD_PAD(20),
	{ _field_data, "encoded stencil", &meter_stencil_data_definition },
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool meter_definition_postprocess(long tag_index, bool for_editing)
{
	meter_definition *meter = meter_definition_get(tag_index);

	match_assert(THIS_FILE, 128, meter);

	meter->color_interpolation_mode = PIN(meter->color_interpolation_mode, 0, NUMBER_OF_METER_COLOR_INTERPOLATION_MODES);
	tag_data_resize(&meter->encoded_stencil, 0);

	meter->stencil_bitmaps.index = tag_load(meter->stencil_bitmaps.group_tag, meter->stencil_bitmaps.name, FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_default_bit));

	if (meter->stencil_bitmaps.index != NONE)
	{
		bitmap_group *group = bitmap_group_get(meter->stencil_bitmaps.index);

		if (group->sequences.count > meter->stencil_sequence_index)
		{
			bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 145, group)->sequences, meter->stencil_sequence_index, bitmap_group_sequence);
			bitmap_data *mask_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 146, group)->bitmaps, sequence->first_bitmap_index, bitmap_data);
			bitmap_data *levels_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 147, group)->bitmaps, sequence->first_bitmap_index + 1, bitmap_data);

			if (mask_bitmap->format == _bitmap_format_y8 && levels_bitmap->format == _bitmap_format_y8)
			{
				bitmap_data *source_bitmap;

				if (mask_bitmap->width == levels_bitmap->width && mask_bitmap->height == levels_bitmap->height &&
					(meter->source_bitmap.index == NONE ||
					(source_bitmap = bitmap_group_try_and_get_bitmap(meter->source_bitmap.index, 0)) == NULL ||
					mask_bitmap->width == source_bitmap->width && mask_bitmap->height == source_bitmap->height))
				{
					long size;

					meter->width = mask_bitmap->width;
					meter->height = mask_bitmap->height;
					meter->registration_point = mask_bitmap->registration_point;

					if (tag_data_resize(&meter->encoded_stencil, MAXIMUM_METER_DEFINITION_ENCODED_STENCIL_SIZE) &&
						meter_encode_stencil(mask_bitmap, levels_bitmap, (byte *)tag_data_get_address(&meter->encoded_stencil), &size))
					{
						tag_data_resize(&meter->encoded_stencil, size);
						match_assert(THIS_FILE, 173, meter->encoded_stencil.size==size);
					}
					else
					{
						tag_data_resize(&meter->encoded_stencil, 0);
						match_assert(THIS_FILE, 179, !meter->encoded_stencil.size);
						error(_error_silent, c_string_resource(2264).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
					}
				}
				else
				{
					error(_error_silent, c_string_resource(2265).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
				}
			}
			else
			{
				error(_error_silent, c_string_resource(2266).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2267).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), 2);
		}

		tag_unload(meter->stencil_bitmaps.index);
	}
	else
	{
		error(_error_silent, c_string_resource(2268).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
	}

	return true;
}

static bool meter_encode_stencil(bitmap_data *mask_bitmap, bitmap_data *levels_bitmap, byte *encoded_data, long *size)
{
	short x;
	short y;
	meter_stencil_run *encoded_run = NULL;
	meter_stencil_pixel *encoded_pixels = NULL;

	match_assert(THIS_FILE, 219, mask_bitmap && levels_bitmap);
	match_assert(THIS_FILE, 220, mask_bitmap->format==_bitmap_format_y8);
	match_assert(THIS_FILE, 221, levels_bitmap->format==_bitmap_format_y8);
	match_assert(THIS_FILE, 222, mask_bitmap->width==levels_bitmap->width);
	match_assert(THIS_FILE, 223, mask_bitmap->height==levels_bitmap->height);
	match_assert(THIS_FILE, 224, encoded_data);

	*size = 0;
	texture_cache_bitmap_load(mask_bitmap, 0.0f);
	texture_cache_bitmap_load(levels_bitmap, 0.0f);

	for (y = 0; y < mask_bitmap->height; y++)
	{
		byte *mask = (byte *)bitmap_2d_address(mask_bitmap, 0, y, 0);
		byte *level = (byte *)bitmap_2d_address(levels_bitmap, 0, y, 0);

		for (x = 0; x < mask_bitmap->width; x++)
		{
			if (*mask != 0)
			{
				if (encoded_run == NULL)
				{
					*size += sizeof(*encoded_run);

					if (*size > MAXIMUM_METER_DEFINITION_ENCODED_STENCIL_SIZE)
					{
						return false;
					}

					encoded_run = (meter_stencil_run *)encoded_data;
					encoded_run->x = x;
					encoded_run->y = y;
					encoded_run->pixel_count = 0;
					encoded_data += sizeof(*encoded_run);
					encoded_pixels = (meter_stencil_pixel *)encoded_data;
				}

				match_assert(THIS_FILE, 259, encoded_pixels);
				*size += sizeof(*encoded_pixels);
				encoded_data += sizeof(*encoded_pixels);

				if (*size > MAXIMUM_METER_DEFINITION_ENCODED_STENCIL_SIZE)
				{
					return false;
				}

				encoded_pixels[encoded_run->pixel_count].mask = *mask;
				encoded_pixels[encoded_run->pixel_count].level = *level << 8;
				encoded_run->pixel_count++;
			}
			else if (encoded_run != NULL)
			{
				encoded_run = NULL;
				encoded_pixels = NULL;
			}

			mask++;
			level++;
		}

		encoded_run = NULL;
		encoded_pixels = NULL;
	}

	return true;
}

static void byte_swap_meter_stencil_data(meter_definition *meter, void *address, long size)
{
}
