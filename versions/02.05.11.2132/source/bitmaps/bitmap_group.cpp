/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "tag_files/tag_defaults.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\bitmaps\\bitmap_group.cpp"

/* ---------- types */

#ifdef TAG_BUILD

/* The bitmaps of the first version, before the texture cache had two sizes of each. */
struct old_bitmap_data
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

#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool postprocess_bitmap(long tag_index, void *bitmap, bool editing);
static void delete_bitmap(tag_block *bitmaps_block, long bitmap_index);
bool load_old_bitmap(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_address, tag_field const *new_fields, long new_count, long new_element_size, void *new_address);
static bool postprocess_bitmap_group(long bitmap_group_index, bool editing);
#endif

/* ---------- globals */

#ifdef TAG_BUILD

TAG_REFERENCE_DEFINITION(global_bitmap_reference, 'bitm');

TAG_REFERENCE_DEFINITION(global_bitmap_reference_optional, 'bitm');

TAG_ENUM(bitmap_types, NUMBER_OF_BITMAP_TYPES)
{
	"2D texture",
	"3D texture",
	"cube map"
};

TAG_ENUM(bitmap_formats, NUMBER_OF_BITMAP_FORMATS)
{
	"a8",
	"y8",
	"ay8",
	"a8y8",
	"unused1",
	"unused2",
	"r5g6b5",
	"unused3",
	"a1r5g5b5",
	"a4r4g4b4",
	"x8r8g8b8",
	"a8r8g8b8",
	"unused4",
	"unused5",
	"dxt1",
	"dxt3",
	"dxt5",
	"p8-bump",
	"p8"
};

TAG_FLAGS(bitmap_flags, k_bitmap_tag_flag_count)
{
	"power of two dimensions",
	"compressed",
	"palettized",
	"swizzled",
	"linear",
	"v16u16",
	"MIPmap debug level",
	"allow stabbing (no low detail)"
};

tag_field bitmap_tags_v1[] =
{
	{_field_tag, "signature*"},
	{_field_short_integer, "width*:pixels"},
	{_field_short_integer, "height*:pixels"},
	{_field_short_integer, "depth*:pixels#depth is 1 for 2D textures and cube maps"},
	{_field_enum, "type*#determines bitmap 'geometry'", &bitmap_types},
	{_field_enum, "format*#determines how pixels are represented internally", &bitmap_formats},
	{_field_word_flags, "flags*", &bitmap_flags},
	{_field_point2d, "registration point*"},
	{_field_short_integer, "mipmap count*"},
	FIELD_PAD(sizeof(short)),
	{_field_long_integer, "pixels offset*"},
	FIELD_PAD(sizeof(long)),
	FIELD_PAD(sizeof(long)),
	FIELD_PAD(sizeof(long)),
	FIELD_PAD(2 * sizeof(long)),
	{_field_terminator}
};

tag_field bitmap_tags_v2[] =
{
	{_field_tag, "signature*"},
	{_field_short_integer, "width*:pixels"},
	{_field_short_integer, "height*:pixels"},
	{_field_short_integer, "depth*:pixels#depth is 1 for 2D textures and cube maps"},
	{_field_enum, "type*#determines bitmap 'geometry'", &bitmap_types},
	{_field_enum, "format*#determines how pixels are represented internally", &bitmap_formats},
	{_field_word_flags, "flags*", &bitmap_flags},
	{_field_point2d, "registration point*"},
	{_field_short_integer, "mipmap count*"},
	{_field_short_integer, "low-detail mipmap count*"},
	{_field_long_integer, "pixels offset*"},
	FIELD_PAD(sizeof(long)),
	FIELD_PAD(sizeof(long)),
	FIELD_PAD(sizeof(long)),
	FIELD_PAD(2 * sizeof(long)),
	FIELD_PAD(sizeof(long)),
	FIELD_PAD(sizeof(long)),
	FIELD_PAD(2 * sizeof(long)),
	FIELD_PAD(sizeof(long)),
	FIELD_PAD(sizeof(long)),
	FIELD_PAD(2 * sizeof(long)),
	FIELD_PAD(sizeof(s_low_detail_format)),
	{_field_terminator}
};

