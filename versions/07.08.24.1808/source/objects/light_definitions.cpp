/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "editor/function_editor_definitions.h"
#include "effects/lens_flare_definitions.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\objects\\light_definitions.cpp"

/* light_gel_parameters.specular_mask */
enum
{
	_light_specular_mask_default = 0,
	_light_specular_mask_none,
	_light_specular_mask_gel_alpha,
	_light_specular_mask_gel_color,
	NUMBER_OF_LIGHT_SPECULAR_MASKS
};

/* ---------- prototypes */

static bool light_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

extern enum_definition global_reverse_transition_functions_enum;
extern tag_reference_definition global_shader_reference;

extern tag_block_definition light_brightness_animation_block;
extern tag_block_definition light_color_animation_block;

TAG_FLAGS(light_flags, 23)
{
	"no illumination#don't cast any per-pixel dynamic light",
	"no specular#don't cast any specular highlights",
	"force cast environment shadows through portals",
	"no shadow#don't cast any stencil shadows",
	"force frustum visibility on small light#nobody here but us chickens...",
	"only render in first person",
	"only render in third person",
	"don't fade when invisible?#don't fade out this light when under active-camouflage",
	"multiplayer override#don't turn off in multiplayer",
	"animated gel",
	"only in dynamic envmap?#only draw this light in dynamic reflection maps",
	"ignore parent object#don't illuminate or shadow the single object we are attached to",
	"don't shadow parent#don't shadow the object we are attached to",
	"ignore all parents#don't illuminate or shadow all the way up to our parent object",
	"march milestone hack#don't click this unless you know what you're doing",
	"force light inside world#every update will push light back inside the world",
	"environment doesnt cast stencil shadows#environment in this light will not cast stencil shadows",
	"objects don't cast stencil shadows#objects in this light will not cast stencil shadows",
	"first person from camera",
	"texture camera gel",
	"light framerate killer",
	"allowed in split screen",
	"only on parent bipeds"
};

static TAG_REFERENCE_DEFINITION(lens_flare_reference, LENS_FLARE_DEFINITION_TAG);

extern tag_reference_definition light_volume_reference;

GLOBAL_TAG_ENUM(light_type_enum, 4)
{
	"sphere",
	"orthogonal",
	"projective",
	"pyramid"
};

TAG_ENUM(light_specular_mask_enum, 4)
{
	"default",
	"none (no mask)",
	"gel alpha",
	"gel color"
};

TAG_ENUM(light_falloff_function_enum, 4)
{
	"default",
	"narrow",
	"broad",
	"very broad"
};

TAG_ENUM(light_falloff_geometry_enum, 3)
{
	"default",
	"directional",
	"spherical"
};

TAG_ENUM(light_diffuse_contrast_enum, 4)
{
	"default (linear)",
	"high",
	"low",
	"very low"
};

TAG_ENUM(light_specular_contrast_enum, 4)
{
	"default (one)",
	"high (linear)",
	"low",
	"very low"
};

TAG_ENUM(light_default_lightmap_setting_enum, 3)
{
	"dynamic only",
	"dynamic with lightmaps",
	"lightmaps only"
};

TAG_ENUM(light_distance_fading_enum, 5)
{
	"fade very far",
	"fade far",
	"fade medium",
	"fade close",
	"fade very close"
};

TAG_FLAGS(light_animation_flags, 1)
{
	"synchronized"
};

TAG_ENUM(light_shadow_tap_bias_enum, 3)
{
	"3 tap",
	"UNUSED",
	"1 tap"
};

static c_function_default_scalar_editor light_scalar_function_editor(&light_brightness_animation_block);
static c_function_default_color_editor light_color_function_editor(&light_color_animation_block);

