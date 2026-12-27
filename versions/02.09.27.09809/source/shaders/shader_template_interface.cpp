/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "editor/function_editor_definitions.h"
#include "editor/material_string_editor.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_tag_interface.h"
#include "shaders/shader_template_interface.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_group_template_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\shaders\\shader_template_interface.cpp"

enum
{
	k_maximum_shader_template_parameter_name_length = 256
};

/* the parameters that every shader has */
enum
{
	_standard_parameter_material_name = 0,
	_standard_parameter_flags,
	_standard_parameter_specular_type,
	_standard_parameter_lightmap_type,
	_standard_parameter_lightmap_specular_brightness,
	_standard_parameter_lightmap_ambient_bias,
	_standard_parameter_level_of_detail_bias,
	k_standard_parameter_count
};

/* ---------- macros */

/* The index of a parameter in the layout is the index of the template's parameter, or for an animation also its type and the sign bit. */
#define SHADER_ANIMATION_PARAMETER_INDEX(animation_type, parameter_index) ((((animation_type) | ~MASK(8)) << 23) | ((parameter_index) & MASK(23)))
#define SHADER_PARAMETER_INDEX_IS_ANIMATION(index) TEST_FLAG(index, 31)
#define SHADER_PARAMETER_INDEX_GET_ANIMATION_TYPE(index) (((unsigned long)(index) >> 23) & MASK(8))
#define SHADER_PARAMETER_INDEX_GET_PARAMETER_INDEX(index) ((index) & MASK(23))

/* ---------- classes */

class c_shader_template_interface : public c_tag_template_interface
{
public:
	c_shader_template_interface()
	{
		m_tag_index = NONE;
	}

	virtual tag_reference *get_template_reference(tag_reference_definition const **out_definition);
	virtual bool fill_layout(long template_tag_index, s_tag_template_layout *layout);
	virtual bool get_parameter_help(long template_tag_index, long category_index, long parameter_index, e_tag_template_help_type help_type, s_tag_template_parameter_help *help);
	virtual void *get_default_parameter(long template_tag_index, long category_index, long parameter_index);
	virtual void *get_parameter(long template_tag_index, long category_index, long parameter_index, unsigned long flags);
	virtual void clear_parameter(long template_tag_index, long category_index, long parameter_index);
	virtual tag_block *get_parameter_block();
};

/* ---------- prototypes */

static c_tag_template_interface *create_shader_template_interface();

/* ---------- globals */

extern tag_reference_definition global_shader_template_reference;
extern flags_definition shader_flags_definition;
extern enum_definition shader_level_of_detail_bias_enum_definition;
extern enum_definition shader_specular_type_enum_definition;
extern enum_definition shader_lightmap_type_enum_definition;

extern c_function_default_scalar_editor g_shader_animation_scalar_editor;
extern c_function_default_color_editor g_shader_animation_color_editor;

s_tag_template_definition g_shader_tag_template_definition =
{
	SHADER_DEFINITION_TAG,
	FLAG(_tag_template_whole_tag_bit),
	create_shader_template_interface
};

s_tag_template_definition g_particle_tag_template_definition =
{
	PARTICLE_DEFINITION_TAG,
	0,
	create_shader_template_interface
};

/* the defaults of the standard parameters */
static real g_default_lightmap_specular_brightness = 1.0f;
static word g_default_flags = 0;
static word g_default_level_of_detail_bias = 0;
static word g_default_specular_type = 0;
static word g_default_lightmap_type = 0;
static real g_default_lightmap_ambient_bias = 0.0f;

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
	match_assert(THIS_FILE, 161, shader_parameter);
	match_assert(THIS_FILE, 162, shader_template_parameter);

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
	match_assert(THIS_FILE, 237, shader_template_parameter);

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

