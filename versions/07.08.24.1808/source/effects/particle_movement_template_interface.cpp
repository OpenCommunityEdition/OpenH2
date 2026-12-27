/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/function_editor_definitions.h"
#include "effects/particle_movement_definitions.h"
#include "effects/particle_property_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_group_template_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\effects\\particle_movement_template_interface.cpp"

/* ---------- types */

/* a parameter of a type of movement, and the title of its function in the editor */
struct s_particle_movement_template_parameter
{
	long parameter_id;
	char const *name;
};

struct s_particle_movement_template_parameter_list
{
	long count;
	s_particle_movement_template_parameter const *parameters;
};

/* The movement of particles is shown as the template of its tag: the flags say which types of movement there are, and each type is a category of functions. */
class c_particle_movement_template_interface : public c_tag_template_interface
{
public:
	c_particle_movement_template_interface()
	{
		m_tag_index = NONE;
	}

	virtual void initialize(long tag_index, __int64 block_offset)
	{
		m_tag_index = tag_index;
	}

	virtual tag_reference *get_template_reference(tag_reference_definition const **out_definition);
	virtual bool fill_layout(long template_tag_index, s_tag_template_layout *out_layout);
	virtual bool get_parameter_help(long template_tag_index, long category_index, long parameter_index, e_tag_template_help_type help_type, s_tag_template_parameter_help *help);
	virtual void *get_default_parameter(long template_tag_index, long category_index, long parameter_index);
	virtual void *get_parameter(long template_tag_index, long category_index, long parameter_index, unsigned long flags);
	virtual void clear_parameter(long template_tag_index, long category_index, long parameter_index);

	virtual tag_block *get_parameter_block()
	{
		return NULL;
	}

private:
	c_particle_property *find_property(long tag_index, long category_index, long parameter_index);
	c_particle_property *add_property(long template_tag_index, long category_index, long parameter_index);
};

/* ---------- prototypes */

static c_tag_template_interface *create_particle_movement_template_interface();

/* ---------- globals */

extern flags_definition particle_physics_flags;
extern enum_definition particle_controller_type_enum;
extern c_function_default_scalar_editor particle_property_scalar_editor;

static s_particle_movement_template_parameter const g_physics_parameters[c_particle_movement_definition::k_physics_parameter_count] =
{
	{ c_particle_movement_definition::_physics_parameter_gravity, "gravity" },
	{ c_particle_movement_definition::_physics_parameter_air_friction, "air_friction" },
	{ c_particle_movement_definition::_physics_parameter_rotational_friction, "rotational_friction" }
};

static s_particle_movement_template_parameter const g_collider_parameters[c_particle_movement_definition::k_collider_parameter_count] =
{
	{ c_particle_movement_definition::_collider_parameter_friction, "friction" },
	{ c_particle_movement_definition::_collider_parameter_elasticity, "elasticity" }
};

static tag_reference_definition g_particle_movement_template_reference = { 0, PARTICLE_MOVEMENT_DEFINITION_TAG, NULL };

static s_particle_movement_template_parameter const g_flocking_parameters[c_particle_movement_definition::k_flocking_parameter_count] =
{
	{ c_particle_movement_definition::_flocking_parameter_separation_distance, "separation_distance" },
	{ c_particle_movement_definition::_flocking_parameter_separation_weight, "separation_weight" },
	{ c_particle_movement_definition::_flocking_parameter_cohesion_distance, "cohesion_distance" },
	{ c_particle_movement_definition::_flocking_parameter_cohesion_weight, "cohesion_weight" },
	{ c_particle_movement_definition::_flocking_parameter_alignment_weight, "alignment_weight" },
	{ c_particle_movement_definition::_flocking_parameter_avoidance_distance, "avoidance_distance" },
	{ c_particle_movement_definition::_flocking_parameter_minimum_velocity, "minimum_velocity" },
	{ c_particle_movement_definition::_flocking_parameter_maximum_velocity, "maximum_velocity" },
	{ c_particle_movement_definition::_flocking_parameter_maximum_acceleration, "maximum_acceleration" }
};

