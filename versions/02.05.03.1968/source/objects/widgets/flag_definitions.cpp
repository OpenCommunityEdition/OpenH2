/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/widgets/flag_definitions.h"
#include "physics/point_physics.h"
#include "shaders/old_shader_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

TAG_BLOCK(flag_attachment_point_block, MAXIMUM_NUMBER_OF_ATTACHMENT_POINTS, sizeof(flag_attachment_point), NULL, NULL, NULL)
{
	{ _field_short_integer, "height_to_next_attachment:vertices#flag vertices between this attachment point and the next" },
	FIELD_PAD(2),
	FIELD_PAD(16),
	{ _field_string, "marker name^" },
	FIELD_TERMINATOR
};

TAG_FLAGS(flag_flags, 0)
{
	"none"
};

static TAG_REFERENCE_DEFINITION(flag_bitmap_reference, BITMAP_GROUP_TAG);

TAG_ENUM(flag_trailing_edge_shape_enum, NUMBER_OF_TRAILING_EDGE_SHAPES)
{
	"flat",
	"concave triangular",
	"convex triangular",
	"trapezoid, short top",
	"trapezoid, short bottom"
};

TAG_ENUM(flag_attached_edge_shape_enum, NUMBER_OF_ATTACHED_EDGE_SHAPES)
{
	"flat",
	"concave triangular"
};

TAG_GROUP(flag, FLAG_DEFINITION_TAG, 1, sizeof(flag_definition), 0, NONE, NULL)
{
	{ _field_long_flags, "flags", &flag_flags },
	{ _field_enum, "trailing edge shape", &flag_trailing_edge_shape_enum },
	{ _field_short_integer, "trailing edge shape offset:vertices#zero places the shape exactly on the trailing edge, positive numbers push it off the edge" },
	{ _field_enum, "attached edge shape", &flag_attached_edge_shape_enum },
	FIELD_PAD(2),
	{ _field_short_integer, "width:vertices#flag size from attached to trailing edge" },
	{ _field_short_integer, "height:vertices#flag size along the direction of attachment (should be odd)" },
	{ _field_real, "cell width:world units#width of the cell between each pair of vertices" },
	{ _field_real, "cell height:world units#height of the cell between each pair of vertices" },
	{ _field_tag_reference, "red flag shader^", &global_shader_reference_old },
	{ _field_tag_reference, "physics", &global_point_physics_reference },
	{ _field_real, "wind noise:world units per second^2" },
	FIELD_PAD(8),
	{ _field_tag_reference, "blue flag shader^", &global_shader_reference_old },
	{ _field_block, "attachment points#attachment points determine where the flag is attached", &flag_attachment_point_block },
	FIELD_TERMINATOR
};