static real shader_template_parameter_get_default_animation_value(long animation_type, s_shader_template_parameter *shader_template_parameter)
{
	match_assert(THIS_FILE, 262, shader_template_parameter);

	real value = 0.0f;

	switch (animation_type)
	{
		case _shader_animation_type_bitmap_scale_uniform:
		case _shader_animation_type_bitmap_scale_x:
		case _shader_animation_type_bitmap_scale_y:
		case _shader_animation_type_bitmap_scale_z:
			value = shader_template_parameter->bitmap_scale;
			break;
		case _shader_animation_type_bitmap_rotation_axis_x:
			value = 1.0f;
			break;
		case _shader_animation_type_bitmap_translation_x:
		case _shader_animation_type_bitmap_translation_y:
		case _shader_animation_type_bitmap_translation_z:
		case _shader_animation_type_bitmap_rotation_angle:
		case _shader_animation_type_bitmap_rotation_axis_y:
		case _shader_animation_type_bitmap_rotation_axis_z:
		case _shader_animation_type_bitmap_index:
			value = 0.0f;
			break;
		case _shader_animation_type_value:
			value = shader_template_parameter->default_value;
			break;
		default:
			match_unreachable(THIS_FILE, 289);
	}

	return value;
}

static long find_shader_parameter_index(tag_block *parameters, s_shader_template_parameter *shader_template_parameter)
{
	long result = NONE;
	string_id name = shader_template_parameter->name;

	if (name != NONE)
	{
		long parameter_index;

		for (parameter_index = 0; parameter_index < parameters->count; parameter_index++)
		{
			s_shader_parameter *shader_parameter = TAG_BLOCK_GET_ELEMENT(parameters, parameter_index, s_shader_parameter);

			if (shader_parameter->name == name)
			{
				break;
			}
		}

		result = (parameter_index >= parameters->count) ? NONE : parameter_index;
	}

	return result;
}

static long find_or_create_shader_parameter(tag_block *parameters, s_shader_template_parameter *shader_template_parameter, long parameter_index)
{
	long shader_parameter_index = find_shader_parameter_index(parameters, shader_template_parameter);

	if (shader_parameter_index == NONE)
	{
		shader_parameter_index = tag_block_add_element(parameters);

		if (shader_parameter_index != NONE)
		{
			s_shader_parameter *shader_parameter = TAG_BLOCK_GET_ELEMENT(parameters, shader_parameter_index, s_shader_parameter);

			shader_parameter->name = shader_template_parameter->name;
			shader_parameter->type = shader_template_parameter->type;
			shader_parameter->color = shader_template_parameter->default_color;
			shader_parameter->value = shader_template_parameter->default_value;
			tag_reference_set(&shader_parameter->bitmap, shader_template_parameter->default_bitmap.group_tag, shader_template_parameter->default_bitmap.name);
		}
	}

	if (shader_parameter_index != NONE && SHADER_PARAMETER_INDEX_IS_ANIMATION(parameter_index))
	{
		s_shader_parameter *shader_parameter = TAG_BLOCK_GET_ELEMENT(parameters, shader_parameter_index, s_shader_parameter);
		long animation_type = SHADER_PARAMETER_INDEX_GET_ANIMATION_TYPE(parameter_index);

		if (!shader_parameter_find_animation(shader_parameter, animation_type, NULL))
		{
			long animation_index = tag_block_add_element(&shader_parameter->animation_properties);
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
				case _shader_animation_type_bitmap_index:
					function->set_color_graph_type(c_function_definition::_function_color_graph_type_scalar);
					break;
				case _shader_animation_type_color:
					function->set_color_graph_type(c_function_definition::_function_color_graph_type_two_color);
					break;
				default:
					match_unreachable(THIS_FILE, 387);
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
				real default_value = shader_template_parameter_get_default_animation_value(animation_type, shader_template_parameter);

				function->set_clamp_range_min(default_value);
				function->set_clamp_range_max(1.0f);
			}

		}
	}

	return shader_parameter_index;
}

