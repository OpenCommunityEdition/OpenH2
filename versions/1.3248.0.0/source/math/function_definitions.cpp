#define CSERIES_ASSERT_ACTION_LOOP
#include "math/function_definitions.h"
#include "tag_files/tag_groups.h"
#include "math/periodic_functions.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\function_definitions.cpp"

#define TEST_FLAG(flags, bit) ((flags) & FLAG(bit))

void profile_enter(wchar_t const *name);
void profile_exit(void);
extern real_argb_color const *global_real_argb_white;

enum
{
	_function_flag_range_bit = 0
};

inline long real_to_long_floor(real x)
{
	long shift = 23 - (((*(long *)&x & 0x7FFFFFFF) >> 23) - 127);
	long result;

	result = ((*(long *)&x & 0x7FFFFF) | 0x800000) >> shift;

	result = (result ^ (*(long *)&x >> 31)) - (*(long *)&x >> 31);
	result &= ~((((*(long *)&x & 0x7FFFFFFF) >> 23) - 127) >> 31);
	if (*(long *)&x & 0x7FFFFFFF)
	{
		result -= (*(long *)&x >> 31)
			&& (((((*(long *)&x & 0x7FFFFFFF) >> 23) - 127) >> 31) || ((*(long *)&x & 0x7FFFFF) & ((1 << shift) - 1)));
	}

	return result;
}

inline bool function_real_near_equal(real a, real b)
{
	return (real)fabs(a - b) < k_real_epsilon;
}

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
		real m_constants[c_function_definition::k_maximum_graph_count];
		struct
		{
			real m_clamp_range_min;
			real m_clamp_range_max;
		};
	};

	real const *get_data(void) const;
	real *get_data(void);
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
	3, // _function_type_exponent
	12, // _function_type_spline2
};

inline real const *s_function_definition_internal::get_data(void) const
{
	return (real const *)(this + 1);
}

inline real *s_function_definition_internal::get_data(void)
{
	return (real *)(this + 1);
}

inline s_function_definition_internal *get_internal(void *data)
{
	return (s_function_definition_internal *)data;
}

