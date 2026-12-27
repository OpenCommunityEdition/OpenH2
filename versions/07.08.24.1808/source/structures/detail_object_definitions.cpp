/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "structures/detail_object_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\structures\\detail_object_definitions.cpp"

/* ---------- prototypes */

static bool postprocess_detail_object_collection(long tag_index, bool for_editing);
static bool postprocess_detail_object_type(bitmap_group *bitmap_group, detail_object_type_definition *type, char const **error_string);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_detail_object_collection_reference, DETAIL_OBJECT_COLLECTION_DEFINITION_TAG);

extern tag_reference_definition global_bitmap_reference;

TAG_ENUM(detail_object_collection_type_enum, NUMBER_OF_DETAIL_OBJECT_COLLECTION_TYPES)
{
	"screen-facing",
	"viewer-facing"
};

TAG_FLAGS(detail_object_type_flags, NUMBER_OF_DETAIL_OBJECT_TYPE_FLAGS)
{
	"unused",
	"unused",
	"interpolate color in hsv",
	"...more colors"
};

TAG_BLOCK(detail_object_type_block, MAXIMUM_DETAIL_OBJECT_TYPES_PER_COLLECTION, sizeof(struct detail_object_type_definition), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_char_integer, "sequence index:[0,15]" },
	{ _field_byte_flags, "type flags", &detail_object_type_flags },
	FIELD_PAD(2),
	{ _field_real_fraction, "color override factor#fraction of detail object color to use instead of the base map color in the environment:[0,1]" },
	FIELD_PAD(8),
	{ _field_real, "near fade distance:world units" },
	{ _field_real, "far fade distance:world units" },
	{ _field_real, "size:world units per pixel" },
	FIELD_PAD(4),
	{ _field_real_rgb_color, "minimum color:[0,1]" },
	{ _field_real_rgb_color, "maximum color:[0,1]" },
	{ _field_argb_color, "ambient color:[0,255]" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_GROUP(detail_object_collection, DETAIL_OBJECT_COLLECTION_DEFINITION_TAG, 1, sizeof(struct detail_object_collection_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, postprocess_detail_object_collection)
{
	{ _field_enum, "collection type", &detail_object_collection_type_enum },
	FIELD_PAD(2),
	{ _field_real, "global z offset:applied to all detail objects of in this collection so they don't float above the ground" },
	FIELD_PAD(44),
	{ _field_tag_reference, "sprite plate", &global_bitmap_reference },
	{ _field_block, "types", &detail_object_type_block },
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_detail_object_cells_block, MAXIMUM_DETAIL_OBJECT_CELLS_PER_STRUCTURE, sizeof(struct detail_object_cell_definition), NULL, NULL, NULL)
{
	{ _field_short_integer, "*" },
	{ _field_short_integer, "*" },
	{ _field_short_integer, "*" },
	{ _field_short_integer, "*" },
	{ _field_long_integer, "*" },
	{ _field_long_integer, "*" },
	{ _field_long_integer, "*" },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_detail_object_block, MAXIMUM_DETAIL_OBJECTS_PER_STRUCTURE, sizeof(struct detail_object), NULL, NULL, NULL)
{
	{ _field_char_integer, "*" },
	{ _field_char_integer, "*" },
	{ _field_char_integer, "*" },
	{ _field_char_integer, "*" },
	{ _field_short_integer, "*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_detail_object_counts_block, MAXIMUM_DETAIL_OBJECT_CELLS_PER_STRUCTURE*MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE, sizeof(struct detail_object_count), NULL, NULL, NULL)
{
	{ _field_short_integer, "*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_z_reference_vector_block, MAXIMUM_DETAIL_OBJECT_CELLS_PER_STRUCTURE, sizeof(real_vector4d), NULL, NULL, NULL)
{
	{ _field_real, "*" },
	{ _field_real, "*" },
	{ _field_real, "*" },
	{ _field_real, "*" },
	FIELD_TERMINATOR
};

/* ---------- public code */

void postprocess_detail_objects(scenario *scenario, structure_detail_object_data *detail_object_data)
{
	if (detail_object_data->detail_object_z_reference_vectors.count)
	{
		detail_object_collection_definition *collections[MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE] = { NULL };
		short layer_index;
		short cell_index;

		for (layer_index = 0; layer_index < scenario->detail_object_collection_palette.count; layer_index++)
		{
			long collection_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 32, scenario)->detail_object_collection_palette, layer_index, scenario_detail_object_collection_palette_entry)->collection.index;

			match_assert(THIS_FILE, 33, layer_index<MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE);
			collections[layer_index] = collection_index == NONE ? NULL : detail_object_collection_definition_get(collection_index);
		}

		for (cell_index = 0; cell_index < detail_object_data->cells.count; cell_index++)
		{
			detail_object_cell_definition *cell = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 39, detail_object_data)->cells, cell_index, detail_object_cell_definition);
			short cell_layer_index = 0;

			for (layer_index = 0; layer_index < scenario->detail_object_collection_palette.count; layer_index++)
			{
				if (TEST_FLAG(cell->valid_layers, layer_index) && collections[layer_index])
				{
					real_vector4d *z_reference_vector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 47, detail_object_data)->detail_object_z_reference_vectors, cell->count_index + cell_layer_index, real_vector4d);

					z_reference_vector->l = collections[layer_index]->global_z_offset / DETAIL_OBJECT_CELL_SIZE + z_reference_vector->l;
					cell_layer_index++;
				}
			}
		}
	}
}

/* ---------- private code */

static bool postprocess_detail_object_collection(long tag_index, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		detail_object_collection_definition *collection = detail_object_collection_definition_get(tag_index);

		match_assert(THIS_FILE, 68, collection);

		if (collection->map.index != NONE)
		{
			bitmap_group *bitmap_group = bitmap_group_get(collection->map.index);
			char const *error_str = NULL;
			short type_index;

			for (type_index = 0; type_index < collection->type_definitions.count; type_index++)
			{
				detail_object_type_definition *type = TAG_BLOCK_GET_ELEMENT(&collection->type_definitions, type_index, detail_object_type_definition);

				success = success && postprocess_detail_object_type(bitmap_group, type, &error_str);

				if (!success && error_str)
				{
					/* detail_object_type %s: %s */
					error(_error_silent, c_string_resource(2638).c_str(), c_string_converter(type->name).get_wide(), c_string_converter(error_str).get_wide());
				}
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2639).c_str(), c_string_converter(collection->map.name).get_wide()); /* bitmap '%s' does not exist */
			success = false;
		}

		if (!success)
		{
			error(_error_silent, c_string_resource(2640).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide()); /* error loading detail_object_collection '%s' */
		}
	}

	return success;
}

static bool postprocess_detail_object_type(bitmap_group *bitmap_group, detail_object_type_definition *type, char const **error_string)
{
	bool success = true;

	*error_string = NULL;

	if (!VALID_INDEX(type->sequence_index, bitmap_group->sequences.count))
	{
		success = false;
		*error_string = "type does not reference a valid sequence";
	}
	else
	{
		bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 129, bitmap_group)->sequences, type->sequence_index, bitmap_group_sequence);
		short sequence_index;

		type->first_frame_index = 0;

		for (sequence_index = 0; sequence_index < type->sequence_index; sequence_index++)
		{
			type->first_frame_index += TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 135, bitmap_group)->sequences, sequence_index, bitmap_group_sequence)->sprites.count;
		}

		type->frame_count = (byte)sequence->sprites.count;
	}

	return success;
}
