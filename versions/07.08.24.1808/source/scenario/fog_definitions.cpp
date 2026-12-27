/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "game/materials.h"
#include "scenario/fog_definitions.h"
#include "sound/sound_definitions.h"
#include "sound/sound_environment_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- forward declarations */

class c_material_string_editor;

/* ---------- prototypes */

static bool planar_fog_postprocess(long tag_index, s_planar_fog_definition *definition, bool for_editing);
static bool patchy_fog_postprocess(long tag_index, s_patchy_fog_definition *definition, bool for_editing);

/* ---------- globals */

extern c_material_string_editor g_material_string_editor;

/* of the sound definitions */
extern real_definition gain_decibel_definition;

TAG_REFERENCE_DEFINITION(global_sound_environment_reference, SOUND_ENVIRONMENT_DEFINITION_TAG);
TAG_REFERENCE_DEFINITION(global_patchy_fog_reference, PATCHY_FOG_DEFINITION_TAG);

TAG_BLOCK(planar_fog_patchy_fog_block, 1, sizeof(s_planar_fog_patchy_fog), NULL, NULL, NULL)
{
	{ _field_real_rgb_color, "color" },
	FIELD_PAD(12),
	{ _field_real_fraction_bounds, "density:[0,1]" },
	{ _field_real_bounds, "distance:world units" },
	FIELD_USELESS_PAD(16),
	{ _field_real_fraction, "min depth fraction:[0,1]#in range (0,max_depth) world units, where patchy fog starts fading in" },
	FIELD_USELESS_PAD(12),
	{ _field_tag_reference, "patchy fog", &global_patchy_fog_reference },
	FIELD_TERMINATOR
};

TAG_FLAGS(planar_fog_flags, 6)
{
	"render only submerged geometry",
	"extend infinitely while visible",
	"don't floodfill",
	"aggressive floodfill",
	"do not render",
	"do not render unless submerged"
};

