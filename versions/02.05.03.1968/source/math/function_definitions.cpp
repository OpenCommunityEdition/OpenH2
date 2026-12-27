/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\math\\function_definitions.cpp"

enum
{
	_function_flag_range_bit = 0,

	/* the tag's flags have the type of the colors in the upper half */
	NUMBER_OF_MAPPING_FUNCTION_FLAGS = 8
};

/* ---------- globals */

#ifdef TAG_BUILD

static char const *function_type_names[c_function_definition::k_function_type_count] =
{
	"identity",
	"constant",
	"transition",
	"periodic",
	"linear",
	"linear key",
	"multi linear key",
	"spline",
	"multi spline"
};

enum_definition function_type_enum_definition = { c_function_definition::k_function_type_count, function_type_names };

static char const *color_graph_type_names[c_function_definition::k_function_color_graph_type_count] =
{
	"scalar (intensity)",
	"constant",
	"2-color",
	"3-color",
	"4-color"
};

enum_definition color_graph_type_enum_definition = { c_function_definition::k_function_color_graph_type_count, color_graph_type_names };

TAG_FLAGS(mapping_function_flags, NUMBER_OF_MAPPING_FUNCTION_FLAGS)
{
	"Range",
	"Unused 0",
	"Unused 1",
	"Unused 2",
	"Color Bit 0",
	"Color Bit 1",
	"Color Bit 2",
	"Color Bit 3"
};

TAG_BLOCK(real_block, 64, sizeof(real), NULL, NULL, NULL)
{
	{ _field_real, "Value" },
	FIELD_TERMINATOR
};

TAG_BLOCK_WITH_FIELDS(extern, mapping_function_block, "mapping_function", mapping_function_fields, 1, sizeof(c_function_definition), 0, c_function_definition::postprocess, NULL, NULL, NULL);

tag_struct_definition mapping_function = { "mapping_function", 'MAPP', "Mapping", &mapping_function_block };

static tag_field mapping_function_fields[] =
{
	FIELD_CUSTOM('hide'),
	{ _field_char_integer, "Function Type" },
	{ _field_byte_flags, "Flags", &mapping_function_flags },
	{ _field_char_integer, "Function 1" },
	{ _field_char_integer, "Function 2" },
	{ _field_rgb_color, "Color 0" },
	{ _field_rgb_color, "Color 1" },
	{ _field_rgb_color, "Color 2" },
	{ _field_rgb_color, "Color 3" },
	{ _field_block, "Values", &real_block },
	FIELD_CUSTOM('edih'),
	FIELD_TERMINATOR
};

static unsigned char const g_control_point_count_by_function_type[c_function_definition::k_function_type_count] =
{
	0, // _function_type_identity
	0, // _function_type_constant
	0, // _function_type_transition
	0, // _function_type_periodic
	2, // _function_type_linear
	4, // _function_type_linear_key
	16, // _function_type_multi_linear_key
	4, // _function_type_spline
	16, // _function_type_multi_spline
};

static unsigned char const g_constant_count_by_function_type[c_function_definition::k_function_type_count] =
{
	0, // _function_type_identity
	1, // _function_type_constant
	2, // _function_type_transition
	4, // _function_type_periodic
	6, // _function_type_linear
	20, // _function_type_linear_key
	32, // _function_type_multi_linear_key
	12, // _function_type_spline
	4, // _function_type_multi_spline
};

/* which of m_colors the colors of a graph are: the first and the last color are always at the ends */
static unsigned char const g_true_color_indices[c_function_definition::k_function_color_graph_type_count][c_function_definition::k_maximum_colors_per_function_field] =
{
	{ 0, 0, 0, 0 }, // _function_color_graph_type_scalar
	{ 0, 0, 0, 0 }, // _function_color_graph_type_one_color
	{ 0, 3, 0, 0 }, // _function_color_graph_type_two_color
	{ 0, 1, 3, 0 }, // _function_color_graph_type_three_color
	{ 0, 1, 2, 3 }, // _function_color_graph_type_four_color
};

#endif

/* ---------- public code */

