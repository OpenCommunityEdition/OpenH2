/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "editor/function_editor_definitions.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_template_interface.h"
#include "shaders/shaders.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_group_template_definitions.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\shaders\\shader_template_interface.cpp"

enum
{
	k_maximum_shader_template_parameter_name_length = 256
};

/* ---------- macros */

/* The index of a parameter in the layout is the index of the template's parameter, or for an animation also its type and the sign bit. */
#define SHADER_ANIMATION_PARAMETER_INDEX(animation_type, parameter_index) ((((animation_type) | ~MASK(8)) << 23) | ((parameter_index) & MASK(23)))
#define SHADER_PARAMETER_INDEX_IS_ANIMATION(index) TEST_FLAG(index, 31)
#define SHADER_PARAMETER_INDEX_GET_ANIMATION_TYPE(index) (((unsigned long)(index) >> 23) & MASK(8))
#define SHADER_PARAMETER_INDEX_GET_PARAMETER_INDEX(index) ((index) & MASK(23))

/* ---------- prototypes */

static s_shader_animation_property *shader_parameter_find_animation(s_shader_parameter *shader_parameter, long animation_type, long *out_animation_index);
static void *shader_parameter_get_address(s_shader_template_parameter *shader_template_parameter, s_shader_parameter *shader_parameter, long parameter_index);
static void *shader_template_parameter_get_address(s_shader_template_parameter *shader_template_parameter);
static long find_shader_parameter_index(s_shader_definition *shader, s_shader_template_parameter *shader_template_parameter);
static long find_or_create_shader_parameter(s_shader_definition *shader, s_shader_template_parameter *shader_template_parameter, long parameter_index);
static s_shader_template_parameter *get_shader_template_parameter(s_shader_template_definition *shader_template, long category_index, long parameter_index);
static tag_reference *shader_template_get_tag_template_reference(long shader_index, tag_reference_definition const **out_definition);
static bool shader_template_fill_tag_layout(long shader_template_index, s_tag_template_layout *layout);
static void *shader_template_get_default_tag_parameter(long shader_template_index, long category_index, long parameter_index);
static void *shader_template_get_tag_parameter(long shader_template_index, long shader_index, long category_index, long parameter_index, unsigned long flags);
static void shader_template_clear_tag_parameter(long shader_template_index, long shader_index, long category_index, long parameter_index);
static tag_block *shader_template_get_tag_parameter_block(long shader_index);
static bool shader_template_get_parameter_help(long shader_template_index, long shader_index, long category_index, long parameter_index, e_tag_template_help_type help_type, s_tag_template_parameter_help *help);

/* ---------- globals */

extern c_function_default_scalar_editor g_shader_animation_scalar_editor;
extern c_function_default_color_editor g_shader_animation_color_editor;

s_tag_template_definition g_shader_tag_template_definition =
{
	SHADER_DEFINITION_TAG,
	shader_template_get_tag_template_reference,
	shader_template_fill_tag_layout,
	shader_template_get_parameter_help,
	shader_template_get_default_tag_parameter,
	shader_template_get_tag_parameter,
	shader_template_clear_tag_parameter,
	shader_template_get_tag_parameter_block,
	{ 0.082f, 0.6094f, 0.3086f }
};

/* ---------- code */

static s_shader_animation_property *shader_parameter_find_animation(s_shader_parameter *shader_parameter, long animation_type, long *out_animation_index)
{
	for (long animation_index = 0; animation_index < shader_parameter->animation_properties.count; animation_index++)
	{
		s_shader_animation_property *animation = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, animation_index, s_shader_animation_property);

		if (animation->type == animation_type)
		{
			if (out_animation_index)
			{
				*out_animation_index = animation_index;
			}

			return animation;
		}
	}

	if (out_animation_index)
	{
		*out_animation_index = NONE;
	}

	return NULL;
}

