/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "objects/widgets/antenna_definitions.h"
#include "physics/point_physics.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static bool antenna_postprocess(long tag_index, antenna_definition *definition, bool for_runtime);
static bool antenna_vertex_postprocess(long tag_index, antenna_vertex *vertex, bool for_runtime);

/* ---------- globals */

static TAG_REFERENCE_DEFINITION(antenna_bitmaps_reference, BITMAP_GROUP_TAG);
extern tag_reference_definition global_point_physics_reference;

TAG_BLOCK(antenna_vertex_block, MAXIMUM_NUMBER_OF_ANTENNA_VERTICES, sizeof(struct antenna_vertex), antenna_vertex_postprocess, NULL, NULL)
{
	{ _field_real_fraction, "spring strength coefficient#strength of the spring (larger values make the spring stronger)" },
	FIELD_PAD(24),
	{ _field_real_euler_angles2d, "angles#direction toward next vertex" },
	{ _field_real, "length:world units#distance between this vertex and the next" },
	{ _field_short_integer, "sequence index#bitmap group sequence index for this vertex's texture" },
	FIELD_PAD(2),
	{ _field_real_argb_color, "color#color at this vertex" },
	{ _field_real_argb_color, "LOD color#color at this vertex for the low-LOD line primitives" },
	FIELD_PAD(40),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

TAG_GROUP_FULL(antenna, ANTENNA_DEFINITION_TAG, 1, sizeof(struct antenna_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, antenna_postprocess, NULL, NULL, NULL)
{
	{ _field_old_string_id, "attachment marker name#the marker name where the antenna should be attached" },
	{ _field_tag_reference, "bitmaps", &antenna_bitmaps_reference },
	{ _field_tag_reference, "physics", &global_point_physics_reference },
	FIELD_PAD(80),
	{ _field_real_fraction, "spring strength coefficient#strength of the spring (larger values make the spring stronger)" },
	{ _field_real, "falloff pixels" },
	{ _field_real, "cutoff pixels" },
	FIELD_PAD(40),
	{ _field_block, "vertices", &antenna_vertex_block },
	FIELD_TERMINATOR
};

/* ---------- code */

static bool antenna_postprocess(long tag_index, antenna_definition *definition, bool for_runtime)
{
	short vertex_index;

	definition->runtime_total_length = 0.0f;

	for (vertex_index = 0; vertex_index < definition->vertices.count; vertex_index++)
	{
		antenna_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&definition->vertices, vertex_index, antenna_vertex);

		definition->runtime_total_length += vertex->length_to_next;
	}

	return true;
}

static bool antenna_vertex_postprocess(long tag_index, antenna_vertex *vertex, bool for_runtime)
{
	real sine_pitch = sine(vertex->angle_to_next.pitch);

	vertex->vector_to_next.i = cosine(vertex->angle_to_next.yaw) * vertex->length_to_next * sine_pitch;
	vertex->vector_to_next.j = sine(vertex->angle_to_next.yaw) * vertex->length_to_next * sine_pitch;
	vertex->vector_to_next.k = cosine(vertex->angle_to_next.pitch) * vertex->length_to_next;

	return true;
}
