/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#ifdef TAG_BUILD
#include "editor/function_editor_definitions.h"
#endif
#include "math/function_definitions.h"
#include "math/periodic_functions.h"

#include <windows.h>
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "..\\math\\function_definitions.cpp"

/* as in ntstatus.h, which windows.h leaves out */
#define STATUS_UNSUCCESSFUL 0xC0000001

enum
{
	_function_flag_range_bit = 0,

	/* the flags of a tag have the type of the colors in the upper half */
	NUMBER_OF_MAPPING_FUNCTION_FLAGS = 8,

	k_kilo = 1024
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

#ifdef TAG_BUILD

/* a function as it was before its values moved into the block of bytes */
struct s_function_definition_v1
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
	tag_block m_values;
};

struct s_single_scalar_function_definition
{
	real input;
	c_function_definition scalar;
	byte unused[16];
};

#endif

/* ---------- prototypes */

inline s_function_definition_internal *get_internal(void *data);
__forceinline unsigned long blend_pixel32s(real blend_amount, unsigned long color0, unsigned long color1);

/* ---------- globals */

#ifdef TAG_BUILD

static c_function_default_scalar_editor scalar_function_editor(scalar_function_struct.struct_block_definition);
static c_function_default_color_editor color_function_editor(color_function_struct.struct_block_definition);
static c_function_default_scalar_editor single_scalar_function_editor(g_single_scalar_function_evaluation_struct.struct_block_definition);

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
	"multi spline",
	"exponent",
	"spline2"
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

GLOBAL_TAG_BLOCK(byte_block, k_kilo, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "Value" },
	FIELD_TERMINATOR
};

static tag_field function_definition_fields_v1[] =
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

static tag_field function_definition_fields_v2[] =
{
	FIELD_CUSTOM('hide'),
	{ _field_block, "data", &byte_block },
	FIELD_CUSTOM('edih'),
	FIELD_TERMINATOR
};

static tag_field_set mapping_function_field_sets[] =
{
	TAG_FIELD_SET(function_definition_fields_v1, 0, c_function_definition::convert_v1, sizeof(s_function_definition_v1)),
	TAG_FIELD_SET(function_definition_fields_v2, 0, NULL, sizeof(c_function_definition))
};

TAG_BLOCK_DEFINITION(mapping_function_block, "mapping_function", 1, mapping_function_field_sets, c_function_definition::postprocess, NULL, c_function_definition::initialize_element, NULL, NULL);

tag_struct_definition mapping_function = { "mapping_function", 'MAPP', "Mapping", &mapping_function_block };

GLOBAL_TAG_STRUCT(scalar_function_struct, 'SCFN', "", sizeof(c_function_definition))
{
	{ _field_custom, "function", &scalar_function_editor, 'fned' },
	{ _field_struct, "function", &mapping_function },
	FIELD_TERMINATOR
};

GLOBAL_TAG_STRUCT(color_function_struct, 'CLFN', "", sizeof(c_function_definition))
{
	{ _field_custom, "function", &color_function_editor, 'fned' },
	{ _field_struct, "function", &mapping_function },
	FIELD_TERMINATOR
};

GLOBAL_TAG_STRUCT(g_single_scalar_function_evaluation_struct, 'SSFE', "", sizeof(s_single_scalar_function_definition))
{
	{ _field_real, "input" },
	{ _field_custom, "scalar", &single_scalar_function_editor, 'fned' },
	{ _field_struct, "scalar", &mapping_function },
	FIELD_PAD(16),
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
	0, // _function_type_exponent
	4, // _function_type_spline2
};

#endif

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

#ifdef TAG_BUILD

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

static profile_section function_evaluate_section = { "function_evaluate", NONE, true };
static profile_section function_evaluate_color_section = { "function_evaluate_color", NONE, true };