static void *shader_parameter_get_address(s_shader_template_parameter *shader_template_parameter, s_shader_parameter *shader_parameter, long parameter_index)
{
	match_assert(THIS_FILE, 110, shader_parameter);
	match_assert(THIS_FILE, 111, shader_template_parameter);

	void *address = NULL;

	if (!SHADER_PARAMETER_INDEX_IS_ANIMATION(parameter_index))
	{
		switch (shader_template_parameter->type)
		{
			case _shader_parameter_type_bitmap:
				address = &shader_parameter->bitmap;
				break;
			case _shader_parameter_type_value:
				address = &shader_parameter->value;
				break;
			case _shader_parameter_type_color:
				address = &shader_parameter->color;
				break;
		}
	}
	else
	{
		long animation_type = SHADER_PARAMETER_INDEX_GET_ANIMATION_TYPE(parameter_index);
		s_shader_animation_property *animation = shader_parameter_find_animation(shader_parameter, animation_type, NULL);

		if (shader_parameter && animation)
		{
			address = &animation->function;
		}
	}

	return address;
}

static void *shader_template_parameter_get_address(s_shader_template_parameter *shader_template_parameter)
{
	match_assert(THIS_FILE, 186, shader_template_parameter);

	void *address = NULL;

	switch (shader_template_parameter->type)
	{
		case _shader_parameter_type_bitmap:
			address = &shader_template_parameter->default_bitmap;
			break;
		case _shader_parameter_type_value:
			address = &shader_template_parameter->default_value;
			break;
		case _shader_parameter_type_color:
			address = &shader_template_parameter->default_color;
			break;
	}

	return address;
}

static long find_shader_parameter_index(s_shader_definition *shader, s_shader_template_parameter *shader_template_parameter)
{
	long result = NONE;
	string_id name = shader_template_parameter->name;

	if (name != NONE)
	{
		long parameter_index;

		for (parameter_index = 0; parameter_index < shader->parameters.count; parameter_index++)
		{
			s_shader_parameter *shader_parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, parameter_index, s_shader_parameter);

			if (shader_parameter->name == name)
			{
				break;
			}
		}

		result = (parameter_index >= shader->parameters.count) ? NONE : parameter_index;
	}

	return result;
}

static long find_or_create_shader_parameter(s_shader_definition *shader, s_shader_template_parameter *shader_template_parameter, long parameter_index)
{
	long shader_parameter_index = find_shader_parameter_index(shader, shader_template_parameter);

	if (shader_parameter_index == NONE)
	{
		shader_parameter_index = tag_block_add_element(&shader->parameters);

		if (shader_parameter_index != NONE)
		{
			s_shader_parameter *shader_parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, shader_parameter_index, s_shader_parameter);

			shader_parameter->name = shader_template_parameter->name;
			shader_parameter->type = shader_template_parameter->type;
			shader_parameter->color = shader_template_parameter->default_color;
			shader_parameter->value = shader_template_parameter->default_value;
			tag_reference_set(&shader_parameter->bitmap, shader_template_parameter->default_bitmap.group_tag, shader_template_parameter->default_bitmap.name);
		}
	}

	if (shader_parameter_index != NONE && SHADER_PARAMETER_INDEX_IS_ANIMATION(parameter_index))
	{
		s_shader_parameter *shader_parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, shader_parameter_index, s_shader_parameter);
		long animation_type = SHADER_PARAMETER_INDEX_GET_ANIMATION_TYPE(parameter_index);

		if (!shader_parameter_find_animation(shader_parameter, animation_type, NULL))
		{
			long animation_index = tag_block_add_element(&shader_parameter->animation_properties);

			if (animation_index != NONE)
			{
				s_shader_animation_property *animation = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, animation_index, s_shader_animation_property);
				c_function_definition *function = &animation->function;

				animation->type = (word)animation_type;

				switch (animation_type)
				{
					case _shader_animation_type_bitmap_scale_uniform:
					case _shader_animation_type_bitmap_scale_x:
					case _shader_animation_type_bitmap_scale_y:
					case _shader_animation_type_bitmap_scale_z:
					case _shader_animation_type_bitmap_translation_x:
					case _shader_animation_type_bitmap_translation_y:
					case _shader_animation_type_bitmap_translation_z:
					case _shader_animation_type_bitmap_rotation_angle:
					case _shader_animation_type_bitmap_rotation_axis_x:
					case _shader_animation_type_bitmap_rotation_axis_y:
					case _shader_animation_type_bitmap_rotation_axis_z:
					case _shader_animation_type_value:
						function->set_color_graph_type(c_function_definition::_function_color_graph_type_scalar);
						break;
					case _shader_animation_type_color:
						function->set_color_graph_type(c_function_definition::_function_color_graph_type_two_color);
						break;
					default:
						match_unreachable(THIS_FILE, 296);
				}

				function->set_function_type(c_function_definition::_function_type_constant);
				function->calc_default_values();

				if (animation_type == _shader_animation_type_color)
				{
					unsigned long color = real_rgb_color_to_pixel32(&shader_template_parameter->default_color);

					function->set_color(0, color);
					function->set_color(1, color);
					function->set_color(2, color);
					function->set_color(3, color);
				}
				else
				{
					switch (animation_type)
					{
						case _shader_animation_type_bitmap_scale_uniform:
						case _shader_animation_type_bitmap_scale_x:
						case _shader_animation_type_bitmap_scale_y:
						case _shader_animation_type_bitmap_scale_z:
							break;
						case _shader_animation_type_bitmap_translation_x:
						case _shader_animation_type_bitmap_translation_y:
						case _shader_animation_type_bitmap_translation_z:
							break;
						case _shader_animation_type_bitmap_rotation_angle:
						case _shader_animation_type_bitmap_rotation_axis_x:
						case _shader_animation_type_bitmap_rotation_axis_y:
						case _shader_animation_type_bitmap_rotation_axis_z:
							break;
						case _shader_animation_type_value:
							break;
						default:
							match_unreachable(THIS_FILE, 336);
							break;
					}

					function->set_clamp_range_min(0.0f);
					function->set_clamp_range_max(1.0f);
				}
			}
		}
	}

	return shader_parameter_index;
}