static s_shader_light_response_definition *shader_template_get_light_response(long tag_index, c_shader_template_information *shader_template_information, s_shader_template_definition *shader_template)
{
	s_shader_light_response_definition *light_response = NULL;

	match_assert(THIS_FILE, 426, shader_template!=NULL);

	if (shader_template->light_response.name_length > 0)
	{
		shader_template->light_response.index = tag_load(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, shader_template->light_response.name, FLAG(_tag_load_for_editing_bit));
		light_response = (s_shader_light_response_definition *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, shader_template->light_response.index);
	}

	return light_response;
}

/* The categories of the light response follow those of the template. */
static s_shader_template_parameter *get_shader_template_parameter(long tag_index, c_shader_template_information *shader_template_information, s_shader_template_definition *shader_template, long category_index, long parameter_index)
{
	s_shader_template_parameter *shader_template_parameter = NULL;
	s_shader_template_category *category = NULL;

	if (PIN(category_index, 0, shader_template->categories.count - 1) == category_index)
	{
		category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);
	}
	else
	{
		s_shader_light_response_definition *light_response = shader_template_get_light_response(tag_index, shader_template_information, shader_template);
		long light_response_category_index = category_index - shader_template->categories.count;

		if (light_response && PIN(light_response_category_index, 0, light_response->categories.count - 1) == light_response_category_index)
		{
			category = TAG_BLOCK_GET_ELEMENT(&light_response->categories, light_response_category_index, s_shader_template_category);
		}
	}

	if (category)
	{
		long template_parameter_index = SHADER_PARAMETER_INDEX_GET_PARAMETER_INDEX(parameter_index);

		if (PIN(template_parameter_index, 0, category->parameters.count - 1) == template_parameter_index)
		{
			shader_template_parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, template_parameter_index, s_shader_template_parameter);
		}
	}

	return shader_template_parameter;
}