/* ---------- public code */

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

	profile_enter(function_evaluate_section);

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

				real temp;
				real range_exponent = values[2];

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

					if (realcmp(mag_01_squared, 0.0f))
					{
						in1 = 1.0f;
					}
					else if (!realcmp(mag_01_squared, mag_23_squared))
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

						if (realcmp(mag_01_squared, 0.0f))
						{
							in1 = 1.0f;
						}
						else if (!realcmp(mag_01_squared, mag_23_squared))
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
	if (m_data.offset_from_base_address != NONE && m_data.count > 0)
	{
		return map_to_output_range(evaluate(input, range));
	}

	return 0.0f;
}

/* halo2.exe has these two functions without optimization */
#pragma optimize("", off)

__forceinline unsigned long blend_pixel32s(real blend_amount, unsigned long color0, unsigned long color1)
{
	static __declspec(align(16)) real Float_64_Times_256 = 64.0f * 256.0f;
	__int64 zero = 0;
	__int64 one = 0x0001000100010001;

	/* color0 + (color1 - color0) * blend_amount for the four channels, rounded */
	__asm
	{
		movd mm0, color0
		movd mm1, color1
		punpcklbw mm0, zero
		punpcklbw mm1, zero
		movss xmm2, blend_amount
		mulss xmm2, Float_64_Times_256
		cvtps2pi mm2, xmm2
		pshufw mm2, mm2, 0
		psubw mm1, mm0
		psllw mm1, 3
		pmulhw mm1, mm2
		paddw mm1, one
		psraw mm1, 1
		paddw mm0, mm1
		packuswb mm0, mm0
		movd eax, mm0
		emms
	}
}

unsigned long c_function_definition::evaluate_color(real input) const
{
	unsigned long result = 0xFFFFFFFF;

	profile_enter(function_evaluate_color_section);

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

				result = blend_pixel32s(input, color0, color1);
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

				result = blend_pixel32s(input, color0, color1);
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

				result = blend_pixel32s(input, color0, color1);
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

#ifdef TAG_BUILD

static long get_true_color_index(long color_graph_type, long color_index)
{
	match_assert(THIS_FILE, 811, IN_RANGE(color_graph_type, 0, c_function_definition::k_function_color_graph_type_count-1));
	match_assert(THIS_FILE, 812, IN_RANGE(color_index, 0, c_function_definition::k_maximum_colors_per_function_field-1));

	return g_true_color_indices[color_graph_type][color_index];
}

/* true if neither the input nor the range changes what the function gives */
bool c_function_definition::is_constant(void) const
{
	bool result = false;
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));
	match_assert(THIS_FILE, 823, internal);
	real const *values = internal->get_data();

	switch (internal->m_function_type)
	{
	case _function_type_identity:
		break;
	case _function_type_constant:
	{
		result = result || !get_ranged();
	}
	break;
	case _function_type_transition:
	{
		bool constant = realcmp(values[1], values[0]);
		if (get_ranged() && constant)
		{
			real value = values[1];

			values += 2;
			constant = realcmp(values[1], values[0]);
			constant = constant && realcmp(values[1], value);
		}
		result = result || constant;
	}
	break;
	case _function_type_exponent:
	{
		bool constant = realcmp(values[1], values[0]);
		if (get_ranged() && constant)
		{
			real value = values[1];

			values += 3;
			constant = realcmp(values[1], values[0]);
			constant = constant && realcmp(values[1], value);
		}
		result = result || constant;
	}
	break;
	case _function_type_periodic:
	{
		bool constant_range = realcmp(values[3], values[2]);
		bool constant_function = internal->m_function_index[0] == _periodic_function_one || internal->m_function_index[0] == _periodic_function_zero;

		if (get_ranged())
		{
			real value = values[3];

			values += 4;
			constant_range = constant_range && realcmp(values[3], values[2]);
			constant_function = constant_function && (internal->m_function_index[1] == _periodic_function_one || internal->m_function_index[1] == _periodic_function_zero);
			constant_range = constant_range && realcmp(values[3], value);
		}
		result = result || constant_range || constant_function;
	}
	break;
	case _function_type_linear:
	{
		bool constant = realcmp(values[4], 0.0f);
		if (get_ranged() && constant)
		{
			real value = values[5];

			values += 6;
			constant = realcmp(values[4], 0.0f);
			constant = constant && realcmp(value, values[5]);
		}
		result = result || constant;
	}
	break;
	case _function_type_linear_key:
	{
		bool constant = realcmp(values[17], 0.0f) && realcmp(values[18], 0.0f) && realcmp(values[19], 0.0f);
		if (get_ranged() && constant)
		{
			real value = values[16];

			values += 20;
			constant = realcmp(values[17], 0.0f) && realcmp(values[18], 0.0f) && realcmp(values[19], 0.0f);
			constant = constant && realcmp(value, values[16]);
		}
		result = result || constant;
	}
	break;
	}

	switch (internal->m_color_graph_type)
	{
	case _function_color_graph_type_scalar:
	{
		result = result || realcmp(internal->m_clamp_range_min, internal->m_clamp_range_max);
	}
	break;
	case _function_color_graph_type_one_color:
	{
		result = true;
	}
	break;
	case _function_color_graph_type_two_color:
	{
		result = result || internal->m_colors[0] == internal->m_colors[3];
	}
	break;
	case _function_color_graph_type_three_color:
	{
		result = result || (internal->m_colors[0] == internal->m_colors[3] && internal->m_colors[0] == internal->m_colors[1]);
	}
	break;
	case _function_color_graph_type_four_color:
	{
		result = result || (internal->m_colors[0] == internal->m_colors[3] && internal->m_colors[0] == internal->m_colors[1]
			&& internal->m_colors[0] == internal->m_colors[2]);
	}
	break;
	}

	return result;
}

