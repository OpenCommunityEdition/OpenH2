/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/function_editor_definitions.h"
#include "effects/particle_movement_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_template_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

/* The names of the types, functions and variables that only this file has are inferred. */
struct s_particle_controller_parameter_name
{
	long parameter_id;
	char const *name;
};

struct s_particle_controller_template
{
	long parameter_count;
	s_particle_controller_parameter_name const *parameters;
};

class c_particle_movement_template_interface : public c_tag_template_interface
{
public:
	c_particle_movement_template_interface()
	{
		m_tag_index = NONE;
	}

	virtual tag_reference *get_template_reference(tag_reference_definition const **out_definition);
	virtual bool fill_layout(long template_tag_index, s_tag_template_layout *layout);
	virtual bool get_parameter_help(long template_tag_index, long category_index, long parameter_index, e_tag_template_help_type help_type, s_tag_template_parameter_help *help);
	virtual void *get_default_parameter(long template_tag_index, long category_index, long parameter_index);
	virtual void *get_parameter(long template_tag_index, long category_index, long parameter_index, unsigned long flags);
	virtual void clear_parameter(long template_tag_index, long category_index, long parameter_index);

private:
	c_particle_property *add_parameter(long template_tag_index, long category_index, long parameter_index);
};

/* ---------- prototypes */

static c_tag_template_interface *create_particle_movement_template_interface();

/* ---------- globals */

extern c_function_default_scalar_editor particle_property_scalar_editor;
extern flags_definition particle_physics_flags;
extern enum_definition particle_controller_type_enum;

extern s_tag_template_definition g_particle_physics_tag_template_definition =
{
	PARTICLE_MOVEMENT_DEFINITION_TAG,
	FLAG(_tag_template_whole_tag_bit),
	create_particle_movement_template_interface
};

static s_particle_controller_parameter_name const particle_physics_parameters[c_particle_movement_definition::k_physics_parameter_count] =
{
	{ c_particle_movement_definition::_physics_parameter_gravity, "gravity" },
	{ c_particle_movement_definition::_physics_parameter_air_friction, "air_friction" },
	{ c_particle_movement_definition::_physics_parameter_rotational_friction, "rotational_friction" }
};

static s_particle_controller_parameter_name const particle_collider_parameters[c_particle_movement_definition::k_collider_parameter_count] =
{
	{ c_particle_movement_definition::_collider_parameter_friction, "friction" },
	{ c_particle_movement_definition::_collider_parameter_elasticity, "elasticity" }
};

static s_particle_controller_parameter_name const particle_flocking_parameters[c_particle_movement_definition::k_flocking_parameter_count] =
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

static s_particle_controller_parameter_name const particle_wind_parameters[c_particle_movement_definition::k_wind_parameter_count] =
{
	{ c_particle_movement_definition::_wind_parameter_wind_scale, "wind scale" },
	{ c_particle_movement_definition::_wind_parameter_wind_spread, "wind gust spread" },
	{ c_particle_movement_definition::_wind_parameter_wind_angular_acceleration, "angular acceleration" }
};

static s_particle_controller_template const particle_controller_templates[c_particle_movement_definition::k_type_count] =
{
	{ NUMBEROF(particle_physics_parameters), particle_physics_parameters },
	{ NUMBEROF(particle_collider_parameters), particle_collider_parameters },
	{ NUMBEROF(particle_flocking_parameters), particle_flocking_parameters },
	{ NUMBEROF(particle_wind_parameters), particle_wind_parameters }
};

static TAG_REFERENCE_DEFINITION(particle_movement_template_reference, PARTICLE_MOVEMENT_DEFINITION_TAG);

/* the flags of the definition that need a controller */
static unsigned long const particle_controller_flags[c_particle_movement_definition::k_type_count] =
{
	FLAG(c_particle_movement_definition::_flag_physics),
	FLAG(c_particle_movement_definition::_flag_collide_with_structure) |
		FLAG(c_particle_movement_definition::_flag_collide_with_media) |
		FLAG(c_particle_movement_definition::_flag_collide_with_scenery) |
		FLAG(c_particle_movement_definition::_flag_collide_with_vehicles) |
		FLAG(c_particle_movement_definition::_flag_collide_with_bipeds),
	FLAG(c_particle_movement_definition::_flag_flocking),
	FLAG(c_particle_movement_definition::_flag_wind)
};

/* ---------- code */