real c_function_definition::evaluate(real input, real range) const
{
	real result = 0.0f;
	real const *values = (real const *)m_data.address;

	switch (m_function_type)
	{
	case _function_type_identity:
	{
		result = input;
	}
	break;
	case _function_type_constant:
	{
		result = values[0];

		if (TEST_FLAG(m_flags, _function_flag_range_bit))
		{
			values += 1;
			result = (1.0f - range) * result + range * values[0];
		}
	}
	break;
	case _function_type_transition:
	{
		result = transition_function_evaluate(m_function_index[0], input);
		result = (values[1] - values[0]) * result + values[0];

		if (TEST_FLAG(m_flags, _function_flag_range_bit))
		{
			values += 2;

			real temp = transition_function_evaluate(m_function_index[1], input);
			temp = (values[1] - values[0]) * temp + values[0];
			result = (1.0f - range) * result + temp * range;
		}
	}
	break;
	case _function_type_periodic:
	{
		result = periodic_function_evaluate(m_function_index[0], values[0] * input + values[1]);
		result = (values[3] - values[2]) * result + values[2];

		if (TEST_FLAG(m_flags, _function_flag_range_bit))
		{
			values += 4;

			real temp = periodic_function_evaluate(m_function_index[1], values[0] * input + values[1]);
			temp = (values[3] - values[2]) * temp + values[2];
			result = (1.0f - range) * result + temp * range;
		}
	}
	break;
	case _function_type_linear:
	{
		result = values[4] * input + values[5];

		if (TEST_FLAG(m_flags, _function_flag_range_bit))
		{
			values += 6;
			result = (1.0f - range) * result + (values[4] * input + values[5]) * range;
		}
	}
	break;
	case _function_type_linear_key:
	{
		real t_vector[4];

		t_vector[0] = 1.0f;
		t_vector[1] = PIN((input - values[9]) * values[13], 0.0f, 1.0f);
		t_vector[2] = PIN((input - values[10]) * values[14], 0.0f, 1.0f);
		t_vector[3] = PIN((input - values[11]) * values[15], 0.0f, 1.0f);
		result = t_vector[0] * values[16] + t_vector[1] * values[17] + t_vector[2] * values[18] + t_vector[3] * values[19];

		if (TEST_FLAG(m_flags, _function_flag_range_bit))
		{
			values += 20;

			t_vector[0] = 1.0f;
			t_vector[1] = PIN((input - values[9]) * values[13], 0.0f, 1.0f);
			t_vector[2] = PIN((input - values[10]) * values[14], 0.0f, 1.0f);
			t_vector[3] = PIN((input - values[11]) * values[15], 0.0f, 1.0f);
			result = (1.0f - range) * result +
				(t_vector[0] * values[16] + t_vector[1] * values[17] + t_vector[2] * values[18] + t_vector[3] * values[19]) * range;
		}
	}
	break;
	case _function_type_spline:
	{
		real const *values = TAG_BLOCK_GET_ELEMENT(&m_data, 8, real const);
		real_vector4d t_vector = { input, input, input, 1.0f };

		t_vector.j *= input;
		t_vector.i *= t_vector.j;
		result = values[0] * t_vector.i + values[1] * t_vector.j + values[2] * t_vector.k + values[3] * t_vector.l;

		if (TEST_FLAG(m_flags, _function_flag_range_bit))
		{
			values += 12;
			result = (1.0f - range) * result +
				(values[0] * t_vector.i + values[1] * t_vector.j + values[2] * t_vector.k + values[3] * t_vector.l) * range;
		}
	}
	break;
	}

	return PIN(result, 0.0f, 1.0f);
}

real c_function_definition::map_to_output_range(real normalized_output) const
{
	if (get_color_graph_type() == _function_color_graph_type_scalar)
	{
		real clamp_min = get_clamp_range_min();
		real clamp_max = get_clamp_range_max();

		return PIN((clamp_max - clamp_min) * normalized_output + clamp_min, clamp_min, clamp_max);
	}
	else
	{
		return normalized_output;
	}
}

