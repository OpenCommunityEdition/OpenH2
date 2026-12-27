/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/particle_property_definitions.h"
#include "effects/particle_states.h"
#include "math/color_math.h"
#ifdef TAG_BUILD
#include "editor/function_editor_definitions.h"
#include "tag_files/tag_groups.h"
#endif

#ifdef TAG_BUILD

/* ---------- prototypes */

static bool particle_property_color_postprocess(long tag_index, void *element, bool for_editing);

/* ---------- globals */

extern tag_struct_definition mapping_function;
extern tag_struct_definition particle_property_scalar_struct_new;

static c_function_default_color_editor particle_property_color_editor(particle_property_scalar_struct_new.struct_block_definition);
extern c_function_default_scalar_editor particle_property_scalar_editor(particle_property_scalar_struct_new.struct_block_definition);

TAG_ENUM(particle_property_output_modifier_enum, c_particle_property::k_output_modifier_count)
{
	" ",
	"Plus",
	"Times"
};

TAG_ENUM(particle_property_state_enum, c_particle_state::k_count)
{
	"particle age",
	"particle emit time",
	"particle random 1",
	"particle random 2",
	"emitter age",
	"emitter random 1",
	"emitter random 2",
	"system lod",
	"game time",
	"effect a scale",
	"effect b scale",
	"particle rotation",
	"explosion animation",
	"explosion rotation",
	"particle random 3",
	"particle random 4",
	"location random"
};

GLOBAL_TAG_STRUCT(particle_property_scalar_struct_new, 'PRPS', "", sizeof(c_particle_property))
{
	{ _field_enum, "Input Variable", &particle_property_state_enum, 'fnin' },
	{ _field_enum, "Range Variable", &particle_property_state_enum, 'fnir' },
	{ _field_enum, "Output Modifier", &particle_property_output_modifier_enum, 'fnop' },
	{ _field_enum, "Output Modifier Input", &particle_property_state_enum, 'fnom' },
	{ _field_custom, "Mapping", &particle_property_scalar_editor, 'fned' },
	{ _field_struct, "Mapping", &mapping_function },
	FIELD_TERMINATOR
};

TAG_STRUCT_FULL(extern, particle_property_color_struct_new, 'PRPC', "", sizeof(c_particle_property), particle_property_color_postprocess)
{
	{ _field_enum, "Input Variable", &particle_property_state_enum, 'fnin' },
	{ _field_enum, "Range Variable", &particle_property_state_enum, 'fnir' },
	{ _field_enum, "Output Modifier", &particle_property_output_modifier_enum, 'fnop' },
	{ _field_enum, "Output Modifier Input", &particle_property_state_enum, 'fnom' },
	{ _field_custom, "Mapping", &particle_property_color_editor, 'fned' },
	{ _field_struct, "Mapping", &mapping_function },
	FIELD_TERMINATOR
};

#endif

/* ---------- public code */

real c_particle_property::evaluate(c_particle_state_list const *state_list) const
{
#ifdef DEBUG
	/* a state that is not needed may not be up to date, which get_state_value would complain about */
	real result = m_function.evaluate(
		m_function.get_function_type() != c_function_definition::_function_type_constant ? state_list->get_state_value(m_input_index) : 0.0f,
		m_function.get_ranged() ? state_list->get_state_value(m_range_input_index) : 0.0f);
#else
	real result = m_function.evaluate(state_list->get_state_value(m_input_index), state_list->get_state_value(m_range_input_index));
#endif

	result = m_function.map_to_output_range(result);

	if (m_output_modifier_input_index != NONE && m_output_modifier_input_index >= 0)
	{
		switch (m_output_modifier_type)
		{
		case _output_modifier_add:
			result += state_list->get_state_value(m_output_modifier_input_index);
			break;
		case _output_modifier_multiply:
			result *= state_list->get_state_value(m_output_modifier_input_index);
			break;
		}
	}

	return result;
}

