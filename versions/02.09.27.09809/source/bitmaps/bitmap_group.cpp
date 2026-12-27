/* ---------- headers */

#include "cseries/cseries.h"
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

#define THIS_FILE "\\halo2\\source\\bitmaps\\bitmap_group.cpp"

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
static void delete_bitmap(tag_block *bitmaps_block, long bitmap_index);
bool load_old_bitmap(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_address, tag_field const *new_fields, long new_count, long new_element_size, void *new_address);
static bool postprocess_bitmap_group(long bitmap_group_index, bool editing);
static bool postprocess_bitmap_group_for_sync(long bitmap_group_index, c_tag_file_cache_writer *resources);
static short bitmap_group_add_bitmap_internal(struct bitmap_group *group, short width, short height, short depth, short type, long format, short mipmap_count, bool allocate_pixels);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_bitmap_reference, BITMAP_GROUP_TAG);

TAG_REFERENCE_DEFINITION(global_bitmap_reference_optional, BITMAP_GROUP_TAG);

TAG_ENUM(bitmap_data_type_enum, k_bitmap_type_count)
{
	"2D texture",
	"3D texture",
	"cube map"
};

TAG_ENUM(bitmap_data_format_enum, k_bitmap_format_count)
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
	"p8",
	"argbfp32",
	"rgbfp32",
	"rgbfp16",
	"v8u8",
	"g8b8"
};

TAG_FLAGS(bitmap_data_flags, 8)
{
	"power of two dimensions",
	"compressed",
	"palettized",
	"swizzled",
	"linear",
	"v16u16",
	"MIPmap debug level",
	"prefer stutter (prefer low detail)"
};

TAG_FLAGS(bitmap_data_more_flags, 1)
{
	"delete from cache file"
};

