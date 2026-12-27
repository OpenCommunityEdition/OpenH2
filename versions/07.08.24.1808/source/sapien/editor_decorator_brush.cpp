/* ---------- headers */

#include "stdafx.h"
#include "sapien/decorator_brush_options.h"

#include "math/color_math.h"
#include "decorators/decorator_brushes.h"
#include "decorators/decorators.h"
#include "guerilla/structured_resource.h"
#include "sapien/editor_can_edit.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_persist.h"
#include "sapien/editor_save.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_resource_definitions.h"

/* ---------- constants */

/* tag_field::id of the options: the button they belong to, and the kinds of brushes that use them */
enum
{
	_decorator_paint_option_left_button_bit = 0,
	_decorator_paint_option_right_button_bit,
	_decorator_paint_option_unused_bit,
	_decorator_paint_option_airbrush_bit,
	_decorator_paint_option_density_bit,
	_decorator_paint_option_precision_bit,
	_decorator_paint_option_scale_bit,
	_decorator_paint_option_scale_delta_bit,
	_decorator_paint_option_rotate_bit,
	_decorator_paint_option_erase_bit,

	NUMBER_OF_DECORATOR_PAINT_OPTION_BITS,

	k_decorator_paint_option_radius_flags =
		FLAG(_decorator_paint_option_airbrush_bit) |
		FLAG(_decorator_paint_option_density_bit) |
		FLAG(_decorator_paint_option_scale_bit) |
		FLAG(_decorator_paint_option_scale_delta_bit) |
		FLAG(_decorator_paint_option_rotate_bit) |
		FLAG(_decorator_paint_option_erase_bit)
};

/* ---------- prototypes */

static long decorator_brush_type_get_option_bit(long brush_type);
static void decorator_brush_apply_options(real_point3d const *point, real_vector3d const *normal, s_decorator_brush_options const *brush);

inline structured_resource_node &operator<<(structured_resource_node &node, s_decorator_brush_options const &brush);
inline structured_resource_node_reader const &operator>>(structured_resource_node_reader const &node, s_decorator_brush_options &brush);

/* ---------- types */

class c_decorator_brush_options_proxy :
	public editor_scenario_data
{
public:
	c_decorator_brush_options_proxy()
	{
		editor_register_scenario_data(this, _persist_data_type_configuration);
	}

	~c_decorator_brush_options_proxy()
	{
		editor_deregister_scenario_data(this, _persist_data_type_configuration);
	}

	virtual wchar_t const *get_id()
	{
		return L"decorator_brush_options";
	}

	virtual void archive(structured_resource_node &node)
	{
		node[L"left_button_brush"] << g_decorator_paint_options.left_button_brush;
		node[L"right_button_brush"] << g_decorator_paint_options.right_button_brush;
	}

	virtual void extract(structured_resource_node const &node)
	{
		try
		{
			node[L"left_button_brush"] >> g_decorator_paint_options.left_button_brush;
		}
		catch (...)
		{
		}

		try
		{
			node[L"right_button_brush"] >> g_decorator_paint_options.right_button_brush;
		}
		catch (...)
		{
		}
	}
};

/* ---------- globals */

extern tag_block_definition decorator_placement_definition_block;

TAG_FLAGS(decorator_paint_decal_flags, 1)
{
	"don't align to surface normal"
};

TAG_ENUM(decorator_brush_type_enum, NUMBER_OF_DECORATOR_BRUSH_TYPES)
{
	"airbrush add",
	"airbrush erase",
	"density",
	"density replace",
	"precision place",
	"precision delete",
	"scale",
	"scale additive",
	"scale subtractive",
	"rotate random",
	"rotate clockwise",
	"rotate counter clockwise",
	"eraser"
};

