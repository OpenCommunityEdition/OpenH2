/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "math/function_definitions.h"
#include "math/periodic_functions.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\math\\function_definitions.cpp"

enum
{
	_function_flag_range_bit = 0,
};

/* ---------- types */

struct s_function_definition_internal
{
	unsigned char m_function_type;
	unsigned char m_flags : 4;
	unsigned char m_color_graph_type : 4;
	union
	{
		unsigned char m_function_index[c_function_definition::k_maximum_graph_count];
		unsigned char m_control_point_count[c_function_definition::k_maximum_graph_count];
	};
	union
	{
		unsigned long m_colors[c_function_definition::k_maximum_colors_per_function_field];
		struct
		{
			real m_clamp_range_min;
			real m_clamp_range_max;
		};
	};

	real const *get_data(void) const;
};

/* ---------- prototypes */

inline s_function_definition_internal *get_internal(void *data);

/* ---------- globals */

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
	3, // _function_type_exponent
	12, // _function_type_spline2
};

static profile_section function_evaluate_section = { "function_evaluate", NONE, true };
static profile_section function_evaluate_color_section = { "function_evaluate_color", NONE, true };

/* ---------- public code */

inline real const *s_function_definition_internal::get_data(void) const
{
	return (real const *)(this + 1);
}

inline s_function_definition_internal *get_internal(void *data)
{
	return (s_function_definition_internal *)data;
}

