/* ---------- headers */

#include "cseries/cseries.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_validation.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- prototypes */

static bool shader_light_response_postprocess(long shader_light_response_index, bool for_editing);

/* ---------- globals */

extern tag_block_definition shader_template_category_block;
extern tag_block_definition shader_template_level_of_detail_block;

TAG_REFERENCE_DEFINITION(global_shader_light_response_reference, SHADER_LIGHT_RESPONSE_DEFINITION_TAG);

TAG_GROUP(shader_light_response, SHADER_LIGHT_RESPONSE_DEFINITION_TAG, 2, sizeof(s_shader_light_response_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, shader_light_response_postprocess)
{
	{ _field_block, "categories", &shader_template_category_block },
	{ _field_block, "shader LODs", &shader_template_level_of_detail_block },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

/* ---------- code */

static bool shader_light_response_postprocess(long shader_light_response_index, bool for_editing)
{
	if (!for_editing)
	{
		s_shader_light_response_definition *light_response = (s_shader_light_response_definition *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, shader_light_response_index);

		if (!shader_light_response_validate(shader_light_response_index))
		{
			SET_FLAG(light_response->runtime_flags, _shader_template_runtime_invalid_bit, true);
		}

		SET_FLAG(light_response->runtime_flags, _shader_template_runtime_postprocessed_bit, true);
	}

	return true;
}

#endif
