/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/function_editor_definitions.h"
#include "sound/sound_effect_definitions.h"
#include "sound/sound_effect_template_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_group_template_definitions.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_effect_template_information.cpp"

#define SOUND_EFFECT_TEMPLATE_PARAMETER_TYPES_WITH_FUNCTION (FLAG(_sound_effect_template_parameter_type_integer) | FLAG(_sound_effect_template_parameter_type_real))

/* ---------- types */

class c_sound_effect_template_interface : public c_tag_template_interface
{
public:
	c_sound_effect_template_interface()
	{
		m_tag_index = NONE;
		m_sound_effect = NULL;
	}

	virtual void initialize(long tag_index, __int64 block_offset);
	virtual tag_reference *get_template_reference(tag_reference_definition const **out_definition);
	virtual bool fill_layout(long template_tag_index, s_tag_template_layout *out_layout);
	virtual bool get_parameter_help(long template_tag_index, long category_index, long parameter_index, e_tag_template_help_type help_type, s_tag_template_parameter_help *help);
	virtual void *get_default_parameter(long template_tag_index, long category_index, long parameter_index);
	virtual void *get_parameter(long template_tag_index, long category_index, long parameter_index, unsigned long flags);
	virtual void clear_parameter(long template_tag_index, long category_index, long parameter_index);

private:
	s_sound_effect_definition *m_sound_effect;
};

/* ---------- prototypes */

long tag_block_find_element_by_string_id(tag_block const *block, string_id string);
long tag_block_find_or_add_element_by_string_id(tag_block *block, string_id string);
static c_tag_template_interface *create_sound_effect_template_interface();

/* ---------- globals */

static TAG_REFERENCE_DEFINITION(sound_effect_template_reference, SOUND_EFFECT_TEMPLATE_DEFINITION_TAG);

TAG_ENUM(sound_effect_filter_type_enum, 6)
{
	"low-pass",
	"high-pass",
	"band-pass",
	"band-pass zero gain",
	"notch",
	"all-pass"
};

static long const g_sound_effect_parameter_field_types[k_number_of_sound_effect_template_parameter_types] =
{
	_field_long_integer,
	_field_real,
	_field_long_enum
};

static void const *g_sound_effect_parameter_field_definitions[k_number_of_sound_effect_template_parameter_types] =
{
	NULL,
	NULL,
	&sound_effect_filter_type_enum
};

extern c_function_default_scalar_editor g_sound_effect_parameter_function_editor;
extern c_function_default_scalar_editor_misc_parameters_only g_sound_effect_sound_input_function_editor;

extern s_tag_template_definition g_sound_effect_tag_template_definition =
{
	'ssfx',
	0,
	create_sound_effect_template_interface
};

/* ---------- code */

bool c_sound_effect_template_interface::get_parameter_help(long template_tag_index, long category_index, long parameter_index, e_tag_template_help_type help_type, s_tag_template_parameter_help *help)
{
	bool has_help = false;

	return has_help;
}

tag_reference *c_sound_effect_template_interface::get_template_reference(tag_reference_definition const **out_definition)
{
	tag_reference *reference = NULL;

	if (m_sound_effect)
	{
		reference = &m_sound_effect->effect_template;

		if (out_definition)
		{
			*out_definition = &sound_effect_template_reference;
		}
	}

	return reference;
}