static tag_field_set bitmap_data_block_field_sets[] =
{
	TAG_FIELD_SET(bitmap_tags_v1, 0, load_old_bitmap, sizeof(old_bitmap_data)),
	TAG_FIELD_SET(bitmap_tags_v2, 0, NULL, sizeof(bitmap_data))
};

static TAG_BLOCK_WITH_FIELD_SETS(bitmap_data_block, "bitmap_data_block", MAXIMUM_BITMAPS_PER_BITMAP_GROUP, bitmap_data_block_field_sets, postprocess_bitmap, NULL, delete_bitmap, NULL);

TAG_BLOCK(bitmap_group_sprite_block, MAXIMUM_SPRITES_PER_SEQUENCE, sizeof(bitmap_group_sprite), NULL, NULL, NULL)
{
	{_field_short_integer, "bitmap index*"},
	FIELD_PAD(sizeof(short)),
	FIELD_PAD(sizeof(long)),
	{_field_real, "left*"},
	{_field_real, "right*"},
	{_field_real, "top*"},
	{_field_real, "bottom*"},
	{_field_real_point2d, "registration point*"},
	{_field_terminator}
};

TAG_BLOCK(bitmap_group_sequence_block, MAXIMUM_SEQUENCES_PER_BITMAP_GROUP, sizeof(bitmap_group_sequence), NULL, NULL, NULL)
{
	{_field_string, "name^"},
	{_field_short_integer, "first bitmap index*"},
	{_field_short_integer, "bitmap count*"},
	FIELD_PAD(4 * sizeof(long)),
	{_field_block, "sprites*", &bitmap_group_sprite_block},
	{_field_terminator}
};

TAG_FLAGS(bitmap_group_flags, k_bitmap_group_flag_count)
{
	"enable diffusion dithering",
	"disable height map compression",
	"uniform sprite sequences",
	"filthy sprite bug fix",
	"use sharp bump filter",
	"use bump map dithering"
};

TAG_ENUM(bitmap_group_types, NUMBER_OF_BITMAP_GROUP_TYPES)
{
	"2D textures",
	"3D textures",
	"cube maps",
	"sprites",
	"interface bitmaps"
};

TAG_ENUM(bitmap_group_usages, NUMBER_OF_BITMAP_GROUP_USAGES)
{
	"alpha-blend",
	"default",
	"height map",
	"detail map",
	"light map",
	"vector map"
};

TAG_ENUM(bitmap_group_formats, NUMBER_OF_BITMAP_GROUP_FORMATS)
{
	"compressed with color-key transparency",
	"compressed with explicit alpha",
	"compressed with interpolated alpha",
	"16-bit color",
	"32-bit color",
	"monochrome"
};

TAG_ENUM(bitmap_group_sprite_budgets, k_bitmap_group_sprite_budget_count)
{
	"32x32",
	"64x64",
	"128x128",
	"256x256",
	"512x512"
};

TAG_ENUM(bitmap_group_sprite_usages, k_bitmap_group_sprite_usage_count)
{
	"blend/add/subtract/max",
	"multiply/min",
	"double multiply"
};

static TAG_DATA_DEFINITION(bitmap_pixel_data, 0, 0, MAXIMUM_BITMAP_PIXELS_SIZE, NULL, NULL);
static TAG_DATA_DEFINITION(color_plate_data, FLAG(_tag_data_never_streamed_bit), 0, MAXIMUM_BITMAP_PIXELS_SIZE, NULL, NULL);