tag_field const g_decorator_paint_options_fields[] =
{
	{ _field_explanation, "NOTE", "You need to check out the scenario before you can paint decorators", 'mono' },
	{ _field_explanation, "NOTE", "You need to check out the scenario_decorator_resource before you can paint decorators", 'splt' },
	FIELD_CUSTOM('dset'),
	FIELD_PAD(4 * sizeof(long)),
	{ _field_long_flags, "decal flags", &decorator_paint_decal_flags, 'crap' },

	FIELD_EXPLANATION("LEFT BUTTON BRUSH OPTIONS", ""),
	{ _field_long_enum, "left button brush", &decorator_brush_type_enum, 'enum' },
	{ _field_real, "inner radius", NULL, FLAG(_decorator_paint_option_left_button_bit) },
	{ _field_real, "outer radius", NULL, FLAG(_decorator_paint_option_left_button_bit) | k_decorator_paint_option_radius_flags },
	{ _field_real, "\0paint rate (per second)", NULL, FLAG(_decorator_paint_option_left_button_bit) | FLAG(_decorator_paint_option_airbrush_bit) },
	{ _field_real, "density", NULL, FLAG(_decorator_paint_option_left_button_bit) | FLAG(_decorator_paint_option_density_bit) },
	{ _field_real_bounds, "scale bounds", NULL, FLAG(_decorator_paint_option_left_button_bit) | FLAG(_decorator_paint_option_scale_bit) },
	{ _field_real, "noise", NULL, FLAG(_decorator_paint_option_left_button_bit) | FLAG(_decorator_paint_option_scale_bit) },
	{ _field_real_bounds, "scale bounds", NULL, FLAG(_decorator_paint_option_left_button_bit) | FLAG(_decorator_paint_option_scale_delta_bit) },

	FIELD_EXPLANATION("RIGHT BUTTON BRUSH OPTIONS", ""),
	{ _field_long_enum, "right button brush", &decorator_brush_type_enum, 'enum' },
	{ _field_real, "inner radius", NULL, FLAG(_decorator_paint_option_right_button_bit) },
	{ _field_real, "outer radius", NULL, FLAG(_decorator_paint_option_right_button_bit) | k_decorator_paint_option_radius_flags },
	{ _field_real, "\0paint rate (per second)", NULL, FLAG(_decorator_paint_option_right_button_bit) | FLAG(_decorator_paint_option_airbrush_bit) },
	{ _field_real, "density", NULL, FLAG(_decorator_paint_option_right_button_bit) | FLAG(_decorator_paint_option_density_bit) },
	{ _field_real_bounds, "scale bounds", NULL, FLAG(_decorator_paint_option_right_button_bit) | FLAG(_decorator_paint_option_scale_bit) },
	{ _field_real, "noise", NULL, FLAG(_decorator_paint_option_right_button_bit) | FLAG(_decorator_paint_option_scale_bit) },
	{ _field_real_bounds, "scale bounds", NULL, FLAG(_decorator_paint_option_right_button_bit) | FLAG(_decorator_paint_option_scale_delta_bit) },

	FIELD_TERMINATOR
};

s_decorator_paint_options g_decorator_paint_options;

/* ---------- code */

static long decorator_brush_type_get_option_bit(long brush_type)
{
	long bit = _decorator_paint_option_airbrush_bit;

	switch (brush_type)
	{
		case _decorator_brush_airbrush_add:
		case _decorator_brush_airbrush_erase:
			bit = _decorator_paint_option_airbrush_bit;
			break;
		case _decorator_brush_density:
		case _decorator_brush_density_replace:
			bit = _decorator_paint_option_density_bit;
			break;
		case _decorator_brush_precision_place:
		case _decorator_brush_precision_delete:
			bit = _decorator_paint_option_precision_bit;
			break;
		case _decorator_brush_scale:
			bit = _decorator_paint_option_scale_bit;
			break;
		case _decorator_brush_scale_additive:
		case _decorator_brush_scale_subtractive:
			bit = _decorator_paint_option_scale_delta_bit;
			break;
		case _decorator_brush_rotate_random:
		case _decorator_brush_rotate_clockwise:
		case _decorator_brush_rotate_counter_clockwise:
			bit = _decorator_paint_option_rotate_bit;
			break;
		case _decorator_brush_eraser:
			bit = _decorator_paint_option_erase_bit;
			break;
	}

	return bit;
}