static void shader_template_categories_fill_layout(tag_block *categories, long first_category_index, s_tag_template_layout *layout)
{
	long category_index;

	for (category_index = 0; category_index < categories->count; category_index++)
	{
		if (layout->category_count < k_maximum_categories_per_tag_template)
		{
			s_shader_template_category *shader_template_category = TAG_BLOCK_GET_ELEMENT(categories, category_index, s_shader_template_category);
			s_tag_template_category *category = &layout->categories[layout->category_count++];
			long parameter_index;

			category->index = first_category_index++;
			category->name = shader_template_category->name;
			category->parameter_count = 0;

			for (parameter_index = 0; parameter_index < shader_template_category->parameters.count; parameter_index++)
			{
				s_shader_template_parameter *shader_template_parameter = TAG_BLOCK_GET_ELEMENT(&shader_template_category->parameters, parameter_index, s_shader_template_parameter);

				if ((shader_template_parameter->type == _shader_parameter_type_bitmap && !TEST_FLAG(shader_template_parameter->flags, _shader_template_parameter_hide_bitmap_reference_bit)) || !TEST_FLAG(shader_template_parameter->flags, _shader_template_parameter_animated_bit))
				{
					if (category->parameter_count < k_maximum_parameters_per_tag_template_category)
					{
						s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];
						long type = _field_pad;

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
					long animation_property_types[k_shader_animation_type_count];
					long animation_type_count = 0;
					long animation_index;

					switch (shader_template_parameter->type)
					{
						case _shader_parameter_type_bitmap:
							if (TEST_FLAG(shader_template_parameter->bitmap_animation_flags, _shader_template_bitmap_animation_scale_uniform_bit))
							{
								animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_scale_uniform;
							}
							else if (TEST_FLAG(shader_template_parameter->bitmap_animation_flags, _shader_template_bitmap_animation_scale_bit))
							{
								animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_scale_x;
								animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_scale_y;

								if (shader_template_parameter->bitmap_type == _bitmap_type_3d || shader_template_parameter->bitmap_type == _bitmap_type_cube_map)
								{
									animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_scale_z;
								}
							}

							if (TEST_FLAG(shader_template_parameter->bitmap_animation_flags, _shader_template_bitmap_animation_translation_bit))
							{
								animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_translation_x;
								animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_translation_y;

								if (shader_template_parameter->bitmap_type == _bitmap_type_3d || shader_template_parameter->bitmap_type == _bitmap_type_cube_map)
								{
									animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_translation_z;
								}
							}

							if (TEST_FLAG(shader_template_parameter->bitmap_animation_flags, _shader_template_bitmap_animation_rotation_bit))
							{
								animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_rotation_angle;

								if (shader_template_parameter->bitmap_type == _bitmap_type_3d || shader_template_parameter->bitmap_type == _bitmap_type_cube_map)
								{
									animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_rotation_axis_x;
									animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_rotation_axis_y;
									animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_rotation_axis_z;
								}
							}

							if (TEST_FLAG(shader_template_parameter->bitmap_animation_flags, _shader_template_bitmap_animation_index_bit))
							{
								animation_property_types[animation_type_count++] = _shader_animation_type_bitmap_index;
							}
							break;
						case _shader_parameter_type_value:
							animation_property_types[animation_type_count++] = _shader_animation_type_value;
							break;
						case _shader_parameter_type_color:
							animation_property_types[animation_type_count++] = _shader_animation_type_color;
							break;
						default:
							match_unreachable(THIS_FILE, 587);
					}

					for (animation_index = 0; animation_index < animation_type_count; animation_index++)
					{
						if (category->parameter_count < k_maximum_parameters_per_tag_template_category)
						{
							s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];
							char const *animation_name = NULL;
							c_function_editor_definition *function_editor = &g_shader_animation_scalar_editor;
							char namebuf[k_maximum_shader_template_parameter_name_length];
							long animation_type = animation_property_types[animation_index];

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
								case _shader_animation_type_bitmap_index:
									animation_name = "index";
									break;
								default:
									match_unreachable(THIS_FILE, 643);
							}

							csnzprintf(namebuf, sizeof(namebuf), "%s %s", string_id_get_string_const(shader_template_parameter->name), animation_name);
							tag_template_build_function_parameter(namebuf, function_editor, parameter);
							parameter->index = SHADER_ANIMATION_PARAMETER_INDEX(animation_type, parameter_index);
						}
					}
				}
			}
		}
	}
}

tag_reference *c_shader_template_interface::get_template_reference(tag_reference_definition const **out_definition)
{
	c_shader_template_information *shader_template_information = shader_tag_interface_get(tag_get_group_tag(m_tag_index));

	if (out_definition)
	{
		*out_definition = &global_shader_template_reference;
	}

	return shader_template_information->get_shader_template(m_tag_index);
}