void c_function_definition::dispose(void)
{
	tag_block_resize(&m_data, 0);
}

unsigned char c_function_definition::get_graph_count(void) const
{
	return get_ranged() ? 2 : 1;
}

unsigned char c_function_definition::get_color_count(void) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));
	match_assert(THIS_FILE, 979, internal);
	unsigned char result = 0;

	if (internal->m_color_graph_type > _function_color_graph_type_scalar)
	{
		result = internal->m_function_type == _function_type_constant && !get_ranged() ? 1 : internal->m_color_graph_type;
	}

	return result;
}

unsigned long c_function_definition::get_color(unsigned char color_index) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));
	long true_color_index;

	match_assert(THIS_FILE, 996, internal);

	true_color_index = get_true_color_index(internal->m_color_graph_type, color_index);

	match_vassert(THIS_FILE, 999, true_color_index < k_maximum_colors_per_function_field,
		"c_function_definition::get_color - invalid color index");

	return internal->m_colors[true_color_index];
}

real c_function_definition::get_constant(unsigned char graph_index) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1010, internal);

	match_vassert(THIS_FILE, 1011, graph_index < k_maximum_graph_count,
		"c_function_definition::get_constant - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_constant:
	{
		return internal->m_constants[graph_index];
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1021, false,
			"c_function_definition::get_constant() - can only be used with constant functions");
		return 0.0f;
	}
	break;
	}
}

unsigned char c_function_definition::get_function_index(unsigned char graph_index) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1030, internal);

	match_vassert(THIS_FILE, 1032, graph_index < k_maximum_graph_count,
		"c_function_definition::get_function_index - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_transition:
	{
		return internal->m_function_index[graph_index];
	}
	break;
	case _function_type_periodic:
	{
		return internal->m_function_index[graph_index];
	}
	default:
	{
		match_vassert(THIS_FILE, 1046, false,
			"c_function_definition::get_function_index() - can only be used with transition or periodic functions");
		return 0;
	}
	break;
	}
}

unsigned char c_function_definition::get_function_index_max(void) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1054, internal);

	switch (internal->m_function_type)
	{
	case _function_type_transition:
	{
		return k_transition_functions_count - 1;
	}
	break;
	case _function_type_periodic:
	{
		return k_periodic_functions_count - 1;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1065, false,
			"c_function_definition::get_function_index() - can only be used with transition or periodic functions");
		return 0;
	}
	break;
	}
}