bool decorator_placements_can_be_edited(void)
{
	return editor_can_edit_block(global_scenario_index, global_editor_facade->get_root_block_interface()->resolve_block_reference(&decorator_placement_definition_block));
}

bool decorator_paint_option_can_be_displayed(tag_field const *field)
{
	bool can_be_displayed = false;
	bool decorator_split_out;

	scenario_block_writeable(global_scenario_index, &decorator_placement_definition_block, &decorator_split_out);

	if (decorator_placements_can_be_edited())
	{
		if (!(NUMBER_OF_DECORATOR_PAINT_OPTION_BITS > 0 && (field->id >> (NUMBER_OF_DECORATOR_PAINT_OPTION_BITS - 1)) >> 1))
		{
			if (TEST_FLAG(field->id, _decorator_paint_option_left_button_bit))
			{
				can_be_displayed = TEST_FLAG(field->id, decorator_brush_type_get_option_bit(g_decorator_paint_options.left_button_brush.brush_type));
			}
			else if (TEST_FLAG(field->id, _decorator_paint_option_right_button_bit))
			{
				can_be_displayed = TEST_FLAG(field->id, decorator_brush_type_get_option_bit(g_decorator_paint_options.right_button_brush.brush_type));
			}
			else
			{
				can_be_displayed = true;
			}
		}
		else if (field->id != 'mono' && field->id != 'splt' && field->id != 'crap')
		{
			can_be_displayed = true;
		}
	}
	else if (field->id == 'mono' && !decorator_split_out)
	{
		can_be_displayed = true;
	}
	else if (field->id == 'splt' && decorator_split_out)
	{
		can_be_displayed = true;
	}

	return can_be_displayed;
}

static void decorator_brush_apply_options(real_point3d const *point, real_vector3d const *normal, s_decorator_brush_options const *brush)
{
	switch (brush->brush_type)
	{
		case _decorator_brush_airbrush_add:
			decorator_brush_airbrush(point, normal, brush->inner_radius, brush->outer_radius);
			break;
		case _decorator_brush_airbrush_erase:
			decorator_brush_airbrush_erase(point, normal, brush->inner_radius, brush->outer_radius);
			break;
		case _decorator_brush_density:
			decorator_brush_density(point, normal, brush->outer_radius, brush->desired_density);
			break;
		case _decorator_brush_density_replace:
			decorator_brush_change_permutation(point, normal, brush->outer_radius);
			break;
		case _decorator_brush_precision_place:
			decorator_brush_add_single(point, normal);
			break;
		case _decorator_brush_precision_delete:
			decorator_brush_delete_single(point, normal);
			break;
		case _decorator_brush_scale:
			decorator_brush_set_scale(point, normal, brush->inner_radius, brush->outer_radius, brush->scale.min, brush->scale.max, brush->noise);
			break;
		case _decorator_brush_scale_additive:
			decorator_brush_enlarge(point, normal, brush->inner_radius, brush->outer_radius, brush->scale_delta.min, brush->scale_delta.max, 0.0f);
			break;
		case _decorator_brush_scale_subtractive:
			decorator_brush_shrink(point, normal, brush->inner_radius, brush->outer_radius, brush->scale_delta.min, brush->scale_delta.max, 0.0f);
			break;
		case _decorator_brush_rotate_random:
			decorator_brush_rotate_randomly(point, normal, brush->outer_radius);
			break;
		case _decorator_brush_rotate_clockwise:
			decorator_brush_rotate_left(point, normal, brush->outer_radius);
			break;
		case _decorator_brush_rotate_counter_clockwise:
			decorator_brush_rotate_right(point, normal, brush->outer_radius);
			break;
		case _decorator_brush_eraser:
			decorator_brush_erase_all(point, normal, brush->outer_radius);
			break;
	}

	editor_set_modified(global_scenario_index, true);
}

