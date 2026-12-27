/* ---------- headers */

#include "cseries/cseries.h"
#include "game/players.h"
#ifndef TAG_BUILD
#include "interface/new_hud.h"
#endif
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_screen_effects.h"
#include "rasterizer/rasterizer_shaders.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/shader_extern_info.h"
#include "scenario/scenario_fog.h"
#include "units/units.h"

/* ---------- constants */

/* What rasterizer_get_shader_value_extern can give a shader. */
enum e_shader_value_extern
{
	_shader_value_extern_none = 0,
	_shader_value_extern_unused2 = 2,
	_shader_value_extern_fog_planar_density,
	_shader_value_extern_fog_atmospheric_planar_blend,
	_shader_value_extern_fog_atmospheric_density = 10,
	_shader_value_extern_pad3_scale = 12,
	_shader_value_extern_pad_thai,
	_shader_value_extern_shadow_fade_clamped = 16,
	_shader_value_extern_shadow_fade,
	_shader_value_extern_fog_atmospheric_density_blended,
	_shader_value_extern_fog_planar_density_in_plane,
	_shader_value_extern_fog_planar_density_out_of_plane,
	_shader_value_extern_lightmap_specular_brightness,
	_shader_value_extern_lightmap_shadow_darkening,
	_shader_value_extern_lightmap_brightness,
	_shader_value_extern_render_fog_atmospheric_density,
	_shader_value_extern_render_fog_atmospheric_planar_blend,
	_shader_value_extern_render_fog_planar_density_blended,
	_shader_value_extern_render_fog_atmospheric_density_planar_blended,
	_shader_value_extern_render_fog_secondary_density,
	_shader_value_extern_render_fog_atmospheric_secondary_blend,
	_shader_value_extern_render_fog_secondary_density_blended,
	_shader_value_extern_render_fog_atmospheric_density_secondary_blended,
	_shader_value_extern_render_fog_sky_density,
	_shader_value_extern_render_fog_planar_density,
	_shader_value_extern_render_fog_planar_eye_density,
	_shader_value_extern_render_fog_planar_density_out_of_plane,
	_shader_value_extern_render_fog_planar_density_in_plane,
	_shader_value_extern_active_camo_amount,
	_shader_value_extern_unused38,
	_shader_value_extern_patchy_fog_offset,
	_shader_value_extern_hud_user_alpha,
	_shader_value_extern_screen_effect_input0,
	_shader_value_extern_screen_effect_input1
};

/* What rasterizer_get_shader_color_extern can give a shader. Directions are colors as well. */
enum e_shader_color_extern
{
	_shader_color_extern_camera_forward = 0,
	_shader_color_extern_change_color_primary = 3,
	_shader_color_extern_change_color_secondary,
	_shader_color_extern_light_diffuse,
	_shader_color_extern_light_specular,
	_shader_color_extern_lightmap_direct_direction = 14,
	_shader_color_extern_lightmap_direct_color,
	_shader_color_extern_lightmap_indirect_direction,
	_shader_color_extern_lightmap_indirect_color,
	_shader_color_extern_fog_atmospheric_color,
	_shader_color_extern_fog_planar_color,
	_shader_color_extern_change_color_tertiary = 21,
	_shader_color_extern_change_color_quaternary,
	_shader_color_extern_lightmap_specular_color,
	_shader_color_extern_lightmap_ambient_color,
	_shader_color_extern_render_fog_atmospheric_color,
	_shader_color_extern_render_fog_atmospheric_color_scaled,
	_shader_color_extern_render_fog_secondary_color,
	_shader_color_extern_render_fog_secondary_color_scaled,
	_shader_color_extern_render_fog_sky_color,
	_shader_color_extern_render_fog_sky_color_scaled,
	_shader_color_extern_render_fog_planar_color,
	_shader_color_extern_render_fog_planar_color_scaled,
	_shader_color_extern_hud_primary_color,
	_shader_color_extern_hud_secondary_color,
	_shader_color_extern_lightmap_specular_color_half,
	_shader_color_extern_hud_color0,
	_shader_color_extern_hud_color1,
	_shader_color_extern_hud_color2,
	_shader_color_extern_hud_color3,
	_shader_color_extern_active_camo_amount,
	_shader_color_extern_patchy_fog_plane
};