static s_shader_template_parameter *get_shader_template_parameter(s_shader_template_definition *shader_template, long category_index, long parameter_index)
{
	s_shader_template_parameter *shader_template_parameter = NULL;

	if (IN_RANGE(category_index, 0, shader_template->categories.count - 1))
	{
		s_shader_template_category *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);

		long template_parameter_index = SHADER_PARAMETER_INDEX_GET_PARAMETER_INDEX(parameter_index);

		if (IN_RANGE(template_parameter_index, 0, category->parameters.count - 1))
		{
			shader_template_parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, template_parameter_index, s_shader_template_parameter);
		}
	}

	return shader_template_parameter;
}

static tag_reference *shader_template_get_tag_template_reference(long shader_index, tag_reference_definition const **out_definition)
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);

	if (out_definition)
	{
		*out_definition = &global_shader_template_reference;
	}

	return &shader->shader_template;
}

static bool shader_template_fill_tag_layout(long shader_template_index, s_tag_template_layout *layout)
{
	s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
	long category_index;

	layout->category_count = 1;

	s_tag_template_category *category = &layout->categories[0];

	category->index = NONE;
	category->name = string_id_new("standard parameters");
	category->parameter_count = 1;
	category->parameters[0].name = string_id_new("material name");
	category->parameters[0].type = _field_string_id;
	category->parameters[0].definition = NULL;
	category->parameters[0].index = 0;
	category->parameters[0].id = NONE;

	for (category_index = 0; category_index < shader_template->categories.count; category_index++)
	{
		if (layout->category_count < k_maximum_categories_per_tag_template)
		{
			s_shader_template_category *shader_template_category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);
			s_tag_template_category *category = &layout->categories[layout->category_count++];
			long parameter_index;

			category->index = category_index;
			category->name = shader_template_category->name;
			category->parameter_count = 0;

			for (parameter_index = 0; parameter_index < shader_template_category->parameters.count; parameter_index++)
			{
				s_shader_template_parameter *shader_template_parameter = TAG_BLOCK_GET_ELEMENT(&shader_template_category->parameters, parameter_index, s_shader_template_parameter);

				if (shader_template_parameter->type == _shader_parameter_type_bitmap || !TEST_FLAG(shader_template_parameter->flags, _shader_template_parameter_animated_bit))
				{
					if (category->parameter_count < k_maximum_parameters_per_tag_template_category)
					{
						s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];
						short type = _field_pad;

						parameter->name = shader_template_parameter->name;

						switch (shader_template_parameter->type)
						{
							case _shader_parameter_type_bitmap:
								type = _field_tag_reference;
								break;
							case _shader_parameter_type_value:
								type = _field_real;
								break;
							case _shader_parameter_type_color:
								type = _field_real_rgb_color;
								break;
						}

						parameter->type = type;

						void const *definition = NULL;

						if (shader_template_parameter->type == _shader_parameter_type_bitmap)
						{
							definition = &global_bitmap_reference;
						}

						parameter->definition = definition;
						parameter->index = parameter_index;
						parameter->id = NONE;
					}
				}

				if (TEST_FLAG(shader_template_parameter->flags, _shader_template_parameter_animated_bit))
				{
					long animation_types[k_shader_animation_type_count];
					long animation_type_count = 0;
					long animation_index;

					switch (shader_template_parameter->type)
					{
						case _shader_parameter_type_bitmap:
							if (TEST_FLAG(shader_template_parameter->bitmap_animation_flags, _shader_template_bitmap_animation_scale_uniform_bit))
							{
								animation_types[animation_type_count++] = _shader_animation_type_bitmap_scale_uniform;
							}
							else if (TEST_FLAG(shader_template_parameter->bitmap_animation_flags, _shader_template_bitmap_animation_scale_bit))
							{
								animation_types[animation_type_count++] = _shader_animation_type_bitmap_scale_x;
								animation_types[animation_type_count++] = _shader_animation_type_bitmap_scale_y;

								if (shader_template_parameter->bitmap_type == _shader_bitmap_type_3d || shader_template_parameter->bitmap_type == _shader_bitmap_type_cube_map)
								{
									animation_types[animation_type_count++] = _shader_animation_type_bitmap_scale_z;
								}
							}

							if (TEST_FLAG(shader_template_parameter->bitmap_animation_flags, _shader_template_bitmap_animation_translation_bit))
							{
								animation_types[animation_type_count++] = _shader_animation_type_bitmap_translation_x;
								animation_types[animation_type_count++] = _shader_animation_type_bitmap_translation_y;

								if (shader_template_parameter->bitmap_type == _shader_bitmap_type_3d || shader_template_parameter->bitmap_type == _shader_bitmap_type_cube_map)
								{
									animation_types[animation_type_count++] = _shader_animation_type_bitmap_translation_z;
								}
							}

							if (TEST_FLAG(shader_template_parameter->bitmap_animation_flags, _shader_template_bitmap_animation_rotation_bit))
							{
								animation_types[animation_type_count++] = _shader_animation_type_bitmap_rotation_angle;

								if (shader_template_parameter->bitmap_type == _shader_bitmap_type_3d || shader_template_parameter->bitmap_type == _shader_bitmap_type_cube_map)
								{
									animation_types[animation_type_count++] = _shader_animation_type_bitmap_rotation_axis_x;
									animation_types[animation_type_count++] = _shader_animation_type_bitmap_rotation_axis_y;
									animation_types[animation_type_count++] = _shader_animation_type_bitmap_rotation_axis_z;
								}
							}
							break;
						case _shader_parameter_type_value:
							animation_types[animation_type_count++] = _shader_animation_type_value;
							break;
						case _shader_parameter_type_color:
							animation_types[animation_type_count++] = _shader_animation_type_color;
							break;
						default:
							match_unreachable(THIS_FILE, 547);
					}

					for (animation_index = 0; animation_index < animation_type_count; animation_index++)
					{
						if (category->parameter_count < k_maximum_parameters_per_tag_template_category)
						{
							long animation_type = animation_types[animation_index];
							s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];
							char const *animation_name = NULL;
							c_function_editor_definition *function_editor = &g_shader_animation_scalar_editor;
							char name[k_maximum_shader_template_parameter_name_length];

							switch (animation_type)
							{
								case _shader_animation_type_bitmap_scale_uniform:
									animation_name = "scale";
									break;
								case _shader_animation_type_bitmap_scale_x:
									animation_name = "scale x";
									break;
								case _shader_animation_type_bitmap_scale_y:
									animation_name = "scale y";
									break;
								case _shader_animation_type_bitmap_scale_z:
									animation_name = "scale z";
									break;
								case _shader_animation_type_bitmap_translation_x:
									animation_name = "translation x";
									break;
								case _shader_animation_type_bitmap_translation_y:
									animation_name = "translation y";
									break;
								case _shader_animation_type_bitmap_translation_z:
									animation_name = "translation z";
									break;
								case _shader_animation_type_bitmap_rotation_angle:
									animation_name = "rotation";
									break;
								case _shader_animation_type_bitmap_rotation_axis_x:
									animation_name = "rotation axis x";
									break;
								case _shader_animation_type_bitmap_rotation_axis_y:
									animation_name = "rotation axis y";
									break;
								case _shader_animation_type_bitmap_rotation_axis_z:
									animation_name = "rotation axis z";
									break;
								case _shader_animation_type_value:
									break;
								case _shader_animation_type_color:
									function_editor = &g_shader_animation_color_editor;
									break;
								default:
									match_unreachable(THIS_FILE, 600);
							}

							_snprintf(name, sizeof(name), "%s %s", string_id_get_string_const(shader_template_parameter->name), animation_name);
							tag_template_build_function_parameter(name, function_editor, parameter);
							parameter->index = SHADER_ANIMATION_PARAMETER_INDEX(animation_type, parameter_index);
						}
					}
				}
			}
		}
	}

	return true;
}