real decorator_brush_get_radius(s_decorator_brush_options const *brush)
{
	real radius = 0.0f;

	switch (brush->brush_type)
	{
		case _decorator_brush_airbrush_add:
		case _decorator_brush_airbrush_erase:
		case _decorator_brush_density:
		case _decorator_brush_density_replace:
		case _decorator_brush_scale:
		case _decorator_brush_scale_additive:
		case _decorator_brush_scale_subtractive:
		case _decorator_brush_rotate_random:
		case _decorator_brush_rotate_clockwise:
		case _decorator_brush_rotate_counter_clockwise:
		case _decorator_brush_eraser:
			radius = brush->outer_radius;
			break;
		case _decorator_brush_precision_delete:
			radius = k_decorator_brush_delete_single_radius;
			break;
	}

	return radius;
}

bool decorator_brush_affects_all_decorators(s_decorator_brush_options const *brush)
{
	bool result = false;

	switch (brush->brush_type)
	{
		case _decorator_brush_airbrush_erase:
		case _decorator_brush_precision_delete:
		case _decorator_brush_scale:
		case _decorator_brush_scale_additive:
		case _decorator_brush_scale_subtractive:
		case _decorator_brush_rotate_random:
		case _decorator_brush_rotate_clockwise:
		case _decorator_brush_rotate_counter_clockwise:
		case _decorator_brush_eraser:
			result = true;
			break;
	}

	return result;
}

void decorator_brush_apply(real_point3d const *point, real_vector3d const *normal, bool left_button, bool right_button)
{
	if (left_button)
	{
		decorator_brush_apply_options(point, normal, &g_decorator_paint_options.left_button_brush);
	}

	if (right_button)
	{
		decorator_brush_apply_options(point, normal, &g_decorator_paint_options.right_button_brush);
	}
}

inline structured_resource_node &operator<<(structured_resource_node &node, s_decorator_brush_options const &brush)
{
	node[L"brush_type"] << brush.brush_type;
	node[L"common_options"][L"inner_radius"] << brush.inner_radius;
	node[L"common_options"][L"outer_radius"] << brush.outer_radius;
	node[L"airbrush_options"][L"painting_rate"] << brush.painting_rate;
	node[L"density_options"][L"desired_density"] << brush.desired_density;
	node[L"scale_options"][L"scale_inner"] << brush.scale.min;
	node[L"scale_options"][L"scale_outer"] << brush.scale.max;
	node[L"scale_options"][L"noise"] << brush.noise;
	node[L"scale_delta_options"][L"scale_inner"] << brush.scale_delta.min;
	node[L"scale_delta_options"][L"scale_outer"] << brush.scale_delta.max;

	return node;
}

void editor_decorator_brush_initialize(void)
{
	static c_decorator_brush_options_proxy proxy;
}

inline structured_resource_node_reader const &operator>>(structured_resource_node_reader const &node, s_decorator_brush_options &brush)
{
	node[L"brush_type"] >> brush.brush_type;
	node[L"common_options"][L"inner_radius"] >> brush.inner_radius;
	node[L"common_options"][L"outer_radius"] >> brush.outer_radius;
	node[L"airbrush_options"][L"painting_rate"] >> brush.painting_rate;
	node[L"density_options"][L"desired_density"] >> brush.desired_density;
	node[L"scale_options"][L"scale_inner"] >> brush.scale.min;
	node[L"scale_options"][L"scale_outer"] >> brush.scale.max;
	node[L"scale_options"][L"noise"] >> brush.noise;
	node[L"scale_delta_options"][L"scale_inner"] >> brush.scale_delta.min;
	node[L"scale_delta_options"][L"scale_outer"] >> brush.scale_delta.max;

	return node;
}
