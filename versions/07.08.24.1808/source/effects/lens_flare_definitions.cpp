/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/lens_flare_definitions.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_reflections_per_lens_flare = 32
};

/* ---------- definitions of other files */

extern enum_definition global_reverse_transition_functions_enum;
extern tag_reference_definition global_bitmap_reference;
extern tag_struct_definition color_function_struct;
extern tag_struct_definition scalar_function_struct;

/* ---------- prototypes */

static bool lens_flare_postprocess(long tag_index, void *address, bool for_editing);
static void lens_flare_construct(void *address);
static void lens_flare_reflection_construct(void *address);

/* ---------- globals */

TAG_FLAGS(lens_flare_reflection_flags, k_lens_flare_reflection_flag_count)
{
	"align rotation with screen center",
	"radius NOT scaled by distance",
	"radius scaled by occlusion factor",
	"occluded by solid objects",
	"ignore light color",
	"not affected by inner occlusion"
};

TAG_BLOCK_CONSTRUCTED(static, lens_flare_reflection_block, "reflection", k_maximum_reflections_per_lens_flare, sizeof(s_lens_flare_reflection), NULL, NULL, lens_flare_reflection_construct, NULL)
{
	{ _field_word_flags, "flags", &lens_flare_reflection_flags },
	FIELD_PAD(2),
	{ _field_short_integer, "bitmap index" },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(20),
	{ _field_real, "position:along flare axis#0 is on top of light, 1 is opposite light, 0.5 is the center of the screen, etc." },
	{ _field_real, "rotation offset:degrees" },
	FIELD_USELESS_PAD(4),
	{ _field_real_bounds, "radius:world units#interpolated by external input" },
	FIELD_USELESS_PAD(4),
	{ _field_real_fraction_bounds, "brightness:[0,1]#interpolated by external input" },
	FIELD_USELESS_PAD(4),
	FIELD_EXPLANATION("TINT COLOR", "Tinting and modulating are not the same; 'tinting' a reflection will color the darker regions but leave the highlights, while 'modulating' will color everything uniformly. The modulation factor controls how much the reflection is modulated as opposed to tinted (0 is tinted, 1 is modulated)."),
	{ _field_real_fraction, "modulation factor:[0,1]" },
	{ _field_real_rgb_color, "color" },
	FIELD_USELESS_PAD(48),
	FIELD_TERMINATOR
};

TAG_FLAGS(lens_flare_flags, k_lens_flare_flag_count)
{
	"sun",
	"no occlusion test",
	"only render in first person",
	"only render in third person",
	"fade in more quickly",
	"fade out more quickly",
	"scale by marker"
};

TAG_ENUM(lens_flare_occlusion_offset_direction_enum, k_lens_flare_occlusion_offset_count)
{
	"toward viewer",
	"marker forward",
	"none"
};

TAG_ENUM(lens_flare_occlusion_inner_radius_scale_enum, k_lens_flare_occlusion_inner_radius_scale_count)
{
	"none",
	"1/2",
	"1/4",
	"1/8",
	"1/16",
	"1/32",
	"1/64"
};

TAG_ENUM(lens_flare_corona_rotation_function_enum, k_lens_flare_corona_rotation_function_count)
{
	"none",
	"rotation A",
	"rotation B",
	"rotation-translation",
	"translation"
};