/* What rasterizer_get_shader_switch_extern can give a shader. */
enum e_shader_switch_extern
{
	_shader_switch_extern_light_overbrighten_scale = 0,
	_shader_switch_extern_light_overbrighten_scale2,
	_shader_switch_extern_light_diffuse_contrast,
	_shader_switch_extern_light_specular_mask,
	_shader_switch_extern_shader_specular_type,
	_shader_switch_extern_shader_lightmap_type,
	_shader_switch_extern_light_specular_enabled,
	_shader_switch_extern_light_has_specular
};

/* ---------- macros */

#define THIS_FILE "..\\rasterizer\\rasterizer_shaders.cpp"

/* ---------- prototypes */

static real get_active_camo_amount(long object_index);

/* ---------- code */

real rasterizer_get_shader_value_extern(long extern_index)
{
	s_render_fog const *render_fog = &global_window_parameters.fog;
	real result = 0.0f;

	switch (extern_index)
	{
	case _shader_value_extern_none:
		result = 0.0f;
		break;
	case _shader_value_extern_shadow_fade_clamped:
		result = MIN(1.0f, global_rasterizer_state.light.shadow_fade);
		break;
	case _shader_value_extern_lightmap_brightness:
		if (global_rasterizer_state.extern_info)
		{
			real_rgb_color const *a = &global_rasterizer_state.extern_info->lighting.distant_lights[0].color;
			real_rgb_color const *b = &global_rasterizer_state.extern_info->lighting.ambient_color;
			real a_factor = rasterizer_debug_options.LMO_direct;
			real b_factor = rasterizer_debug_options.LMO_ambient;
			real_rgb_color envmap_ambient_color;

			envmap_ambient_color.red = a_factor * a->red + b_factor * b->red;
			envmap_ambient_color.green = a_factor * a->green + b_factor * b->green;
			envmap_ambient_color.blue = a_factor * a->blue + b_factor * b->blue;
			result = real_rgb_color_brightness(&envmap_ambient_color);
			result = PIN(result, 0.0f, 1.0f);
		}
		else
		{
			result = 1.0f;
		}
		break;
	case _shader_value_extern_shadow_fade:
		result = global_rasterizer_state.light.shadow_fade;
		break;
	case _shader_value_extern_unused2:
		result = 0.0f;
		break;
	case _shader_value_extern_fog_atmospheric_density:
		result = global_window_parameters.fog.atmospheric_max_density;
		break;
	case _shader_value_extern_fog_planar_density:
		result = global_window_parameters.fog.planar_max_density;
		break;
	case _shader_value_extern_fog_atmospheric_planar_blend:
		result = global_window_parameters.fog.atmospheric_planar_blend;
		break;
	case _shader_value_extern_fog_atmospheric_density_blended:
		result = global_window_parameters.fog.atmospheric_max_density * global_window_parameters.fog.atmospheric_planar_blend;
		break;
	case _shader_value_extern_fog_planar_density_in_plane:
		result = global_window_parameters.fog.planar_max_density * global_window_parameters.fog.planar_eye_density;
		break;
	case _shader_value_extern_fog_planar_density_out_of_plane:
		result = (1.0f - global_window_parameters.fog.planar_eye_density) * global_window_parameters.fog.planar_max_density;
		break;
	case _shader_value_extern_lightmap_specular_brightness:
		result = global_rasterizer_state.shader_lightmap_specular_brightness;
		break;
	case _shader_value_extern_pad3_scale:
		result = rasterizer_debug_options.pad3_scale;
		break;
	case _shader_value_extern_pad_thai:
		result = rasterizer_debug_options.pad_thai;
		break;
	case _shader_value_extern_lightmap_shadow_darkening:
		result = PIN(stencilshadow_control.lightmap_shadow_darkening, 0.0f, 1.0f);
		break;
	case _shader_value_extern_render_fog_atmospheric_density:
		result = render_fog->atmospheric_max_density;
		break;
	case _shader_value_extern_render_fog_atmospheric_planar_blend:
		result = render_fog->atmospheric_planar_blend;
		break;
	case _shader_value_extern_render_fog_planar_density_blended:
		result = (1.0f - render_fog->atmospheric_planar_blend) * render_fog->planar_max_density;
		break;
	case _shader_value_extern_render_fog_atmospheric_density_planar_blended:
		result = render_fog->atmospheric_max_density * render_fog->atmospheric_planar_blend;
		break;
	case _shader_value_extern_render_fog_secondary_density:
		result = render_fog->atmospheric_secondary_max_density;
		break;
	case _shader_value_extern_render_fog_atmospheric_secondary_blend:
		result = render_fog->atmospheric_secondary_blend;
		break;
	case _shader_value_extern_render_fog_secondary_density_blended:
		result = (1.0f - render_fog->atmospheric_secondary_blend) * render_fog->atmospheric_secondary_max_density;
		break;
	case _shader_value_extern_render_fog_atmospheric_density_secondary_blended:
		result = render_fog->atmospheric_max_density * render_fog->atmospheric_secondary_blend;
		break;
	case _shader_value_extern_render_fog_sky_density:
		result = render_fog->sky_fog_max_density;
		break;
	case _shader_value_extern_render_fog_planar_density:
		result = render_fog->planar_max_density;
		break;
	case _shader_value_extern_render_fog_planar_eye_density:
		result = render_fog->planar_eye_density;
		break;
	case _shader_value_extern_render_fog_planar_density_out_of_plane:
		result = (1.0f - render_fog->planar_eye_density) * render_fog->planar_max_density;
		break;
	case _shader_value_extern_render_fog_planar_density_in_plane:
		result = render_fog->planar_max_density * render_fog->planar_eye_density;
		break;
	case _shader_value_extern_active_camo_amount:
		result = get_active_camo_amount(global_rasterizer_state.extern_info->context);
		break;
	case _shader_value_extern_unused38:
		result = 0.0f;
		break;
	case _shader_value_extern_patchy_fog_offset:
		if (render.fog.patchy_fog_definition_index != NONE && render.fog.patchy_min_distance < render.fog.patchy_max_distance)
		{
			real inverse_patchy_range = 1.0f / (render.fog.patchy_max_distance - render.fog.patchy_min_distance);

			result = -inverse_patchy_range * render.fog.patchy_min_distance;
		}
		else
		{
			result = 0.0f;
		}
		break;
	case _shader_value_extern_hud_user_alpha:
#ifndef TAG_BUILD
		if (render.user_index >= 0 && render.user_index < k_number_of_users)
		{
			result = new_hud_global_shader_data.user_alpha[render.user_index];
		}
		else
#endif
		{
			result = 1.0f;
		}
		break;
	case _shader_value_extern_screen_effect_input0:
		result = rasterizer_screen_effect_get_input_value(0);
		break;
	case _shader_value_extern_screen_effect_input1:
		result = rasterizer_screen_effect_get_input_value(1);
		break;
	default:
		match_unreachable(THIS_FILE, 234);
		break;
	}

	return result;
}