static void *shader_template_get_default_tag_parameter(long shader_template_index, long category_index, long parameter_index)
{
	void *address = NULL;
	s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);

	if (category_index != NONE)
	{
		s_shader_template_parameter *shader_template_parameter = get_shader_template_parameter(shader_template, category_index, parameter_index);

		if (shader_template_parameter)
		{
			address = shader_template_parameter_get_address(shader_template_parameter);
		}
	}
	else
	{
		switch (parameter_index)
		{
			case 0:
				address = &shader_template->default_material_name;
				break;
			default:
				match_unreachable(THIS_FILE, 750);
		}
	}

	return address;
}

static void *shader_template_get_tag_parameter(long shader_template_index, long shader_index, long category_index, long parameter_index, unsigned long flags)
{
	void *address = NULL;
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);

	if (category_index != NONE)
	{
		s_shader_template_parameter *shader_template_parameter = get_shader_template_parameter(shader_template, category_index, parameter_index);

		if (shader_template_parameter)
		{
			long shader_parameter_index;

			if (TEST_FLAG(flags, _tag_template_get_parameter_create_bit))
			{
				shader_parameter_index = find_or_create_shader_parameter(shader, shader_template_parameter, parameter_index);
			}
			else
			{
				shader_parameter_index = find_shader_parameter_index(shader, shader_template_parameter);
			}

			if (shader_parameter_index != NONE)
			{
				s_shader_parameter *shader_parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, shader_parameter_index, s_shader_parameter);

				address = shader_parameter_get_address(shader_template_parameter, shader_parameter, parameter_index);
			}
		}
	}
	else
	{
		switch (parameter_index)
		{
			case 0:
				if (TEST_FLAG(flags, _tag_template_get_parameter_create_bit) || shader->material_name != _string_id_empty_string)
				{
					address = &shader->material_name;
				}
				break;
			default:
				match_unreachable(THIS_FILE, 823);
		}
	}

	return address;
}

