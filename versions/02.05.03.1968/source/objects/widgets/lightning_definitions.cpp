/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "objects/object_definitions.h"
#include "objects/widgets/lightning_definitions.h"
#include "shaders/old_shader_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static bool lightning_postprocess(long tag_index, lightning_definition *definition, bool for_runtime);

/* ---------- globals */

TAG_FLAGS(lightning_marker_flags, NUMBER_OF_LIGHTNING_MARKER_FLAGS)
{
	"not connected to next marker"
};

TAG_BLOCK(lightning_marker_block, MAXIMUM_MARKERS_PER_LIGHTNING, sizeof(lightning_marker_definition), NULL, NULL, NULL)
{
	{ _field_string, "attachment marker" },
	{ _field_word_flags, "flags", &lightning_marker_flags },
	FIELD_PAD(2),
	{ _field_short_integer, "octaves to next marker" },
	FIELD_PAD(2),
	FIELD_PAD(76),
	{ _field_real_vector3d, "random position bounds:world units" },
	{ _field_real, "random jitter:world units" },
	{ _field_real, "thickness:world units" },
	{ _field_real_argb_color, "tint#alpha is brightness" },
	FIELD_PAD(76),
	FIELD_TERMINATOR
};

TAG_BLOCK(lightning_shader_block, 1, sizeof(shader_effect), NULL, NULL, NULL)
{
	FIELD_PAD(40),
	{ _field_word_flags, "shader flags", &shader_effect_flags },
	{ _field_enum, "framebuffer blend function", &shader_framebuffer_blend_functions_enum },
	{ _field_enum, "framebuffer fade mode", &shader_framebuffer_fade_modes_enum },
	{ _field_word_flags, "map flags", &shader_effect_map_flags },
	FIELD_PAD(28),
	FIELD_PAD(16),
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(56),
	FIELD_PAD(28),
	FIELD_TERMINATOR
};

TAG_FLAGS(lightning_flags, 1)
{
	"connect in a loop"
};

TAG_GROUP_FULL(lightning, LIGHTNING_DEFINITION_TAG, 1, sizeof(lightning_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, lightning_postprocess, NULL, NULL, NULL)
{
	FIELD_EXPLANATION("lightning", ""),
	FIELD_PAD(2),
	{ _field_short_integer, "count#number of overlapping lightning effects to render; 0 defaults to 1" },
	FIELD_PAD(16),
	{ _field_real, "near fade distance:world units#distance at which lightning is at full brightness" },
	{ _field_real, "far fade distance:world units#distance at which lightning is at zero brightness" },
	FIELD_PAD(16),
	{ _field_enum, "jitter scale source", &global_object_function_enum },
	{ _field_enum, "thickness scale source", &global_object_function_enum },
	{ _field_enum, "tint modulation source", &global_object_change_color_enum },
	{ _field_enum, "brightness scale source", &global_object_function_enum },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	FIELD_PAD(84),
	{ _field_block, "markers", &lightning_marker_block },
	{ _field_block, "shader", &lightning_shader_block },
	FIELD_PAD(88),
	FIELD_TERMINATOR
};

/* ---------- code */

static bool lightning_postprocess(long tag_index, lightning_definition *definition, bool for_runtime)
{
	if (!for_runtime)
	{
		short marker_index;
		short shader_index;

		if (definition->count <= 1)
		{
			definition->count = 1;
		}

		for (marker_index = 0; marker_index < definition->markers.count; marker_index++)
		{
			lightning_marker_definition *marker = TAG_BLOCK_GET_ELEMENT(&definition->markers, marker_index, lightning_marker_definition);

			if (marker->octaves_to_next_marker <= 0)
			{
				marker->octaves_to_next_marker = 0;
			}

			if (marker->octaves_to_next_marker >= MAXIMUM_LIGHTNING_MARKER_OCTAVES)
			{
				marker->octaves_to_next_marker = MAXIMUM_LIGHTNING_MARKER_OCTAVES;
			}
		}

		for (shader_index = 0; shader_index < definition->shaders.count; shader_index++)
		{
			shader_effect *shader = TAG_BLOCK_GET_ELEMENT(&definition->shaders, shader_index, shader_effect);

			shader->shader.type = _shader_type_effect;
			shader->effect.secondary_map.index = NONE;
		}
	}

	return true;
}