tag_reference *c_particle_movement_template_interface::get_template_reference(tag_reference_definition const **out_definition)
{
	c_particle_movement_definition *particle_movement = (c_particle_movement_definition *)c_particle_movement_definition::get(m_tag_index);

	if (out_definition)
	{
		*out_definition = &particle_movement_template_reference;
	}

	tag_reference *result = particle_movement->get_template();

	if (result->index == m_tag_index)
	{
		result = NULL;
	}

	return result;
}

bool c_particle_movement_template_interface::fill_layout(long template_tag_index, s_tag_template_layout *layout)
{
	c_particle_movement_definition *definition = (c_particle_movement_definition *)c_particle_movement_definition::get(m_tag_index);
	s_tag_template_category *category = &layout->categories[0];
	s_tag_template_parameter *parameter = &category->parameters[0];

	layout->category_count = 1;
	category->index = NONE;
	category->name = string_id_new("standard parameters");
	category->parameter_count = 1;
	parameter->name = string_id_new("flags");
	parameter->definition = &particle_physics_flags;
	parameter->type = _field_long_flags;
	parameter->id = 'rfsh';
	parameter->index = 0;

	for (long type = 0; type < c_particle_movement_definition::k_type_count; type++)
	{
		if (definition->get_flags() & particle_controller_flags[type])
		{
			s_tag_template_category *category = &layout->categories[layout->category_count++];

			category->index = type;
			category->name = string_id_new(particle_controller_type_enum.strings[type]);
			category->parameter_count = 0;

			for (long parameter_index = 0; parameter_index < particle_controller_templates[type].parameter_count; parameter_index++)
			{
				s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];

				parameter->name = string_id_new(particle_controller_templates[type].parameters[parameter_index].name);
				parameter->definition = &particle_property_scalar_editor;
				parameter->type = _field_custom;
				parameter->id = 'fned';
				parameter->index = particle_controller_templates[type].parameters[parameter_index].parameter_id;
			}
		}
	}

	return true;
}

bool c_particle_movement_template_interface::get_parameter_help(long template_tag_index, long category_index, long parameter_index, e_tag_template_help_type help_type, s_tag_template_parameter_help *help)
{
	return false;
}

c_particle_property *c_particle_movement_template_interface::add_parameter(long template_tag_index, long category_index, long parameter_index)
{
	c_particle_property *property = NULL;
	c_particle_movement_definition *definition = (c_particle_movement_definition *)c_particle_movement_definition::get(m_tag_index);

	if (category_index >= 0 && category_index <= c_particle_movement_definition::k_type_count - 1)
	{
		property = definition->add_property(category_index, parameter_index);
	}

	return property;
}

void *c_particle_movement_template_interface::get_default_parameter(long template_tag_index, long category_index, long parameter_index)
{
	void *result = NULL;
	c_particle_movement_definition *particle_movement = (c_particle_movement_definition *)c_particle_movement_definition::get(template_tag_index);

	if (category_index != NONE)
	{
		c_particle_property *property = particle_movement->find_template_property(category_index, parameter_index);

		if (property)
		{
			result = &property->get_function();
		}
	}
	else
	{
		result = particle_movement->get_flags_address();
	}

	return result;
}

void *c_particle_movement_template_interface::get_parameter(long template_tag_index, long category_index, long parameter_index, unsigned long flags)
{
	void *result = NULL;
	c_particle_movement_definition *definition = (c_particle_movement_definition *)c_particle_movement_definition::get(m_tag_index);

	if (category_index != NONE)
	{
		if (category_index >= 0 && category_index <= c_particle_movement_definition::k_type_count - 1)
		{
			c_particle_property *property = definition->find_property(category_index, parameter_index);

			if (!property && TEST_FLAG(flags, _tag_template_get_parameter_create_bit))
			{
				property = add_parameter(template_tag_index, category_index, parameter_index);
			}
			if (property)
			{
				result = &property->get_function();
			}
		}
	}
	else
	{
		result = definition->get_flags_address();
	}

	return result;
}

void c_particle_movement_template_interface::clear_parameter(long template_tag_index, long category_index, long parameter_index)
{
	c_particle_movement_definition *definition = (c_particle_movement_definition *)c_particle_movement_definition::get(m_tag_index);

	if (category_index != NONE)
	{
		if (category_index >= 0 && category_index <= c_particle_movement_definition::k_type_count - 1)
		{
			definition->delete_property(category_index, parameter_index);
		}
	}
	else
	{
		definition->set_flags(0);
	}
}

static c_tag_template_interface *create_particle_movement_template_interface()
{
	return new c_particle_movement_template_interface;
}