static void shader_template_clear_tag_parameter(long shader_template_index, long shader_index, long category_index, long parameter_index)
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);

	if (category_index != NONE)
	{
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
		s_shader_template_parameter *shader_template_parameter = get_shader_template_parameter(shader_template, category_index, parameter_index);
		long shader_parameter_index = find_shader_parameter_index(shader, shader_template_parameter);

		if (shader_parameter_index != NONE)
		{
			if (!SHADER_PARAMETER_INDEX_IS_ANIMATION(parameter_index))
			{
				tag_block_delete_element(&shader->parameters, shader_parameter_index);
			}
			else
			{
				s_shader_parameter *shader_parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, shader_parameter_index, s_shader_parameter);
				long animation_index = NONE;

				shader_parameter_find_animation(shader_parameter, SHADER_PARAMETER_INDEX_GET_ANIMATION_TYPE(parameter_index), &animation_index);

				if (animation_index != NONE)
				{
					tag_block_delete_element(&shader_parameter->animation_properties, animation_index);
				}
			}
		}
	}
	else
	{
		switch (parameter_index)
		{
			case 0:
				shader->material_name = _string_id_empty_string;
				break;
			default:
				match_unreachable(THIS_FILE, 887);
		}
	}
}

static tag_block *shader_template_get_tag_parameter_block(long shader_index)
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);

	return &shader->parameters;
}