unsigned long c_particle_property::evaluate_color(c_particle_state_list const *state_list) const
{
	real result = m_function.evaluate(
		m_function.get_function_type() != c_function_definition::_function_type_constant ? state_list->get_state_value(m_input_index) : 0.0f,
		m_function.get_ranged() ? state_list->get_state_value(m_range_input_index) : 0.0f);

	if (m_output_modifier_input_index != NONE && m_output_modifier_input_index >= 0)
	{
		switch (m_output_modifier_type)
		{
		case _output_modifier_add:
			result += state_list->get_state_value(m_output_modifier_input_index);
			break;
		case _output_modifier_multiply:
			result *= state_list->get_state_value(m_output_modifier_input_index);
			break;
		}
	}

	return m_function.evaluate_color(result);
}

void c_particle_property::evaluate_color(c_particle_state_list const *state_list, real_rgb_color *color) const
{
	real result = m_function.evaluate(
		m_function.get_function_type() != c_function_definition::_function_type_constant ? state_list->get_state_value(m_input_index) : 0.0f,
		m_function.get_ranged() ? state_list->get_state_value(m_range_input_index) : 0.0f);

	if (m_output_modifier_input_index != NONE && m_output_modifier_input_index >= 0)
	{
		switch (m_output_modifier_type)
		{
		case _output_modifier_add:
			result += state_list->get_state_value(m_output_modifier_input_index);
			break;
		case _output_modifier_multiply:
			result *= state_list->get_state_value(m_output_modifier_input_index);
			break;
		}
	}

	m_function.evaluate_color(result, color);
}

unsigned long c_particle_property::get_used_particle_states(void) const
{
	unsigned long used_states = m_function.get_function_type() != c_function_definition::_function_type_constant ? FLAG(m_input_index) : 0;

	if (m_function.get_ranged())
	{
		SET_BIT(used_states, m_range_input_index, true);
	}

	if (m_output_modifier_type != _output_modifier_none)
	{
		SET_BIT(used_states, m_output_modifier_input_index, true);
	}

	return used_states;
}

#ifdef TAG_BUILD

static bool particle_property_color_postprocess(
	long tag_index,
	void *element,
	bool for_editing)
{
	return true;
}

/* Brings the function into its simplest form. */
void c_particle_property::postprocess(
	bool scalar)
{
	bool constant = false;

	if (m_function.get_function_type() == c_function_definition::_function_type_constant && m_function.get_ranged())
	{
		m_input_index = m_range_input_index;
		m_function.set_function_type(c_function_definition::_function_type_identity);
		m_function.set_ranged(false);
	}

	if (m_function.get_function_type() == c_function_definition::_function_type_identity)
	{
		m_function.set_ranged(false);
	}

	if (scalar)
	{
		m_function.set_color_graph_type(c_function_definition::_function_color_graph_type_scalar);
	}

	constant = m_function.is_constant();
	if (constant)
	{
		if (scalar)
		{
			real value = m_function.evaluate(0.0f, 0.0f);

			value = m_function.map_to_output_range(value);
			m_function.set_function_type(c_function_definition::_function_type_constant);
			m_function.set_ranged(false);
			m_function.set_clamp_range_min(value);
			m_function.set_clamp_range_max(value);
		}
		else
		{
			real value = m_function.evaluate(0.0f, 0.0f);
			unsigned long color = m_function.evaluate_color(value);

			m_function.set_function_type(c_function_definition::_function_type_constant);
			m_function.set_ranged(false);
			m_function.set_color_graph_type(c_function_definition::_function_color_graph_type_one_color);
			m_function.set_color(0, color);
		}
	}

	m_function.postprocess();
}

bool c_particle_property::same_for_all_particles(void) const
{
	bool constant = m_function.is_constant();
	bool input_same = c_particle_state::same_for_all_particles(m_input_index);
	bool output_modifier_same = true;

	if (m_function.get_ranged())
	{
		input_same = input_same && c_particle_state::same_for_all_particles(m_range_input_index);
	}

	if (m_output_modifier_type != _output_modifier_none)
	{
		output_modifier_same = c_particle_state::same_for_all_particles(m_output_modifier_input_index);
	}

	return (constant || input_same) && output_modifier_same;
}

#endif