bool c_shader_template_interface::fill_layout(long template_tag_index, s_tag_template_layout *layout)
{
	s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, template_tag_index);
	c_shader_template_information *shader_template_information = shader_tag_interface_get(tag_get_group_tag(m_tag_index));
	s_shader_light_response_definition *light_response = shader_template_get_light_response(m_tag_index, shader_template_information, shader_template);

	layout->category_count = 0;

	if (!TEST_FLAG(shader_template->flags, _shader_template_hide_standard_parameters_bit))
	{
		s_tag_template_category *category = &layout->categories[layout->category_count++];

		category->index = NONE;
		category->name = string_id_new("standard parameters");
		category->parameter_count = 0;

		if (shader_template_information->get_material_name(m_tag_index))
		{
			s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];

			parameter->name = string_id_new("material name");
			parameter->type = _field_string_id;
			parameter->definition = &g_material_string_editor;
			parameter->index = _standard_parameter_material_name;
			parameter->id = 'sted';
		}

		if (shader_template_information->get_flags(m_tag_index))
		{
			s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];

			parameter->name = string_id_new("flags");
			parameter->type = _field_word_flags;
			parameter->definition = &shader_flags_definition;
			parameter->index = _standard_parameter_flags;
			parameter->id = NONE;
		}

		if (shader_template_information->get_specular_type(m_tag_index))
		{
			s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];

			parameter->name = string_id_new("dynamic light specular type");
			parameter->type = _field_enum;
			parameter->definition = &shader_specular_type_enum_definition;
			parameter->index = _standard_parameter_specular_type;
			parameter->id = NONE;
		}

		if (shader_template_information->get_lightmap_type(m_tag_index))
		{
			s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];

			parameter->name = string_id_new("lightmap type");
			parameter->type = _field_enum;
			parameter->definition = &shader_lightmap_type_enum_definition;
			parameter->index = _standard_parameter_lightmap_type;
			parameter->id = NONE;
		}

		if (shader_template_information->get_lightmap_type(m_tag_index))
		{
			s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];

			parameter->name = string_id_new("lightmap specular brightness");
			parameter->type = _field_real;
			parameter->definition = NULL;
			parameter->index = _standard_parameter_lightmap_specular_brightness;
			parameter->id = NONE;
		}

		{
			s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];

			parameter->name = string_id_new("lightmap ambient bias");
			parameter->type = _field_real;
			parameter->definition = NULL;
			parameter->index = _standard_parameter_lightmap_ambient_bias;
			parameter->id = NONE;
		}

		if (shader_template_information->get_level_of_detail_bias(m_tag_index))
		{
			s_tag_template_parameter *parameter = &category->parameters[category->parameter_count++];

			parameter->name = string_id_new("shader LOD bias");
			parameter->type = _field_enum;
			parameter->definition = &shader_level_of_detail_bias_enum_definition;
			parameter->index = _standard_parameter_level_of_detail_bias;
			parameter->id = NONE;
		}
	}

	shader_template_categories_fill_layout(&shader_template->categories, 0, layout);

	if (light_response)
	{
		shader_template_categories_fill_layout(&light_response->categories, shader_template->categories.count, layout);
	}

	return true;
}