static bool shader_template_get_parameter_help(long shader_template_index, long shader_index, long category_index, long parameter_index, e_tag_template_help_type help_type, s_tag_template_parameter_help *help)
{
	csstrnzcpy(help->text, "???", sizeof(help->text));
	SET_FLAG(help->flags, _tag_template_parameter_help_text_bit, true);

	if (category_index != NONE && !SHADER_PARAMETER_INDEX_IS_ANIMATION(parameter_index))
	{
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
		s_shader_template_parameter *shader_template_parameter = get_shader_template_parameter(shader_template, category_index, parameter_index);

		if (shader_template_parameter)
		{
			if (help_type == _tag_template_help_type_explanation)
			{
				if (shader_template_parameter->explanation.size > 1)
				{
					csstrnzcpy(help->text, (char const *)shader_template_parameter->explanation.address, sizeof(help->text));
				}
				else
				{
					csstrnzcpy(help->text, "help nazi says - NO HELP FOR YOU!", sizeof(help->text));
				}
			}
			else
			{
				void *address = NULL;

				if (help_type == _tag_template_help_type_default_value)
				{
					address = shader_template_get_default_tag_parameter(shader_template_index, category_index, parameter_index);
				}
				else if (help_type == _tag_template_help_type_value)
				{
					address = shader_template_get_tag_parameter(shader_template_index, shader_index, category_index, parameter_index, 0);
				}

				if (address)
				{
					if (shader_template_parameter->type == _shader_parameter_type_value)
					{
						_snprintf(help->text, sizeof(help->text), "%9f", *(real *)address);
					}
					else if (shader_template_parameter->type == _shader_parameter_type_color)
					{
						real_rgb_color color = *(real_rgb_color *)address;
						unsigned long pixel;

						color.red = PIN(color.red, 0.0f, 1.0f);
						color.green = PIN(color.green, 0.0f, 1.0f);
						color.blue = PIN(color.blue, 0.0f, 1.0f);
						pixel = real_rgb_color_to_pixel32(&color);
						_snprintf(help->text, sizeof(help->text), "R=%d G=%d B=%d", (pixel >> 16) & 0xff, (pixel >> 8) & 0xff, pixel & 0xff);
					}
					else if (shader_template_parameter->type == _shader_parameter_type_bitmap)
					{
						tag_reference *reference = (tag_reference *)address;
						long bitmap_group_index = tag_load(reference->group_tag, reference->name, FLAG(_tag_load_for_editing_bit));

						if (*reference->name)
						{
							csstrnzcpy(help->text, reference->name, sizeof(help->text));
						}

						if (bitmap_group_index != NONE)
						{
							bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_group_index);

							if (group->bitmaps.count > 0)
							{
								bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data);

								help->bitmap = extract_build_debug_plate(bitmap, false, false, false, group->flags);
								SET_FLAG(help->flags, _tag_template_parameter_help_bitmap_bit, help->bitmap != NULL);
							}

							tag_unload(bitmap_group_index);
						}
					}
				}
			}
		}
	}

	return true;
}