real c_function_definition::evaluate(real input, real range) const
{
	real result = 0.0f;

	profile_enter(function_evaluate_section);

	if (m_data.address && m_data.size > 0)
	{
		s_function_definition_internal const *internal = get_internal(m_data.address);
		real const *values = internal->get_data();

		switch (internal->m_function_type)
		{
		case _function_type_identity:
		{
			result = input;
		}
		break;
		case _function_type_constant:
		{
			if (TEST_FLAG(internal->m_flags, _function_flag_range_bit))
			{
				result = range;
			}
			else
			{
				result = 0.0f;
			}
		}
		break;
		case _function_type_transition:
		{
			result = transition_function_evaluate(internal->m_function_index[0], input);
			result = (values[1] - values[0]) * result + values[0];

			if (TEST_FLAG(internal->m_flags, _function_flag_range_bit))
			{
				values += 2;

				real temp = transition_function_evaluate(internal->m_function_index[1], input);
				temp = (values[1] - values[0]) * temp + values[0];
				result = (1.0f - range) * result + temp * range;
			}
		}
		break;
		case _function_type_exponent:
		{
			real exponent = values[2];

			if (realcmp(exponent, 0.0f) || (exponent < 0.0f && realcmp(input, 0.0f)))
			{
				result = 1.0f;
			}
			else
			{
				result = power(input, exponent);
				result = (values[1] - values[0]) * result + values[0];
			}

			if (TEST_FLAG(internal->m_flags, _function_flag_range_bit))
			{
				values += 3;

				real range_exponent = values[2];
				real temp;

				if (realcmp(range_exponent, 0.0f) || (range_exponent < 0.0f && realcmp(input, 0.0f)))
				{
					temp = 1.0f;
				}
				else
				{
					temp = power(input, range_exponent);
					temp = (values[1] - values[0]) * temp + values[0];
				}

				result = (1.0f - range) * result + temp * range;
			}
		}
		break;
		case _function_type_periodic:
		{
			result = periodic_function_evaluate(internal->m_function_index[0], values[0] * input + values[1]);
			result = (values[3] - values[2]) * result + values[2];

			if (TEST_FLAG(internal->m_flags, _function_flag_range_bit))
			{
				values += 4;

				real temp = periodic_function_evaluate(internal->m_function_index[1], values[0] * input + values[1]);
				temp = (values[3] - values[2]) * temp + values[2];
				result = (1.0f - range) * result + temp * range;
			}
		}
		break;
		case _function_type_linear:
		{
			result = values[4] * input + values[5];

			if (TEST_FLAG(internal->m_flags, _function_flag_range_bit))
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

			if (TEST_FLAG(internal->m_flags, _function_flag_range_bit))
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
		case _function_type_spline2:
		{
			real in1 = input;

			if (internal->m_function_type == _function_type_spline2)
			{
				real_point2d const *p0 = get_control_point(0, 0);
				real_point2d const *p1 = get_control_point(0, 1);
				real_point2d const *p2 = get_control_point(0, 2);
				real_point2d const *p3 = get_control_point(0, 3);
				real mag_01 = square_root((p0->x - p1->x) * (p0->x - p1->x) + (p0->y - p1->y) * (p0->y - p1->y));
				real mag_23 = square_root((p2->x - p3->x) * (p2->x - p3->x) + (p2->y - p3->y) * (p2->y - p3->y));

				if (mag_23 > 0.0f)
				{
					real mag_ratio = mag_01 / mag_23;

					if (mag_ratio == 0.0f)
					{
						in1 = 1.0f;
					}
					else if (mag_ratio != 1.0f)
					{
						in1 = PIN(power(input, mag_ratio), 0.0f, 1.0f);
					}
				}
			}

			real const *values = internal->get_data() + 8;
			real_vector4d t_vector = { in1, in1, in1, 1.0f };
			t_vector.j *= in1;
			t_vector.i *= t_vector.j;
			result = values[0] * t_vector.i + values[1] * t_vector.j + values[2] * t_vector.k + values[3] * t_vector.l;

			if (TEST_FLAG(internal->m_flags, _function_flag_range_bit))
			{
				values += 12;

				if (internal->m_function_type == _function_type_spline2)
				{
					real_point2d const *p0 = get_control_point(1, 0);
					real_point2d const *p1 = get_control_point(1, 1);
					real_point2d const *p2 = get_control_point(1, 2);
					real_point2d const *p3 = get_control_point(1, 3);
					real mag_01 = square_root((p0->x - p1->x) * (p0->x - p1->x) + (p0->y - p1->y) * (p0->y - p1->y));
					real mag_23 = square_root((p2->x - p3->x) * (p2->x - p3->x) + (p2->y - p3->y) * (p2->y - p3->y));

					in1 = input;
					if (mag_23 > 0.0f)
					{
						real mag_ratio = mag_01 / mag_23;

						if (mag_ratio == 0.0f)
						{
							in1 = 1.0f;
						}
						else if (mag_ratio != 1.0f)
						{
							in1 = PIN(power(input, mag_ratio), 0.0f, 1.0f);
						}
					}

					t_vector.k = in1;
					t_vector.j = in1 * t_vector.k;
					t_vector.i = in1 * t_vector.j;
				}

				result = (1.0f - range) * result +
					(values[0] * t_vector.i + values[1] * t_vector.j + values[2] * t_vector.k + values[3] * t_vector.l) * range;
			}
		}
		break;
		}
	}

	profile_exit(function_evaluate_section);

	return PIN(result, 0.0f, 1.0f);
}

real c_function_definition::map_to_output_range(real normalized_output) const
{
	if (get_color_graph_type() == _function_color_graph_type_scalar)
	{
		real clamp_min = get_clamp_range_min();
		real clamp_max = get_clamp_range_max();

		return interpolate_linear(clamp_min, clamp_max, PIN(normalized_output, 0.0f, 1.0f));
	}
	else
	{
		return normalized_output;
	}
}

real c_function_definition::evaluate_and_map_to_output_range(real input, real range) const
{
	if (m_data.address && m_data.size > 0)
	{
		return map_to_output_range(evaluate(input, range));
	}
	else
	{
		return 0.0f;
	}
}

unsigned long c_function_definition::evaluate_color(real input) const
{
	unsigned long result = 0xFFFFFFFF;

	profile_enter(function_evaluate_color_section);

	if (m_data.address && m_data.size > 0)
	{
		s_function_definition_internal const *internal = get_internal(m_data.address);

		match_vassert(THIS_FILE, 465, internal->m_color_graph_type < k_function_color_graph_type_count,
			"c_function_definition::evaluate_color - invalid field type");

		if (internal->m_function_type != _function_type_constant ||
			(TEST_FLAG(internal->m_flags, _function_flag_range_bit) && internal->m_color_graph_type > _function_color_graph_type_one_color))
		{
			input = PIN(input, 0.0f, 1.0f);

			switch (internal->m_color_graph_type)
			{
			case _function_color_graph_type_scalar:
			{
				unsigned char intensity = (unsigned char)real_to_long_round(input * 255.0f);
				result = 0xFF000000 | (intensity << 16) | (intensity << 8) | intensity;
			}
			break;
			case _function_color_graph_type_one_color:
			{
				result = internal->m_colors[0];
			}
			break;
			case _function_color_graph_type_two_color:
			{
				byte_argb_color color0;
				byte_argb_color color1;

				color0.integer = internal->m_colors[0];
				color1.integer = internal->m_colors[3];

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
					color0.integer = internal->m_colors[0];
					color1.integer = internal->m_colors[1];
				}
				else
				{
					color0.integer = internal->m_colors[1];
					color1.integer = internal->m_colors[3];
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

				color0.integer = internal->m_colors[color_index];
				color1.integer = internal->m_colors[color_index + 1];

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
			result = internal->m_colors[0];
		}
	}

	profile_exit(function_evaluate_color_section);

	return result;
}

void c_function_definition::evaluate_color(real input, real_rgb_color *out_color) const
{
	match_assert(THIS_FILE, 587, out_color);

	if (m_data.address && m_data.size > 0)
	{
		unsigned long color = evaluate_color(input);
		pixel32_to_real_rgb_color(color, out_color);
	}
	else
	{
		*out_color = global_real_argb_white->rgb;
	}
}

bool c_function_definition::get_ranged(void) const
{
	s_function_definition_internal const *internal = get_internal(m_data.address);

	return TEST_FLAG(internal->m_flags, _function_flag_range_bit);
}

unsigned char c_function_definition::get_function_type(void) const
{
	s_function_definition_internal const *internal = get_internal(m_data.address);

	return internal->m_function_type;
}

real c_function_definition::get_clamp_range_min(void) const
{
	if (get_color_graph_type() == _function_color_graph_type_scalar)
	{
		s_function_definition_internal const *internal = get_internal(m_data.address);

		return internal->m_clamp_range_min;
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
		s_function_definition_internal const *internal = get_internal(m_data.address);

		return internal->m_clamp_range_max;
	}
	else
	{
		return 1.0f;
	}
}

unsigned char c_function_definition::get_color_graph_type(void) const
{
	s_function_definition_internal const *internal = get_internal(m_data.address);

	return internal->m_color_graph_type;
}

unsigned char c_function_definition::get_control_point_count(unsigned char graph_index) const
{
	s_function_definition_internal const *internal = get_internal(m_data.address);

	match_vassert(THIS_FILE, 657, graph_index < k_maximum_graph_count,
		"c_function_definition::get_control_point_count - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_linear:
		return 2;
	case _function_type_linear_key:
		return 4;
	case _function_type_spline:
	case _function_type_spline2:
		return 4;
	case _function_type_multi_linear_key:
	case _function_type_multi_spline:
		return internal->m_control_point_count[graph_index];
	default:
		return 0;
	}
}

real_point2d const *c_function_definition::get_control_point(unsigned char graph_index, unsigned char point_index) const
{
	s_function_definition_internal const *internal = get_internal(m_data.address);

	match_vassert(THIS_FILE, 688, point_index < get_control_point_count(graph_index),
		"c_function_definition::get_control_point - passed invalid point");

	switch (internal->m_function_type)
	{
	case _function_type_linear:
	case _function_type_linear_key:
	case _function_type_multi_linear_key:
	case _function_type_spline:
	case _function_type_multi_spline:
	case _function_type_spline2:
	{
		s_function_definition_internal const *internal = get_internal(m_data.address);

		return (real_point2d const *)(internal->get_data() +
			g_constant_count_by_function_type[internal->m_function_type] * graph_index + point_index * 2);
	}
	default:
		return NULL;
	}
}