static tag_field bitmap_tags_v1[] =
{
	{ _field_tag, "signature*" },
	{ _field_short_integer, "width*:pixels" },
	{ _field_short_integer, "height*:pixels" },
	{ _field_short_integer, "depth*:pixels#depth is 1 for 2D textures and cube maps" },
	{ _field_enum, "type*#determines bitmap 'geometry'", &bitmap_data_type_enum },
	{ _field_enum, "format*#determines how pixels are represented internally", &bitmap_data_format_enum },
	{ _field_word_flags, "flags*", &bitmap_data_flags },
	{ _field_point2d, "registration point*" },
	{ _field_short_integer, "mipmap count*" },
	FIELD_PAD(2),
	{ _field_long_integer, "pixels offset*" },
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

static tag_field bitmap_tags_v2[] =
{
	{ _field_tag, "signature*" },
	{ _field_short_integer, "width*:pixels" },
	{ _field_short_integer, "height*:pixels" },
	{ _field_char_integer, "depth*:pixels#depth is 1 for 2D textures and cube maps" },
	{ _field_byte_flags, "more flags", &bitmap_data_more_flags },
	{ _field_enum, "type*#determines bitmap 'geometry'", &bitmap_data_type_enum },
	{ _field_enum, "format*#determines how pixels are represented internally", &bitmap_data_format_enum },
	{ _field_word_flags, "flags*", &bitmap_data_flags },
	{ _field_point2d, "registration point*" },
	{ _field_short_integer, "mipmap count*" },
	{ _field_short_integer, "low-detail mipmap count*" },
	{ _field_long_integer, "pixels offset*" },
	FIELD_SKIP(12),
	FIELD_SKIP(12),
	FIELD_SKIP(12),
	FIELD_SKIP(12),
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	FIELD_SKIP(20),
	FIELD_SKIP(4),
	FIELD_TERMINATOR
};

static tag_field_set bitmap_data_block_field_sets[] =
{
	TAG_FIELD_SET(bitmap_tags_v1, 0, load_old_bitmap, sizeof(struct bitmap_data_v1)),
	TAG_FIELD_SET(bitmap_tags_v2, 0, NULL, sizeof(struct bitmap_data))
};

static TAG_BLOCK_WITH_FIELD_SETS(bitmap_data_block, "bitmap_data_block", MAXIMUM_BITMAPS_PER_BITMAP_GROUP, bitmap_data_block_field_sets, postprocess_bitmap, NULL, delete_bitmap, NULL);

TAG_BLOCK(bitmap_group_sprite_block, MAXIMUM_SPRITES_PER_SEQUENCE, sizeof(struct bitmap_group_sprite), NULL, NULL, NULL)
{
	{ _field_short_integer, "bitmap index*" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_real, "left*" },
	{ _field_real, "right*" },
	{ _field_real, "top*" },
	{ _field_real, "bottom*" },
	{ _field_real_point2d, "registration point*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(bitmap_group_sequence_block, MAXIMUM_SEQUENCES_PER_BITMAP_GROUP, sizeof(struct bitmap_group_sequence), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_short_integer, "first bitmap index*" },
	{ _field_short_integer, "bitmap count*" },
	FIELD_PAD(16),
	{ _field_block, "sprites*", &bitmap_group_sprite_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(bitmap_flags, k_bitmap_group_flag_count)
{
	"enable diffusion dithering",
	"disable height map compression",
	"uniform sprite sequences",
	"filthy sprite bug fix",
	"use sharp bump filter",
	"UNUSED",
	"use clamped/mirrored bump filter",
	"invert detail fade",
	"swap x-y vector components",
	"convert from signed",
	"convert to signed",
	"import mipmap chains",
	"intentionally true color"
};

TAG_ENUM(bitmap_type_enum, k_bitmap_group_type_count)
{
	"2D textures",
	"3D textures",
	"cube maps",
	"sprites",
	"interface bitmaps"
};

TAG_ENUM(bitmap_usage_enum, k_bitmap_group_usage_count)
{
	"alpha-blend",
	"default",
	"height map",
	"detail map",
	"light map",
	"vector map",
	"height map BLUE 255",
	"embm",
	"height map A8L8",
	"height map G8B8",
	"height map G8B8 w/ alpha"
};

TAG_ENUM(bitmap_format_enum, NUMBER_OF_BITMAP_GROUP_FORMATS)
{
	"compressed with color-key transparency",
	"compressed with explicit alpha",
	"compressed with interpolated alpha",
	"16-bit color",
	"32-bit color",
	"monochrome"
};

TAG_ENUM(bitmap_sprite_budget_enum, k_bitmap_group_sprite_budget_count)
{
	"32x32",
	"64x64",
	"128x128",
	"256x256",
	"512x512",
	"1024x1024"
};

TAG_ENUM(bitmap_sprite_usage_enum, k_bitmap_group_sprite_usage_count)
{
	"blend/add/subtract/max",
	"multiply/min",
	"double multiply"
};

static TAG_DATA_DEFINITION(bitmap_pixel_data, 0, 0, MAXIMUM_BITMAP_PIXELS_SIZE, NULL, NULL);

static TAG_DATA_DEFINITION(color_plate_data, FLAG(_tag_data_never_streamed_bit), 0, MAXIMUM_BITMAP_PIXELS_SIZE, NULL, NULL);

TAG_ENUM(bitmap_force_format_enum, k_bitmap_group_force_format_count)
{
	"default",
	"force G8B8",
	"force DXT1",
	"force DXT3",
	"force DXT5",
	"force ALPHA-LUMINANCE8",
	"force A4R4G4B4"
};

TAG_BLOCK_WITH_FIELDS(static, bitmap_block, "bitmap", bitmap_block_fields, 1, sizeof(struct bitmap_group), 0, NULL, NULL, NULL, handle_missing_bitmap);
TAG_GROUP_DEFINITION(bitmap, BITMAP_GROUP_TAG, BITMAP_GROUP_VERSION, FLAG(_tag_group_can_be_reloaded_bit), NONE, postprocess_bitmap_group, NULL, postprocess_bitmap_group_for_sync, 1, bitmap_block);

static tag_field bitmap_block_fields[] =
{
	FIELD_CUSTOM(BITMAP_GROUP_SHOW_BITMAP_CUSTOM_ID),
	FIELD_EXPLANATION("type", 
		"Type controls bitmap 'geometry'. All dimensions must be a power of two except for SPRITES and INTERFACE BITMAPS:\n"
		"\n"
		"* 2D TEXTURES: Ordinary, 2D textures will be generated.\n"
		"* 3D TEXTURES: Volume textures will be generated from each sequence of 2D texture 'slices'.\n"
		"* CUBE MAPS: Cube maps will be generated from each consecutive set of six 2D textures in each sequence, all faces of a cube map must be square and the same size.\n"
		"* SPRITES: Sprite texture pages will be generated.\n"
		"* INTERFACE BITMAPS: Similar to 2D TEXTURES, but without mipmaps and without the power of two restriction."),
	{ _field_enum, "type", &bitmap_type_enum },
	FIELD_EXPLANATION("format", 
		"Format controls how pixels will be stored internally:\n"
		"\n"
		"* COMPRESSED WITH COLOR-KEY TRANSPARENCY: DXT1 compression, uses 4 bits per pixel. 4x4 blocks of pixels are reduced to 2 colors and interpolated, alpha channel uses color-key transparency instead of alpha from the plate (all zero-alpha pixels also have zero-color).\n"
		"* COMPRESSED WITH EXPLICIT ALPHA: DXT2/3 compression, uses 8 bits per pixel. Same as DXT1 without the color key transparency, alpha channel uses alpha from plate quantized down to 4 bits per pixel.\n"
		"* COMPRESSED WITH INTERPOLATED ALPHA: DXT4/5 compression, uses 8 bits per pixel. Same as DXT2/3, except alpha is smoother. Better for smooth alpha gradients, worse for noisy alpha.\n"
		"* 16-BIT COLOR: Uses 16 bits per pixel. Depending on the alpha channel, bitmaps are quantized to either r5g6b5 (no alpha), a1r5g5b5 (1-bit alpha), or a4r4g4b4 (>1-bit alpha).\n"
		"* 32-BIT COLOR: Uses 32 bits per pixel. Very high quality, can have alpha at no added cost. This format takes up the most memory, however. Bitmap formats are x8r8g8b8 and a8r8g8b.\n"
		"* MONOCHROME: Uses either 8 or 16 bits per pixel. Bitmap formats are a8 (alpha), y8 (intensity), ay8 (combined alpha-intensity) and a8y8 (separate alpha-intensity).\n"
		"\n"
		"Note: Height maps (a.k.a. bump maps) should use 32-bit color; this is internally converted to a palettized format which takes less memory."),
	{ _field_enum, "format", &bitmap_format_enum },
	FIELD_EXPLANATION("usage", 
		"Usage controls how mipmaps are generated:\n"
		"\n"
		"* ALPHA BLEND: Pixels with zero alpha are ignored in mipmaps, to prevent bleeding the transparent color.\n"
		"* DEFAULT: Downsampling works normally, as in Photoshop.\n"
		"* HEIGHT MAP: The bitmap (normally grayscale) is a height map which gets converted to a bump map. Uses <bump height> below. Alpha is passed through unmodified.\n"
		"* DETAIL MAP: Mipmap color fades to gray, controlled by <detail fade factor> below. Alpha fades to white.\n"
		"* LIGHT MAP: Generates no mipmaps. Do not use!\n"
		"* VECTOR MAP: Used mostly for special effects; pixels are treated as XYZ vectors and normalized after downsampling. Alpha is passed through unmodified."),
	{ _field_enum, "usage", &bitmap_usage_enum },
	{ _field_word_flags, "flags", &bitmap_flags },
	FIELD_EXPLANATION("post-processing", "These properties control how mipmaps are post-processed."),
	{ _field_real_fraction, "detail fade factor:[0,1]#0 means fade to gray by last mipmap, 1 means fade to gray by first mipmap" },
	{ _field_real_fraction, "sharpen amount:[0,1]#sharpens mipmap after downsampling" },
	{ _field_real, "bump height:repeats#the apparent height of the bump map above the triangle it is textured onto, in texture repeats (i.e., 1.0 would be as high as the texture is wide)" },
	{ _field_enum, "", &bitmap_sprite_budget_enum },
	{ _field_short_integer, "" },
	FIELD_EXPLANATION("color plate", "The original TIFF file used to import the bitmap group."),
	{ _field_short_integer, "color plate width*:pixels" },
	{ _field_short_integer, "color plate height*:pixels" },
	{ _field_data, "compressed color plate data*", &color_plate_data },
	FIELD_EXPLANATION("processed pixel data", "Pixel data after being processed by the tool."),
	{ _field_data, "processed pixel data*", &bitmap_pixel_data },
	FIELD_EXPLANATION("miscellaneous", ""),
	{ _field_real, "blur filter size:[0,10] pixels#blurs the bitmap before generating mipmaps" },
	{ _field_real, "alpha bias:[-1,1]#affects alpha mipmap generation" },
	{ _field_short_integer, "mipmap count:levels#0 defaults to all levels" },
	FIELD_EXPLANATION("...more sprite processing", "Sprite usage controls the background color of sprite plates."),
	{ _field_enum, "sprite usage", &bitmap_sprite_usage_enum },
	{ _field_short_integer, "sprite spacing*" },
	FIELD_EXPLANATION("...more stuff", ""),
	{ _field_enum, "force format", &bitmap_force_format_enum },
	{ _field_block, "sequences*", &bitmap_group_sequence_block },
	{ _field_block, "bitmaps*", &bitmap_data_block },
	FIELD_TERMINATOR
};

/* Every bitmap that is large enough loses its first two mipmaps when it is loaded. */
bool bitmap_downsample = false;

static s_bitmap_cache_usage_definition const bitmap_cache_usage_definitions[k_bitmap_cache_usage_count] =
{
	{ _bitmap_cache_usage_default, 48 },
	{ _bitmap_cache_usage_environment, 5 },
	{ _bitmap_cache_usage_environment_bump, 15 },
	{ _bitmap_cache_usage_environment_lightmap, 3 },
	{ _bitmap_cache_usage_scenery, 32 },
	{ _bitmap_cache_usage_scenery_bump, 34 },
	{ _bitmap_cache_usage_weapon, 46 },
	{ _bitmap_cache_usage_weapon_bump, 42 },
	{ _bitmap_cache_usage_vehicle, 25 },
	{ _bitmap_cache_usage_vehicle_bump, 35 },
	{ _bitmap_cache_usage_biped, 22 },
	{ _bitmap_cache_usage_biped_bump, 28 },
	{ _bitmap_cache_usage_object, 38 },
	{ _bitmap_cache_usage_object_bump, 35 },
	{ _bitmap_cache_usage_effect, 36 },
	{ _bitmap_cache_usage_hud, 0 },
	{ _bitmap_cache_usage_ui, 11 },
	{ _bitmap_cache_usage_sky, 14 },
	{ _bitmap_cache_usage_first_person, 12 },
	{ _bitmap_cache_usage_rasterizer, 0 }
};

/* ---------- private code */

static e_bitmap_cache_usage bitmap_group_get_cache_usage(long bitmap_group_index)
{
	e_bitmap_cache_usage usage = _bitmap_cache_usage_default;
	char const *name = tag_get_name(bitmap_group_index);
	bool bump = strstr(name, "_bump") != NULL;

	if (strstr(name, "objects\\characters"))
	{
		usage = bump ? _bitmap_cache_usage_biped_bump : _bitmap_cache_usage_biped;
	}
	else if (strstr(name, "objects\\weapons"))
	{
		usage = bump ? _bitmap_cache_usage_weapon_bump : _bitmap_cache_usage_weapon;
	}
	else if (strstr(name, "objects\\vehicles"))
	{
		usage = bump ? _bitmap_cache_usage_vehicle_bump : _bitmap_cache_usage_vehicle;
	}
	else if (strstr(name, "scenarios\\objects"))
	{
		usage = bump ? _bitmap_cache_usage_scenery_bump : _bitmap_cache_usage_scenery;
	}
	else if (strstr(name, "objects"))
	{
		usage = bump ? _bitmap_cache_usage_object_bump : _bitmap_cache_usage_object;
	}
	else if (strstr(name, "ui\\hud"))
	{
		usage = _bitmap_cache_usage_hud;
	}
	else if (strstr(name, "ui\\"))
	{
		usage = _bitmap_cache_usage_ui;
	}
	else if (strstr(name, "scenarios\\skies"))
	{
		usage = _bitmap_cache_usage_sky;
	}
	else if (strstr(name, "fp_arms"))
	{
		usage = _bitmap_cache_usage_first_person;
	}
	else if (strstr(name, "rasterizer"))
	{
		usage = _bitmap_cache_usage_rasterizer;
	}
	else if (strstr(name, "effects"))
	{
		usage = _bitmap_cache_usage_effect;
	}
	else if (strstr(name, "lightmap_bitmaps"))
	{
		usage = _bitmap_cache_usage_environment_lightmap;
	}
	else if (strstr(name, "scenarios"))
	{
		usage = bump ? _bitmap_cache_usage_environment_bump : _bitmap_cache_usage_environment;
	}

	return usage;
}

static void delete_bitmap(tag_block *bitmaps_block, long bitmap_index)
{
	bitmap_delete(TAG_BLOCK_GET_ELEMENT(bitmaps_block, bitmap_index, bitmap_data));
}

bool load_old_bitmap(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_address, tag_field const *new_fields, long new_count, long new_element_size, void *new_address)
{
	if (version != 0)
	{
		match_assert(THIS_FILE, 456, 0);

		return false;
	}

	bitmap_data_v1 *old_bitmaps = (bitmap_data_v1 *)old_address;
	bitmap_data *new_bitmaps = (bitmap_data *)new_address;
	long count = MIN(old_count, new_count);

	csmemset(new_bitmaps, 0, new_count * sizeof(bitmap_data));

	for (long bitmap_index = 0; bitmap_index < count; bitmap_index++)
	{
		bitmap_data_v1 *old_bitmap = &old_bitmaps[bitmap_index];
		bitmap_data *new_bitmap = &new_bitmaps[bitmap_index];

		csmemcpy(new_bitmap, old_bitmap, sizeof(bitmap_data_v1));
		csmemset(old_bitmap, 0, sizeof(bitmap_data_v1));
	}

	return true;
}

static e_add_resource_result write_bitmap_pixels_for_sync(void *context, void const *data, long size, long *offset)
{
	c_tag_file_cache_writer *resources = (c_tag_file_cache_writer *)context;

	return resources->write(0, data, size, offset) ? _add_resource_succeeded : _add_resource_failed;
}

static bool write_bitmap_for_sync(void *context, long bitmap_group_index, bitmap_data *bitmap)
{
	c_tag_file_cache_writer *resources = (c_tag_file_cache_writer *)context;
	long scratch_space_size;
	void *scratch_space = resources->get_scratch_space(k_bitmap_sync_scratch_space_size, &scratch_space_size);

	return bitmap_write_to_cache(bitmap, resources, scratch_space, scratch_space_size, write_bitmap_pixels_for_sync) != _add_resource_failed;
}

static bool postprocess_bitmap_pixels(bitmap_data *bitmap, long bitmap_group_index, bool load, void *context, bool (*load_function)(void *context, long bitmap_group_index, bitmap_data *bitmap))
{
	struct bitmap_group *group = bitmap_group_get(bitmap_group_index);
	bool success = true;

	if (bitmap_verify(bitmap, false) && rasterizer_xbox_bitmap_valid(bitmap))
	{
		bitmap->base_address = NULL;
		bitmap->hardware_format = NULL;

		for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
		{
			bitmap->pixels_size[texture_size] = 0;
			bitmap->cache_block_index[texture_size] = NONE;
		}

		bitmap->tag_index = bitmap_group_index;
		bitmap->pixels_size[_texture_size_standard] = bitmap_get_pixel_data_size(bitmap);

		if (group->type == _bitmap_group_type_interface_bitmaps)
		{
			SET_BIT(bitmap->flags, _bitmap_linear_bit, true);
		}

		if (group->pixel_data.size > 0)
		{
			if (bitmap->pixels_offset >= 0 && bitmap->pixels_offset + bitmap_get_pixel_data_size(bitmap) <= group->pixel_data.size)
			{
				bitmap->base_address = (byte *)group->pixel_data.address + bitmap->pixels_offset;

				if (load)
				{
					bitmap_byte_swap_pixels(bitmap);

					success = load_function(context, bitmap_group_index, bitmap);
				}
			}
			else
			{
				error(_error_silent, "bad pixels offset in postprocess_bitmap_group");
				success = false;
			}
		}
	}
	else
	{
		error(_error_silent, "bitmap verify failed in postprocess_bitmap_group");
		success = false;
	}

	return success;
}

static bool postprocess_bitmap_group_for_sync(long bitmap_group_index, c_tag_file_cache_writer *resources)
{
	bool success = true;
	struct bitmap_group *group = bitmap_group_get(bitmap_group_index);

	for (long bitmap_index = 0; success && bitmap_index < group->bitmaps.count; bitmap_index++)
	{
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

		if (!TEST_BIT(bitmap->flags, _bitmap_cached_bit))
		{
			if (postprocess_bitmap_pixels(bitmap, bitmap_group_index, true, resources, write_bitmap_for_sync))
			{
				SET_BIT(bitmap->flags, _bitmap_cached_bit, true);
			}
			else
			{
				error(_error_silent, "### failed to postprocess bitmap for sync");
				success = false;
			}
		}
	}

	tag_data_resize(&group->import_bitmap, 0);
	tag_data_resize(&group->pixel_data, 0);

	return success;
}

static bool postprocess_bitmap_group(long bitmap_group_index, bool editing)
{
	struct bitmap_group *group = bitmap_group_get(bitmap_group_index);
	bool success = true;
	bool load = !editing;

	if (load && TEST_BIT(group->pixel_data.definition->flags, _tag_data_never_streamed_bit) && group->pixel_data.size > 0)
	{
		success = tag_data_load(group, &group->pixel_data, true, NULL) != 0;
	}

	if (group->type != _bitmap_group_type_sprites && group->sequences.count == 1)
	{
		tag_block_resize(&group->sequences, 0);
	}

	for (long bitmap_index = 0; success && bitmap_index < group->bitmaps.count; bitmap_index++)
	{
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

		/* The original compares the format of the bitmap with one of the bitmap group. */
		if (!TEST_BIT(group->flags, _bitmap_group_intentionally_true_color_bit) && bitmap->format == _bitmap_group_format_32bit_color)
		{
			error(_error_silent, "bitmap %s was truecolor", tag_get_name(bitmap_group_index));
		}

		if (!TEST_BIT(bitmap->flags, _bitmap_cached_bit))
		{
			if (bitmap_verify(bitmap, false))
			{
				bitmap->base_address = NULL;
				bitmap->hardware_format = NULL;

				for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
				{
					bitmap->pixels_size[texture_size] = 0;
					bitmap->cache_block_index[texture_size] = NONE;
				}

				bitmap->tag_index = bitmap_group_index;
				bitmap->pixels_size[_texture_size_standard] = bitmap_get_pixel_data_size(bitmap);

				if (group->type == _bitmap_group_type_interface_bitmaps)
				{
					SET_BIT(bitmap->flags, _bitmap_linear_bit, true);
				}

				if (group->pixel_data.size > 0)
				{
					if (bitmap->pixels_offset >= 0 && bitmap->pixels_offset + bitmap_get_pixel_data_size(bitmap) <= group->pixel_data.size)
					{
						bitmap->base_address = (byte *)group->pixel_data.address + bitmap->pixels_offset;

						if (load)
						{
							bitmap_byte_swap_pixels(bitmap);
							success = texture_cache_bitmap_new(bitmap_group_index, bitmap);
						}
					}
					else
					{
						error(_error_silent, "bad pixels offset in postprocess_bitmap_group");
						success = false;
					}
				}
			}
			else
			{
				error(_error_silent, "bitmap verify failed in postprocess_bitmap_group");
			}
		}
		else if (load)
		{
			if (bitmap_verify(bitmap, false))
			{
				texture_cache_bitmap_reset(bitmap_group_index, bitmap);
			}
			else
			{
				error(_error_silent, "bitmap verify failed in postprocess_bitmap_group");
				success = false;
			}
		}
	}

	if (load && TEST_BIT(group->pixel_data.definition->flags, _tag_data_never_streamed_bit))
	{
		tag_data_unload(group, &group->pixel_data, true);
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
				error(_error_log, "### FATAL_ERROR failed to fix bitmap group '%s'", tag_get_name(bitmap_group_index));
				match_halt(THIS_FILE, 952);
				success = false;
			}
		}
	}

	if (!editing && !group->bitmaps.count)
	{
		error(_error_silent, "### ERROR ### Bitmap %s has no bitmaps!", tag_get_name(bitmap_group_index));
		success = false;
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
		match_assert(THIS_FILE, 1122, sequence_index>=0 && frame_index>=0);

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
		match_assert(THIS_FILE, 1155, sequence_index>=0 && frame_index>=0);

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
		struct bitmap_group const *group = bitmap_group_get(bitmap_group_index);

		if (VALID_INDEX(bitmap_index, group->bitmaps.count))
		{
			bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);
		}
	}

	return bitmap;
}

#ifdef TAG_BUILD

short bitmap_group_add_bitmap(struct bitmap_group *group, short width, short height, short depth, long type, long format, short mipmap_count)
{
	return bitmap_group_add_bitmap_internal(group, width, height, depth, type, format, mipmap_count, true);
}

short bitmap_group_add_bitmap_without_pixels(struct bitmap_group *group, short width, short height, short depth, long type, long format, short mipmap_count)
{
	return bitmap_group_add_bitmap_internal(group, width, height, depth, type, format, mipmap_count, false);
}

bool bitmap_group_allocate_pixels(struct bitmap_group *group)
{
	long bitmap_count = group->bitmaps.count;
	long pixel_data_size = 0;
	long bitmap_index;

	match_assert(THIS_FILE, 1453, group->pixel_data.address==NULL);

	for (bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
	{
		pixel_data_size += bitmap_get_pixel_data_size(TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data));
	}

	if (tag_data_resize(&group->pixel_data, pixel_data_size))
	{
		long pixels_offset = 0;

		csmemset(group->pixel_data.address, 0, pixel_data_size);

		for (bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

			bitmap->base_address = (byte *)group->pixel_data.address + pixels_offset;
			bitmap->pixels_offset = pixels_offset;
			pixels_offset += bitmap_get_pixel_data_size(bitmap);
		}

		return true;
	}

	error(_error_silent, "### ERROR failed to allocate bitmap data!");

	return false;
}

void bitmap_group_remove_bitmap(struct bitmap_group *group, long removed_bitmap_index)
{
	match_assert(THIS_FILE, 1494, group);

	if (VALID_INDEX(removed_bitmap_index, group->bitmaps.count))
	{
		bitmap_data *removed_bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, removed_bitmap_index, bitmap_data);
		long removed_bitmap_size = bitmap_get_pixel_data_size(removed_bitmap);
		long bitmap_index;

		if (removed_bitmap_index + 1 < group->bitmaps.count)
		{
			long pixel_data_size_above_us = 0;

			for (bitmap_index = removed_bitmap_index + 1; bitmap_index < group->bitmaps.count; bitmap_index++)
			{
				pixel_data_size_above_us += bitmap_get_pixel_data_size(TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data));
			}

			match_assert(THIS_FILE, 1512, group->pixel_data.size == pixel_data_size_above_us + removed_bitmap_size + removed_bitmap->pixels_offset);
			match_assert(THIS_FILE, 1513, removed_bitmap->base_address == (byte *)group->pixel_data.address + removed_bitmap->pixels_offset);

			csmemmove(removed_bitmap->base_address, (byte *)removed_bitmap->base_address + removed_bitmap_size, pixel_data_size_above_us);

			for (bitmap_index = removed_bitmap_index + 1; bitmap_index < group->bitmaps.count; bitmap_index++)
			{
				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

				bitmap->pixels_offset -= removed_bitmap_size;
			}

			csmemmove(TAG_BLOCK_GET_ELEMENT(&group->bitmaps, removed_bitmap_index, bitmap_data),
				TAG_BLOCK_GET_ELEMENT(&group->bitmaps, removed_bitmap_index + 1, bitmap_data),
				(group->bitmaps.count - removed_bitmap_index - 1) * sizeof(bitmap_data));
		}

		if (!tag_block_resize(&group->bitmaps, group->bitmaps.count - 1))
		{
			error(_error_silent, "### ERROR tag_block_resize failed!\n");
		}

		if (tag_data_resize(&group->pixel_data, group->pixel_data.size - removed_bitmap_size))
		{
			long total_size = 0;

			for (bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
			{
				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

				bitmap->base_address = (byte *)group->pixel_data.address + bitmap->pixels_offset;
				total_size += bitmap_get_pixel_data_size(bitmap);
			}

			match_assert(THIS_FILE, 1557, total_size==group->pixel_data.size);
		}
		else
		{
			error(_error_silent, "### ERROR tag_data_resize failed!\n");
		}
	}
}