real c_function_definition::get_frequency(unsigned char graph_index) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1074, internal);

	match_vassert(THIS_FILE, 1076, graph_index < k_maximum_graph_count,
		"c_function_definition::get_frequency - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_periodic:
	{
		return internal->get_data()[graph_index * 4];
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1085, false,
			"c_function_definition::get_frequency() - can only be used with periodic functions");
		return 0.0f;
	}
	break;
	}
}

real c_function_definition::get_phase(unsigned char graph_index) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1094, internal);

	match_vassert(THIS_FILE, 1095, graph_index < k_maximum_graph_count,
		"c_function_definition::get_phase - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_periodic:
	{
		return internal->get_data()[graph_index * 4 + 1];
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1104, false,
			"c_function_definition::get_phase() - can only be used with periodic functions");
		return 0.0f;
	}
	break;
	}
}

real c_function_definition::get_amplitude_range_min(unsigned char graph_index) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1113, internal);

	match_vassert(THIS_FILE, 1115, graph_index < k_maximum_graph_count,
		"c_function_definition::get_amplitude_range_min - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_transition:
	{
		return internal->get_data()[graph_index * 2];
	}
	break;
	case _function_type_exponent:
	{
		return internal->get_data()[graph_index * 3];
	}
	break;
	case _function_type_periodic:
	{
		return internal->get_data()[graph_index * 4 + 2];
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1129, false,
			"c_function_definition::get_amplitude_range_min() - can only be used with transition and periodic functions");
		return 0.0f;
	}
	break;
	}
}

real c_function_definition::get_amplitude_range_max(unsigned char graph_index) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1137, internal);

	match_vassert(THIS_FILE, 1138, graph_index < k_maximum_graph_count,
		"c_function_definition::get_amplitude_range_max - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_transition:
	{
		return internal->get_data()[graph_index * 2 + 1];
	}
	break;
	case _function_type_exponent:
	{
		return internal->get_data()[graph_index * 3 + 1];
	}
	break;
	case _function_type_periodic:
	{
		return internal->get_data()[graph_index * 4 + 3];
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1152, false,
			"c_function_definition::get_amplitude_range_max() - can only be used with transition and periodic functions");
		return 0.0f;
	}
	break;
	}
}

real c_function_definition::get_exponent(unsigned char graph_index) const
{
	s_function_definition_internal const *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1161, internal);

	match_vassert(THIS_FILE, 1163, graph_index < k_maximum_graph_count,
		"c_function_definition::get_exponent - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_exponent:
	{
		return internal->get_data()[graph_index * 3 + 2];
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1171, false,
			"c_function_definition::get_exponent() - can only be used with exponent functions");
		return 0.0f;
	}
	break;
	}
}

void c_function_definition::verify_data(void)
{
	if (m_data.count < sizeof(s_function_definition_internal))
	{
		tag_block_resize(&m_data, sizeof(s_function_definition_internal));
	}
}

void c_function_definition::set_function_type(unsigned char function_type)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1190, internal);

	if (function_type >= k_function_type_count)
	{
		RaiseException(STATUS_UNSUCCESSFUL, 0, 0, NULL);
	}

	if (internal->m_function_type != function_type || m_data.count != sizeof(s_function_definition_internal) + k_maximum_graph_count * g_constant_count_by_function_type[function_type] * sizeof(real))
	{
		internal->m_function_type = function_type;
		tag_block_resize(&m_data, sizeof(s_function_definition_internal) + k_maximum_graph_count * g_constant_count_by_function_type[function_type] * sizeof(real));
		calc_default_values();
	}
}

void c_function_definition::set_ranged(bool ranged)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1214, internal);

	SET_FLAG(internal->m_flags, _function_flag_range_bit, ranged);
}