bool c_shader_template_interface::get_parameter_help(long template_tag_index, long category_index, long parameter_index, e_tag_template_help_type help_type, s_tag_template_parameter_help *help)
{
	csstrnzcpy(help->text, "???", sizeof(help->text));
	SET_FLAG(help->flags, _tag_template_parameter_help_text_bit, true);

	if (category_index != NONE)
	{
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, template_tag_index);
		c_shader_template_information *shader_template_information = shader_tag_interface_get(tag_get_group_tag(m_tag_index));
		s_shader_template_parameter *shader_template_parameter = get_shader_template_parameter(m_tag_index, shader_template_information, shader_template, category_index, parameter_index);

		if (!SHADER_PARAMETER_INDEX_IS_ANIMATION(parameter_index))
		{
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
						csstrnzcpy(help->text, "help naughtzee says - NO HELP FOR YOU!", sizeof(help->text));
					}
				}
				else
				{
					void *address = NULL;

					if (help_type == _tag_template_help_type_default_value)
					{
						address = get_default_parameter(template_tag_index, category_index, parameter_index);
					}
					else if (help_type == _tag_template_help_type_value)
					{
						address = get_parameter(template_tag_index, category_index, parameter_index, 0);
					}

					if (address)
					{
						if (shader_template_parameter->type == _shader_parameter_type_value)
						{
							csnzprintf(help->text, sizeof(help->text), "%9f", *(real *)address);
						}
						else if (shader_template_parameter->type == _shader_parameter_type_color)
						{
							real_rgb_color real_color = *(real_rgb_color *)address;
							unsigned long pixel;

							real_color.red = PIN(real_color.red, 0.0f, 1.0f);
							real_color.green = PIN(real_color.green, 0.0f, 1.0f);
							real_color.blue = PIN(real_color.blue, 0.0f, 1.0f);
							pixel = real_rgb_color_to_pixel32(&real_color);
							csnzprintf(help->text, sizeof(help->text), "R=%d G=%d B=%d", (pixel >> 16) & 0xff, (pixel >> 8) & 0xff, pixel & 0xff);
						}
						else if (shader_template_parameter->type == _shader_parameter_type_bitmap)
						{
							tag_reference *reference = (tag_reference *)address;
							long bitmap_group_index = tag_load(reference->group_tag, reference->name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_orphan_bit));

							if (*reference->name)
							{
								csstrnzcpy(help->text, reference->name, sizeof(help->text));
							}

							if (bitmap_group_index != NONE)
							{
								bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_group_index);

								if (bitmap_group->bitmaps.count > 0)
								{
									bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, 0, bitmap_data);

									help->bitmap = extract_build_debug_plate(bitmap, false, false, false, bitmap_group->flags);
									SET_FLAG(help->flags, _tag_template_parameter_help_bitmap_bit, help->bitmap != NULL);
								}

								tag_unload(bitmap_group_index);
							}
						}
					}
				}
			}
		}
		else
		{
			long animation_type = SHADER_PARAMETER_INDEX_GET_ANIMATION_TYPE(parameter_index);

			if (animation_type == _shader_animation_type_color)
			{
				unsigned long pixel = real_rgb_color_to_pixel32(&shader_template_parameter->default_color);

				csnzprintf(help->text, sizeof(help->text), "default color: R=%d G=%d B=%d", (pixel >> 16) & 0xff, (pixel >> 8) & 0xff, pixel & 0xff);
				help->bitmap = bitmap_2d_new(1, 1, 0, _bitmap_format_a8r8g8b8, 0);

				if (help->bitmap)
				{
					bitmap_fill(help->bitmap, pixel);
				}

				SET_FLAG(help->flags, _tag_template_parameter_help_bitmap_bit, help->bitmap != NULL);
			}
			else
			{
				csnzprintf(help->text, sizeof(help->text), "default value: %.2f", shader_template_parameter_get_default_animation_value(animation_type, shader_template_parameter));
			}

			SET_FLAG(help->flags, _tag_template_parameter_help_text_bit, true);
		}
	}

	return true;
}

void *c_shader_template_interface::get_default_parameter(long template_tag_index, long category_index, long parameter_index)
{
	void *address = NULL;
	c_shader_template_information *shader_template_information = shader_tag_interface_get(tag_get_group_tag(m_tag_index));
	s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, template_tag_index);

	if (category_index != NONE)
	{
		if (!SHADER_PARAMETER_INDEX_IS_ANIMATION(parameter_index))
		{
			s_shader_template_parameter *shader_template_parameter = get_shader_template_parameter(m_tag_index, shader_template_information, shader_template, category_index, parameter_index);

			if (shader_template_parameter)
			{
				address = shader_template_parameter_get_address(shader_template_parameter);
			}
		}
	}
	else
	{
		switch (parameter_index)
		{
			case _standard_parameter_material_name:
				address = &shader_template->default_material_name;
				break;
			case _standard_parameter_flags:
				address = &g_default_flags;
				break;
			case _standard_parameter_specular_type:
				address = &g_default_specular_type;
				break;
			case _standard_parameter_lightmap_type:
				address = &g_default_lightmap_type;
				break;
			case _standard_parameter_lightmap_specular_brightness:
				address = &g_default_lightmap_specular_brightness;
				break;
			case _standard_parameter_lightmap_ambient_bias:
				address = &g_default_lightmap_ambient_bias;
				break;
			case _standard_parameter_level_of_detail_bias:
				address = &g_default_level_of_detail_bias;
				break;
			default:
				match_unreachable(THIS_FILE, 1032);
		}
	}

	return address;
}

