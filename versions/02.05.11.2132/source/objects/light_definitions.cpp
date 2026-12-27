/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "effects/lens_flare_definitions.h"
#include "game/game_time.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static bool light_postprocess(long tag_index, bool for_runtime);
static bool postprocess_lens_flare_reflection(long tag_index, lens_flare_reflection *reflection, bool for_runtime);
static bool postprocess_lens_flare(long tag_index, bool for_runtime);

/* ---------- globals */

TAG_FLAGS(light_flags, 18)
{
	"no illumination#don't cast any per-pixel dynamic light",
	"no specular#don't cast any specular highlights",
	"UNUSED",
	"no stencil shadow#don't cast any stencil shadows",
	"UNUSED#nobody here but us chickens...",
	"light everything in first person#light every visible surface if attached to the current gun",
	"first-person flashlight#perform auto-stabilization for flashlight",
	"don't fade when invisible#don't fade out this light when under active-camouflage",
	"UNUSED",
	"animated gel",
	"only in dynamic envmap#only draw this light in dynamic reflection maps",
	"ignore parent object#don't illuminate or shadow the single object we are attached to",
	"don't shadow parent#don't shadow the object we are attached to",
	"ignore all parents#don't illuminate or shadow all the way up to our parent object",
	"march milestone hack#don't click this unless you know what you're doing",
	"force light inside world#every update will push light back inside the world",
	"environment doesnt cast stencil shadows#environment in this light will not cast stencil shadows",
	"objects don't cast stencil shadows#objects in this light will not cast stencil shadows"
};

static TAG_REFERENCE_DEFINITION(light_lens_flare_reference, LENS_FLARE_DEFINITION_TAG);

GLOBAL_TAG_ENUM(light_type_enum_definition, NUMBER_OF_LIGHT_TYPES)
{
	"sphere",
	"orthogonal",
	"projective",
	"pyramid"
};

TAG_ENUM(light_specular_mask_enum, NUMBER_OF_LIGHT_SPECULAR_MASKS)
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

TAG_ENUM(light_falloff_geometry_enum, NUMBER_OF_LIGHT_FALLOFF_GEOMETRIES)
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

TAG_ENUM(light_default_lightmap_setting_enum, NUMBER_OF_LIGHT_DEFAULT_LIGHTMAP_SETTINGS)
{
	"dynamic only",
	"dynamic with lightmaps",
	"lightmaps only"
};

TAG_ENUM(light_distance_fading_enum, k_number_of_light_distance_fadings)
{
	"fade very far",
	"fade far",
	"fade medium",
	"fade close",
	"fade very close"
};