TAG_BLOCK_NAMED(light_brightness_animation_block, "brightness animation", 1, sizeof(struct light_brightness_animation_parameters), NULL, NULL, NULL)
{
	{ _field_custom, "function", &light_scalar_function_editor, 'fned' },
	{ _field_struct, "function", &mapping_function },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(light_color_animation_block, "color animation", 1, sizeof(struct light_color_animation_parameters), NULL, NULL, NULL)
{
	{ _field_custom, "function", &light_color_function_editor, 'fned' },
	{ _field_struct, "function", &mapping_function },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(light_gel_animation_block, "gel animation", 1, sizeof(struct light_gel_animation_parameters), NULL, NULL, NULL)
{
	{ _field_custom, "dx", &light_scalar_function_editor, 'fned' },
	{ _field_struct, "dx", &mapping_function },
	{ _field_custom, "dy", &light_scalar_function_editor, 'fned' },
	{ _field_struct, "dy", &mapping_function },
	FIELD_TERMINATOR
};

TAG_GROUP(light, LIGHT_DEFINITION_TAG, 4, sizeof(struct light_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, light_postprocess)
{
	{ _field_long_flags, "flags", &light_flags },
	FIELD_USELESS_PAD(16),
	FIELD_EXPLANATION("SHAPE", "overall shape of the light"),
	{ _field_enum, "type", &light_type_enum },
	FIELD_PAD(2),
	{ _field_real_bounds, "size modifer#how the light's size changes with external scale" },
	{ _field_real, "shadow quality bias#larger positive numbers improve quality, larger negative numbers improve speed" },
	{ _field_enum, "shadow tap bias#the less taps you use, the faster the light (but edges can look worse)", &light_shadow_tap_bias_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(24),
	FIELD_EXPLANATION("SPHERE LIGHT", "default shape parameters for spherical lights"),
	{ _field_real, "radius:world units#the radius at which illumination falls off to zero" },
	{ _field_real, "specular radius:world units#the radius at which specular highlights fall off to zero (if zero, same as maximum radius)" },
	FIELD_USELESS_PAD(32),
	FIELD_EXPLANATION("FRUSTUM LIGHT", "default shape parameters for frustum lights (orthogonal, projective or pyramid types)"),
	{ _field_real, "near width:world units#width of the frustum light at its near plane" },
	{ _field_real, "height stretch#how much the gel is stretched vertically (0.0 or 1.0 = aspect ratio same as gel)" },
	{ _field_real, "field of view:degrees#horizontal angle that the frustum light covers (0.0 = no spread, a parallel beam)" },
	{ _field_real, "falloff distance#distance from near plane to where the light falloff starts" },
	{ _field_real, "cutoff distance#distance from near plane to where illumination falls off to zero" },
	FIELD_USELESS_PAD(4),
	FIELD_EXPLANATION("COLOR", ""),
	{ _field_long_flags, "interpolation flags", &global_rgb_interpolation_flags },
	{ _field_real_bounds, "bloom bounds:[0..2]" },
	{ _field_real_rgb_color, "specular lower bound" },
	{ _field_real_rgb_color, "specular upper bound" },
	{ _field_real_rgb_color, "diffuse lower bound" },
	FIELD_USELESS_PAD(4),
	{ _field_real_rgb_color, "diffuse upper bound" },
	{ _field_real_bounds, "brightness bounds:[0..2]" },
	FIELD_USELESS_PAD(4),
	FIELD_EXPLANATION("GEL", "the gel map tints the light's illumination per-pixel"),
	{ _field_tag_reference, "gel map#must be a cubemap for spherical light and a 2d texture for frustum light", &global_bitmap_reference },
	{ _field_enum, "specular mask", &light_specular_mask_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(12),
	FIELD_PAD(4),
	FIELD_USELESS_PAD(80),
	FIELD_USELESS_PAD(12),
	FIELD_USELESS_PAD(12),
	FIELD_USELESS_PAD(12),
	FIELD_USELESS_PAD(16),
	FIELD_EXPLANATION("FALLOFF", ""),
	{ _field_enum, "falloff function", &light_falloff_function_enum },
	{ _field_enum, "diffuse contrast", &light_diffuse_contrast_enum },
	{ _field_enum, "specular contrast", &light_specular_contrast_enum },
	{ _field_enum, "falloff geometry", &light_falloff_geometry_enum },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("LENS FLARE", "optional lens flare and light volume associated with this light"),
	{ _field_tag_reference, "lens flare", &lens_flare_reference },
	{ _field_real, "bounding radius:world units#used to generate a bounding radius for lensflare-only lights" },
	{ _field_tag_reference, "light volume", &light_volume_reference },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("RADIOSITY", "how the light affects the lightmaps (ignored for dynamic lights)"),
	{ _field_enum, "default lightmap setting", &light_default_lightmap_setting_enum },
	FIELD_PAD(2),
	{ _field_real, "lightmap half life" },
	{ _field_real, "lightmap light scale" },
	FIELD_USELESS_PAD(20),
	FIELD_EXPLANATION("EFFECT PARAMETERS", "if the light is created by an effect, it will animate itself as follows"),
	{ _field_real, "duration:seconds#the light will last this long when created by an effect" },
	FIELD_PAD(2),
	{ _field_enum, "falloff function#the scale of the light will diminish over time according to this function", &global_reverse_transition_functions_enum },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("DISTANCE FADING PARAMETERS", "To fade the light's illumination and shadow casting abilities"),
	{ _field_enum, "illumination fade", &light_distance_fading_enum },
	{ _field_enum, "shadow fade", &light_distance_fading_enum },
	{ _field_enum, "specular fade", &light_distance_fading_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("ANIMATION PARAMETERS", ""),
	{ _field_long_flags, "flags", &light_animation_flags },
	{ _field_block, "brightness animation", &light_brightness_animation_block },
	{ _field_block, "color animation", &light_color_animation_block },
	{ _field_block, "gel animation", &light_gel_animation_block },
	FIELD_USELESS_PAD(72),
	FIELD_EXPLANATION("SHADER", ""),
	{ _field_tag_reference, "shader", &global_shader_reference },
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool light_postprocess(long tag_index, bool for_editing)
{
	light_definition *light_definition = light_definition_get(tag_index);

	if (!for_editing)
	{
		match_assert(THIS_FILE, 702, light_definition);

		if (light_definition->geometry.geometry_type < 0 || light_definition->geometry.geometry_type >= NUMBER_OF_LIGHT_TYPES)
		{
			light_definition->geometry.geometry_type = _light_type_spherical;
		}

		if (light_definition->geometry.size_modifier_lower_bound < _real_epsilon && light_definition->geometry.size_modifier_upper_bound < _real_epsilon)
		{
			light_definition->geometry.size_modifier_lower_bound = 1.0f;
			light_definition->geometry.size_modifier_upper_bound = 1.0f;
		}

		if (light_definition->geometry.spherical.specular_radius == 0.0f)
		{
			light_definition->geometry.spherical.specular_radius = light_definition->geometry.spherical.diffuse_radius;
		}

		if (light_definition->geometry.frustum.height_scale == 0.0f)
		{
			light_definition->geometry.frustum.height_scale = 1.0f;
		}

		light_definition->geometry.frustum.field_of_view = PIN(light_definition->geometry.frustum.field_of_view, 1.0f, 120.0f);
		light_definition->geometry.frustum.field_of_view *= k_degrees_to_radians;

		if (light_definition->geometry.shadow_tap_bias == _light_shadow_tap_bias_unused)
		{
			light_definition->geometry.shadow_tap_bias = _light_shadow_tap_bias_3_tap;
		}

		if (light_definition->color.diffuse_lower_bound.red < _real_epsilon && light_definition->color.diffuse_lower_bound.green < _real_epsilon && light_definition->color.diffuse_lower_bound.blue < _real_epsilon &&
			light_definition->color.diffuse_upper_bound.red < _real_epsilon && light_definition->color.diffuse_upper_bound.green < _real_epsilon && light_definition->color.diffuse_upper_bound.blue < _real_epsilon)
		{
			light_definition->color.diffuse_lower_bound = *global_real_rgb_white;
			light_definition->color.diffuse_upper_bound = *global_real_rgb_white;
		}

		light_definition->color.diffuse_lower_bound.red = PIN(light_definition->color.diffuse_lower_bound.red, 0.0f, 1.0f);
		light_definition->color.diffuse_lower_bound.green = PIN(light_definition->color.diffuse_lower_bound.green, 0.0f, 1.0f);
		light_definition->color.diffuse_lower_bound.blue = PIN(light_definition->color.diffuse_lower_bound.blue, 0.0f, 1.0f);
		light_definition->color.diffuse_upper_bound.red = PIN(light_definition->color.diffuse_upper_bound.red, 0.0f, 1.0f);
		light_definition->color.diffuse_upper_bound.green = PIN(light_definition->color.diffuse_upper_bound.green, 0.0f, 1.0f);
		light_definition->color.diffuse_upper_bound.blue = PIN(light_definition->color.diffuse_upper_bound.blue, 0.0f, 1.0f);

		if (TEST_FLAG(light_definition->flags, _light_no_specular_bit))
		{
			light_definition->color.specular_lower_bound.red = 0.0f;
			light_definition->color.specular_lower_bound.green = 0.0f;
			light_definition->color.specular_lower_bound.blue = 0.0f;
			light_definition->color.specular_upper_bound.red = 0.0f;
			light_definition->color.specular_upper_bound.green = 0.0f;
			light_definition->color.specular_upper_bound.blue = 0.0f;
		}
		else if (light_definition->color.specular_lower_bound.red < _real_epsilon && light_definition->color.specular_lower_bound.green < _real_epsilon && light_definition->color.specular_lower_bound.blue < _real_epsilon &&
			light_definition->color.specular_upper_bound.red < _real_epsilon && light_definition->color.specular_upper_bound.green < _real_epsilon && light_definition->color.specular_upper_bound.blue < _real_epsilon)
		{
			light_definition->color.specular_lower_bound = light_definition->color.diffuse_lower_bound;
			light_definition->color.specular_upper_bound = light_definition->color.diffuse_upper_bound;
		}

		light_definition->color.specular_lower_bound.red = PIN(light_definition->color.specular_lower_bound.red, 0.0f, 1.0f);
		light_definition->color.specular_lower_bound.green = PIN(light_definition->color.specular_lower_bound.green, 0.0f, 1.0f);
		light_definition->color.specular_lower_bound.blue = PIN(light_definition->color.specular_lower_bound.blue, 0.0f, 1.0f);
		light_definition->color.specular_upper_bound.red = PIN(light_definition->color.specular_upper_bound.red, 0.0f, 1.0f);
		light_definition->color.specular_upper_bound.green = PIN(light_definition->color.specular_upper_bound.green, 0.0f, 1.0f);
		light_definition->color.specular_upper_bound.blue = PIN(light_definition->color.specular_upper_bound.blue, 0.0f, 1.0f);

		if (light_definition->color.brightness_lower_bound == 0.0f && light_definition->color.brightness_upper_bound == 0.0f)
		{
			light_definition->color.brightness_lower_bound = 1.0f;
			light_definition->color.brightness_upper_bound = 1.0f;
		}

		if (light_definition->gel.map.index != NONE)
		{
			bitmap_group const *group = bitmap_group_get(light_definition->gel.map.index);
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 792, group)->bitmaps, 0, bitmap_data);

			light_definition->gel.runtime_aspect_ratio = (real)bitmap->width / bitmap->height;
		}
		else
		{
			light_definition->gel.runtime_aspect_ratio = 1.0f;
		}

		light_definition->minimum_bounding_radius = MAX(0.0f, light_definition->minimum_bounding_radius);

		if (light_definition->gel.specular_mask < 0 || light_definition->gel.specular_mask >= NUMBER_OF_LIGHT_SPECULAR_MASKS)
		{
			light_definition->gel.specular_mask = _light_specular_mask_default;
		}

		if (light_definition->gel.specular_mask == _light_specular_mask_default)
		{
			if (light_type_is_spherical(light_definition->geometry.geometry_type))
			{
				light_definition->gel.specular_mask = _light_specular_mask_none;
			}
			else
			{
				light_definition->gel.specular_mask = _light_specular_mask_gel_color;
			}
		}

		if (light_definition->falloff.falloff_geometry == _light_falloff_geometry_default)
		{
			if (light_type_is_spherical(light_definition->geometry.geometry_type))
			{
				light_definition->falloff.falloff_geometry = _light_falloff_geometry_spherical;
			}
			else
			{
				light_definition->falloff.falloff_geometry = _light_falloff_geometry_directional;
			}
		}

		if (light_type_is_spherical(light_definition->geometry.geometry_type) && light_definition->falloff.falloff_geometry == _light_falloff_geometry_directional)
		{
			error(_error_silent, "### WARNING: light '%s' specified directional falloff which is not allowed with spherical lights", tag_get_name(tag_index));
			light_definition->falloff.falloff_geometry = _light_falloff_geometry_spherical;
		}
	}

	return true;
}
