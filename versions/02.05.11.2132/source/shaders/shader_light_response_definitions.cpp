/* ---------- headers */

#include "cseries/cseries.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_light_response_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static bool shader_light_response_conversion_func(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_shader_light_response_reference, SHADER_LIGHT_RESPONSE_DEFINITION_TAG);

TAG_ENUM(shader_light_response_pass_reference_layer_enum, k_shader_light_response_layer_count)
{
	"accumulate",
	"utility",
	"lightmap (indirect)",
	"lightmap (diffuse)",
	"lightmap (specular)"
};

TAG_BLOCK_NAMED(shader_light_response_mixer_block, "mixer", k_maximum_mixers_per_shader_light_response_pass, sizeof(s_shader_template_mixer), NULL, NULL, NULL)
{
	{ _field_string_id, "input parameter A" },
	{ _field_string_id, "input parameter B" },
	FIELD_USELESS_PAD(64),
	{ _field_string_id, "output parameter (A x B)^" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(shader_light_response_pass_reference_block, "pass", k_maximum_pass_references_per_shader_light_response, sizeof(s_shader_template_pass_reference), NULL, NULL, NULL)
{
	{ _field_enum, "layer", &shader_light_response_pass_reference_layer_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(64),
	{ _field_tag_reference, "pass^", &global_shader_pass_reference },
	FIELD_USELESS_PAD(64),
	{ _field_block, "mixers", &shader_light_response_mixer_block },
	FIELD_USELESS_PAD(64),
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_light_response_global_lighting_block, k_shader_global_lighting_model_count, sizeof(s_shader_template_global_lighting_model_reference), NULL, global_lighting_format_proc, NULL)
{
	{ _field_enum, "lighting model", &shader_template_global_lighting_model_enum },
	FIELD_PAD(2),
	{ _field_block, "pass", &shader_light_response_pass_reference_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_light_response_dynamic_lighting_block, k_shader_global_lighting_model_count, sizeof(s_shader_template_global_lighting_model_reference), NULL, global_lighting_format_proc, NULL)
{
	{ _field_enum, "lighting model", &shader_template_global_lighting_model_enum },
	FIELD_PAD(2),
	{ _field_block, "pass", &shader_light_response_pass_reference_block },
	FIELD_TERMINATOR
};

static tag_field shader_light_response_fields_v1[] =
{
	{ _field_block, "pass references", &shader_light_response_pass_reference_block },
	FIELD_USELESS_PAD(128),
	FIELD_TERMINATOR
};

static tag_field shader_light_response_fields_v2[] =
{
	{ _field_block, "global lighting", &shader_light_response_global_lighting_block },
	{ _field_block, "dynamic lighting", &shader_light_response_dynamic_lighting_block },
	FIELD_TERMINATOR
};

static tag_field_set shader_light_response_field_sets[] =
{
	TAG_FIELD_SET(shader_light_response_fields_v1, 0, shader_light_response_conversion_func, sizeof(s_shader_light_response_definition_v1)),
	TAG_FIELD_SET(shader_light_response_fields_v2, 0, NULL, sizeof(s_shader_light_response_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(shader_light_response_block, "shader_light_response", 1, shader_light_response_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(shader_light_response, SHADER_LIGHT_RESPONSE_DEFINITION_TAG, 1, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, shader_light_response_block);

/* ---------- private code */

/* The old passes become those of the first lighting model, for lightmaps as well as for lights. */
static bool shader_light_response_conversion_func(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	s_shader_light_response_definition_v1 const *old_definition = (s_shader_light_response_definition_v1 const *)old_elements;
	s_shader_light_response_definition *new_definition = (s_shader_light_response_definition *)new_elements;

	tag_block_resize(&new_definition->global_lighting_models, 1);
	tag_block_resize(&new_definition->dynamic_lighting_models, 1);

	for (long pass_index = 0; pass_index < old_definition->passes.count; pass_index++)
	{
		s_shader_template_pass_reference const *old_pass = TAG_BLOCK_GET_ELEMENT(&old_definition->passes, pass_index, s_shader_template_pass_reference);
		s_shader_template_global_lighting_model_reference *lighting_model;
		s_shader_template_pass_reference *new_pass;
		long new_pass_index;

		switch (old_pass->layer)
		{
		case _shader_light_response_layer_accumulate:
		case _shader_light_response_layer_utility:
			lighting_model = TAG_BLOCK_GET_ELEMENT(&new_definition->dynamic_lighting_models, 0, s_shader_template_global_lighting_model_reference);
			lighting_model->lighting_model = _shader_global_lighting_model_legacy;
			new_pass_index = tag_block_add_element(&lighting_model->passes);
			new_pass = TAG_BLOCK_GET_ELEMENT(&lighting_model->passes, new_pass_index, s_shader_template_pass_reference);
			break;
		case _shader_light_response_layer_lightmap_indirect:
		case _shader_light_response_layer_lightmap_diffuse:
		case _shader_light_response_layer_lightmap_specular:
			lighting_model = TAG_BLOCK_GET_ELEMENT(&new_definition->global_lighting_models, 0, s_shader_template_global_lighting_model_reference);
			lighting_model->lighting_model = _shader_global_lighting_model_legacy;
			new_pass_index = tag_block_add_element(&lighting_model->passes);
			new_pass = TAG_BLOCK_GET_ELEMENT(&lighting_model->passes, new_pass_index, s_shader_template_pass_reference);
			break;
		default:
			continue;
		}

		if (new_pass)
		{
			new_pass->layer = old_pass->layer;
			tag_reference_set(&new_pass->shader_pass, old_pass->shader_pass.group_tag, old_pass->shader_pass.name);
			new_pass->shader_pass.index = old_pass->shader_pass.index;
			tag_block_resize(&new_pass->mixers, 0);
		}
	}

	return true;
}