void c_function_definition::set_color_graph_type(unsigned char color_graph_type)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1223, internal);

	match_vassert(THIS_FILE, 1225, color_graph_type < k_function_color_graph_type_count,
		"c_function_definition::set_color_graph_type - invalid type passed in");

	internal->m_color_graph_type = color_graph_type;
}

void c_function_definition::set_color(unsigned char color_index, unsigned long color)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1233, internal);

	long true_color_index = get_true_color_index(internal->m_color_graph_type, color_index);

	match_vassert(THIS_FILE, 1236, true_color_index < k_maximum_colors_per_function_field,
		"c_function_definition::set_color - invalid color index");

	internal->m_colors[true_color_index] = color;
}

void c_function_definition::set_clamp_range_min(real clamp_range_min)
{
	verify_data();

	if (get_color_graph_type() == _function_color_graph_type_scalar)
	{
		s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

		internal->m_clamp_range_min = clamp_range_min;
	}
}

void c_function_definition::set_clamp_range_max(real clamp_range_max)
{
	verify_data();

	if (get_color_graph_type() == _function_color_graph_type_scalar)
	{
		s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

		internal->m_clamp_range_max = clamp_range_max;
	}
}

void c_function_definition::set_constant(unsigned char graph_index, real constant)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1271, internal);

	match_vassert(THIS_FILE, 1273, graph_index < k_maximum_graph_count,
		"c_function_definition::set_constant - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_constant:
	{
		internal->m_constants[graph_index] = constant;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1283, false,
			"c_function_definition::set_constant() - can only be used with constant functions");
	}
	break;
	}
}

void c_function_definition::set_function_index(unsigned char graph_index, unsigned char function_index)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1295, internal);

	match_vassert(THIS_FILE, 1297, graph_index < k_maximum_graph_count,
		"c_function_definition::set_function_index - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_transition:
	{
		match_vassert(THIS_FILE, 1302, function_index < k_transition_functions_count,
			"c_function_definition::set_function_index - passed invalid function index");
		internal->m_function_index[graph_index] = PIN(function_index, 0, k_transition_functions_count - 1);
	}
	break;
	case _function_type_periodic:
	{
		match_vassert(THIS_FILE, 1306, function_index < k_periodic_functions_count,
			"c_function_definition::set_function_index - passed invalid function index");
		internal->m_function_index[graph_index] = PIN(function_index, 0, k_periodic_functions_count - 1);
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1310, false,
			"c_function_definition::set_function_index() - can only be used with transition or periodic functions");
	}
	break;
	}
}

void c_function_definition::set_frequency(unsigned char graph_index, real frequency)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1322, internal);

	match_vassert(THIS_FILE, 1324, graph_index < k_maximum_graph_count,
		"c_function_definition::set_frequency - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_periodic:
	{
		internal->get_data()[graph_index * 4] = frequency;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1333, false,
			"c_function_definition::set_frequency() - can only be used with periodic functions");
	}
	break;
	}
}

void c_function_definition::set_phase(unsigned char graph_index, real phase)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1345, internal);

	match_vassert(THIS_FILE, 1347, graph_index < k_maximum_graph_count,
		"c_function_definition::set_phase - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_periodic:
	{
		internal->get_data()[graph_index * 4 + 1] = phase;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1356, false,
			"c_function_definition::set_phase() - can only be used with periodic functions");
	}
	break;
	}
}

void c_function_definition::set_amplitude_range_min(unsigned char graph_index, real amplitude_range_min)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1368, internal);

	match_vassert(THIS_FILE, 1370, graph_index < k_maximum_graph_count,
		"c_function_definition::set_amplitude_range_min - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_transition:
	{
		internal->get_data()[graph_index * 2] = amplitude_range_min;
	}
	break;
	case _function_type_exponent:
	{
		internal->get_data()[graph_index * 3] = amplitude_range_min;
	}
	break;
	case _function_type_periodic:
	{
		internal->get_data()[graph_index * 4 + 2] = amplitude_range_min;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1384, false,
			"c_function_definition::set_amplitude_range_min() - can only be used with transition and periodic functions");
	}
	break;
	}
}