void bitmap_group_insert_bitmap(struct bitmap_group *group, long inserted_bitmap_index, bitmap_data const *source_bitmap)
{
	match_assert(THIS_FILE, 1575, group);
	match_assert(THIS_FILE, 1576, source_bitmap);
	match_assert(THIS_FILE, 1577, source_bitmap->base_address);

	if (inserted_bitmap_index >= 0 && inserted_bitmap_index <= group->bitmaps.count)
	{
		long inserted_bitmap_size = bitmap_get_pixel_data_size(source_bitmap);
		long bitmap_count_above_us = group->bitmaps.count - inserted_bitmap_index;

		if (tag_block_resize(&group->bitmaps, group->bitmaps.count + 1)
			&& tag_data_resize(&group->pixel_data, group->pixel_data.size + inserted_bitmap_size))
		{
			long pixel_size_below_us = 0;
			bitmap_data *inserted_bitmap;

			for (long bitmap_index = 0; bitmap_index < inserted_bitmap_index; bitmap_index++)
			{
				pixel_size_below_us += bitmap_get_pixel_data_size(TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data));
			}

			if (bitmap_count_above_us > 0)
			{
				long pixel_size_above_us = 0;

				for (long bitmap_index = inserted_bitmap_index; bitmap_index < inserted_bitmap_index + bitmap_count_above_us; bitmap_index++)
				{
					bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

					pixel_size_above_us += bitmap_get_pixel_data_size(bitmap);
					bitmap->pixels_offset += inserted_bitmap_size;
				}

				match_assert(THIS_FILE, 1610, pixel_size_below_us + pixel_size_above_us + inserted_bitmap_size==group->pixel_data.size);

				csmemmove(TAG_BLOCK_GET_ELEMENT(&group->bitmaps, inserted_bitmap_index + 1, bitmap_data),
					TAG_BLOCK_GET_ELEMENT(&group->bitmaps, inserted_bitmap_index, bitmap_data),
					bitmap_count_above_us * sizeof(bitmap_data));
				csmemmove((byte *)group->pixel_data.address + pixel_size_below_us + inserted_bitmap_size,
					(byte *)group->pixel_data.address + pixel_size_below_us,
					pixel_size_above_us);
			}

			inserted_bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, inserted_bitmap_index, bitmap_data);
			csmemcpy(inserted_bitmap, source_bitmap, sizeof(bitmap_data));
			inserted_bitmap->pixels_offset = pixel_size_below_us;
			csmemcpy((byte *)group->pixel_data.address + inserted_bitmap->pixels_offset, source_bitmap->base_address, bitmap_get_pixel_data_size(inserted_bitmap));
			SET_BIT(inserted_bitmap->flags, _bitmap_free_on_delete_bit, false);

			long total_size = 0;

			for (long bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
			{
				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

				bitmap->base_address = (byte *)group->pixel_data.address + bitmap->pixels_offset;
				total_size += bitmap_get_pixel_data_size(bitmap);
			}

			match_assert(THIS_FILE, 1656, total_size==group->pixel_data.size);
		}
		else
		{
			error(_error_silent, "### ERROR couldn't insert bitmap!\n");
		}
	}
}