unsigned long c_function_definition::evaluate_color(real input) const
{
	unsigned long result = 0xFFFFFFFF;

	match_vassert(THIS_FILE, 237, m_color_graph_type < k_function_color_graph_type_count,
		"c_function_definition::evaluate_color - invalid field type");

	if (m_function_type != _function_type_constant)
	{
		input = PIN(input, 0.0f, 1.0f);

		switch (m_color_graph_type)
		{
		case _function_color_graph_type_scalar:
		{
			unsigned char intensity = (unsigned char)real_to_long_round(input * 255.0f);
			result = 0xFF000000 | (intensity << 16) | (intensity << 8) | intensity;
		}
		break;
		case _function_color_graph_type_one_color:
		{
			result = m_colors[0];
		}
		break;
		case _function_color_graph_type_two_color:
		{
			byte_argb_color color0;
			byte_argb_color color1;

			color0.integer = m_colors[0];
			color1.integer = m_colors[3];

			color0.n[0] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[0] + color1.n[0] * input);
			color0.n[1] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[1] + color1.n[1] * input);
			color0.n[2] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[2] + color1.n[2] * input);
			color0.n[3] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[3] + color1.n[3] * input);
			result = color0.integer;
		}
		break;
		case _function_color_graph_type_three_color:
		{
			byte_argb_color color0;
			byte_argb_color color1;

			input *= 2.0;
			long color_index = real_to_long_floor(input);
			input -= color_index;
			if (color_index >= 2)
			{
				color_index = 1;
				input = 1.0f;
			}

			if (color_index == 0)
			{
				color0.integer = m_colors[0];
				color1.integer = m_colors[1];
			}
			else
			{
				color0.integer = m_colors[1];
				color1.integer = m_colors[3];
			}

			color0.n[0] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[0] + color1.n[0] * input);
			color0.n[1] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[1] + color1.n[1] * input);
			color0.n[2] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[2] + color1.n[2] * input);
			color0.n[3] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[3] + color1.n[3] * input);
			result = color0.integer;
		}
		break;
		case _function_color_graph_type_four_color:
		{
			byte_argb_color color0;
			byte_argb_color color1;

			input *= 3.0;
			long color_index = real_to_long_floor(input);
			input -= color_index;
			if (color_index >= 3)
			{
				color_index = 2;
				input = 1.0f;
			}

			color0.integer = m_colors[color_index];
			color1.integer = m_colors[color_index + 1];

			color0.n[0] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[0] + color1.n[0] * input);
			color0.n[1] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[1] + color1.n[1] * input);
			color0.n[2] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[2] + color1.n[2] * input);
			color0.n[3] = (unsigned char)real_to_long_round((1.0 - input) * color0.n[3] + color1.n[3] * input);
			result = color0.integer;
		}
		break;
		}
	}
	else
	{
		result = m_colors[0];
	}

	return result;
}

void c_function_definition::evaluate_color(real input, real_rgb_color *out_color) const
{
}

real c_function_definition::get_clamp_range_min(void) const
{
	if (get_color_graph_type() == _function_color_graph_type_scalar)
	{
		return m_clamp_range_min;
	}
	else
	{
		return 0.0f;
	}
}

real c_function_definition::get_clamp_range_max(void) const
{
	if (get_color_graph_type() == _function_color_graph_type_scalar)
	{
		return m_clamp_range_max;
	}
	else
	{
		return 1.0f;
	}
}

unsigned char c_function_definition::get_color_graph_type(void) const
{
	return m_color_graph_type;
}

#ifdef TAG_BUILD

static long get_true_color_index(long color_index, long color_graph_type)
{
	match_assert(THIS_FILE, 402, IN_RANGE(color_graph_type, 0, c_function_definition::k_function_color_graph_type_count-1));
	match_assert(THIS_FILE, 403, IN_RANGE(color_index, 0, c_function_definition::k_maximum_colors_per_function_field-1));

	return g_true_color_indices[color_graph_type][color_index];
}

unsigned char c_function_definition::get_function_type(void) const
{
	return m_function_type;
}

bool c_function_definition::get_ranged(void) const
{
	return TEST_FLAG(m_flags, _function_flag_range_bit);
}

unsigned char c_function_definition::get_graph_count(void) const
{
	return get_ranged() ? 2 : 1;
}

unsigned char c_function_definition::get_color_count(void) const
{
	return m_color_graph_type;
}

unsigned long c_function_definition::get_color(unsigned char color_index) const
{
	long true_color_index = get_true_color_index(color_index, m_color_graph_type);

	match_vassert(THIS_FILE, 435, true_color_index < k_maximum_colors_per_function_field,
		"c_function_definition::get_color - invalid color index");

	return m_colors[true_color_index];
}

real c_function_definition::get_constant(unsigned char graph_index) const
{
	real result;

	match_vassert(THIS_FILE, 445, graph_index < k_maximum_graph_count,
		"c_function_definition::get_constant - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_constant:
	{
		result = *TAG_BLOCK_GET_ELEMENT(&m_data, graph_index, real);
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 454, false,
			"c_function_definition::get_constant() - can only be used with constant functions");
		result = 0.0f;
	}
	break;
	}

	return result;
}