void c_function_definition::set_amplitude_range_max(unsigned char graph_index, real amplitude_range_max)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1395, internal);

	match_vassert(THIS_FILE, 1397, graph_index < k_maximum_graph_count,
		"c_function_definition::set_amplitude_range_max - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_transition:
	{
		internal->get_data()[graph_index * 2 + 1] = amplitude_range_max;
	}
	break;
	case _function_type_exponent:
	{
		internal->get_data()[graph_index * 3 + 1] = amplitude_range_max;
	}
	break;
	case _function_type_periodic:
	{
		internal->get_data()[graph_index * 4 + 3] = amplitude_range_max;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1411, false,
			"c_function_definition::set_amplitude_range_max() - can only be used with transition and periodic functions");
	}
	break;
	}
}

void c_function_definition::set_exponent(unsigned char graph_index, real exponent)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_assert(THIS_FILE, 1423, internal);

	match_vassert(THIS_FILE, 1425, graph_index < k_maximum_graph_count,
		"c_function_definition::set_amplitude_range_max - passed out of range graph_index");

	switch (internal->m_function_type)
	{
	case _function_type_exponent:
	{
		internal->get_data()[graph_index * 3 + 2] = exponent;
	}
	break;
	default:
	{
		match_vassert(THIS_FILE, 1433, false,
			"c_function_definition::set_exponent() - can only be used with exponent functions");
	}
	break;
	}
}

void c_function_definition::set_control_point_x(unsigned char graph_index, unsigned char point_index, real x)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_vassert(THIS_FILE, 1446, graph_index < k_maximum_graph_count,
		"c_function_definition::set_control_point_x - passed out of range graph_index");
	match_vassert(THIS_FILE, 1447, point_index < get_control_point_count(graph_index),
		"c_function_definition::set_control_point_x - passed invalid point_index");

	switch (internal->m_function_type)
	{
	case _function_type_linear_key:
	{
		if (point_index > 0 && point_index < 3)
		{
			long value_index = graph_index * 20 + point_index * 2;

			internal->get_data()[value_index] = PIN(x, internal->get_data()[value_index - 2], internal->get_data()[value_index + 2]);
		}
	}
	break;
	case _function_type_spline:
	case _function_type_spline2:
	{
		if (point_index > 0 && point_index < 3)
		{
			long value_index = graph_index * 12 + point_index * 2;
			long previous_index = graph_index * 12;
			long next_index = previous_index + 6;

			internal->get_data()[value_index] = PIN(x, internal->get_data()[previous_index], internal->get_data()[next_index]);
		}
	}
	break;
	case _function_type_multi_linear_key:
	{
		if (point_index > 0 && point_index < internal->m_control_point_count[graph_index] - 1)
		{
			long value_index = graph_index * 32 + point_index * 2;

			internal->get_data()[value_index] = PIN(x, internal->get_data()[value_index - 2], internal->get_data()[value_index + 2]);
		}
	}
	break;
	case _function_type_multi_spline:
	{
		if (point_index > 0 && point_index < internal->m_control_point_count[graph_index] - 1)
		{
			long value_index = graph_index * 4 + point_index * 2;
			long previous_index = graph_index * 12 + point_index / 3 * 3 * 2;
			long next_index = previous_index + 6;

			internal->get_data()[value_index] = PIN(x, internal->get_data()[previous_index], internal->get_data()[next_index]);
		}
	}
	break;
	}
}

void c_function_definition::set_control_point_y(unsigned char graph_index, unsigned char point_index, real y)
{
	verify_data();

	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	match_vassert(THIS_FILE, 1501, graph_index < k_maximum_graph_count,
		"c_function_definition::set_control_point_y - passed out of range graph_index");
	match_vassert(THIS_FILE, 1502, point_index < get_control_point_count(graph_index),
		"c_function_definition::set_control_point_y - passed invalid point_index");

	switch (internal->m_function_type)
	{
	case _function_type_linear:
	case _function_type_linear_key:
	case _function_type_multi_linear_key:
	case _function_type_spline:
	case _function_type_multi_spline:
	case _function_type_spline2:
	{
		long value_index = graph_index * g_constant_count_by_function_type[internal->m_function_type] + point_index * 2 + 1;

		internal->get_data()[value_index] = y;
	}
	break;
	}
}

