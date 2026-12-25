#ifndef __FUNCTION_DEFINITIONS_H__
#define __FUNCTION_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

class c_function_definition
{
public:
	enum
	{
		k_maximum_colors_per_function_field = 4,
		k_maximum_graph_count = 2,
	};

	enum e_function_type
	{
		_function_type_identity = 0,
		_function_type_constant,
		_function_type_transition,
		_function_type_periodic,
		_function_type_linear,
		_function_type_linear_key,
		_function_type_multi_linear_key,
		_function_type_spline,
		_function_type_multi_spline,
		_function_type_exponent,
		_function_type_spline2,
		k_function_type_count,
	};

	enum e_color_graph_type
	{
		_function_color_graph_type_scalar = 0,
		_function_color_graph_type_one_color,
		_function_color_graph_type_two_color,
		_function_color_graph_type_three_color,
		_function_color_graph_type_four_color,
		k_function_color_graph_type_count,
	};

	real evaluate(real input, real range) const;
	real map_to_output_range(real normalized_output) const;
	real evaluate_and_map_to_output_range(real input, real range) const;
	unsigned long evaluate_color(real input) const;
	void evaluate_color(real input, real_rgb_color *out_color) const;
	bool get_ranged(void) const;
	unsigned char get_function_type(void) const;
	real get_clamp_range_min(void) const;
	real get_clamp_range_max(void) const;
	unsigned char get_color_graph_type(void) const;
	unsigned char get_control_point_count(unsigned char graph_index) const;
	real_point2d const *get_control_point(unsigned char graph_index, unsigned char point_index) const;

private:
	tag_data m_data;
};

#endif // __FUNCTION_DEFINITIONS_H__
