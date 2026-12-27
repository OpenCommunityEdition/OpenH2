/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#include "objects/widgets/liquid_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_cores_per_liquid_arc = 4,
	k_maximum_arcs_per_liquid_definition = k_maximum_arcs_per_liquid
};

/* ---------- prototypes */

static void liquid_core_construct(void *element);
static void liquid_arc_construct(void *element);
static void liquid_definition_construct(void *element);

/* ---------- globals */

extern tag_reference_definition global_material_effects_reference;
extern tag_struct_definition scalar_function_struct;
extern tag_struct_definition color_function_struct;

/* ---------- tag definitions */

extern tag_reference_definition global_bitmap_reference;

TAG_FLAGS(liquid_arc_flags, 4)
{
	"basis marker-relative",
	"spread by external input",
	"collide with stuff",
	"no perspective midpoints"
};

TAG_ENUM(liquid_type_enum, 3)
{
	"standard",
	"weapon to projectile",
	"projectile from weapon"
};

TAG_ENUM(liquid_arc_sprite_count_enum, 7)
{
	"4 sprites",
	"8 sprites",
	"16 sprites",
	"32 sprites",
	"64 sprites",
	"128 sprites",
	"256 sprites"
};

TAG_BLOCK_CONSTRUCTED(static, liquid_core_block, "core", k_maximum_cores_per_liquid_arc, sizeof(s_liquid_core), NULL, NULL, liquid_core_construct, NULL)
{
	FIELD_PAD(12),
	{ _field_short_integer, "bitmap index" },
	FIELD_PAD(2),
	FIELD_EXPLANATION("THICKNESS", "In world units."),
	{ _field_struct, "thickness", &scalar_function_struct },
	FIELD_EXPLANATION("COLOR", ""),
	{ _field_struct, "color", &color_function_struct },
	FIELD_EXPLANATION("BRIGHTNESS/TIME", "Periodic function based on time."),
	{ _field_struct, "brightness-time", &scalar_function_struct },
	FIELD_EXPLANATION("BRIGHTNESS/FACING", "Brightness when facing perpendicular versus parallel."),
	{ _field_struct, "brightness-facing", &scalar_function_struct },
	FIELD_EXPLANATION("ALONG-AXIS SCALE", "Scale along-axis. Default should be 1."),
	{ _field_struct, "along-axis scale", &scalar_function_struct },
	FIELD_TERMINATOR
};

TAG_FLAGS(liquid_arc_octave_flags, 9)
{
	"octave 1",
	"octave 2",
	"octave 3",
	"octave 4",
	"octave 5",
	"octave 6",
	"octave 7",
	"octave 8",
	"octave 9"
};