static real get_active_camo_amount(long object_index)
{
	object_datum *object = (object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_all);
	real active_camo_amount = 0.0f;

	while (object)
	{
		if (object->object.object_identifier.get_type() == _object_type_biped)
		{
			unit_datum *unit = unit_get(object_index);

			active_camo_amount = unit->unit.active_camouflage;
			break;
		}
		else if (object->object.parent_object_index != NONE)
		{
			object_index = object->object.parent_object_index;
			object = object_get(object_index);
		}
		else
		{
			object = NULL;
		}
	}

	return PIN(active_camo_amount, 0.0f, 1.0f);
}

void rasterizer_get_shader_color_extern(long extern_index, real_rgb_color *color)
{
	s_render_fog const *render_fog = &global_window_parameters.fog;

	switch (extern_index)
	{
	case _shader_color_extern_camera_forward:
		color->red = global_window_parameters.camera.forward.i;
		color->green = global_window_parameters.camera.forward.j;
		color->blue = global_window_parameters.camera.forward.k;
		break;
	case _shader_color_extern_change_color_primary:
	case _shader_color_extern_change_color_secondary:
	case _shader_color_extern_change_color_tertiary:
	case _shader_color_extern_change_color_quaternary:
	{
		long change_color_index;

		switch (extern_index)
		{
		case _shader_color_extern_change_color_primary:
			change_color_index = 0;
			break;
		case _shader_color_extern_change_color_secondary:
			change_color_index = 1;
			break;
		case _shader_color_extern_change_color_tertiary:
			change_color_index = 2;
			break;
		case _shader_color_extern_change_color_quaternary:
			change_color_index = 3;
			break;
		default:
			match_unreachable(THIS_FILE, 279);
			break;
		}

		if (global_rasterizer_state.extern_info && change_color_index >= 0 && change_color_index < global_rasterizer_state.extern_info->change_color_count)
		{
			pixel32 pixel_color;

			pixel_color = global_rasterizer_state.extern_info->change_colors[change_color_index];

			pixel32_to_real_rgb_color(pixel_color, color);
		}
		else
		{
			*color = *global_real_rgb_white;
		}
		break;
	}
	case _shader_color_extern_light_diffuse:
		real inverse_patchy_range; // for the patchy fog plane at the end; its place on the stack shows that it is declared here

		*color = global_rasterizer_state.light.constants.diffuse_color;
		break;
	case _shader_color_extern_light_specular:
		*color = global_rasterizer_state.light.constants.specular_color;
		break;
	case _shader_color_extern_lightmap_direct_direction:
	{
		real_rgb_color const *source = global_rasterizer_state.extern_info == NULL ? &global_real_argb_black->rgb : (real_rgb_color const *)&global_rasterizer_state.extern_info->lighting.distant_lights[0].direction;

		*color = *source;
		break;
	}
	case _shader_color_extern_lightmap_direct_color:
	{
		real_rgb_color const *source = global_rasterizer_state.extern_info == NULL ? &global_real_argb_black->rgb : &global_rasterizer_state.extern_info->lighting.distant_lights[0].color;

		*color = *source;
		color->red *= rasterizer_debug_options.LMO_direct;
		color->green *= rasterizer_debug_options.LMO_direct;
		color->blue *= rasterizer_debug_options.LMO_direct;
		break;
	}
	case _shader_color_extern_lightmap_indirect_direction:
	{
		real_rgb_color const *source = global_rasterizer_state.extern_info == NULL ? &global_real_argb_black->rgb : (real_rgb_color const *)&global_rasterizer_state.extern_info->lighting.distant_lights[1].direction;

		*color = *source;
		break;
	}
	case _shader_color_extern_lightmap_indirect_color:
	{
		real_rgb_color const *source = global_rasterizer_state.extern_info == NULL ? &global_real_argb_black->rgb : &global_rasterizer_state.extern_info->lighting.distant_lights[1].color;

		*color = *source;
		color->red *= rasterizer_debug_options.LMO_indirect;
		color->green *= rasterizer_debug_options.LMO_indirect;
		color->blue *= rasterizer_debug_options.LMO_indirect;
		break;
	}
	case _shader_color_extern_lightmap_specular_color:
	{
		real_rgb_color const *source = global_rasterizer_state.extern_info == NULL ? &global_real_argb_black->rgb : &global_rasterizer_state.extern_info->lighting.distant_lights[0].color;

		*color = *source;
		color->red = PIN(color->red * global_rasterizer_state.shader_lightmap_specular_brightness, 0.0f, 1.0f);
		color->green = PIN(color->green * global_rasterizer_state.shader_lightmap_specular_brightness, 0.0f, 1.0f);
		color->blue = PIN(color->blue * global_rasterizer_state.shader_lightmap_specular_brightness, 0.0f, 1.0f);
		color->red *= rasterizer_debug_options.LMO_specular;
		color->green *= rasterizer_debug_options.LMO_specular;
		color->blue *= rasterizer_debug_options.LMO_specular;
		break;
	}
	case _shader_color_extern_lightmap_specular_color_half:
	{
		real_rgb_color const *source = global_rasterizer_state.extern_info == NULL ? &global_real_argb_black->rgb : &global_rasterizer_state.extern_info->lighting.distant_lights[0].color;

		*color = *source;
		color->red = PIN(0.5f * color->red * global_rasterizer_state.shader_lightmap_specular_brightness, 0.0f, 1.0f);
		color->green = PIN(0.5f * color->green * global_rasterizer_state.shader_lightmap_specular_brightness, 0.0f, 1.0f);
		color->blue = PIN(0.5f * color->blue * global_rasterizer_state.shader_lightmap_specular_brightness, 0.0f, 1.0f);
		color->red *= rasterizer_debug_options.LMO_specular;
		color->green *= rasterizer_debug_options.LMO_specular;
		color->blue *= rasterizer_debug_options.LMO_specular;
		break;
	}
	case _shader_color_extern_lightmap_ambient_color:
	{
		real_rgb_color const *source = global_rasterizer_state.extern_info == NULL ? &global_real_argb_black->rgb : &global_rasterizer_state.extern_info->lighting.ambient_color;

		*color = *source;
		color->red = PIN((1.0f + global_rasterizer_state.shader_lightmap_ambient_bias) * color->red, 0.0f, 1.0f);
		color->green = PIN((1.0f + global_rasterizer_state.shader_lightmap_ambient_bias) * color->green, 0.0f, 1.0f);
		color->blue = PIN((1.0f + global_rasterizer_state.shader_lightmap_ambient_bias) * color->blue, 0.0f, 1.0f);
		color->red *= rasterizer_debug_options.LMO_ambient;
		color->green *= rasterizer_debug_options.LMO_ambient;
		color->blue *= rasterizer_debug_options.LMO_ambient;
		break;
	}
	case _shader_color_extern_fog_atmospheric_color:
		*color = global_window_parameters.fog.atmospheric_color;
		break;
	case _shader_color_extern_fog_planar_color:
		*color = global_window_parameters.fog.planar_color;
		break;
	case _shader_color_extern_render_fog_atmospheric_color:
		*color = render_fog->atmospheric_color;
		break;
	case _shader_color_extern_render_fog_atmospheric_color_scaled:
		color->red = render_fog->atmospheric_max_density * render_fog->atmospheric_color.red;
		color->green = render_fog->atmospheric_max_density * render_fog->atmospheric_color.green;
		color->blue = render_fog->atmospheric_max_density * render_fog->atmospheric_color.blue;
		break;
	case _shader_color_extern_render_fog_secondary_color:
		*color = render_fog->secondary_color;
		break;
	case _shader_color_extern_render_fog_secondary_color_scaled:
		color->red = render_fog->atmospheric_secondary_max_density * render_fog->secondary_color.red;
		color->green = render_fog->atmospheric_secondary_max_density * render_fog->secondary_color.green;
		color->blue = render_fog->atmospheric_secondary_max_density * render_fog->secondary_color.blue;
		break;
	case _shader_color_extern_render_fog_sky_color:
		*color = render_fog->sky_fog_color;
		break;
	case _shader_color_extern_render_fog_sky_color_scaled:
		color->red = render_fog->sky_fog_max_density * render_fog->sky_fog_color.red;
		color->green = render_fog->sky_fog_max_density * render_fog->sky_fog_color.green;
		color->blue = render_fog->sky_fog_max_density * render_fog->sky_fog_color.blue;
		break;
	case _shader_color_extern_render_fog_planar_color:
		*color = render_fog->planar_color;
		break;
	case _shader_color_extern_render_fog_planar_color_scaled:
		color->red = render_fog->planar_max_density * render_fog->planar_color.red;
		color->green = render_fog->planar_max_density * render_fog->planar_color.green;
		color->blue = render_fog->planar_max_density * render_fog->planar_color.blue;
		break;
#ifndef TAG_BUILD
	case _shader_color_extern_hud_primary_color:
		*color = new_hud_global_shader_data.primary_color;
		break;
	case _shader_color_extern_hud_secondary_color:
		*color = new_hud_global_shader_data.secondary_color;
		break;
	case _shader_color_extern_hud_color0:
		*color = new_hud_global_shader_data.color0;
		break;
	case _shader_color_extern_hud_color1:
		*color = new_hud_global_shader_data.color1;
		break;
	case _shader_color_extern_hud_color2:
		*color = new_hud_global_shader_data.color2;
		break;
	case _shader_color_extern_hud_color3:
		*color = new_hud_global_shader_data.color3;
		break;
#endif
	case _shader_color_extern_active_camo_amount:
		color->red = get_active_camo_amount(global_rasterizer_state.extern_info->context);
		color->green = color->red;
		color->blue = color->red;
		break;
	case _shader_color_extern_patchy_fog_plane:
		if (render.fog.patchy_fog_definition_index != NONE && render.fog.patchy_min_distance < render.fog.patchy_max_distance)
		{
			inverse_patchy_range = 1.0f / (render.fog.patchy_max_distance - render.fog.patchy_min_distance);
			color->red = -inverse_patchy_range * render.camera.forward.i;
			color->green = -inverse_patchy_range * render.camera.forward.j;
			color->blue = -inverse_patchy_range * render.camera.forward.k;
		}
		else
		{
			*color = global_real_argb_black->rgb;
		}
		break;
	default:
		match_unreachable(THIS_FILE, 445);
		break;
	}
}