static s_particle_movement_template_parameter const g_wind_parameters[c_particle_movement_definition::k_wind_parameter_count] =
{
	{ c_particle_movement_definition::_wind_parameter_wind_scale, "wind scale" },
	{ c_particle_movement_definition::_wind_parameter_wind_spread, "wind gust spread" },
	{ c_particle_movement_definition::_wind_parameter_wind_angular_acceleration, "angular acceleration" }
};

static s_particle_movement_template_parameter_list g_particle_movement_parameter_lists[c_particle_movement_definition::k_type_count] =
{
	{ NUMBEROF(g_physics_parameters), g_physics_parameters },
	{ NUMBEROF(g_collider_parameters), g_collider_parameters },
	{ NUMBEROF(g_flocking_parameters), g_flocking_parameters },
	{ NUMBEROF(g_wind_parameters), g_wind_parameters }
};

/* the flags that make each type of movement exist */
static unsigned long g_particle_movement_type_flags[c_particle_movement_definition::k_type_count] =
{
	FLAG(c_particle_movement_definition::_flag_physics),
	FLAG(c_particle_movement_definition::_flag_collide_with_structure) | FLAG(c_particle_movement_definition::_flag_collide_with_media) | FLAG(c_particle_movement_definition::_flag_collide_with_scenery) | FLAG(c_particle_movement_definition::_flag_collide_with_vehicles) | FLAG(c_particle_movement_definition::_flag_collide_with_bipeds),
	FLAG(c_particle_movement_definition::_flag_flocking),
	FLAG(c_particle_movement_definition::_flag_wind)
};

extern s_tag_template_definition g_particle_movement_tag_template_definition =
{
	PARTICLE_MOVEMENT_DEFINITION_TAG,
	FLAG(_tag_template_whole_tag_bit),
	create_particle_movement_template_interface
};

/* ---------- code */

tag_reference *c_particle_movement_template_interface::get_template_reference(tag_reference_definition const **out_definition)
{
	tag_reference *result = NULL;
	c_particle_movement_definition *particle_movement = c_particle_movement_definition::get_writable(m_tag_index);

	match_assert(THIS_FILE, 145, particle_movement);

	if (out_definition)
	{
		*out_definition = &g_particle_movement_template_reference;
	}

	result = particle_movement->get_template();

	match_assert(THIS_FILE, 155, result);

	/* a tag is not its own template */
	if (result->index == m_tag_index)
	{
		result = NULL;
	}

	return result;
}

bool c_particle_movement_template_interface::fill_layout(long template_tag_index, s_tag_template_layout *out_layout)
{
	c_particle_movement_definition *particle_movement = c_particle_movement_definition::get_writable(m_tag_index);
	s_tag_template_category *category = NULL;
	s_tag_template_parameter *flags_parameter;

	out_layout->category_count = 0;

	category = &out_layout->categories[out_layout->category_count++];
	category->index = NONE;
	category->name = string_id_new("standard parameters");
	category->parameter_count = 0;

	flags_parameter = &category->parameters[category->parameter_count++];
	flags_parameter->name = string_id_new("flags");
	flags_parameter->definition = &particle_physics_flags;
	flags_parameter->type = _field_long_flags;
	flags_parameter->id = 'rfsh';
	flags_parameter->index = 0;

	for (long type = 0; type < c_particle_movement_definition::k_type_count; type++)
	{
		if (TEST_MASK(particle_movement->get_flags(), g_particle_movement_type_flags[type]))
		{
			category = &out_layout->categories[out_layout->category_count++];
			category->index = type;
			category->name = string_id_new(particle_controller_type_enum.strings[type]);
			category->parameter_count = 0;

			s_particle_movement_template_parameter_list *parameter_list = &g_particle_movement_parameter_lists[type];

			for (long parameter_index = 0; parameter_index < parameter_list->count; parameter_index++)
			{
				s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];

				parameter->name = string_id_new(parameter_list->parameters[parameter_index].name);
				parameter->definition = &particle_property_scalar_editor;
				parameter->type = _field_custom;
				parameter->id = 'fned';
				parameter->index = parameter_list->parameters[parameter_index].parameter_id;
			}
		}
	}

	return true;
}

