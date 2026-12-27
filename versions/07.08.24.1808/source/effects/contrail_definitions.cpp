/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "effects/contrail_definitions.h"
#include "math/periodic_functions.h"
#include "physics/point_physics.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- constants */

/* _shader.type */
enum
{
	_shader_type_effect = 1
};

/* ---------- prototypes */

static wchar_t *contrail_point_state_format(long tag_index, tag_block *block, long state_index, wchar_t *string, long string_size);
static bool contrail_postprocess(long tag_index, contrail_definition *definition, bool for_editing);

/* ---------- globals */

TAG_FLAGS(contrail_point_state_scale_flags, NUMBER_OF_CONTRAIL_POINT_STATE_SCALEABLE_VALUES)
{
	"duration",
	"duration delta",
	"transition duration",
	"transition duration delta",
	"width",
	"color"
};

TAG_BLOCK(contrail_point_states_block, MAXIMUM_CONTRAIL_POINT_STATES_PER_CONTRAIL, sizeof(struct contrail_point_state), NULL, contrail_point_state_format, NULL)
{
	FIELD_EXPLANATION("state timing", ""),
	{ _field_real_bounds, "duration:seconds:seconds#the time a point spends in this state" },
	{ _field_real_bounds, "transition duration:seconds#the time a point takes to transition to the next state" },
	FIELD_EXPLANATION("point variables", ""),
	{ _field_tag_reference, "physics", &global_point_physics_reference },
	FIELD_USELESS_PAD(32),
	{ _field_real, "width:world units#contrail width at this point" },
	{ _field_real_argb_color, "color lower bound#contrail color at this point" },
	{ _field_real_argb_color, "color upper bound#contrail color at this point" },
	{ _field_long_flags, "scale flags#these flags determine which fields are scaled by the contrail density", &contrail_point_state_scale_flags },
	FIELD_TERMINATOR
};

TAG_ENUM(contrail_render_type_enum, NUMBER_OF_CONTRAIL_DEFINITION_RENDER_TYPES)
{
	"vertical orientation",
	"horizontal orientation",
	"media mapped",
	"ground mapped",
	"viewer facing",
	"double-marker linked"
};

TAG_FLAGS(contrail_flags, NUMBER_OF_CONTRAIL_DEFINITION_FLAGS)
{
	"first point unfaded",
	"last point unfaded",
	"points start pinned to media",
	"points start pinned to ground",
	"points always pinned to media",
	"points always pinned to ground",
	"edge effect fades slowly",
	"dont't inherit object change color"
};

TAG_FLAGS(contrail_scale_flags, NUMBER_OF_CONTRAIL_DEFINITION_SCALEABLE_VALUES)
{
	"point generation rate",
	"point velocity",
	"point velocity delta",
	"point velocity cone angle",
	"inherited velocity fraction",
	"sequence animation rate",
	"texture scale u",
	"texture scale v",
	"texture animation u",
	"texture animation v"
};

TAG_GROUP_FULL(contrail, CONTRAIL_DEFINITION_TAG, 3, sizeof(struct contrail_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, contrail_postprocess, NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &contrail_flags },
	{ _field_word_flags, "scale flags#these flags determine which fields are scaled by the contrail density", &contrail_scale_flags },
	FIELD_EXPLANATION("point creation", ""),
	{ _field_real, "point generation rate:points per second#this many points are generated per second" },
	{ _field_real_bounds, "point velocity:world units per second#velocity added to each point's initial velocity" },
	{ _field_angle, "point velocity cone angle:degrees#initial velocity is inside the cone defined by the marker's forward vector and this angle" },
	{ _field_real_fraction, "inherited velocity fraction#fraction of parent object's velocity that is inherited by contrail points." },
	FIELD_EXPLANATION("rendering", ""),
	{ _field_enum, "render type#this specifies how the contrail is oriented in space", &contrail_render_type_enum },
	FIELD_PAD(2),
	{ _field_real, "texture repeats u#texture repeats per contrail segment" },
	{ _field_real, "texture repeats v#texture repeats across contrail width" },
	{ _field_real, "texture animation u:repeats per second#the texture along the contrail is animated by this value" },
	{ _field_real, "texture animation v:repeats per second#the texture across the contrail is animated by this value" },
	{ _field_real, "animation rate:frames per second" },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_short_integer, "first sequence index" },
	{ _field_short_integer, "sequence count" },
	FIELD_USELESS_PAD(64),
	SHADER_EFFECT_FIELDS,
	{ _field_block, "point states", &contrail_point_states_block },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_contrail_reference, CONTRAIL_DEFINITION_TAG);

/* ---------- private code */

static wchar_t *contrail_point_state_format(long tag_index, tag_block *block, long state_index, wchar_t *string, long string_size)
{
	contrail_point_state const *state = TAG_BLOCK_GET_ELEMENT(block, state_index, contrail_point_state);

	csnzprintf(string, string_size, L"%.2f", state->duration_lower_bound);

	if (state->duration_upper_bound != state->duration_lower_bound)
	{
		csnzappendf(string, string_size, L"-%.2f", state->duration_upper_bound);
	}

	if (state->transition_duration_upper_bound != 0.0f)
	{
		csnzappendf(string, string_size, L" + %.2f", state->transition_duration_lower_bound);

		if (state->transition_duration_lower_bound != state->transition_duration_upper_bound)
		{
			csnzappendf(string, string_size, L"-%.2f", state->transition_duration_upper_bound);
		}
	}

	csnzappendf(string, string_size, L" ");
	csnzappendf(string, string_size, c_string_resource(4714).c_str());

	return string;
}

static bool contrail_postprocess(long tag_index, contrail_definition *definition, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		if (definition->point_generation_rate <= 0.0f)
		{
			error(_error_silent, "contrail point generation rate must be greater than zero.");
			definition->point_generation_rate = 30.0f;
		}

		if (definition->render_type == _contrail_render_type_media)
		{
			SET_FLAG(definition->flags, _contrail_points_start_on_media_bit, true);
			SET_FLAG(definition->flags, _contrail_points_start_on_ground_bit, false);
			SET_FLAG(definition->flags, _contrail_points_pinned_to_media_bit, true);
			SET_FLAG(definition->flags, _contrail_points_pinned_to_ground_bit, false);
		}
		else if (definition->render_type == _contrail_render_type_ground)
		{
			SET_FLAG(definition->flags, _contrail_points_start_on_media_bit, false);
			SET_FLAG(definition->flags, _contrail_points_start_on_ground_bit, true);
			SET_FLAG(definition->flags, _contrail_points_pinned_to_media_bit, false);
			SET_FLAG(definition->flags, _contrail_points_pinned_to_ground_bit, true);
		}
		else if (definition->render_type == _contrail_render_type_linked)
		{
			SET_FLAG(definition->flags, _contrail_points_start_on_media_bit, false);
			SET_FLAG(definition->flags, _contrail_points_start_on_ground_bit, false);
			SET_FLAG(definition->flags, _contrail_points_pinned_to_media_bit, false);
			SET_FLAG(definition->flags, _contrail_points_pinned_to_ground_bit, false);
		}

		success &= definition->states.count > 0;
		definition->shader.shader.type = _shader_type_effect;
	}

	return success;
}

#endif // TAG_BUILD