unsigned char c_function_definition::get_function_index(unsigned char graph_index) const
{
	match_vassert(THIS_FILE, 462, graph_index < k_maximum_graph_count,
		"c_function_definition::get_function_index - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_transition:
	{
		return m_function_index[graph_index];
	}
	case _function_type_periodic:
	{
		return m_function_index[graph_index];
	}
	default:
	{
		match_vassert(THIS_FILE, 476, false,
			"c_function_definition::get_function_index() - can only be used with transition or periodic functions");
	}
	break;
	}

	return 0;
}

unsigned char c_function_definition::get_function_index_max(void) const
{
	unsigned char result;

	switch (m_function_type)
	{
	case _function_type_transition:
	{
		result = NUMBER_OF_TRANSITION_FUNCTIONS - 1;
	}
	break;
	case _function_type_periodic:
	{
		result = NUMBER_OF_PERIODIC_FUNCTIONS - 1;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 494, false,
			"c_function_definition::get_function_index() - can only be used with transition or periodic functions");
		result = 0;
	}
	break;
	}

	return result;
}

real c_function_definition::get_frequency(unsigned char graph_index) const
{
	real result;

	match_vassert(THIS_FILE, 502, graph_index < k_maximum_graph_count,
		"c_function_definition::get_frequency - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_periodic:
	{
		result = *TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 4, real);
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 511, false,
			"c_function_definition::get_frequency() - can only be used with periodic functions");
		result = 0.0f;
	}
	break;
	}

	return result;
}

real c_function_definition::get_phase(unsigned char graph_index) const
{
	real result;

	match_vassert(THIS_FILE, 519, graph_index < k_maximum_graph_count,
		"c_function_definition::get_phase - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_periodic:
	{
		result = *TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 4 + 1, real);
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 528, false,
			"c_function_definition::get_phase() - can only be used with periodic functions");
		result = 0.0f;
	}
	break;
	}

	return result;
}

real c_function_definition::get_amplitude_range_min(unsigned char graph_index) const
{
	real result;

	match_vassert(THIS_FILE, 536, graph_index < k_maximum_graph_count,
		"c_function_definition::get_amplitude_range_min - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_transition:
	{
		result = *TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 2, real);
	}
	break;
	case _function_type_periodic:
	{
		result = *TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 4 + 2, real);
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 549, false,
			"c_function_definition::get_amplitude_range_min() - can only be used with transition and periodic functions");
		result = 0.0f;
	}
	break;
	}

	return result;
}

real c_function_definition::get_amplitude_range_max(unsigned char graph_index) const
{
	real result;

	match_vassert(THIS_FILE, 556, graph_index < k_maximum_graph_count,
		"c_function_definition::get_amplitude_range_max - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_transition:
	{
		result = *TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 2 + 1, real);
	}
	break;
	case _function_type_periodic:
	{
		result = *TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 4 + 3, real);
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 569, false,
			"c_function_definition::get_amplitude_range_max() - can only be used with transition and periodic functions");
		result = 0.0f;
	}
	break;
	}

	return result;
}

unsigned char c_function_definition::get_control_point_count(unsigned char graph_index) const
{
	unsigned char result;

	match_vassert(THIS_FILE, 577, graph_index < k_maximum_graph_count,
		"c_function_definition::get_control_point_count - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_linear:
	{
		result = 2;
	}
	break;
	case _function_type_linear_key:
	case _function_type_spline:
	{
		result = 4;
	}
	break;
	case _function_type_multi_linear_key:
	case _function_type_multi_spline:
	{
		result = m_control_point_count[graph_index];
	}
	break;
	default:
	{
		result = 0;
	}
	break;
	}

	return result;
}

real_point2d const *c_function_definition::get_control_point(unsigned char graph_index, unsigned char point_index) const
{
	real_point2d const *result;

	match_vassert(THIS_FILE, 606, point_index < get_control_point_count(graph_index),
		"c_function_definition::get_control_point - passed invalid point");

	switch (m_function_type)
	{
	case _function_type_linear:
	case _function_type_linear_key:
	case _function_type_multi_linear_key:
	case _function_type_spline:
	case _function_type_multi_spline:
	{
		result = (real_point2d const *)TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * g_constant_count_by_function_type[m_function_type] + point_index * 2, real);
	}
	break;
	default:
	{
		result = NULL;
	}
	break;
	}

	return result;
}

