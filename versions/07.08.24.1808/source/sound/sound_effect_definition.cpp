/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/function_editor_definitions.h"
#include "math/function_definitions.h"
#include "sound/sound_effect_definitions.h"
#include "sound/sound_effect_template_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_effect_definition.cpp"

enum
{
	k_kilo = 1024
};

enum
{
	k_maximum_number_of_sound_effect_components = 16,
	k_maximum_number_of_sound_effect_parameters = 128,
	k_maximum_number_of_sound_effect_templates = 8,
	k_maximum_sound_effect_hardware_format_size = 1024
};

/* ---------- types */

struct s_sound_effect_override_parameter_v1
{
	string_id name;
	long integer_value;
	real real_value;
};

/* ---------- prototypes */

static bool convert_sound_effect_override_parameters_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static void sound_effect_override_parameter_construct(void *element);
static void sound_effect_template_parameter_construct(void *element);
static void sound_effect_template_sound_input_construct(void *element);
static bool convert_sound_effect_template(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool sound_effect_template_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

extern tag_struct_definition mapping_function;
extern tag_block_definition platform_sound_effect_collection_block;
extern tag_block_definition sound_effect_override_parameters_block;
extern tag_block_definition sound_effect_template_additional_sound_input_block;

c_function_default_scalar_editor g_sound_effect_parameter_function_editor(&sound_effect_override_parameters_block);
c_function_default_scalar_editor_misc_parameters_only g_sound_effect_sound_input_function_editor(&sound_effect_override_parameters_block);
static c_function_default_scalar_editor sound_effect_template_sound_input_function_editor(&sound_effect_template_additional_sound_input_block);

TAG_ENUM(sound_effect_function_input_enum, 3)
{
	"time",
	"scale",
	"rolloff"
};

static TAG_REFERENCE_DEFINITION(sound_effect_struct_definition_reference, SOUND_EFFECT_TEMPLATE_DEFINITION_TAG);

static unsigned long sound_effect_component_sound_reference_group_tags[] = { LOOPING_SOUND_DEFINITION_TAG, SOUND_DEFINITION_TAG, NONE };
static tag_reference_definition sound_effect_component_sound_reference = { 0, NONE, sound_effect_component_sound_reference_group_tags };

TAG_FLAGS(sound_effect_component_flags, 6)
{
	"don't play at start",
	"play on stop",
	"",
	"play alternate",
	"",
	"sync with origin looping sound"
};

TAG_BLOCK(sound_effect_component_block, k_maximum_number_of_sound_effect_components, sizeof(s_sound_effect_component_definition), NULL, NULL, NULL)
{
	{ _field_tag_reference, "sound^", &sound_effect_component_sound_reference },
	{ _field_real, "gain:dB#additional attenuation to sound", NULL, '+dB+' },
	{ _field_long_flags, "flags", &sound_effect_component_flags },
	FIELD_TERMINATOR
};

static tag_field g_sound_effect_override_parameters_fields_v1[] =
{
	{ _field_string_id, "name" },
	{ _field_long_integer, "integer value" },
	{ _field_real, "real value" },
	FIELD_TERMINATOR
};

static tag_field g_sound_effect_override_parameters_fields_v2[] =
{
	{ _field_string_id, "name" },
	{ _field_string_id, "input", &sound_effect_function_input_enum, 'fnin' },
	{ _field_string_id, "range", &sound_effect_function_input_enum, 'fnir' },
	{ _field_real, "time period: seconds", NULL, 'fn**' },
	{ _field_long_integer, "integer value" },
	{ _field_real, "real value" },
	{ _field_custom, "sound effect value", &g_sound_effect_parameter_function_editor, 'fned' },
	{ _field_struct, "function value", &mapping_function },
	FIELD_TERMINATOR
};

static tag_field_set sound_effect_override_parameters_block_field_sets[] =
{
	TAG_FIELD_SET(g_sound_effect_override_parameters_fields_v1, 0, convert_sound_effect_override_parameters_v1, sizeof(s_sound_effect_override_parameter_v1)),
	TAG_FIELD_SET(g_sound_effect_override_parameters_fields_v2, 0, NULL, sizeof(s_sound_effect_override_parameter))
};

TAG_BLOCK_DEFINITION(sound_effect_override_parameters_block, "sound_effect_override_parameters_block", k_maximum_number_of_sound_effect_parameters, sound_effect_override_parameters_block_field_sets, NULL, NULL, sound_effect_override_parameter_construct, NULL, NULL);

TAG_BLOCK(sound_effect_overrides_block, 128, sizeof(s_sound_effect_override_collection), NULL, NULL, NULL)
{
	{ _field_string_id, "name" },
	{ _field_block, "overrides", &sound_effect_override_parameters_block },
	FIELD_TERMINATOR
};

static TAG_DATA_DEFINITION(sound_effect_hardware_format_data_definition, 0, 2, k_maximum_sound_effect_hardware_format_size, NULL, NULL);

GLOBAL_TAG_STRUCT(sound_effect_struct_definition, 'ssfx', "", sizeof(s_sound_effect_definition))
{
	{ _field_custom, "sound effect", (void *)'ssfx', 'tmpl' },
	{ _field_tag_reference, "", &sound_effect_struct_definition_reference },
	{ _field_block, "components", &sound_effect_component_block },
	{ _field_block, "", &sound_effect_overrides_block },
	{ _field_data, "", &sound_effect_hardware_format_data_definition },
	{ _field_block, "", &platform_sound_effect_collection_block },
	FIELD_TERMINATOR
};

extern tag_block_definition platform_sound_effect_template_collection_block;

TAG_ENUM(sound_effect_template_parameter_type_enum, 3)
{
	"integer",
	"real",
	"filter type"
};

TAG_FLAGS(sound_effect_template_parameter_flags, 1)
{
	"expose as function"
};

TAG_FLAGS(sound_effect_templates_flags, 2)
{
	"use high level parameters",
	"custom parameters"
};

TAG_BLOCK_CONSTRUCTED(static, sound_effect_template_parameter_block, "sound_effect_template_parameter_block", k_maximum_number_of_sound_effect_parameters, sizeof(s_sound_effect_template_parameter_definition), NULL, NULL, sound_effect_template_parameter_construct, NULL)
{
	{ _field_string_id, "name" },
	{ _field_enum, "type", &sound_effect_template_parameter_type_enum },
	{ _field_word_flags, "flags", &sound_effect_template_parameter_flags },
	{ _field_long_integer, "hardware offset" },
	{ _field_long_integer, "default enum integer value" },
	{ _field_real, "default scalar value" },
	{ _field_custom, "default function", &g_default_function_editor, 'fned' },
	{ _field_struct, "default function", &mapping_function },
	{ _field_real, "minimum scalar value" },
	{ _field_real, "maximum scalar value" },
	FIELD_TERMINATOR
};

static TAG_DATA_DEFINITION(sound_effect_template_explanation, 6, 0, 64*k_kilo, NULL, NULL);

static tag_field g_sound_effect_template_fields[] =
{
	{ _field_string_id, "dsp effect" },
	FIELD_EXPLANATION("WARNING", "DON'T MODIFY THIS TAG UNLESS YOU KNOW WHAT YOU ARE DOING"),
	{ _field_data, "explanation", &sound_effect_template_explanation },
	{ _field_long_flags, "flags", &sound_effect_templates_flags },
	{ _field_short_integer, "" },
	{ _field_short_integer, "" },
	{ _field_block, "parameters", &sound_effect_template_parameter_block },
	FIELD_TERMINATOR
};

static tag_field_set sound_effect_templates_block_field_sets[] =
{
	TAG_FIELD_SET(g_sound_effect_template_fields, 0, NULL, sizeof(s_sound_effect_template_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(sound_effect_templates_block, "sound_effect_templates_block", k_maximum_number_of_sound_effect_templates, sound_effect_templates_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK_CONSTRUCTED(extern, sound_effect_template_additional_sound_input_block, "sound_effect_template_additional_sound_input_block", 1, sizeof(s_sound_effect_template_sound_input_definition), NULL, NULL, sound_effect_template_sound_input_construct, NULL)
{
	{ _field_string_id, "dsp effect" },
	{ _field_custom, "low frequency sound", &sound_effect_template_sound_input_function_editor, 'fned' },
	{ _field_struct, "low frequency sound", &mapping_function },
	{ _field_real, "time period: seconds", NULL, 'fn**' },
	FIELD_TERMINATOR
};

static tag_field g_sound_effect_template_collection_fields[] =
{
	{ _field_block, "template collection", &sound_effect_templates_block },
	{ _field_string_id, "input effect name" },
	{ _field_block, "additional sound inputs", &sound_effect_template_additional_sound_input_block },
	{ _field_block, "", &platform_sound_effect_template_collection_block },
	FIELD_TERMINATOR
};

static tag_field_set sound_effect_template_block_field_sets[] =
{
	TAG_FIELD_SET(g_sound_effect_template_fields, 0, convert_sound_effect_template, sizeof(s_sound_effect_template_definition)),
	TAG_FIELD_SET(g_sound_effect_template_collection_fields, 0, NULL, sizeof(struct s_sound_effect_template_collection))
};

static TAG_BLOCK_WITH_FIELD_SETS(sound_effect_template_block, "sound_effect_template", 1, sound_effect_template_block_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(sound_effect_template, SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, 1, FLAG(_tag_group_can_be_reloaded_bit), NONE, sound_effect_template_postprocess, sound_effect_template_block);

/* ---------- code */

static bool convert_sound_effect_override_parameters_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 136, old_fields==g_sound_effect_override_parameters_fields_v1);
	match_assert(THIS_FILE, 137, new_fields==g_sound_effect_override_parameters_fields_v2);
	match_assert(THIS_FILE, 138, old_count==1);
	match_assert(THIS_FILE, 139, new_count==1);
	match_assert(THIS_FILE, 140, old_count==new_count);
	match_assert(THIS_FILE, 141, old_element_size==sizeof(s_sound_effect_override_parameter_v1));
	match_assert(THIS_FILE, 142, new_element_size==sizeof(s_sound_effect_override_parameter));

	bool success = true;
	s_sound_effect_override_parameter_v1 const *old_parameter = (s_sound_effect_override_parameter_v1 const *)old_elements;
	s_sound_effect_override_parameter *new_parameter = (s_sound_effect_override_parameter *)new_elements;

	new_parameter->integer_value = old_parameter->integer_value;
	new_parameter->real_value = old_parameter->real_value;
	new_parameter->function_value.initialize();
	new_parameter->function_value.set_function_type(c_function_definition::_function_type_constant);
	new_parameter->function_value.set_color_graph_type(0);
	new_parameter->function_value.set_constant(0, old_parameter->integer_value != 0 ? (real)old_parameter->integer_value : old_parameter->real_value != 0.0f ? old_parameter->real_value : 0.0f);
	new_parameter->input = _string_id_time;
	new_parameter->time_period = 1.0f;
	new_parameter->name = old_parameter->name;

	return success;
}

static void sound_effect_override_parameter_construct(void *element)
{
	s_sound_effect_override_parameter *parameter = (s_sound_effect_override_parameter *)element;

	parameter->time_period = 1.0f;
	parameter->input = _string_id_time;
}

static void sound_effect_template_parameter_construct(void *element)
{
	s_sound_effect_template_parameter_definition *parameter = (s_sound_effect_template_parameter_definition *)element;

	parameter->default_function.set_function_type(c_function_definition::_function_type_constant);
	parameter->default_function.set_ranged(false);
}

static void sound_effect_template_sound_input_construct(void *element)
{
	s_sound_effect_template_sound_input_definition *sound_input = (s_sound_effect_template_sound_input_definition *)element;

	sound_input->low_frequency_sound.set_function_type(c_function_definition::_function_type_periodic);
	sound_input->low_frequency_sound.set_ranged(false);
	sound_input->low_frequency_sound.set_function_index(0, 2);
	sound_input->low_frequency_sound.set_amplitude_range_min(0, 0.0f);
	sound_input->low_frequency_sound.set_amplitude_range_max(0, 1.0f);
	sound_input->low_frequency_sound.set_clamp_range_min(0.0f);
	sound_input->low_frequency_sound.set_clamp_range_max(1.0f);
	sound_input->time_period = 1.0f;
}

static bool convert_sound_effect_template(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 351, old_fields==g_sound_effect_template_fields);
	match_assert(THIS_FILE, 352, new_fields==g_sound_effect_template_collection_fields);
	match_assert(THIS_FILE, 353, old_count==1);
	match_assert(THIS_FILE, 354, new_count==1);
	match_assert(THIS_FILE, 355, old_element_size==sizeof(s_sound_effect_template_definition));
	match_assert(THIS_FILE, 356, new_element_size==sizeof(s_sound_effect_template_collection));

	bool success = false;
	s_sound_effect_template_definition const *old_template = (s_sound_effect_template_definition const *)old_elements;
	s_sound_effect_template_collection *collection = (s_sound_effect_template_collection *)new_elements;

	tag_block_initialize(&collection->templates, &sound_effect_templates_block);

	if (tag_block_add_element(&collection->templates) == 0)
	{
		csmemcpy(TAG_BLOCK_GET_ELEMENT(&collection->templates, 0, s_sound_effect_template_definition), old_template, sizeof(s_sound_effect_template_definition));
		success = true;
	}

	tag_block_initialize(&collection->platform_templates, &platform_sound_effect_template_collection_block);

	return success;
}