int c_function_definition::insert_control_point(unsigned char graph_index, real x)
{
	verify_data();

	match_vassert(THIS_FILE, 1527, graph_index < k_maximum_graph_count,
		"c_function_definition::set_control_point_y - passed out of range graph_index");

	return NONE;
}

void c_function_definition::delete_control_point(unsigned char graph_index, unsigned char point_index)
{
}

void c_function_definition::initialize_element(c_function_definition *element)
{
	c_function_definition *function = element;

	function->verify_data();
}

/* works out the constants that evaluate() needs from the control points */
void c_function_definition::postprocess(void)
{
	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	for (long graph_index = 0; graph_index < k_maximum_graph_count; graph_index++)
	{
		match_assert(THIS_FILE, 1677, internal);

		real *values = internal->get_data();

		match_assert(THIS_FILE, 1680, internal->m_function_type >= 0 && internal->m_function_type < _countof( g_constant_count_by_function_type ));
		values += g_constant_count_by_function_type[internal->m_function_type] * graph_index;

		switch (internal->m_function_type)
		{
		case _function_type_linear:
		{
			values[4] = values[3] - values[1];
			values[5] = values[1];
		}
		break;
		case _function_type_linear_key:
		{
			real_point2d const *point1 = (real_point2d const *)&values[2];
			real_point2d const *point2 = point1 + 1;
			real_point2d const *point3 = point2 + 1;
			real *input_bias = &values[8];
			real *input_scale = &values[12];
			real *output_weights = &values[16];

			input_bias[0] = -1.0f;
			input_bias[1] = 0.0f;
			input_bias[2] = point1->x;
			input_bias[3] = point2->x;
			input_scale[0] = 1.0f;
			input_scale[1] = point1->x > 0.0f ? 1.0f / point1->x : 0.0f;
			input_scale[2] = point2->x > point1->x ? 1.0f / (point2->x - point1->x) : 0.0f;
			input_scale[3] = point2->x < 1.0f ? 1.0f / (1.0f - point2->x) : 0.0f;
			output_weights[0] = values[1];
			output_weights[1] = point1->y - values[1];
			output_weights[2] = point2->y - point1->y;
			output_weights[3] = point3->y - point2->y;
		}
		break;
		case _function_type_spline:
		case _function_type_spline2:
		{
			real y0 = values[1];
			real y1 = values[7];
			real dx0 = values[2];
			real y2 = values[3];
			real slope0 = dx0 > k_real_epsilon ? (y2 - y0) / dx0 : 0.0f;
			real dx1 = 1.0f - values[4];
			real y3 = values[5];
			real slope1 = dx1 > k_real_epsilon ? (y1 - y3) / dx1 : 0.0f;

			values[8] = 2.0 * y0 - 2.0 * y1 + slope0 + slope1;
			values[9] = y0 * -3.0f + y1 * 3.0f - 2.0 * slope0 - slope1;
			values[10] = slope0;
			values[11] = y0;
		}
		break;
		}
	}
}