void c_function_definition::set_function_type(unsigned char function_type)
{
	match_vassert(THIS_FILE, 626, function_type < k_function_type_count,
		"c_function_definition::set_function_type - invalid function type");

	if (m_function_type != function_type || m_data.count != k_maximum_graph_count * g_constant_count_by_function_type[function_type])
	{
		m_function_type = function_type;
		tag_block_resize(&m_data, k_maximum_graph_count * g_constant_count_by_function_type[function_type]);
		calc_default_values();
	}
}

void c_function_definition::set_ranged(bool ranged)
{
	SET_FLAG(m_flags, _function_flag_range_bit, ranged);
}

void c_function_definition::set_color_graph_type(unsigned char color_graph_type)
{
	match_vassert(THIS_FILE, 644, color_graph_type < k_function_color_graph_type_count,
		"c_function_definition::set_color_graph_type - invalid type passed in");

	m_color_graph_type = color_graph_type;
}

void c_function_definition::set_color(unsigned char color_index, unsigned long color)
{
	long true_color_index = get_true_color_index(color_index, m_color_graph_type);

	match_vassert(THIS_FILE, 651, true_color_index < k_maximum_colors_per_function_field,
		"c_function_definition::set_color - invalid color index");

	m_colors[true_color_index] = color;
}

void c_function_definition::set_clamp_range_min(real clamp_range_min)
{
	if (get_color_graph_type() == _function_color_graph_type_scalar)
	{
		m_clamp_range_min = clamp_range_min;
	}
}

void c_function_definition::set_clamp_range_max(real clamp_range_max)
{
	if (get_color_graph_type() == _function_color_graph_type_scalar)
	{
		m_clamp_range_max = clamp_range_max;
	}
}

void c_function_definition::set_constant(unsigned char graph_index, real constant)
{
	match_vassert(THIS_FILE, 679, graph_index < k_maximum_graph_count,
		"c_function_definition::set_constant - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_constant:
	{
		*TAG_BLOCK_GET_ELEMENT(&m_data, graph_index, real) = constant;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 688, false,
			"c_function_definition::set_constant() - can only be used with constant functions");
	}
	break;
	}
}

void c_function_definition::set_function_index(unsigned char graph_index, unsigned char function_index)
{
	match_vassert(THIS_FILE, 697, graph_index < k_maximum_graph_count,
		"c_function_definition::set_function_index - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_transition:
	{
		match_vassert(THIS_FILE, 702, function_index < NUMBER_OF_TRANSITION_FUNCTIONS,
			"c_function_definition::set_function_index - passed invalid function index");
		m_function_index[graph_index] = CEILING(function_index, NUMBER_OF_TRANSITION_FUNCTIONS - 1);
	}
	break;
	case _function_type_periodic:
	{
		match_vassert(THIS_FILE, 707, function_index < NUMBER_OF_PERIODIC_FUNCTIONS,
			"c_function_definition::set_function_index - passed invalid function index");
		m_function_index[graph_index] = CEILING(function_index, NUMBER_OF_PERIODIC_FUNCTIONS - 1);
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 712, false,
			"c_function_definition::set_function_index() - can only be used with transition or periodic functions");
	}
	break;
	}
}

void c_function_definition::set_frequency(unsigned char graph_index, real frequency)
{
	match_vassert(THIS_FILE, 721, graph_index < k_maximum_graph_count,
		"c_function_definition::set_frequency - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_periodic:
	{
		*TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 4, real) = frequency;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 730, false,
			"c_function_definition::set_frequency() - can only be used with periodic functions");
	}
	break;
	}
}

void c_function_definition::set_phase(unsigned char graph_index, real phase)
{
	match_vassert(THIS_FILE, 739, graph_index < k_maximum_graph_count,
		"c_function_definition::set_phase - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_periodic:
	{
		*TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 4 + 1, real) = phase;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 748, false,
			"c_function_definition::set_phase() - can only be used with periodic functions");
	}
	break;
	}
}