void *c_shader_template_interface::get_parameter(long template_tag_index, long category_index, long parameter_index, unsigned long flags)
{
	void *address = NULL;
	c_shader_template_information *shader_template_information = shader_tag_interface_get(tag_get_group_tag(m_tag_index));
	s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, template_tag_index);

	if (category_index != NONE)
	{
		tag_block *parameters = shader_template_information->get_parameters(m_tag_index);
		s_shader_template_parameter *shader_template_parameter = get_shader_template_parameter(m_tag_index, shader_template_information, shader_template, category_index, parameter_index);

		if (shader_template_parameter)
		{
			long shader_parameter_index;

			if (TEST_FLAG(flags, _tag_template_get_parameter_create_bit))
			{
				shader_parameter_index = find_or_create_shader_parameter(parameters, shader_template_parameter, parameter_index);
			}
			else
			{
				shader_parameter_index = find_shader_parameter_index(parameters, shader_template_parameter);
			}

			if (shader_parameter_index != NONE)
			{
				s_shader_parameter *shader_parameter = TAG_BLOCK_GET_ELEMENT(parameters, shader_parameter_index, s_shader_parameter);

				address = shader_parameter_get_address(shader_template_parameter, shader_parameter, parameter_index);
			}
		}
	}
	else
	{
		switch (parameter_index)
		{
			case _standard_parameter_material_name:
				address = shader_template_information->get_material_name(m_tag_index);

				if (address && !TEST_FLAG(flags, _tag_template_get_parameter_create_bit) && *(string_id *)address == _string_id_empty_string)
				{
					address = NULL;
				}
				break;
			case _standard_parameter_flags:
				address = shader_template_information->get_flags(m_tag_index);
				break;
			case _standard_parameter_specular_type:
				address = shader_template_information->get_specular_type(m_tag_index);
				break;
			case _standard_parameter_lightmap_type:
				address = shader_template_information->get_lightmap_type(m_tag_index);
				break;
			case _standard_parameter_lightmap_specular_brightness:
				address = shader_template_information->get_lightmap_specular_brightness(m_tag_index);
				break;
			case _standard_parameter_lightmap_ambient_bias:
				address = shader_template_information->get_lightmap_ambient_bias(m_tag_index);
				break;
			case _standard_parameter_level_of_detail_bias:
				address = shader_template_information->get_level_of_detail_bias(m_tag_index);
				break;
			default:
				match_unreachable(THIS_FILE, 1116);
		}
	}

	return address;
}

void c_shader_template_interface::clear_parameter(long template_tag_index, long category_index, long parameter_index)
{
	c_shader_template_information *shader_template_information = shader_tag_interface_get(tag_get_group_tag(m_tag_index));

	if (category_index != NONE)
	{
		tag_block *parameters = shader_template_information->get_parameters(m_tag_index);
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, template_tag_index);
		s_shader_template_parameter *shader_template_parameter = get_shader_template_parameter(m_tag_index, shader_template_information, shader_template, category_index, parameter_index);
		long shader_parameter_index = find_shader_parameter_index(parameters, shader_template_parameter);

		if (shader_parameter_index != NONE)
		{
			if (!SHADER_PARAMETER_INDEX_IS_ANIMATION(parameter_index))
			{
				tag_block_delete_element(parameters, shader_parameter_index);
			}
			else
			{
				s_shader_parameter *shader_parameter = TAG_BLOCK_GET_ELEMENT(parameters, shader_parameter_index, s_shader_parameter);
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
			case _standard_parameter_material_name:
			{
				string_id *material_name = shader_template_information->get_material_name(m_tag_index);

				if (material_name)
				{
					*material_name = _string_id_empty_string;
				}
				break;
			}
		}
	}
}

tag_block *c_shader_template_interface::get_parameter_block()
{
	c_shader_template_information *shader_template_information = shader_tag_interface_get(tag_get_group_tag(m_tag_index));

	return shader_template_information->get_parameters(m_tag_index);
}

static c_tag_template_interface *create_shader_template_interface()
{
	return new c_shader_template_interface();
}