TAG_GROUP_FULL(bitmap, BITMAP_GROUP_TAG, BITMAP_GROUP_VERSION, sizeof(struct bitmap_group), FLAG(_tag_group_can_be_reloaded_bit), NONE, postprocess_bitmap_group, NULL, NULL, NULL, handle_missing_bitmap)
{
	FIELD_CUSTOM(BITMAP_GROUP_SHOW_BITMAP_CUSTOM_ID),
	{_field_explanation, "type", "Type controls bitmap 'geometry'. All dimensions must be a power of two except for SPRITES and INTERFACE BITMAPS:\n\n* 2D TEXTURES: Ordinary, 2D textures will be generated.\n* 3D TEXTURES: Volume textures will be generated from each sequence of 2D texture 'slices'.\n* CUBE MAPS: Cube maps will be generated from each consecutive set of six 2D textures in each sequence, all faces of a cube map must be square and the same size.\n* SPRITES: Sprite texture pages will be generated.\n* INTERFACE BITMAPS: Similar to 2D TEXTURES, but without mipmaps and without the power of two restriction."},
	{_field_enum, "type", &bitmap_group_types},
	{_field_explanation, "format", "Format controls how pixels will be stored internally:\n\n* COMPRESSED WITH COLOR-KEY TRANSPARENCY: DXT1 compression, uses 4 bits per pixel. 4x4 blocks of pixels are reduced to 2 colors and interpolated, alpha channel uses color-key transparency instead of alpha from the plate (all zero-alpha pixels also have zero-color).\n* COMPRESSED WITH EXPLICIT ALPHA: DXT2/3 compression, uses 8 bits per pixel. Same as DXT1 without the color key transparency, alpha channel uses alpha from plate quantized down to 4 bits per pixel.\n* COMPRESSED WITH INTERPOLATED ALPHA: DXT4/5 compression, uses 8 bits per pixel. Same as DXT2/3, except alpha is smoother. Better for smooth alpha gradients, worse for noisy alpha.\n* 16-BIT COLOR: Uses 16 bits per pixel. Depending on the alpha channel, bitmaps are quantized to either r5g6b5 (no alpha), a1r5g5b5 (1-bit alpha), or a4r4g4b4 (>1-bit alpha).\n* 32-BIT COLOR: Uses 32 bits per pixel. Very high quality, can have alpha at no added cost. This format takes up the most memory, however. Bitmap formats are x8r8g8b8 and a8r8g8b.\n* MONOCHROME: Uses either 8 or 16 bits per pixel. Bitmap formats are a8 (alpha), y8 (intensity), ay8 (combined alpha-intensity) and a8y8 (separate alpha-intensity).\n\nNote: Height maps (a.k.a. bump maps) should use 32-bit color; this is internally converted to a palettized format which takes less memory."},
	{_field_enum, "format", &bitmap_group_formats},
	{_field_explanation, "usage", "Usage controls how mipmaps are generated:\n\n* ALPHA BLEND: Pixels with zero alpha are ignored in mipmaps, to prevent bleeding the transparent color.\n* DEFAULT: Downsampling works normally, as in Photoshop.\n* HEIGHT MAP: The bitmap (normally grayscale) is a height map which gets converted to a bump map. Uses <bump height> below. Alpha is passed through unmodified.\n* DETAIL MAP: Mipmap color fades to gray, controlled by <detail fade factor> below. Alpha fades to white.\n* LIGHT MAP: Generates no mipmaps. Do not use!\n* VECTOR MAP: Used mostly for special effects; pixels are treated as XYZ vectors and normalized after downsampling. Alpha is passed through unmodified."},
	{_field_enum, "usage", &bitmap_group_usages},
	{_field_word_flags, "flags", &bitmap_group_flags},
	{_field_explanation, "post-processing", "These properties control how mipmaps are post-processed."},
	{_field_real_fraction, "detail fade factor:[0,1]#0 means fade to gray by last mipmap, 1 means fade to gray by first mipmap"},
	{_field_real_fraction, "sharpen amount:[0,1]#sharpens mipmap after downsampling"},
	{_field_real_fraction, "bump height:repeats#the apparent height of the bump map above the triangle it is textured onto, in texture repeats (i.e., 1.0 would be as high as the texture is wide)"},
	{_field_explanation, "sprite processing", "When creating a sprite group, specify the number and size of textures that the group is allowed to occupy. During importing, you'll receive feedback about how well the alloted space was used."},
	{_field_enum, "sprite budget size", &bitmap_group_sprite_budgets},
	{_field_short_integer, "sprite budget count"},
	{_field_explanation, "color plate", "The original TIFF file used to import the bitmap group."},
	{_field_short_integer, "color plate width*:pixels"},
	{_field_short_integer, "color plate height*:pixels"},
	{_field_data, "compressed color plate data*", &color_plate_data},
	{_field_explanation, "processed pixel data", "Pixel data after being processed by the tool."},
	{_field_data, "processed pixel data*", &bitmap_pixel_data},
	{_field_explanation, "miscellaneous", ""},
	{_field_real, "blur filter size:[0,10] pixels#blurs the bitmap before generating mipmaps"},
	{_field_real, "alpha bias:[-1,1]#affects alpha mipmap generation"},
	{_field_short_integer, "mipmap count:levels#0 defaults to all levels"},
	{_field_explanation, "...more sprite processing", "Sprite usage controls the background color of sprite plates."},
	{_field_enum, "sprite usage", &bitmap_group_sprite_usages},
	{_field_short_integer, "sprite spacing*"},
	FIELD_PAD(sizeof(short)),
	{_field_block, "sequences*", &bitmap_group_sequence_block},
	{_field_block, "bitmaps*", &bitmap_data_block},
	{_field_terminator}
};