void c_function_definition::set_amplitude_range_min(unsigned char graph_index, real amplitude_range_min)
{
	match_vassert(THIS_FILE, 757, graph_index < k_maximum_graph_count,
		"c_function_definition::set_amplitude_range_min - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_transition:
	{
		*TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 2, real) = amplitude_range_min;
	}
	break;
	case _function_type_periodic:
	{
		*TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 4 + 2, real) = amplitude_range_min;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 770, false,
			"c_function_definition::set_amplitude_range_min() - can only be used with transition and periodic functions");
	}
	break;
	}
}

void c_function_definition::set_amplitude_range_max(unsigned char graph_index, real amplitude_range_max)
{
	match_vassert(THIS_FILE, 778, graph_index < k_maximum_graph_count,
		"c_function_definition::set_amplitude_range_max - passed out of range graph_index");

	switch (m_function_type)
	{
	case _function_type_transition:
	{
		*TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 2 + 1, real) = amplitude_range_max;
	}
	break;
	case _function_type_periodic:
	{
		*TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * 4 + 3, real) = amplitude_range_max;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 791, false,
			"c_function_definition::set_amplitude_range_max() - can only be used with transition and periodic functions");
	}
	break;
	}
}

void c_function_definition::set_control_point_x(unsigned char graph_index, unsigned char point_index, real x)
{
	match_vassert(THIS_FILE, 801, graph_index < k_maximum_graph_count,
		"c_function_definition::set_control_point_x - passed out of range graph_index");
	match_vassert(THIS_FILE, 802, point_index < get_control_point_count(graph_index),
		"c_function_definition::set_control_point_x - passed invalid point_index");

	switch (m_function_type)
	{
	case _function_type_linear_key:
	{
		if (point_index > 0 && point_index < 3)
		{
			long value_index = graph_index * 20 + point_index * 2;

			*TAG_BLOCK_GET_ELEMENT(&m_data, value_index, real) = PIN(x, *TAG_BLOCK_GET_ELEMENT(&m_data, value_index - 2, real), *TAG_BLOCK_GET_ELEMENT(&m_data, value_index + 2, real));
		}
	}
	break;
	case _function_type_spline:
	{
		if (point_index > 0 && point_index < 3)
		{
			long value_index = graph_index * 12 + point_index * 2;
			long previous_index = graph_index * 12;
			long next_index = previous_index + 6;

			*TAG_BLOCK_GET_ELEMENT(&m_data, value_index, real) = PIN(x, *TAG_BLOCK_GET_ELEMENT(&m_data, previous_index, real), *TAG_BLOCK_GET_ELEMENT(&m_data, next_index, real));
		}
	}
	break;
	case _function_type_multi_linear_key:
	{
		if (point_index > 0 && point_index < m_control_point_count[graph_index] - 1)
		{
			long value_index = graph_index * 32 + point_index * 2;

			*TAG_BLOCK_GET_ELEMENT(&m_data, value_index, real) = PIN(x, *TAG_BLOCK_GET_ELEMENT(&m_data, value_index - 2, real), *TAG_BLOCK_GET_ELEMENT(&m_data, value_index + 2, real));
		}
	}
	break;
	case _function_type_multi_spline:
	{
		if (point_index > 0 && point_index < m_control_point_count[graph_index] - 1)
		{
			long value_index = graph_index * 4 + point_index * 2;
			long previous_index = graph_index * 12 + point_index / 3 * 6;
			long next_index = previous_index + 6;

			*TAG_BLOCK_GET_ELEMENT(&m_data, value_index, real) = PIN(x, *TAG_BLOCK_GET_ELEMENT(&m_data, previous_index, real), *TAG_BLOCK_GET_ELEMENT(&m_data, next_index, real));
		}
	}
	break;
	}
}

void c_function_definition::set_control_point_y(unsigned char graph_index, unsigned char point_index, real y)
{
	match_vassert(THIS_FILE, 852, graph_index < k_maximum_graph_count,
		"c_function_definition::set_control_point_y - passed out of range graph_index");
	match_vassert(THIS_FILE, 853, point_index < get_control_point_count(graph_index),
		"c_function_definition::set_control_point_y - passed invalid point_index");

	switch (m_function_type)
	{
	case _function_type_linear:
	case _function_type_linear_key:
	case _function_type_multi_linear_key:
	case _function_type_spline:
	case _function_type_multi_spline:
	{
		long value_index = graph_index * g_constant_count_by_function_type[m_function_type] + point_index * 2 + 1;

		*TAG_BLOCK_GET_ELEMENT(&m_data, value_index, real) = y;
	}
	break;
	}
}