static byte bitmap_get_lod_bias(bitmap_data const *bitmap, long tag_index)
{
	byte lod_bias = 0;

	if (bitmap->usage < k_bitmap_cache_usage_count)
	{
		lod_bias = bitmap_cache_usage_definitions[bitmap->usage].lod_bias;
	}

	if (bitmap->usage == _bitmap_cache_usage_environment || bitmap->usage == _bitmap_cache_usage_environment_bump)
	{
		/* The bitmaps of the environment do not all change their size at the same distance. */
		lod_bias += (byte)(((unsigned long)(-0x10CA1 - tag_index * 0x699F3) >> 16) & 0xF);
	}

	return lod_bias;
}

static bool postprocess_bitmap(long tag_index, void *data, bool editing)
{
	bitmap_data *bitmap = (bitmap_data *)data;
	bool success = true;

	if (!editing)
	{
		long downsample_count = bitmap_downsample ? 2 : 0;

		bitmap->usage = bitmap_group_get_cache_usage(tag_index);
		bitmap->lod_bias = bitmap_get_lod_bias(bitmap, tag_index);

		if (downsample_count > 0
			&& MIN(bitmap->width, bitmap->height) >= 128
			&& TEST_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit)
			&& bitmap->mipmap_count > downsample_count + 1
			&& bitmap->type == _bitmap_type_2d)
		{
			if (TEST_BIT(bitmap->flags, _bitmap_cached_bit))
			{
				texture_cache_bitmap_downsample(tag_index, bitmap);
			}
			else
			{
				long pixels_offset;

				/* Only the distance of the mipmap from the beginning is of interest. */
				bitmap->base_address = (void *)0x100000;
				pixels_offset = (byte *)bitmap_mipmap_address(bitmap, (short)downsample_count) - (byte *)bitmap->base_address;
				bitmap->base_address = NULL;
				bitmap->width /= 1 << downsample_count;
				bitmap->height /= 1 << downsample_count;
				bitmap->mipmap_count -= (short)downsample_count;
				bitmap->pixels_offset += pixels_offset;
				bitmap->pixels_size[_texture_size_standard] -= pixels_offset;
			}
		}

		if (!TEST_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit))
		{
			SET_BIT(bitmap->flags, _bitmap_prefer_stutter_bit, true);
		}

		success = bitmap_verify(bitmap, false);
	}

	return success;
}