TAG_GROUP(light, LIGHT_DEFINITION_TAG, 4, sizeof(light_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, light_postprocess)
{
	{ _field_long_flags, "flags", &light_flags },
	FIELD_PAD(16),
	FIELD_EXPLANATION("SHAPE", "overall shape of the light"),
	{ _field_enum, "type", &light_type_enum_definition },
	FIELD_PAD(2),
	{ _field_real_bounds, "size modifer#how the light's size changes with external scale" },
	FIELD_PAD(32),
	FIELD_EXPLANATION("SPHERE LIGHT", "default shape parameters for spherical lights"),
	{ _field_real, "radius:world units#the radius at which illumination falls off to zero" },
	{ _field_real, "specular radius:world units#the radius at which specular highlights fall off to zero (if zero, same as maximum radius)" },
	FIELD_PAD(32),
	FIELD_EXPLANATION("FRUSTUM LIGHT", "default shape parameters for frustum lights (orthogonal, projective or pyramid types)"),
	{ _field_real, "near width:world units#width of the frustum light at its near plane" },
	{ _field_real, "height stretch#how much the gel is stretched vertically (0.0 or 1.0 = aspect ratio same as gel)" },
	{ _field_real, "field of view:degrees#horizontal angle that the frustum light covers (0.0 = no spread, a parallel beam)" },
	{ _field_real, "falloff distance#distance from near plane to where the light falloff starts" },
	{ _field_real, "cutoff distance#distance from near plane to where illumination falls off to zero" },
	FIELD_PAD(4),
	FIELD_EXPLANATION("COLOR", ""),
	{ _field_long_flags, "interpolation flags", &global_rgb_interpolation_flags },
	{ _field_real_bounds, "bloom bounds:[0..2]" },
	{ _field_real_rgb_color, "specular lower bound" },
	{ _field_real_rgb_color, "specular upper bound" },
	{ _field_real_rgb_color, "diffuse lower bound" },
	FIELD_PAD(4),
	{ _field_real_rgb_color, "diffuse upper bound" },
	{ _field_real_bounds, "brightness bounds:[0..2]" },
	FIELD_PAD(4),
	FIELD_EXPLANATION("GEL", "the gel map tints the light's illumination per-pixel"),
	{ _field_tag_reference, "gel map#must be a cubemap for spherical light and a 2d texture for frustum light", &global_bitmap_reference },
	{ _field_enum, "specular mask", &light_specular_mask_enum },
	FIELD_PAD(2),
	FIELD_PAD(12),
	FIELD_PAD(4),
	FIELD_PAD(80),
	FIELD_EXPLANATION("GEL MOVEMENT",
		"how the gel texture moves over time, for both spherical and frustum lights.\n"
		"\n"
		"for spherical lights, yaw and pitch and roll control rotation, and a scale of 1.0 means 360 degrees.\n"
		"for frustum lights, yaw and pitch slide the gel texture left and up, and a scale of 1.0 (the maximum\n"
		"allowed!) means a sliding of near_width at the near plane. roll rotates the gel texture, and a scale\n"
		"of 1.0 means 360 degrees of rotation."),
	FIELD_PAD(2),
	{ _field_enum, "yaw function#a function to control rotation of the gel in yaw", &global_periodic_functions_enum },
	{ _field_real, "yaw period:seconds#time between repeats" },
	{ _field_real, "yaw scale#magnitude of yaw" },
	FIELD_PAD(2),
	{ _field_enum, "pitch function#a function to control rotation of the gel in pitch", &global_periodic_functions_enum },
	{ _field_real, "pitch period:seconds#time between repeats" },
	{ _field_real, "pitch scale#magnitude of pitch" },
	FIELD_PAD(2),
	{ _field_enum, "roll function#a function to control rotation of the gel in roll", &global_periodic_functions_enum },
	{ _field_real, "roll period:seconds#time between repeats" },
	{ _field_real, "roll scale#magnitude of roll" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("FALLOFF", ""),
	{ _field_enum, "falloff function", &light_falloff_function_enum },
	{ _field_enum, "diffuse contrast", &light_diffuse_contrast_enum },
	{ _field_enum, "specular contrast", &light_specular_contrast_enum },
	{ _field_enum, "falloff geometry", &light_falloff_geometry_enum },
	FIELD_PAD(8),
	FIELD_EXPLANATION("LENS FLARE", "optional lens flare associated with this light"),
	{ _field_tag_reference, "lens flare", &light_lens_flare_reference },
	{ _field_real, "bounding radius:world units#used to generate a bounding radius for lensflare-only lights" },
	FIELD_PAD(24),
	FIELD_EXPLANATION("RADIOSITY", "how the light affects the lightmaps (ignored for dynamic lights)"),
	{ _field_enum, "default lightmap setting", &light_default_lightmap_setting_enum },
	FIELD_PAD(2),
	FIELD_PAD(28),
	FIELD_EXPLANATION("EFFECT PARAMETERS", "if the light is created by an effect, it will animate itself as follows"),
	{ _field_real, "duration:seconds#the light will last this long when created by an effect" },
	FIELD_PAD(2),
	{ _field_enum, "falloff function#the scale of the light will diminish over time according to this function", &global_transition_functions_enum },
	FIELD_PAD(8),
	FIELD_EXPLANATION("DISTANCE FADING PARAMETERS", "To fade the light's illumination and shadow casting abilities"),
	{ _field_enum, "illumination fade", &light_distance_fading_enum },
	{ _field_enum, "stencil shadow fade", &light_distance_fading_enum },
	FIELD_PAD(12),
	FIELD_PAD(112),
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_lens_flare_reference, LENS_FLARE_DEFINITION_TAG);

TAG_FLAGS(lens_flare_reflection_flags, NUMBER_OF_LENS_FLARE_REFLECTION_FLAGS)
{
	"align rotation with screen center",
	"radius NOT scaled by distance",
	"radius scaled by occlusion factor",
	"occluded by solid objects"
};

TAG_ENUM(lens_flare_scale_function_enum, NUMBER_OF_LENS_FLARE_SCALE_FUNCTIONS)
{
	"none",
	"rotation",
	"rotation and strafing",
	"distance from center"
};

TAG_FLAGS(lens_flare_reflection_animation_flags, NUMBER_OF_LENS_FLARE_REFLECTION_ANIMATION_FLAGS)
{
	"interpolate color in hsv",
	"...more colors"
};

TAG_BLOCK(lens_flare_reflection_block, MAXIMUM_REFLECTIONS_PER_LENS_FLARE, sizeof(lens_flare_reflection), postprocess_lens_flare_reflection, NULL, NULL)
{
	{ _field_word_flags, "flags", &lens_flare_reflection_flags },
	FIELD_PAD(2),
	{ _field_short_integer, "bitmap index" },
	FIELD_PAD(2),
	FIELD_PAD(20),
	{ _field_real, "position:along flare axis#0 is on top of light, 1 is opposite light, 0.5 is the center of the screen, etc." },
	{ _field_real, "rotation offset:degrees" },
	FIELD_PAD(4),
	{ _field_real_bounds, "radius:world units#interpolated by light scale" },
	{ _field_enum, "radius scaled by", &lens_flare_scale_function_enum },
	FIELD_PAD(2),
	{ _field_real_fraction_bounds, "brightness:[0,1]#interpolated by light scale" },
	{ _field_enum, "brightness scaled by", &lens_flare_scale_function_enum },
	FIELD_PAD(2),
	FIELD_EXPLANATION("tint color", "Tinting and modulating are not the same; 'tinting' a reflection will color the darker regions but leave the white highlights, while 'modulating' will color everything uniformly (as in most games). The tint alpha controls how much the reflection is tinted as opposed to modulated (0 is modulated, 1 is tinted). If all components are zero, the reflection is fully tinted by the light color."),
	{ _field_real_argb_color, "tint color#if a=r=g=b=0 use light color instead; alpha blends between modulation and tinting" },
	FIELD_EXPLANATION("animation", "Causes lens flare reflection to flicker, pulse, or whatever. Animated color modulates tint color, above, while animated alpha modulates brightness. Animation is ignored if tint color is BLACK or the animation function is ONE or ZERO."),
	{ _field_real_argb_color, "color lower bound#if a=r=g=b=0, default to a=r=g=b=1" },
	{ _field_real_argb_color, "color upper bound#if a=r=g=b=0, default to a=r=g=b=1" },
	{ _field_word_flags, "flags", &lens_flare_reflection_animation_flags },
	{ _field_enum, "animation function", &global_periodic_functions_enum },
	{ _field_real, "animation period:seconds#0 defaults to 1" },
	{ _field_real, "animation phase:seconds" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_ENUM(lens_flare_occlusion_offset_direction_enum, NUMBER_OF_LENS_FLARE_OCCLUSION_OFFSET_DIRECTIONS)
{
	"toward viewer",
	"marker forward",
	"none"
};

TAG_ENUM(lens_flare_rotation_function_enum, NUMBER_OF_LENS_FLARE_CORONA_ROTATION_FUNCTIONS)
{
	"none",
	"rotation A",
	"rotation B",
	"rotation-translation",
	"translation"
};

TAG_FLAGS(lens_flare_flags, NUMBER_OF_LENS_FLARE_FLAGS)
{
	"sun"
};

TAG_GROUP(lens_flare, LENS_FLARE_DEFINITION_TAG, 2, sizeof(lens_flare_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, postprocess_lens_flare)
{
	FIELD_EXPLANATION("lens flare", ""),
	{ _field_angle, "falloff angle:degrees" },
	{ _field_angle, "cutoff angle:degrees" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("occlusion", "Occlusion factor affects overall lens flare brightness and can also affect scale. Occlusion never affects rotation."),
	{ _field_real, "occlusion radius:world units#radius of the square used to test occlusion" },
	{ _field_enum, "occlusion offset direction", &lens_flare_occlusion_offset_direction_enum },
	FIELD_PAD(2),
	{ _field_real, "near fade distance:world units#distance at which the lens flare brightness is maximum" },
	{ _field_real, "far fade distance:world units#distance at which the lens flare brightness is minimum; set to zero to disable distance fading" },
	FIELD_EXPLANATION("bitmaps", ""),
	{ _field_tag_reference, "bitmap#used by reflections", &global_bitmap_reference },
	{ _field_word_flags, "flags", &lens_flare_flags },
	FIELD_PAD(2),
	FIELD_PAD(76),
	FIELD_EXPLANATION("corona rotation", "Controls how corona rotation is affected by viewer and light angles."),
	{ _field_enum, "rotation function", &lens_flare_rotation_function_enum },
	FIELD_PAD(2),
	{ _field_angle, "rotation function scale:degrees" },
	FIELD_PAD(24),
	FIELD_EXPLANATION("corona radius scale", ""),
	{ _field_real, "horizontal scale#amount to stretch the corona along the horizontal axis; 0 defaults to 1" },
	{ _field_real, "vertical scale#amount to stretch the corona along the vertical axis; 0 defaults to 1" },
	FIELD_PAD(28),
	{ _field_block, "reflections", &lens_flare_reflection_block },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

/* ---------- code */

static bool light_postprocess(long tag_index, bool for_runtime)
{
	light_definition *light_definition = light_definition_get(tag_index);

	if (!for_runtime)
	{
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

		light_definition->geometry.frustum.field_of_view *= _pi / 180.0f;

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
			bitmap_group *group = bitmap_group_get(light_definition->gel.map.index);
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data);

			light_definition->gel.runtime_aspect_ratio = (real)bitmap->width / bitmap->height;
		}
		else
		{
			light_definition->gel.runtime_aspect_ratio = 1.0f;
		}

		if (light_definition->gel_u_animation_period == 0.0f)
		{
			light_definition->gel_u_animation_period = 1.0f;
		}

		if (light_definition->gel_v_animation_period == 0.0f)
		{
			light_definition->gel_v_animation_period = 1.0f;
		}

		if (light_definition->gel_rotation_animation_period == 0.0f)
		{
			light_definition->gel_rotation_animation_period = 1.0f;
		}

		light_definition->minimum_bounding_radius = MAX(0.0f, light_definition->minimum_bounding_radius);
		light_definition->effect.duration *= TICKS_PER_SECOND;

		if (light_definition->gel.specular_mask < 0 || light_definition->gel.specular_mask >= NUMBER_OF_LIGHT_SPECULAR_MASKS)
		{
			light_definition->gel.specular_mask = _light_specular_mask_default;
		}

		if (light_definition->gel.specular_mask == _light_specular_mask_default)
		{
			light_definition->gel.specular_mask = light_type_is_spherical(light_definition->geometry.geometry_type) ? _light_specular_mask_none : _light_specular_mask_gel_color;
		}

		if (light_definition->falloff.falloff_geometry == _light_falloff_geometry_default)
		{
			light_definition->falloff.falloff_geometry = light_type_is_spherical(light_definition->geometry.geometry_type) ? _light_falloff_geometry_spherical : _light_falloff_geometry_directional;
		}

		if (light_type_is_spherical(light_definition->geometry.geometry_type) && light_definition->falloff.falloff_geometry == _light_falloff_geometry_directional)
		{
			error(_error_silent, "### WARNING: light '%s' specified directional falloff which is not allowed with spherical lights", tag_get_name(tag_index));
			light_definition->falloff.falloff_geometry = _light_falloff_geometry_spherical;
		}
	}

	return true;
}

static bool postprocess_lens_flare_reflection(long tag_index, lens_flare_reflection *reflection, bool for_runtime)
{
	if (!for_runtime)
	{
		if (reflection->animation_period == 0.0f)
		{
			reflection->animation_period = 1.0f;
		}
	}

	return true;
}

static bool postprocess_lens_flare(long tag_index, bool for_runtime)
{
	if (tag_index != NONE)
	{
		lens_flare_definition *definition = (lens_flare_definition *)tag_get(LENS_FLARE_DEFINITION_TAG, tag_index);

		if (!for_runtime)
		{
			if (definition->corona_rotation_function_scale == 0.0f)
			{
				definition->corona_rotation_function_scale = 360.0f;
			}

			if (definition->corona_radius_scale.i == 0.0f)
			{
				definition->corona_radius_scale.i = 1.0f;
			}

			if (definition->corona_radius_scale.j == 0.0f)
			{
				definition->corona_radius_scale.j = 1.0f;
			}
		}

		definition->runtime_cosine_falloff_angle = cosine(definition->falloff_angle);
		definition->runtime_cosine_cutoff_angle = cosine(definition->cutoff_angle);
	}

	return true;
}