int c_function_definition::insert_control_point(unsigned char graph_index, real x)
{
	match_vassert(THIS_FILE, 875, graph_index < k_maximum_graph_count,
		"c_function_definition::set_control_point_y - passed out of range graph_index");

	return NONE;
}

void c_function_definition::delete_control_point(unsigned char graph_index, unsigned char point_index)
{
}

/* works out the constants that evaluate() needs from the control points */
void c_function_definition::postprocess(void)
{
	for (long graph_index = 0; graph_index < k_maximum_graph_count; graph_index++)
	{
		real *values = NULL;

		if (m_data.count > 0)
		{
			values = TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * g_constant_count_by_function_type[m_function_type], real);
		}

		switch (m_function_type)
		{
		case _function_type_linear:
		{
			values[4] = values[3] - values[1];
			values[5] = values[1];
		}
		break;
		case _function_type_linear_key:
		{
			real *input_bias = &values[8];
			real *input_scale = &values[12];
			real *output_weights = &values[16];

			input_bias[0] = -1.0f;
			input_bias[1] = 0.0f;
			input_bias[2] = values[2];
			input_bias[3] = values[4];
			input_scale[0] = 1.0f;
			input_scale[1] = values[2] > 0.0f ? 1.0f / values[2] : 0.0f;
			input_scale[2] = values[4] > values[2] ? 1.0f / (values[4] - values[2]) : 0.0f;
			input_scale[3] = values[4] < 1.0f ? 1.0f / (1.0f - values[4]) : 0.0f;
			output_weights[0] = values[1];
			output_weights[1] = values[3] - values[1];
			output_weights[2] = values[5] - values[3];
			output_weights[3] = values[7] - values[5];
		}
		break;
		case _function_type_spline:
		{
			real y0 = values[1];
			real y1 = values[7];
			real dx0 = values[2];
			real slope0 = dx0 > k_real_epsilon ? (values[3] - y0) / dx0 : 0.0f;
			real dx1 = 1.0f - values[4];
			real slope1 = dx1 > k_real_epsilon ? (y1 - (values[5])) / dx1 : 0.0f;

			values[8] = 2.0f * y0 - 2.0f * y1 + slope0 + slope1;
			values[9] = 3.0f * y1 - 3.0f * y0 - 2.0f * slope0 - slope1;
			values[10] = slope0;
			values[11] = y0;
		}
		break;
		}
	}
}

void c_function_definition::calc_default_values(void)
{
	for (long graph_index = 0; graph_index < k_maximum_graph_count; graph_index++)
	{
		real *values = NULL;

		if (m_data.count > 0)
		{
			values = TAG_BLOCK_GET_ELEMENT(&m_data, graph_index * g_constant_count_by_function_type[m_function_type], real);
		}

		switch (m_function_type)
		{
		case _function_type_constant:
		{
			values[0] = 1.0f;
		}
		break;
		case _function_type_transition:
		{
			values[0] = 0.0f;
			values[1] = 1.0f;
			m_function_index[graph_index] = 0;
		}
		break;
		case _function_type_periodic:
		{
			values[0] = 1.0f;
			values[1] = 0.0f;
			values[2] = 0.0f;
			values[3] = 1.0f;
			m_function_index[graph_index] = 0;
		}
		break;
		case _function_type_linear:
		case _function_type_linear_key:
		{
			real point_spacing = 1.0f / (g_control_point_count_by_function_type[m_function_type] - 1);

			for (long point_index = 0; point_index < g_control_point_count_by_function_type[m_function_type]; point_index++)
			{
				values[0] = point_index * point_spacing;
				values[1] = 1.0f;
				values += 2;
			}
		}
		break;
		case _function_type_spline:
		{
			m_control_point_count[graph_index] = 4;

			values[0] = 0.0f;
			values[1] = 1.0f;
			values += 2;
			values[0] = 1.0f / 3.0f;
			values[1] = 0.0f;
			values += 2;
			values[0] = 2.0f / 3.0f;
			values[1] = 0.0f;
			values += 2;
			values[0] = 1.0f;
			values[1] = 1.0f;
		}
		break;
		}
	}

	postprocess();
}

bool c_function_definition::postprocess(long tag_index, void *element, bool for_editing)
{
	c_function_definition *function = (c_function_definition *)element;

	function->set_function_type(function->m_function_type);
	function->postprocess();

	return true;
}

#endif
