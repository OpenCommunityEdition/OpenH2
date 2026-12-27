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
	unsigned long evaluate_color(real input) const;
	void evaluate_color(real input, real_rgb_color *out_color) const;
	real get_clamp_range_min(void) const;
	real get_clamp_range_max(void) const;
	unsigned char get_color_graph_type(void) const;

#ifdef TAG_BUILD
	bool get_ranged(void) const;
	void postprocess(void);
	void calc_default_values(void);
	void set_function_type(unsigned char function_type);

	static bool postprocess(long tag_index, void *element, bool for_editing);

	unsigned char get_function_type(void) const;
	unsigned char get_graph_count(void) const;
	unsigned char get_color_count(void) const;
	unsigned long get_color(unsigned char color_index) const;
	unsigned char get_function_index(unsigned char graph_index) const;
	unsigned char get_function_index_max(void) const;
	real get_frequency(unsigned char graph_index) const;
	real get_phase(unsigned char graph_index) const;
	real get_amplitude_range_min(unsigned char graph_index) const;
	real get_amplitude_range_max(unsigned char graph_index) const;
	unsigned char get_control_point_count(unsigned char graph_index) const;
	real_point2d const *get_control_point(unsigned char graph_index, unsigned char point_index) const;

	void set_ranged(bool ranged);
	void set_color_graph_type(unsigned char color_graph_type);
	void set_color(unsigned char color_index, unsigned long color);
	void set_clamp_range_min(real clamp_range_min);
	void set_clamp_range_max(real clamp_range_max);
	void set_function_index(unsigned char graph_index, unsigned char function_index);
	void set_frequency(unsigned char graph_index, real frequency);
	void set_phase(unsigned char graph_index, real phase);
	void set_amplitude_range_min(unsigned char graph_index, real amplitude_range_min);
	void set_amplitude_range_max(unsigned char graph_index, real amplitude_range_max);
	void set_control_point_x(unsigned char graph_index, unsigned char point_index, real x);
	void set_control_point_y(unsigned char graph_index, unsigned char point_index, real y);

	real get_constant(unsigned char graph_index) const;
	void set_constant(unsigned char graph_index, real constant);
	int insert_control_point(unsigned char graph_index, real x);
	void delete_control_point(unsigned char graph_index, unsigned char point_index);
#endif

private:
	unsigned char m_function_type;
	unsigned char m_flags : 4;
	unsigned char m_color_graph_type : 4;
	union
	{
		unsigned char m_function_index[k_maximum_graph_count];
		unsigned char m_control_point_count[k_maximum_graph_count];
	};
	union
	{
		unsigned long m_colors[k_maximum_colors_per_function_field];
		struct
		{
			real m_clamp_range_min;
			real m_clamp_range_max;
		};
	};
	tag_block m_data;
};

/* ---------- globals */

#ifdef TAG_BUILD
extern enum_definition function_type_enum_definition;
extern enum_definition color_graph_type_enum_definition;
extern tag_block_definition mapping_function_block;
extern tag_struct_definition mapping_function;
#endif

#endif // __FUNCTION_DEFINITIONS_H__