static short bitmap_group_add_bitmap_internal(struct bitmap_group *group, short width, short height, short depth, short type, long format, short mipmap_count, bool allocate_pixels)
{
	short new_bitmap_index = NONE;
	long pixels_offset = 0;

	match_assert(THIS_FILE, 1236, group);

	if (!width || !height || !depth)
	{
		return NONE;
	}
	else
	{
		bitmap_data fake_bitmap;
		bool success = true;

		csmemset(&fake_bitmap, 0, sizeof(fake_bitmap));
		fake_bitmap.signature = k_bitmap_signature;
		fake_bitmap.width = width;
		fake_bitmap.height = height;
		fake_bitmap.depth = (char)depth;
		fake_bitmap.type = type;
		fake_bitmap.format = (short)format;
		fake_bitmap.flags = 0;
		fake_bitmap.registration_point.y = 0;
		fake_bitmap.registration_point.x = 0;
		fake_bitmap.mipmap_count = mipmap_count;
		fake_bitmap.pixels_offset = 0;
		fake_bitmap.hardware_format = NULL;
		fake_bitmap.base_address = NULL;
		fake_bitmap.low_detail_format.pixels_offset = 0;
		fake_bitmap.low_detail_format.pixels_size = 0;

		if (group->type == _bitmap_group_type_interface_bitmaps)
		{
			SET_BIT(fake_bitmap.flags, _bitmap_linear_bit, true);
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
				SET_BIT(fake_bitmap.flags, _bitmap_has_power_of_two_dimensions_bit, true);
			}
			else
			{
				error(_error_silent, "### WARNING skipping cube map with non-square faces (#%dx#%d)", width, height);
				success = false;
			}
		}
		else
		{
			SET_BIT(fake_bitmap.flags, _bitmap_has_power_of_two_dimensions_bit, true);
		}

		if (success)
		{
			if (format >= k_bitmap_first_compressed_format && format <= k_bitmap_last_compressed_format)
			{
				SET_BIT(fake_bitmap.flags, _bitmap_compressed_bit, true);
			}

			if (format == _bitmap_format_p8_bump)
			{
				SET_BIT(fake_bitmap.flags, _bitmap_palettized_bit, true);
			}

			if (group->type == _bitmap_group_type_cube_maps && width != height)
			{
				error(_error_silent, "### WARNING skipping cube map with non-square faces (#%dx#%d)", width, height);
			}
			else if (!TEST_BIT(fake_bitmap.flags, _bitmap_has_power_of_two_dimensions_bit) && group->type != _bitmap_group_type_interface_bitmaps)
			{
				error(_error_silent, "### WARNING skipping bitmap with non power-of-two dimensions (#%dx#%d)", width, height);
			}
			else
			{
				long bitmap_count = group->bitmaps.count;
				tag_block *bitmaps = &group->bitmaps;
				long pixel_data_size = bitmap_get_pixel_data_size(&fake_bitmap);

				if (tag_block_resize(bitmaps, bitmaps->count + 1)
					&& (!allocate_pixels || tag_data_resize(&group->pixel_data, group->pixel_data.size + pixel_data_size)))
				{
					bitmap_data *new_bitmap;

					if (allocate_pixels)
					{
						bitmap_data *previous_bitmap = NULL;

						for (short bitmap_index = 0; bitmap_index < bitmaps->count; bitmap_index++)
						{
							bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(bitmaps, bitmap_index, bitmap_data);

							if (bitmap->base_address)
							{
								match_assert(THIS_FILE, 1353, !bitmap->hardware_format);

								bitmap->base_address = (byte *)group->pixel_data.address + bitmap->pixels_offset;

								match_assert(THIS_FILE, 1358, (byte*)bitmap->base_address>=(byte*)group->pixel_data.address);
								match_assert(THIS_FILE, 1360, (byte*)bitmap->base_address + bitmap_get_pixel_data_size(bitmap) <= (byte*)group->pixel_data.address + group->pixel_data.size);

								if (previous_bitmap)
								{
									long space_between = bitmap->pixels_offset - previous_bitmap->pixels_offset - bitmap_get_pixel_data_size(previous_bitmap);

									match_assert(THIS_FILE, 1367, space_between>=0);

									if (space_between)
									{
										error(_error_silent, "### WARNING bitmap group pixel data isn't tight");
									}
								}

								previous_bitmap = bitmap;
								pixels_offset = bitmap->pixels_offset + bitmap_get_pixel_data_size(bitmap);
							}
						}
					}

					new_bitmap_index = (short)bitmap_count;
					new_bitmap = TAG_BLOCK_GET_ELEMENT(bitmaps, new_bitmap_index, bitmap_data);

					match_assert(THIS_FILE, 1389, new_bitmap);

					csmemcpy(new_bitmap, &fake_bitmap, sizeof(bitmap_data));
					new_bitmap->pixels_offset = pixels_offset;
					new_bitmap->base_address = (byte *)group->pixel_data.address + pixels_offset;

					if (!allocate_pixels)
					{
						match_assert(THIS_FILE, 1397, new_bitmap->pixels_offset==0);
						match_assert(THIS_FILE, 1398, new_bitmap->base_address==NULL);
					}
					else
					{
						csmemset(new_bitmap->base_address, 0, pixel_data_size);
					}
				}
				else
				{
					error(_error_silent, "### ERROR failed to add bitmap to group (tag resize failed)");
					tag_block_resize(bitmaps, bitmap_count);
				}
			}
		}
	}

	return new_bitmap_index;
}

#endif
