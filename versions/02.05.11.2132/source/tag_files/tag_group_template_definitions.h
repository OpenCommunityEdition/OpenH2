#ifndef __TAG_GROUP_TEMPLATE_DEFINITIONS_H__
#define __TAG_GROUP_TEMPLATE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_parameters_per_tag_template_category = 64,
	k_maximum_categories_per_tag_template = 16,
	k_maximum_tag_template_parameter_help_length = 256
};

/* what the help of a parameter shows */
enum e_tag_template_help_type
{
	_tag_template_help_type_explanation = 0,
	_tag_template_help_type_default_value,
	_tag_template_help_type_value,
	k_tag_template_help_type_count
};

/* s_tag_template_parameter_help.flags */
enum
{
	_tag_template_parameter_help_text_bit = 0,
	_tag_template_parameter_help_bitmap_bit,
	k_tag_template_parameter_help_flag_count
};

/* flags of s_tag_template_definition.get_parameter */
enum
{
	_tag_template_get_parameter_create_bit = 0,
	k_tag_template_get_parameter_flag_count
};

/* ---------- forward declarations */

class c_function_editor_definition;
struct bitmap_data;

/* ---------- types */

/* a field that the template adds to a tag; from type on the members are those of a tag_field */
struct s_tag_template_parameter
{
	long index;
	string_id name;
	short type;
	void const *definition;
	unsigned long id;
};

struct s_tag_template_category
{
	long index;                                   /* NONE for the parameters that every tag has */
	string_id name;
	long parameter_count;
	s_tag_template_parameter parameters[k_maximum_parameters_per_tag_template_category];
};

struct s_tag_template_layout
{
	long category_count;
	s_tag_template_category categories[k_maximum_categories_per_tag_template];
};

struct s_tag_template_parameter_help
{
	unsigned long flags;
	char text[k_maximum_tag_template_parameter_help_length];
	bitmap_data *bitmap;
};

/* a group of tags whose fields depend on another tag, the template */
struct s_tag_template_definition
{
	unsigned long group_tag;
	tag_reference *(*get_template_reference)(long tag_index, tag_reference_definition const **out_definition);
	bool (*fill_layout)(long template_tag_index, s_tag_template_layout *layout);
	bool (*get_parameter_help)(long template_tag_index, long tag_index, long category_index, long parameter_index, e_tag_template_help_type help_type, s_tag_template_parameter_help *help);
	void *(*get_default_parameter)(long template_tag_index, long category_index, long parameter_index);
	void *(*get_parameter)(long template_tag_index, long tag_index, long category_index, long parameter_index, unsigned long flags);
	void (*clear_parameter)(long template_tag_index, long tag_index, long category_index, long parameter_index);
	tag_block *(*get_parameter_block)(long tag_index);
	real_rgb_color color;
};

/* ---------- prototypes */

bool tag_template_build_function_parameter(char const *name, c_function_editor_definition *definition, s_tag_template_parameter *out_template_parameter);

#endif // __TAG_GROUP_TEMPLATE_DEFINITIONS_H__