void c_sound_effect_template_interface::clear_parameter(long template_tag_index, long category_index, long parameter_index)
{
	if (m_sound_effect && template_tag_index != NONE)
	{
		s_sound_effect_template_collection *sfx_template_collection = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, template_tag_index);

		match_assert(THIS_FILE, 408, sfx_template_collection);

		if (IN_RANGE(category_index, 0, sfx_template_collection->templates.count - 1))
		{
			s_sound_effect_template_definition *effect_template = TAG_BLOCK_GET_ELEMENT(&sfx_template_collection->templates, category_index, s_sound_effect_template_definition);

			if (IN_RANGE(parameter_index, 0, effect_template->parameters.count - 1))
			{
				s_sound_effect_template_parameter_definition *parameter = TAG_BLOCK_GET_ELEMENT(&effect_template->parameters, parameter_index, s_sound_effect_template_parameter_definition);
				long collection_index = tag_block_find_element_by_string_id(&m_sound_effect->effect_template_overrides, effect_template->effect_name);

				if (collection_index != NONE)
				{
					s_sound_effect_override_collection *override_collection = TAG_BLOCK_GET_ELEMENT(&m_sound_effect->effect_template_overrides, collection_index, s_sound_effect_override_collection);
					long override_index = tag_block_find_element_by_string_id(&override_collection->overrides, parameter->name);

					if (override_index != NONE)
					{
						if (override_collection->overrides.count == 1)
						{
							tag_block_delete_element(&m_sound_effect->effect_template_overrides, collection_index);
						}
						else
						{
							tag_block_delete_element(&override_collection->overrides, override_index);
						}
					}
				}
			}
		}
		else if (category_index == sfx_template_collection->templates.count)
		{
			if (IN_RANGE(parameter_index, 0, sfx_template_collection->additional_sound_inputs.count - 1))
			{
				long collection_index = tag_block_find_element_by_string_id(&m_sound_effect->effect_template_overrides, _string_id_sfx_extra_sound_inputs);

				if (collection_index != NONE)
				{
					s_sound_effect_template_sound_input_definition *sound_input = TAG_BLOCK_GET_ELEMENT(&sfx_template_collection->additional_sound_inputs, 0, s_sound_effect_template_sound_input_definition);
					s_sound_effect_override_collection *override_collection = TAG_BLOCK_GET_ELEMENT(&m_sound_effect->effect_template_overrides, collection_index, s_sound_effect_override_collection);
					long override_index = tag_block_find_element_by_string_id(&override_collection->overrides, sound_input->dsp_effect_name);

					if (override_index != NONE)
					{
						if (override_collection->overrides.count == 1)
						{
							tag_block_delete_element(&m_sound_effect->effect_template_overrides, collection_index);
						}
						else
						{
							tag_block_delete_element(&override_collection->overrides, override_index);
						}
					}
				}
			}
		}
	}
}

void c_sound_effect_template_interface::initialize(long tag_index, __int64 block_offset)
{
	s_tag_block_offset_result result;

	if (tag_find_block_from_offset(tag_index, block_offset, &result))
	{
		void *element = tag_block_get_element(result.block, result.element_index);

		m_sound_effect = (s_sound_effect_definition *)offset_pointer(element, (long)result.element_offset);
	}
	else
	{
		m_sound_effect = NULL;
	}
}

static c_tag_template_interface *create_sound_effect_template_interface()
{
	return new c_sound_effect_template_interface;
}

