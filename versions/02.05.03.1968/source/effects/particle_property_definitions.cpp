/* ---------- headers */

#include "cseries/cseries.h"
#ifdef TAG_BUILD
#include "editor/function_editor_definitions.h"
#endif
#include "effects/particle_property_definitions.h"
#include "effects/particle_variable_definitions.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- globals */

static c_function_default_color_editor particle_property_color_editor(particle_property_color_struct.struct_block_definition);
static c_function_default_scalar_editor particle_property_scalar_editor(particle_property_scalar_struct.struct_block_definition);

TAG_ENUM(particle_property_output_modifier_enum, c_particle_property::k_output_modifier_count)
{
	" ",
	"Plus",
	"Times"
};

GLOBAL_TAG_STRUCT(particle_property_scalar_struct, 'PRPS', "", sizeof(c_particle_property))
{
	{ _field_short_block_index, "Input Variable", &particle_variable_block, 'fnin' },
	{ _field_short_block_index, "Range Variable", &particle_variable_block, 'fnir' },
	{ _field_enum, "Output Modifier", &particle_property_output_modifier_enum, 'fnop' },
	{ _field_short_block_index, "Output Modifier Input", &particle_variable_block, 'fnom' },
	{ _field_custom, "Mapping", &particle_property_scalar_editor, 'fned' },
	{ _field_struct, "Mapping", &mapping_function },
	FIELD_TERMINATOR
};

TAG_STRUCT_FULL(extern, particle_property_color_struct, 'PRPC', "", sizeof(c_particle_property), c_particle_property::postprocess)
{
	{ _field_short_block_index, "Input Variable", &particle_variable_block, 'fnin' },
	{ _field_short_block_index, "Range Variable", &particle_variable_block, 'fnir' },
	{ _field_enum, "Output Modifier", &particle_property_output_modifier_enum, 'fnop' },
	{ _field_short_block_index, "Output Modifier Input", &particle_variable_block, 'fnom' },
	{ _field_custom, "Mapping", &particle_property_color_editor, 'fned' },
	{ _field_struct, "Mapping", &mapping_function },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- public code */

real c_particle_property::evaluate(real const *variables) const
{
	real result = m_function.evaluate(variables[m_input_index], variables[m_range_input_index]);

	result = m_function.map_to_output_range(result);

	switch (m_output_modifier_type)
	{
	case _output_modifier_add:
		result += variables[m_output_modifier_input_index];
		break;
	case _output_modifier_multiply:
		result *= variables[m_output_modifier_input_index];
		break;
	}

	return result;
}

unsigned long c_particle_property::evaluate_color(real const *variables) const
{
	real result = evaluate(variables);

	return m_function.evaluate_color(result);
}

void c_particle_property::evaluate_color(real const *variables, real_rgb_color *color) const
{
	real result = evaluate(variables);

	m_function.evaluate_color(result, color);
}

#ifdef TAG_BUILD

bool c_particle_property::postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		c_particle_property *property = (c_particle_property *)element;

		if (property->m_input_index < 0)
		{
			property->m_input_index = 0;
		}
		if (property->m_function.get_ranged() && property->m_range_input_index < 0)
		{
			property->m_range_input_index = 0;
		}
		if (property->m_output_modifier_type != _output_modifier_none)
		{
			property->m_output_modifier_input_index = 0;
		}
	}

	return true;
}

#endif // TAG_BUILD