void c_function_definition::calc_default_values(void)
{
	s_function_definition_internal *internal = get_internal(tag_block_get_address(&m_data));

	for (long graph_index = 0; graph_index < k_maximum_graph_count; graph_index++)
	{
		match_assert(THIS_FILE, 1795, internal);

		real *values = internal->get_data();

		match_assert(THIS_FILE, 1799, internal->m_function_type >= 0 && internal->m_function_type < _countof( g_constant_count_by_function_type ));
		values += g_constant_count_by_function_type[internal->m_function_type] * graph_index;

		switch (internal->m_function_type)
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
			internal->m_function_index[graph_index] = 0;
		}
		break;
		case _function_type_exponent:
		{
			values[0] = 0.0f;
			values[1] = 1.0f;
			values[2] = 5.0f;
			internal->m_function_index[graph_index] = 0;
		}
		break;
		case _function_type_periodic:
		{
			values[0] = 1.0f;
			values[1] = 0.0f;
			values[2] = 0.0f;
			values[3] = 1.0f;
			internal->m_function_index[graph_index] = 0;
		}
		break;
		case _function_type_linear:
		case _function_type_linear_key:
		{
			real point_spacing = 1.0f / (g_control_point_count_by_function_type[internal->m_function_type] - 1);

			for (long point_index = 0; point_index < g_control_point_count_by_function_type[internal->m_function_type]; point_index++)
			{
				values[0] = point_index * point_spacing;
				values[1] = 1.0f;
				values += 2;
			}
		}
		break;
		case _function_type_multi_linear_key:
		case _function_type_multi_spline:
		{
			internal->m_control_point_count[graph_index] = 0;
		}
		break;
		case _function_type_spline:
		case _function_type_spline2:
		{
			internal->m_control_point_count[graph_index] = 4;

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
			values += 2;
		}
		break;
		}
	}

	postprocess();
}

void c_function_definition::initialize(void)
{
	tag_block_initialize(&m_data, &byte_block);
	postprocess();
}

void c_function_definition::move(c_function_definition *source)
{
	tag_block_move(&m_data, &source->m_data);
	m_data.definition = source->m_data.definition;
}

void c_function_definition::duplicate(c_function_definition const *source)
{
	tag_block_resize(&m_data, 0);
	duplicate_recursive_tag_block_elements(&source->m_data, &m_data);
	verify_data();
}

bool c_function_definition::postprocess(long tag_index, void *element, bool for_editing)
{
	c_function_definition *function = (c_function_definition *)element;

	if (function->m_data.offset_from_base_address == NONE)
	{
		return false;
	}

	__try
	{
		function->set_function_type(function->get_function_type());
		function->postprocess();
	}
	__except (GetExceptionCode() == STATUS_UNSUCCESSFUL)
	{
		return false;
	}

	return true;
}

/* the values were floats in a block of their own */
bool c_function_definition::convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements,
	tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	c_function_definition *function = (c_function_definition *)new_elements;
	s_function_definition_v1 *old_function = (s_function_definition_v1 *)old_elements;
	s_function_definition_internal *internal;

	match_assert(THIS_FILE, 2088, old_fields==function_definition_fields_v1);
	match_assert(THIS_FILE, 2089, new_fields==function_definition_fields_v2);
	match_assert(THIS_FILE, 2090, old_element_size==sizeof(s_function_definition_v1));
	match_assert(THIS_FILE, 2091, new_element_size==sizeof(c_function_definition));

	if (old_function->m_function_type >= k_function_type_count)
	{
		return false;
	}

	function->set_function_type(old_function->m_function_type);

	if ((dword)function->m_data.count > sizeof(s_function_definition_internal) + old_function->m_values.count * sizeof(real))
	{
		return false;
	}

	internal = get_internal(tag_block_get_address(&function->m_data));
	internal->m_flags = old_function->m_flags;
	internal->m_color_graph_type = old_function->m_color_graph_type;
	csmemcpy(internal->m_colors, old_function->m_colors, sizeof(internal->m_colors));
	internal->m_clamp_range_min = old_function->m_clamp_range_min;
	internal->m_clamp_range_max = old_function->m_clamp_range_max;
	internal->m_function_index[0] = old_function->m_function_index[0];
	internal->m_function_index[1] = old_function->m_function_index[1];
	csmemcpy(internal->get_data(), tag_block_get_address(&old_function->m_values), function->m_data.count - sizeof(s_function_definition_internal));
	tag_block_resize(&old_function->m_values, 0);

	return true;
}

#endif // TAG_BUILD