bool c_sound_effect_template_interface::fill_layout(long template_tag_index, s_tag_template_layout *out_layout)
{
	match_assert(THIS_FILE, 119, out_layout);

	bool success = false;

	if (m_sound_effect && template_tag_index != NONE)
	{
		long category_index = 0;
		s_sound_effect_template_collection *sfx_template_collection = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, template_tag_index);

		match_assert(THIS_FILE, 127, sfx_template_collection);

		out_layout->category_count = 0;

		for (long template_index = 0; template_index < sfx_template_collection->templates.count; template_index++)
		{
			s_sound_effect_template_definition *effect_template = TAG_BLOCK_GET_ELEMENT(&sfx_template_collection->templates, template_index, s_sound_effect_template_definition);

			if (effect_template->parameters.count)
			{
				s_tag_template_category *category = &out_layout->categories[category_index];

				category->index = category_index;
				category->name = category_index == 0 ? string_id_new("EFFECT PARAMETERS") : (string_id)NONE;
				category->parameter_count = effect_template->parameters.count;

				if (effect_template->explanation.size > 1)
				{
					csstrnzcpy(category->explanation, (char const *)tag_data_get_address(&effect_template->explanation), sizeof(category->explanation));
				}

				for (long parameter_index = 0, parameter_count = effect_template->parameters.count, template_parameter_index = 0; parameter_index < parameter_count; parameter_index++)
				{
					s_sound_effect_template_parameter_definition *parameter = TAG_BLOCK_GET_ELEMENT(&effect_template->parameters, parameter_index, s_sound_effect_template_parameter_definition);

					if (IN_RANGE(parameter->type, 0, k_number_of_sound_effect_template_parameter_types))
					{
						s_tag_template_parameter *template_parameter = &category->parameters[template_parameter_index];

						if (TEST_MASK(FLAG(parameter->type), SOUND_EFFECT_TEMPLATE_PARAMETER_TYPES_WITH_FUNCTION) && parameter->flags.test(_sound_effect_template_parameter_expose_as_function_bit))
						{
							tag_template_build_function_parameter(string_id_get_string_const(parameter->name), &g_sound_effect_parameter_function_editor, template_parameter);
						}
						else
						{
							template_parameter->name = parameter->name;
							template_parameter->type = g_sound_effect_parameter_field_types[parameter->type];
							template_parameter->definition = g_sound_effect_parameter_field_definitions[parameter->type];
						}

						template_parameter->index = parameter_index;
						template_parameter_index++;
					}
				}

				category_index++;
				out_layout->category_count++;
			}
		}

		if (sfx_template_collection->additional_sound_inputs.count > 0)
		{
			s_tag_template_category *category = &out_layout->categories[category_index];

			category->index = category_index;
			category->name = category_index == 0 ? string_id_new("ADDITIONAL EFFECT INPUTS") : (string_id)NONE;
			category->parameter_count = sfx_template_collection->additional_sound_inputs.count;

			s_sound_effect_template_sound_input_definition *sound_input = TAG_BLOCK_GET_ELEMENT(&sfx_template_collection->additional_sound_inputs, 0, s_sound_effect_template_sound_input_definition);
			s_tag_template_parameter *template_parameter = &category->parameters[0];

			tag_template_build_function_parameter(string_id_get_string_const(sound_input->dsp_effect_name), &g_sound_effect_sound_input_function_editor, template_parameter);
			template_parameter->index = 0;
			category_index++;
			out_layout->category_count++;
		}

		success = true;
	}

	return success;
}

void *c_sound_effect_template_interface::get_default_parameter(long template_tag_index, long category_index, long parameter_index)
{
	void *result = NULL;

	if (template_tag_index != NONE)
	{
		s_sound_effect_template_collection *sfx_template_collection = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, template_tag_index);

		match_assert(THIS_FILE, 257, sfx_template_collection);

		if (IN_RANGE(category_index, 0, sfx_template_collection->templates.count - 1))
		{
			s_sound_effect_template_definition *effect_template = TAG_BLOCK_GET_ELEMENT(&sfx_template_collection->templates, category_index, s_sound_effect_template_definition);

			if (IN_RANGE(parameter_index, 0, effect_template->parameters.count - 1))
			{
				s_sound_effect_template_parameter_definition *parameter = TAG_BLOCK_GET_ELEMENT(&effect_template->parameters, parameter_index, s_sound_effect_template_parameter_definition);

				if (TEST_MASK(FLAG(parameter->type), SOUND_EFFECT_TEMPLATE_PARAMETER_TYPES_WITH_FUNCTION) && parameter->flags.test(_sound_effect_template_parameter_expose_as_function_bit))
				{
					result = &parameter->default_function;
				}
				else
				{
					switch (parameter->type)
					{
					case _sound_effect_template_parameter_type_real:
						result = &parameter->default_real_value;
						break;

					case _sound_effect_template_parameter_type_integer:
					case _sound_effect_template_parameter_type_filter_type:
						result = &parameter->default_integer_value;
						break;
					}
				}
			}
		}
	}

	return result;
}