TAG_GROUP_FULL(planar_fog, PLANAR_FOG_DEFINITION_TAG, 1, sizeof(struct s_planar_fog_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, planar_fog_postprocess, NULL, NULL, NULL)
{
	FIELD_EXPLANATION("PLANAR FOG", "Please don't use these flags unless you know what you're doing! Come talk to Bernie first."),
	{ _field_word_flags, "flags", &planar_fog_flags },
	{ _field_short_integer, "priority" },
	{ _field_string_id, "global material name", &g_material_string_editor, 'sted' },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_USELESS_PAD(72),
	FIELD_EXPLANATION("DENSITY", ""),
	FIELD_USELESS_PAD(4),
	{ _field_real_fraction, "maximum density:[0,1]#planar fog density is clamped to this value" },
	FIELD_USELESS_PAD(4),
	{ _field_real, "opaque distance:world units#the fog becomes opaque (maximum density) at this distance from the viewer" },
	FIELD_USELESS_PAD(4),
	{ _field_real, "opaque depth:world units#the fog becomes opaque at this distance below fog plane" },
	FIELD_EXPLANATION("DENSITY (ADVANCED CONTROLS)", ""),
	{ _field_real_bounds, "atmospheric-planar depth:world units#distances above fog plane where atmospheric fog supercedes planar fog and visa-versa" },
	{ _field_real, "eye offset scale:[-1,1]#negative numbers are bad, mmmkay?" },
	FIELD_USELESS_PAD(32),
	FIELD_EXPLANATION("COLOR", ""),
	{ _field_real_rgb_color, "color" },
	FIELD_USELESS_PAD(100),
	{ _field_block, "patchy fog", &planar_fog_patchy_fog_block },
	FIELD_EXPLANATION("SOUND", ""),
	{ _field_tag_reference, "background sound", &global_looping_sound_reference },
	{ _field_tag_reference, "sound environment", &global_sound_environment_reference },
	{ _field_real, "environment damping factor#scales the surrounding background sound by this much", &gain_decibel_definition },
	{ _field_real, "background sound gain#scale for fog background sound", &gain_decibel_definition },
	{ _field_tag_reference, "enter sound", &global_sound_reference },
	{ _field_tag_reference, "exit sound", &global_sound_reference },
	FIELD_USELESS_PAD(80),
	FIELD_TERMINATOR
};

TAG_FLAGS(patchy_fog_flags, 2)
{
	"separate layer depths",
	"sort behind transparents"
};

TAG_GROUP_FULL(patchy_fog, PATCHY_FOG_DEFINITION_TAG, 1, sizeof(struct s_patchy_fog_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, patchy_fog_postprocess, NULL, NULL, NULL)
{
	FIELD_EXPLANATION("PATCHY FOG", "Use the separate_layer_depths flag carefully, it's expensive!"),
	{ _field_word_flags, "flags", &patchy_fog_flags },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(60),
	FIELD_EXPLANATION("MOVEMENT MODIFIERS", ""),
	{ _field_real_fraction, "rotation multiplier:[0,1]" },
	{ _field_real_fraction, "strafing multiplier:[0,1]" },
	{ _field_real_fraction, "zoom multiplier:[0,1]" },
	FIELD_USELESS_PAD(32),
	FIELD_EXPLANATION("NOISE MAP", ""),
	{ _field_real, "noise map scale#0 defaults to 1" },
	{ _field_tag_reference, "noise map", &global_bitmap_reference },
	{ _field_real, "noise vertical scale forward#0 defaults to 1" },
	{ _field_real, "noise vertical scale up#0 defaults to 1" },
	{ _field_real, "noise opacity scale up#0 defaults to 1" },
	FIELD_USELESS_PAD(20),
	FIELD_EXPLANATION("ANIMATION", ""),
	{ _field_real, "animation period:seconds" },
	FIELD_USELESS_PAD(4),
	{ _field_real_bounds, "wind velocity:world units per second" },
	{ _field_real_bounds, "wind period:seconds#0 defaults to 1" },
	{ _field_real_fraction, "wind acceleration weight:[0,1]" },
	{ _field_real_fraction, "wind perpendicular weight:[0,1]" },
	{ _field_real, "wind constant velocity x:world units per second" },
	{ _field_real, "wind constant velocity y:world units per second" },
	{ _field_real, "wind constant velocity z:world units per second" },
	FIELD_USELESS_PAD(20),
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool planar_fog_postprocess(long tag_index, s_planar_fog_definition *definition, bool for_editing)
{
	if (!for_editing)
	{
		if (definition->global_material_name != _string_id_empty_string)
		{
			definition->runtime_global_material_type = global_material_name_resolve(definition->global_material_name);

			if (!global_get_material(definition->runtime_global_material_type))
			{
				definition->runtime_global_material_type = k_global_material_type_default;
			}
		}
		else
		{
			definition->runtime_global_material_type = k_global_material_type_invalid;
		}
	}

	return true;
}

static bool patchy_fog_postprocess(long tag_index, s_patchy_fog_definition *definition, bool for_editing)
{
	if (!for_editing)
	{
		if (definition->noise_map_scale == 0.0f)
		{
			definition->noise_map_scale = 1.0f;
		}

		if (definition->noise_vertical_scale_forward == 0.0f)
		{
			definition->noise_vertical_scale_forward = 1.0f;
		}

		if (definition->noise_vertical_scale_up == 0.0f)
		{
			definition->noise_vertical_scale_up = 1.0f;
		}

		if (definition->noise_opacity_scale_up == 0.0f)
		{
			definition->noise_opacity_scale_up = 1.0f;
		}

		if (definition->rotation_multiplier == 0.0f)
		{
			definition->rotation_multiplier = 1.0f;
		}

		if (definition->strafing_multiplier == 0.0f)
		{
			definition->strafing_multiplier = 1.0f;
		}

		if (definition->zoom_multiplier == 0.0f)
		{
			definition->zoom_multiplier = 1.0f;
		}

		if (definition->wind_period.min == 0.0f)
		{
			definition->wind_period.min = 1.0f;
		}

		if (definition->wind_period.max == 0.0f)
		{
			definition->wind_period.max = 1.0f;
		}
	}

	return true;
}

#endif // TAG_BUILD