bool bitmap_downsample = false;

#endif

/* ---------- private code */

#ifdef TAG_BUILD

static bool postprocess_bitmap(long tag_index, void *bitmap, bool editing)
{
	return true;
}

static void delete_bitmap(tag_block *bitmaps_block, long bitmap_index)
{
	bitmap_delete(TAG_BLOCK_GET_ELEMENT(bitmaps_block, bitmap_index, bitmap_data));
}

bool load_old_bitmap(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_address, tag_field const *new_fields, long new_count, long new_element_size, void *new_address)
{
	if (version != 0)
	{
		match_assert(THIS_FILE, 292, 0);

		return false;
	}

	old_bitmap_data *old_bitmaps = (old_bitmap_data *)old_address;
	bitmap_data *new_bitmaps = (bitmap_data *)new_address;
	long count = MIN(old_count, new_count);

	csmemset(new_bitmaps, 0, new_count * sizeof(bitmap_data));

	for (long bitmap_index = 0; bitmap_index < count; bitmap_index++)
	{
		old_bitmap_data *old_bitmap = &old_bitmaps[bitmap_index];
		bitmap_data *new_bitmap = &new_bitmaps[bitmap_index];

		csmemcpy(new_bitmap, old_bitmap, sizeof(old_bitmap_data));
		csmemset(old_bitmap, 0, sizeof(old_bitmap_data));
	}

	return true;
}