TAG_BLOCK_CONSTRUCTED(static, liquid_arc_block, "arc", k_maximum_arcs_per_liquid_definition, sizeof(s_liquid_arc), NULL, NULL, liquid_arc_construct, NULL)
{
	FIELD_EXPLANATION("LIQUID ARC", "Note that if the type is not STANDARD, then the 'collide_with_stuff' and material effects will not have any effect. In addition, the 'natural_length' will not have an effect except as a means to compute the collision fraction."),
	{ _field_word_flags, "flags", &liquid_arc_flags },
	{ _field_enum, "sprite count", &liquid_arc_sprite_count_enum },
	{ _field_real, "natural length:world units" },
	{ _field_short_integer, "instances" },
	FIELD_PAD(2),
	{ _field_angle, "instance spread angle:degrees" },
	{ _field_real, "instance rotation period:seconds" },
	FIELD_PAD(8),
	{ _field_tag_reference, "material effects", &global_material_effects_reference },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	FIELD_PAD(8),
	FIELD_EXPLANATION("HORIZONTAL RANGE", "In world units, how far the noise extends horizontally. By default the horizontal range is along the world XY plane."),
	{ _field_struct, "horizontal range", &scalar_function_struct },
	FIELD_EXPLANATION("VERTICAL RANGE", "In world units, how far the noise extends vertically. By default the vertical range is along the world Z axis (up)."),
	{ _field_struct, "vertical range", &scalar_function_struct },
	{ _field_real_fraction, "vertical negative scale:[0,1]" },
	FIELD_EXPLANATION("ROUGHNESS", "Roughness controls how the different 'octaves' of noise get scaled. Usually it is in the range [0,1] but it can be slightly higher or lower and still make sense (zero is actually a pretty decent value). The mathematical equation used is 2^(-k*(1-r)) where 'k' is the octave index starting at 0 and 'r' is the roughness value."),
	{ _field_struct, "roughness", &scalar_function_struct },
	FIELD_PAD(64),
	FIELD_EXPLANATION("NOISE FREQUENCIES", 
		"4 sprites is 3 octaves\n"
		"8 sprites is 4 octaves\n"
		"16 sprites is 5 octaves\n"
		"32 sprites is 6 octaves\n"
		"64 sprites is 7 octaves\n"
		"128 sprites is 8 octaves\n"
		"256 sprites is 9 octaves, etc."),
	{ _field_real, "octave 1 frequency:cycles/second" },
	{ _field_real, "octave 2 frequency:cycles/second" },
	{ _field_real, "octave 3 frequency:cycles/second" },
	{ _field_real, "octave 4 frequency:cycles/second" },
	{ _field_real, "octave 5 frequency:cycles/second" },
	{ _field_real, "octave 6 frequency:cycles/second" },
	{ _field_real, "octave 7 frequency:cycles/second" },
	{ _field_real, "octave 8 frequency:cycles/second" },
	{ _field_real, "octave 9 frequency:cycles/second" },
	FIELD_PAD(28),
	{ _field_word_flags, "octave flags", &liquid_arc_octave_flags },
	FIELD_PAD(2),
	{ _field_block, "cores", &liquid_core_block },
	FIELD_EXPLANATION("RANGE-COLLISION SCALE", "Scales range (amplitude) by collision fraction. The input to the function will be 1 if there is no collision, and 0 if the collision occurs at the origin."),
	{ _field_struct, "range-scale", &scalar_function_struct },
	FIELD_EXPLANATION("BRIGHTNESS-COLLISION SCALE", "Scales brightness by collision fraction."),
	{ _field_struct, "brightness-scale", &scalar_function_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK_CONSTRUCTED(static, liquid_block, "liquid", 1, sizeof(s_liquid_definition), NULL, NULL, liquid_definition_construct, NULL)
{
	FIELD_EXPLANATION("LIQUID", ""),
	FIELD_PAD(2),
	{ _field_enum, "type", &liquid_type_enum },
	{ _field_string_id, "attachment marker name" },
	FIELD_PAD(56),
	{ _field_real, "falloff distance from camera:world units" },
	{ _field_real, "cutoff distance from camera:world units" },
	FIELD_PAD(32),
	{ _field_block, "arcs", &liquid_arc_block },
	FIELD_TERMINATOR
};

TAG_GROUP_WITH_BLOCK(liquid, LIQUID_DEFINITION_TAG, 1, FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, liquid_block);

/* ---------- code */

static void liquid_core_construct(void *element)
{
	s_liquid_core *core = (s_liquid_core *)element;

	core->thickness.set_ranged(false);
	core->thickness.set_function_type(c_function_definition::_function_type_constant);
	core->thickness.set_clamp_range_min(0.0f);
	core->thickness.set_clamp_range_max(0.1f);
	core->thickness.set_constant(0, 1.0f);
	core->thickness.set_constant(1, 1.0f);

	core->color.set_ranged(false);
	core->color.set_function_type(c_function_definition::_function_type_constant);
	core->color.set_color_graph_type(c_function_definition::_function_color_graph_type_two_color);
	core->color.set_color(0, 0x00FFFFFF);
	core->color.set_color(1, 0x00FF0000);

	core->brightness_time.set_ranged(false);
	core->brightness_time.set_function_type(c_function_definition::_function_type_constant);
	core->brightness_time.set_clamp_range_min(1.0f);
	core->brightness_time.set_clamp_range_max(1.0f);
	core->brightness_time.set_constant(0, 1.0f);
	core->brightness_time.set_constant(1, 1.0f);

	core->brightness_facing.set_ranged(false);
	core->brightness_facing.set_function_type(c_function_definition::_function_type_constant);
	core->brightness_facing.set_clamp_range_min(1.0f);
	core->brightness_facing.set_clamp_range_max(1.0f);
	core->brightness_facing.set_constant(0, 1.0f);
	core->brightness_facing.set_constant(1, 1.0f);

	core->along_axis_scale.set_ranged(false);
	core->along_axis_scale.set_function_type(c_function_definition::_function_type_constant);
	core->along_axis_scale.set_clamp_range_min(1.0f);
	core->along_axis_scale.set_clamp_range_max(1.0f);
	core->along_axis_scale.set_constant(0, 1.0f);
	core->along_axis_scale.set_constant(1, 1.0f);
}

static void liquid_arc_construct(void *element)
{
	s_liquid_arc *arc = (s_liquid_arc *)element;

	arc->sprite_count = 3;
	arc->natural_length = 1.0f;
	arc->instance_count = 1;

	arc->horizontal_range.set_ranged(false);
	arc->horizontal_range.set_function_type(c_function_definition::_function_type_constant);
	arc->horizontal_range.set_clamp_range_min(0.0f);
	arc->horizontal_range.set_clamp_range_max(0.0f);
	arc->horizontal_range.set_constant(0, 0.0f);
	arc->horizontal_range.set_constant(1, 0.0f);

	arc->vertical_range.set_ranged(false);
	arc->vertical_range.set_function_type(c_function_definition::_function_type_constant);
	arc->vertical_range.set_clamp_range_min(0.0f);
	arc->vertical_range.set_clamp_range_max(0.0f);
	arc->vertical_range.set_constant(0, 0.0f);
	arc->vertical_range.set_constant(1, 0.0f);

	arc->roughness.set_ranged(false);
	arc->roughness.set_function_type(c_function_definition::_function_type_constant);
	arc->roughness.set_clamp_range_min(0.0f);
	arc->roughness.set_clamp_range_max(0.0f);
	arc->roughness.set_constant(0, 0.0f);
	arc->roughness.set_constant(1, 0.0f);

	arc->range_collision_scale.set_ranged(false);
	arc->range_collision_scale.set_function_type(c_function_definition::_function_type_constant);
	arc->range_collision_scale.set_clamp_range_min(1.0f);
	arc->range_collision_scale.set_clamp_range_max(1.0f);
	arc->range_collision_scale.set_constant(0, 1.0f);
	arc->range_collision_scale.set_constant(1, 1.0f);

	arc->brightness_collision_scale.set_ranged(false);
	arc->brightness_collision_scale.set_function_type(c_function_definition::_function_type_constant);
	arc->brightness_collision_scale.set_clamp_range_min(1.0f);
	arc->brightness_collision_scale.set_clamp_range_max(1.0f);
	arc->brightness_collision_scale.set_constant(0, 1.0f);
	arc->brightness_collision_scale.set_constant(1, 1.0f);

	arc->octave_flags = MASK(k_maximum_octaves_per_liquid_arc);
}

static void liquid_definition_construct(void *element)
{
	s_liquid_definition *definition = (s_liquid_definition *)element;

	definition->falloff_distance = 90.0f;
	definition->cutoff_distance = 100.0f;
}