void *c_sound_effect_template_interface::get_parameter(long template_tag_index, long category_index, long parameter_index, unsigned long flags)
{
	void *result = NULL;

	if (m_sound_effect && template_tag_index != NONE)
	{
		s_sound_effect_template_collection *sfx_template_collection = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, template_tag_index);

		match_assert(THIS_FILE, 305, sfx_template_collection);

		if (IN_RANGE(category_index, 0, sfx_template_collection->templates.count - 1))
		{
			s_sound_effect_template_definition *effect_template = TAG_BLOCK_GET_ELEMENT(&sfx_template_collection->templates, category_index, s_sound_effect_template_definition);

			if (IN_RANGE(parameter_index, 0, effect_template->parameters.count - 1))
			{
				s_sound_effect_template_parameter_definition *parameter = TAG_BLOCK_GET_ELEMENT(&effect_template->parameters, parameter_index, s_sound_effect_template_parameter_definition);
				long collection_index = TEST_BIT(flags, _tag_template_get_parameter_create_bit)
					? tag_block_find_or_add_element_by_string_id(&m_sound_effect->effect_template_overrides, effect_template->effect_name)
					: tag_block_find_element_by_string_id(&m_sound_effect->effect_template_overrides, effect_template->effect_name);

				if (collection_index != NONE)
				{
					s_sound_effect_override_collection *override_collection = TAG_BLOCK_GET_ELEMENT(&m_sound_effect->effect_template_overrides, collection_index, s_sound_effect_override_collection);
					long override_index = tag_block_find_element_by_string_id(&override_collection->overrides, parameter->name);

					if (override_index == NONE && TEST_BIT(flags, _tag_template_get_parameter_create_bit))
					{
						override_index = tag_block_find_or_add_element_by_string_id(&override_collection->overrides, parameter->name);

						s_sound_effect_override_parameter *override_parameter = TAG_BLOCK_GET_ELEMENT(&override_collection->overrides, override_index, s_sound_effect_override_parameter);

						override_parameter->function_value.duplicate(&parameter->default_function);
						override_parameter->integer_value = parameter->default_integer_value;
						override_parameter->real_value = parameter->default_real_value;
						override_parameter->time_period = 1.0f;
					}

					if (override_index != NONE)
					{
						s_sound_effect_override_parameter *override_parameter = TAG_BLOCK_GET_ELEMENT(&override_collection->overrides, override_index, s_sound_effect_override_parameter);

						if (TEST_MASK(FLAG(parameter->type), SOUND_EFFECT_TEMPLATE_PARAMETER_TYPES_WITH_FUNCTION) && parameter->flags.test(_sound_effect_template_parameter_expose_as_function_bit))
						{
							result = &override_parameter->function_value;
						}
						else
						{
							switch (parameter->type)
							{
							case _sound_effect_template_parameter_type_real:
								result = &override_parameter->real_value;
								break;

							case _sound_effect_template_parameter_type_integer:
							case _sound_effect_template_parameter_type_filter_type:
								result = &override_parameter->integer_value;
								break;
							}
						}
					}
				}
			}
		}
		else if (category_index == sfx_template_collection->templates.count)
		{
			if (IN_RANGE(parameter_index, 0, sfx_template_collection->additional_sound_inputs.count - 1))
			{
				long collection_index = TEST_BIT(flags, _tag_template_get_parameter_create_bit)
					? tag_block_find_or_add_element_by_string_id(&m_sound_effect->effect_template_overrides, _string_id_sfx_extra_sound_inputs)
					: tag_block_find_element_by_string_id(&m_sound_effect->effect_template_overrides, _string_id_sfx_extra_sound_inputs);

				if (collection_index != NONE)
				{
					s_sound_effect_template_sound_input_definition *sound_input = TAG_BLOCK_GET_ELEMENT(&sfx_template_collection->additional_sound_inputs, 0, s_sound_effect_template_sound_input_definition);
					s_sound_effect_override_collection *override_collection = TAG_BLOCK_GET_ELEMENT(&m_sound_effect->effect_template_overrides, collection_index, s_sound_effect_override_collection);
					long override_index = tag_block_find_element_by_string_id(&override_collection->overrides, sound_input->dsp_effect_name);

					if (override_index == NONE && TEST_BIT(flags, _tag_template_get_parameter_create_bit))
					{
						override_index = tag_block_find_or_add_element_by_string_id(&override_collection->overrides, sound_input->dsp_effect_name);

						s_sound_effect_override_parameter *override_parameter = TAG_BLOCK_GET_ELEMENT(&override_collection->overrides, override_index, s_sound_effect_override_parameter);

						override_parameter->function_value.duplicate(&sound_input->low_frequency_sound);
						override_parameter->time_period = sound_input->time_period;
					}

					if (override_index != NONE)
					{
						s_sound_effect_override_parameter *override_parameter = TAG_BLOCK_GET_ELEMENT(&override_collection->overrides, override_index, s_sound_effect_override_parameter);

						result = &override_parameter->function_value;
					}
				}
			}
		}
	}

	return result;
}