static bool postprocess_bitmap_group(long bitmap_group_index, bool editing)
{
	struct bitmap_group *group = bitmap_group_get(bitmap_group_index);
	bool success = true;

	for (short bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
	{
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

		bitmap->tag_index = bitmap_group_index;

		for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
		{
			bitmap->pixels_size[texture_size] = 0;
			bitmap->cache_block_index[texture_size] = NONE;
		}

		bitmap->pixels_size[_texture_size_standard] = bitmap_get_pixel_data_size(bitmap);
		bitmap->base_address = NULL;
		bitmap->hardware_format = NULL;

		if (group->type == _bitmap_group_type_interface_bitmaps)
		{
			SET_FLAG(bitmap->flags, _bitmap_linear_bit, true);
		}

		if (bitmap_verify(bitmap, false))
		{
			if (bitmap->pixels_offset >= 0 && bitmap->pixels_offset + bitmap_get_pixel_data_size(bitmap) <= group->pixel_data.size)
			{
				bitmap->base_address = (byte *)group->pixel_data.address + bitmap->pixels_offset;
				bitmap_byte_swap_pixels(bitmap);
			}
			else
			{
				error(_error_silent, "bad pixels offset in postprocess_bitmap_group");
				success = false;
			}
		}
		else
		{
			error(_error_silent, "bitmap verify failed in postprocess_bitmap_group");
			success = false;
		}
	}

	if (!editing && success)
	{
		for (short bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

			bitmap_rebuild(bitmap);
		}
	}

	for (short sequence_index = 0; sequence_index < group->sequences.count; sequence_index++)
	{
		bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, bitmap_group_sequence);

		if (group->type == _bitmap_group_type_sprites && (sequence->first_bitmap_index || sequence->bitmap_count))
		{
			TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, bitmap_group_sequence)->first_bitmap_index = 0;
			TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, bitmap_group_sequence)->bitmap_count = 0;
		}
	}

	if (group->sequences.count > 0)
	{
		bitmap_group_sequence *last_sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, group->sequences.count - 1, bitmap_group_sequence);

		if (!last_sequence->bitmap_count && !last_sequence->sprites.count)
		{
			if (!tag_block_resize(&group->sequences, group->sequences.count - 1))
			{
				error(_error_immediate, "### FATAL_ERROR failed to fix bitmap group '%s'", tag_get_name(bitmap_group_index));
				success = false;
			}
		}
	}

	return success;
}

#endif

/* ---------- public code */

bitmap_data *bitmap_group_try_and_get_bitmap(long bitmap_group_index, short bitmap_index)
{
	struct bitmap_group const *bitmap_group = bitmap_group_get(bitmap_group_index);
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
		match_assert(THIS_FILE, 744, sequence_index>=0 && frame_index>=0);

		struct bitmap_group const *group = bitmap_group_get(bitmap_group_index);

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
		match_assert(THIS_FILE, 777, sequence_index>=0 && frame_index>=0);

		struct bitmap_group const *group = bitmap_group_get(bitmap_group_index);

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
		struct bitmap_group const *group = bitmap_group_get(bitmap_group_index);

		if (VALID_INDEX(bitmap_index, group->bitmaps.count))
		{
			bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);
		}
	}

	return bitmap;
}

#ifdef TAG_BUILD