bool c_particle_movement_template_interface::get_parameter_help(long template_tag_index, long category_index, long parameter_index, e_tag_template_help_type help_type, s_tag_template_parameter_help *help)
{
	return false;
}

c_particle_property *c_particle_movement_template_interface::find_property(long tag_index, long category_index, long parameter_index)
{
	c_particle_property *result = NULL;

	switch (category_index)
	{
	case c_particle_movement_definition::_type_physics:
	case c_particle_movement_definition::_type_collider:
	case c_particle_movement_definition::_type_flocking:
	case c_particle_movement_definition::_type_wind:
		{
			c_particle_movement_definition *particle_movement = c_particle_movement_definition::get_writable(tag_index);

			match_assert(THIS_FILE, 282, particle_movement);

			result = particle_movement->find_property(category_index, parameter_index);
		}
		break;
	}

	return result;
}

c_particle_property *c_particle_movement_template_interface::add_property(long template_tag_index, long category_index, long parameter_index)
{
	c_particle_property *result = NULL;

	switch (category_index)
	{
	case c_particle_movement_definition::_type_physics:
	case c_particle_movement_definition::_type_collider:
	case c_particle_movement_definition::_type_flocking:
	case c_particle_movement_definition::_type_wind:
		{
			c_particle_movement_definition *particle_movement = c_particle_movement_definition::get_writable(m_tag_index);

			match_assert(THIS_FILE, 306, particle_movement);

			result = particle_movement->add_property(category_index, parameter_index);
		}
		break;
	}

	return result;
}

void *c_particle_movement_template_interface::get_default_parameter(long template_tag_index, long category_index, long parameter_index)
{
	void *result = NULL;
	c_particle_movement_definition *particle_movement = c_particle_movement_definition::get_writable(template_tag_index);

	switch (category_index)
	{
	case NONE:
		match_assert(THIS_FILE, 352, particle_movement);

		result = particle_movement->get_flags_address();
		break;
	default:
		{
			c_particle_property *property;

			match_assert(THIS_FILE, 359, particle_movement);

			property = particle_movement->find_template_property(category_index, parameter_index);
			if (property)
			{
				result = &property->get_function();
			}
		}
		break;
	}

	return result;
}

void *c_particle_movement_template_interface::get_parameter(long template_tag_index, long category_index, long parameter_index, unsigned long flags)
{
	void *result = NULL;
	c_particle_movement_definition *particle_movement = c_particle_movement_definition::get_writable(m_tag_index);

	switch (category_index)
	{
	case NONE:
		match_assert(THIS_FILE, 385, particle_movement);

		result = particle_movement->get_flags_address();
		break;
	case c_particle_movement_definition::_type_physics:
	case c_particle_movement_definition::_type_collider:
	case c_particle_movement_definition::_type_flocking:
	case c_particle_movement_definition::_type_wind:
		{
			c_particle_property *property;

			match_assert(THIS_FILE, 394, particle_movement);

			property = particle_movement->find_property(category_index, parameter_index);
			if (property)
			{
				result = &property->get_function();
			}
			else if (TEST_BIT(flags, _tag_template_get_parameter_create_bit))
			{
				property = add_property(template_tag_index, category_index, parameter_index);
				if (property)
				{
					result = &property->get_function();
				}
			}
		}
		break;
	}

	return result;
}

void c_particle_movement_template_interface::clear_parameter(long template_tag_index, long category_index, long parameter_index)
{
	c_particle_movement_definition *particle_movement = c_particle_movement_definition::get_writable(m_tag_index);

	switch (category_index)
	{
	case NONE:
		match_assert(THIS_FILE, 426, particle_movement);

		particle_movement->set_flags(0);
		break;
	case c_particle_movement_definition::_type_physics:
	case c_particle_movement_definition::_type_collider:
	case c_particle_movement_definition::_type_flocking:
	case c_particle_movement_definition::_type_wind:
		match_assert(THIS_FILE, 435, particle_movement);

		particle_movement->delete_property(category_index, parameter_index);
		break;
	}
}

static c_tag_template_interface *create_particle_movement_template_interface()
{
	return new c_particle_movement_template_interface;
}