TAG_BLOCK(lens_flare_scalar_animation_block, 1, sizeof(c_function_definition), NULL, NULL, NULL)
{
	{ _field_struct, "function", &scalar_function_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(lens_flare_color_animation_block, 1, sizeof(c_function_definition), NULL, NULL, NULL)
{
	{ _field_struct, "function", &color_function_struct },
	FIELD_TERMINATOR
};

TAG_FLAGS(lens_flare_animation_flags, k_lens_flare_animation_flag_count)
{
	"synchronized"
};

TAG_BLOCK_WITH_FIELDS_FULL(static, lens_flare_block, "lens_flare", lens_flare_block_fields, 1, sizeof(s_lens_flare_definition), 0, lens_flare_postprocess, NULL, lens_flare_construct, NULL, NULL);
TAG_GROUP_WITH_BLOCK(lens_flare, LENS_FLARE_DEFINITION_TAG, 2, FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, lens_flare_block);

static tag_field lens_flare_block_fields[] =
{
	FIELD_EXPLANATION("LENS FLARE", ""),
	{ _field_angle, "falloff angle:degrees" },
	{ _field_angle, "cutoff angle:degrees" },
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	FIELD_EXPLANATION("OCCLUSION", "Occlusion factor affects overall lens flare brightness and can also affect scale. Occlusion never affects rotation."),
	{ _field_real, "occlusion radius:world units#radius of the square used to test occlusion" },
	{ _field_enum, "occlusion offset direction", &lens_flare_occlusion_offset_direction_enum },
	{ _field_enum, "occlusion inner radius scale", &lens_flare_occlusion_inner_radius_scale_enum },
	{ _field_real, "near fade distance:world units#distance at which the lens flare brightness is maximum" },
	{ _field_real, "far fade distance:world units#distance at which the lens flare brightness is minimum; set to zero to disable distance fading" },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_word_flags, "flags", &lens_flare_flags },
	FIELD_SKIP(2),
	FIELD_USELESS_PAD(76),
	{ _field_enum, "rotation function", &lens_flare_corona_rotation_function_enum },
	FIELD_PAD(2),
	{ _field_angle, "rotation function scale:degrees" },
	FIELD_USELESS_PAD(24),
	{ _field_real_vector2d, "corona scale#amount to stretch the corona" },
	FIELD_EXPLANATION("EFFECT PARAMETERS", "Only affects lens flares created by effects."),
	{ _field_enum, "falloff function", &global_reverse_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(24),
	{ _field_block, "reflections", &lens_flare_reflection_block },
	FIELD_EXPLANATION("ANIMATION", ""),
	{ _field_word_flags, "flags", &lens_flare_animation_flags },
	FIELD_PAD(2),
	{ _field_block, "brightness", &lens_flare_scalar_animation_block },
	{ _field_block, "color", &lens_flare_color_animation_block },
	{ _field_block, "rotation", &lens_flare_scalar_animation_block },
	FIELD_USELESS_PAD(4),
	FIELD_TERMINATOR
};

/* ---------- private code */

static void lens_flare_reflection_construct(void *address)
{
	s_lens_flare_reflection *reflection = (s_lens_flare_reflection *)address;

	reflection->tint_color = global_real_argb_white->rgb;
	reflection->brightness_upper_bounds = 1.0f;
	reflection->radius_upper_bounds = 0.1f;
}

static void lens_flare_construct(void *address)
{
	s_lens_flare_definition *definition = (s_lens_flare_definition *)address;

	definition->near_fade_distance = 90.0f;
	definition->far_fade_distance = 100.0f;
	definition->occlusion_radius = 0.05f;
	definition->corona_radius_scale.i = 1.0f;
	definition->corona_radius_scale.j = 1.0f;
	tag_block_add_element(&definition->reflections);
}

static bool lens_flare_postprocess(long tag_index, void *address, bool for_editing)
{
	if (!for_editing)
	{
		s_lens_flare_definition *definition = (s_lens_flare_definition *)address;

		if (definition->corona_radius_scale.i == 0.0f)
		{
			definition->corona_radius_scale.i = 1.0f;
		}

		if (definition->corona_radius_scale.j == 0.0f)
		{
			definition->corona_radius_scale.j = 1.0f;
		}

		if (definition->occlusion_radius == 50.0f)
		{
			SET_BIT(definition->flags, _lens_flare_sun_bit, true);
		}

		bool uses_function_input = true;

		for (long reflection_index = 0; reflection_index < definition->reflections.count; reflection_index++)
		{
			s_lens_flare_reflection *reflection = TAG_BLOCK_GET_ELEMENT(&definition->reflections, reflection_index, s_lens_flare_reflection);

			if (reflection->brightness_lower_bounds != 0.0f && reflection->radius_lower_bounds != 0.0f)
			{
				uses_function_input = false;
				break;
			}
		}

		SET_BIT(definition->runtime_flags, _lens_flare_runtime_uses_function_input_bit, uses_function_input);
		definition->runtime_cosine_falloff_angle = cosine(definition->falloff_angle);
		definition->runtime_cosine_cutoff_angle = cosine(definition->cutoff_angle);
	}

	return true;
}