short bitmap_group_add_bitmap(struct bitmap_group *group, short width, short height, short depth, short type, short format, short mipmap_count)
{
	bitmap_data fake_bitmap;
	long pixels_offset = 0;
	short new_bitmap_index = NONE;
	bool success = true;

	match_assert(THIS_FILE, 831, group);

	fake_bitmap.signature = BITMAP_SIGNATURE;
	fake_bitmap.width = width;
	fake_bitmap.height = height;
	fake_bitmap.depth = depth;
	fake_bitmap.type = type;
	fake_bitmap.format = format;
	fake_bitmap.flags = 0;
	fake_bitmap.registration_point.y = 0;
	fake_bitmap.registration_point.x = 0;
	fake_bitmap.mipmap_count = mipmap_count;
	fake_bitmap.pixels_offset = 0;
	fake_bitmap.hardware_format = NULL;
	fake_bitmap.base_address = NULL;
	fake_bitmap.low_detail_mipmap_count = 0;
	fake_bitmap.low_detail_format.pixels_offset = 0;
	fake_bitmap.low_detail_format.pixels_size = 0;

	if (group->type == _bitmap_group_type_interface_bitmaps)
	{
		SET_FLAG(fake_bitmap.flags, _bitmap_linear_bit, true);
	}
	else if ((width & (width - 1)) || (height & (height - 1)) || (depth & (depth - 1)))
	{
		error(_error_silent, "### WARNING skipping bitmap with non-power-of-two dimensions (#%dx#%d#%d)", width, height, depth);
		success = false;
	}
	else if (group->type == _bitmap_group_type_cube_maps)
	{
		if (width == height)
		{
			SET_FLAG(fake_bitmap.flags, _bitmap_has_power_of_two_dimensions_bit, true);
		}
		else
		{
			error(_error_silent, "### WARNING skipping cube map with non-square faces (#%dx#%d)", width, height);
			success = false;
		}
	}
	else
	{
		SET_FLAG(fake_bitmap.flags, _bitmap_has_power_of_two_dimensions_bit, true);
	}

	if (success)
	{
		if (format >= k_bitmap_first_compressed_format && format <= k_bitmap_last_compressed_format)
		{
			SET_FLAG(fake_bitmap.flags, _bitmap_compressed_bit, true);
		}

		if (format == _bitmap_format_p8_bump)
		{
			SET_FLAG(fake_bitmap.flags, _bitmap_palettized_bit, true);
		}

		if (group->type != _bitmap_group_type_cube_maps || width == height)
		{
			if (TEST_FLAG(fake_bitmap.flags, _bitmap_has_power_of_two_dimensions_bit) || group->type == _bitmap_group_type_interface_bitmaps)
			{
				long bitmap_count = group->bitmaps.count;
				long pixel_data_size = bitmap_get_pixel_data_size(&fake_bitmap);

				if (tag_block_resize(&group->bitmaps, group->bitmaps.count + 1) && tag_data_resize(&group->pixel_data, group->pixel_data.size + pixel_data_size))
				{
					bitmap_data *previous_bitmap = NULL;

					for (short bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
					{
						bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

						if (bitmap->base_address)
						{
							match_assert(THIS_FILE, 943, !bitmap->hardware_format);

							bitmap->base_address = (byte *)group->pixel_data.address + bitmap->pixels_offset;

							match_assert(THIS_FILE, 948, (byte*)bitmap->base_address>=(byte*)group->pixel_data.address);
							match_assert(THIS_FILE, 950, (byte*)bitmap->base_address + bitmap_get_pixel_data_size(bitmap) <= (byte*)group->pixel_data.address + group->pixel_data.size);

							if (previous_bitmap)
							{
								long space_between = bitmap->pixels_offset - previous_bitmap->pixels_offset - bitmap_get_pixel_data_size(previous_bitmap);

								match_assert(THIS_FILE, 957, space_between>=0);

								if (space_between)
								{
									error(_error_silent, "### WARNING bitmap group pixel data isn't tight");
								}
							}

							previous_bitmap = bitmap;
							pixels_offset = bitmap->pixels_offset + bitmap_get_pixel_data_size(bitmap);
						}
					}

					new_bitmap_index = bitmap_count;

					bitmap_data *new_bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, new_bitmap_index, bitmap_data);

					match_assert(THIS_FILE, 979, new_bitmap);

					csmemcpy(new_bitmap, &fake_bitmap, sizeof(bitmap_data));
					new_bitmap->pixels_offset = pixels_offset;
					new_bitmap->base_address = pixels_offset + (byte *)group->pixel_data.address;
					csmemset(new_bitmap->base_address, 0, pixel_data_size);
				}
				else
				{
					error(_error_silent, "### ERROR failed to add bitmap to group (tag resize failed)");
					tag_block_resize(&group->bitmaps, bitmap_count);
				}
			}
			else
			{
				error(_error_silent, "### WARNING skipping bitmap with non power-of-two dimensions (#%dx#%d)", width, height);
			}
		}
		else
		{
			error(_error_silent, "### WARNING skipping cube map with non-square faces (#%dx#%d)", width, height);
		}
	}

	return new_bitmap_index;
}

#endif