long rasterizer_get_shader_switch_extern(long extern_index, unsigned long available_layer_flags)
{
	long result = 0;

	switch (extern_index)
	{
	case _shader_switch_extern_light_overbrighten_scale:
	case _shader_switch_extern_light_overbrighten_scale2:
		result = global_rasterizer_state.light.overbrighten_scale;
		break;
	case _shader_switch_extern_light_diffuse_contrast:
		result = global_rasterizer_state.light.definition->falloff.diffuse_contrast;
		break;
	case _shader_switch_extern_light_specular_mask:
		result = global_rasterizer_state.light.definition->gel.specular_mask;
		break;
	case _shader_switch_extern_shader_specular_type:
		result = global_rasterizer_state.shader_specular_type;
		break;
	case _shader_switch_extern_shader_lightmap_type:
		result = global_rasterizer_state.shader_lightmap_type;
		break;
	case _shader_switch_extern_light_specular_enabled:
		result = !TEST_BIT(global_rasterizer_state.light.definition->flags, _light_no_specular_bit) && global_render_light_get_flag(_global_render_light_has_specular_bit) && TEST_BIT(available_layer_flags, _render_layer_lightaccum_specular);
		break;
	case _shader_switch_extern_light_has_specular:
		result = !TEST_BIT(global_rasterizer_state.light.definition->flags, _light_no_specular_bit);
		break;
	default:
		match_unreachable(THIS_FILE, 486);
		break;
	}

	match_assert(THIS_FILE, 489, result>=0);

	return result;
}