real c_function_definition::evaluate(real input, real range) const
{
	real result = 0.0f;

	profile_enter(L"function_evaluate");

	if (m_data.offset_from_base_address != NONE && m_data.count > 0)
	{
		s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));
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

			if (function_real_near_equal(exponent, 0.0f) || (exponent < 0.0f && function_real_near_equal(input, 0.0f)))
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

				real temp;
				real range_exponent = values[2];

				if (function_real_near_equal(range_exponent, 0.0f) || (range_exponent < 0.0f && function_real_near_equal(input, 0.0f)))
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
		case _function_type_multi_linear_key:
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

				match_assert(THIS_FILE, 356, p0 && p1 && p2 && p3);

				real mag_23_squared = (p2->x - p3->x) * (p2->x - p3->x) + (p2->y - p3->y) * (p2->y - p3->y);

				if (mag_23_squared > 0.0001f)
				{
					real mag_01_squared = (p0->x - p1->x) * (p0->x - p1->x) + (p0->y - p1->y) * (p0->y - p1->y);

					if (function_real_near_equal(mag_01_squared, 0.0f))
					{
						in1 = 1.0f;
					}
					else if (!function_real_near_equal(mag_01_squared, mag_23_squared))
					{
						real mag_01 = approximate_square_root(mag_01_squared);
						real one_over_mag_23 = approximate_reciprocal_square_root(mag_23_squared);
						real mag_ratio = mag_01 * one_over_mag_23;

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
					real mag_23_squared = (p2->x - p3->x) * (p2->x - p3->x) + (p2->y - p3->y) * (p2->y - p3->y);

					if (mag_23_squared > 0.0001f)
					{
						real mag_01_squared = (p0->x - p1->x) * (p0->x - p1->x) + (p0->y - p1->y) * (p0->y - p1->y);

						if (function_real_near_equal(mag_01_squared, 0.0f))
						{
							in1 = 1.0f;
						}
						else if (!function_real_near_equal(mag_01_squared, mag_23_squared))
						{
							real mag_01 = approximate_square_root(mag_01_squared);
							real one_over_mag_23 = approximate_reciprocal_square_root(mag_23_squared);
							real mag_ratio = mag_01 * one_over_mag_23;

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

	profile_exit();

	return PIN(result, 0.0f, 1.0f);
}

real c_function_definition::map_to_output_range(real normalized_output) const
{
	if (get_color_graph_type() == _function_color_graph_type_scalar)
	{
		real clamp_min = get_clamp_range_min();
		real clamp_max = get_clamp_range_max();

		normalized_output = PIN(normalized_output, 0.0f, 1.0f);
		return interpolate_linear(clamp_min, clamp_max, normalized_output);
	}
	else
	{
		return normalized_output;
	}
}

real c_function_definition::evaluate_and_map_to_output_range(real input, real range) const
{
	if (m_data.offset_from_base_address != NONE && m_data.count > 0)
	{
		return map_to_output_range(evaluate(input, range));
	}

	return 0.0f;
}

// The July DLL retains the unoptimized assertion loops and stack locals in evaluate_color.
#pragma optimize("", off)

unsigned long c_function_definition::evaluate_color(real input) const
{
	unsigned long result = 0xFFFFFFFF;

	profile_enter(L"function_evaluate_color");

	if (m_data.offset_from_base_address != NONE && m_data.count > 0)
	{
		s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

		match_assert(THIS_FILE, 545, internal);
		match_vassert(THIS_FILE, 546, internal->m_color_graph_type < k_function_color_graph_type_count,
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
				unsigned long color0 = internal->m_colors[0];
				unsigned long color1 = internal->m_colors[3];

				byte_argb_color a, b;
				a.integer = color0;
				b.integer = color1;
				a.n[0] = (unsigned char)real_to_long_round((1.0f - input) * a.n[0] + input * b.n[0]);
				a.n[1] = (unsigned char)real_to_long_round((1.0f - input) * a.n[1] + input * b.n[1]);
				a.n[2] = (unsigned char)real_to_long_round((1.0f - input) * a.n[2] + input * b.n[2]);
				a.n[3] = (unsigned char)real_to_long_round((1.0f - input) * a.n[3] + input * b.n[3]);
				result = a.integer;
			}
			break;
			case _function_color_graph_type_three_color:
			{
				unsigned long color0;
				unsigned long color1;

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
					color0 = internal->m_colors[0];
					color1 = internal->m_colors[1];
				}
				else
				{
					color0 = internal->m_colors[1];
					color1 = internal->m_colors[3];
				}

				byte_argb_color a, b;
				a.integer = color0;
				b.integer = color1;
				a.n[0] = (unsigned char)real_to_long_round((1.0f - input) * a.n[0] + input * b.n[0]);
				a.n[1] = (unsigned char)real_to_long_round((1.0f - input) * a.n[1] + input * b.n[1]);
				a.n[2] = (unsigned char)real_to_long_round((1.0f - input) * a.n[2] + input * b.n[2]);
				a.n[3] = (unsigned char)real_to_long_round((1.0f - input) * a.n[3] + input * b.n[3]);
				result = a.integer;
			}
			break;
			case _function_color_graph_type_four_color:
			{
				unsigned long color0;
				unsigned long color1;

				input *= 3.0;
				long color_index = real_to_long_floor(input);
				input -= color_index;
				if (color_index >= 3)
				{
					color_index = 2;
					input = 1.0f;
				}

				color0 = internal->m_colors[color_index];
				color1 = internal->m_colors[color_index + 1];

				byte_argb_color a, b;
				a.integer = color0;
				b.integer = color1;
				a.n[0] = (unsigned char)real_to_long_round((1.0f - input) * a.n[0] + input * b.n[0]);
				a.n[1] = (unsigned char)real_to_long_round((1.0f - input) * a.n[1] + input * b.n[1]);
				a.n[2] = (unsigned char)real_to_long_round((1.0f - input) * a.n[2] + input * b.n[2]);
				a.n[3] = (unsigned char)real_to_long_round((1.0f - input) * a.n[3] + input * b.n[3]);
				result = a.integer;
			}
			break;
			}
		}
		else
		{
			result = internal->m_colors[0];
		}
	}

	profile_exit();

	return result;
}

#pragma optimize("", on)

void c_function_definition::evaluate_color(real input, real_rgb_color *out_color) const
{
	match_assert(THIS_FILE, 668, out_color);

	if (m_data.offset_from_base_address != NONE && m_data.count > 0)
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
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 688, internal);

	return TEST_FLAG(internal->m_flags, _function_flag_range_bit);
}

unsigned char c_function_definition::get_function_type(void) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 695, internal);

	return internal->m_function_type;
}

real c_function_definition::get_clamp_range_min(void) const
{
	if (get_color_graph_type() == _function_color_graph_type_scalar)
	{
		s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));
		match_assert(THIS_FILE, 706, internal);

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
		s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));
		match_assert(THIS_FILE, 720, internal);

		return internal->m_clamp_range_max;
	}
	else
	{
		return 1.0f;
	}
}

unsigned char c_function_definition::get_color_graph_type(void) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 732, internal);

	return internal->m_color_graph_type;
}

unsigned char c_function_definition::get_control_point_count(unsigned char graph_index) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 742, internal);

	match_vassert(THIS_FILE, 744, graph_index < k_maximum_graph_count,
		"c_function_definition::get_control_point_count - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_linear:
		return 2;
		break;
	case _function_type_linear_key:
		return 4;
		break;
	case _function_type_spline:
	case _function_type_spline2:
		return 4;
		break;
	case _function_type_multi_linear_key:
	case _function_type_multi_spline:
		return internal->m_control_point_count[graph_index];
		break;
	default:
		return 0;
	}
}

real_point2d const *c_function_definition::get_control_point(unsigned char graph_index, unsigned char point_index) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_vassert(THIS_FILE, 775, point_index < get_control_point_count(graph_index),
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
		s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

		return (real_point2d const *)(internal->get_data() +
			g_constant_count_by_function_type[internal->m_function_type] * graph_index + point_index * 2);
	}
	break;
	default:
		return NULL;
	}
}
