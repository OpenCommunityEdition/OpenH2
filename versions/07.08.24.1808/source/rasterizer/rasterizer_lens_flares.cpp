/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "effects/lens_flare_definitions.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_lens_flares.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\rasterizer_lens_flares.cpp"

enum
{
	k_maximum_suns_per_scene = 1
};

enum
{
	k_lens_flare_outer_occlusion_attachment_types = FLAG(_rasterizer_occlusion_attachment_type_object) |
		FLAG(_rasterizer_occlusion_attachment_type_effect) |
		FLAG(_rasterizer_occlusion_attachment_type_light) |
		FLAG(_rasterizer_occlusion_attachment_type_sky),
	k_lens_flare_occlusion_attachment_types = k_lens_flare_outer_occlusion_attachment_types |
		FLAG(_rasterizer_occlusion_attachment_type_lens_flare_inner)
};

enum
{
	k_lens_flare_pixel_shader_constant = 16
};

static real const k_sqrt2 = 1.4142135f;

/* ---------- types */

/* What a lens flare keeps with its occlusion test. */
struct s_lens_flare_user_data
{
	long lens_flare_index;
	real_point3d position;
	byte forward_i;
	byte forward_j;
	byte forward_k;
	byte brightness;

	/* A scale for lens flares that are scaled by their marker. */
	unsigned long color;
};

struct s_rasterizer_lens_flare_sun
{
	long lens_flare_index;
	real_point3d position;
};

struct s_rasterizer_lens_flare_globals
{
	bool z_buffer_enabled;
	s_rasterizer_lens_flare_sun suns[k_maximum_suns_per_scene];
	long sun_count;
};

struct s_lens_flare_occlusion_vertex
{
	real_vector4d position;
	real_point2d texcoord;
	pixel32 color;
};

/* ---------- prototypes */

void rasterizer_lens_flares_clear_for_player_window(long player_window_index);
void rasterizer_lens_flares_clear_for_effect(long effect_index);
void rasterizer_lens_flares_clear_for_light(long light_index);
static void rasterizer_lens_flare_set_user_data(long lens_flare_index, real_point3d const *position, real_vector3d const *forward, real_rgb_color const *external_color, real brightness_scale, real function_input, real marker_scale, void *out_data);
static long rasterizer_lens_flare_submit_d3d_visibility_test_func(void const *occlusion_data, void *user_data);
static void rasterizer_lens_flare_get_user_data(long *lens_flare_index, real_point3d *position, real_vector3d *forward, real_rgb_color *external_color, real *brightness_scale, real *function_input, real *marker_scale, void const *in_data);
static long rasterizer_lens_flare_draw_func(void const *occlusion, void *user_data);
static real rasterizer_lens_flare_evaluate_corona_rotation_function(long function, real scale, real_point3d const *position, real_vector3d const *forward);

/* ---------- globals */

/* the compiled shaders are not in the source; the name is a guess */
extern DWORD const *const rasterizer_lens_flare_shaders[k_lens_flare_pixel_shader_count];

IDirect3DPixelShader9 *lens_flare_pixel_shaders[k_lens_flare_pixel_shader_count];
s_rasterizer_lens_flare_globals g_rasterizer_lens_flare_globals;

/* ---------- public code */

void rasterizer_lens_flares_initialize_for_new_map(void)
{
	HRESULT hr = S_OK;

	if (global_d3d_device)
	{
		for (long shader = 0; shader < k_lens_flare_pixel_shader_count; shader++)
		{
			hr = global_d3d_device->CreatePixelShader(rasterizer_lens_flare_shaders[shader], &lens_flare_pixel_shaders[shader]);
			match_assert(THIS_FILE, 116, SUCCEEDED(shader)); /* an original bug: `hr` was meant */
		}
	}
}

void rasterizer_lens_flares_dispose_from_old_map(void)
{
	if (global_d3d_device)
	{
		for (long shader = 0; shader < k_lens_flare_pixel_shader_count; shader++)
		{
			if (lens_flare_pixel_shaders[shader])
			{
				lens_flare_pixel_shaders[shader]->Release();
				lens_flare_pixel_shaders[shader] = NULL;
			}
		}
	}
}

bool rasterizer_lens_flare_submit(long lens_flare_index, bool first_person, long attachment_type, long attachment_index, long marker_index, real_point3d const *position, real_vector3d const *forward, real_rgb_color const *external_color, real brightness_scale, real function_input, real marker_scale)
{
	bool result = false;

	match_assert(THIS_FILE, 151, position);
	match_assert(THIS_FILE, 152, forward);
	match_assert(THIS_FILE, 153, external_color);

	if (render.player_window_index != NONE && lens_flare_index != NONE && brightness_scale > 0.0f)
	{
		s_lens_flare_definition const *lens_flare = (s_lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, lens_flare_index);

		if (function_input > 0.0f || !TEST_BIT(match_assert_return(THIS_FILE, 161, lens_flare)->runtime_flags, _lens_flare_runtime_uses_function_input_bit))
		{
			if (first_person && TEST_BIT(lens_flare->flags, _lens_flare_only_render_in_third_person_bit))
			{
				/* not drawn in first person */
			}
			else if (!first_person && TEST_BIT(lens_flare->flags, _lens_flare_only_render_in_first_person_bit))
			{
				/* not drawn in third person */
			}
			else
			{
				real_vector3d eye_to_corona_vector;
				real distance;

				vector_from_points3d(&render.camera.position, position, &eye_to_corona_vector);
				distance = dot_product3d(&render.camera.forward, &eye_to_corona_vector);

				if (lens_flare->near_fade_distance == lens_flare->far_fade_distance || lens_flare->far_fade_distance > distance)
				{
					s_rasterizer_occlusion_attachment_info occlusion_attachment_info;
					s_lens_flare_user_data lens_flare_user_data;
					long occlusion_index = NONE;

					csmemset(&occlusion_attachment_info, 0, sizeof(occlusion_attachment_info));
					occlusion_attachment_info.first_person = first_person;
					occlusion_attachment_info.player_window_index = render.player_window_index;
					occlusion_attachment_info.type = attachment_type;
					occlusion_attachment_info.index = attachment_index;
					occlusion_attachment_info.subindex = marker_index;

					rasterizer_lens_flare_set_user_data(lens_flare_index, position, forward, external_color, brightness_scale, function_input, marker_scale, &lens_flare_user_data);
					occlusion_index = rasterizer_occlusion_submit(&occlusion_attachment_info, &lens_flare_user_data, sizeof(lens_flare_user_data));
					if (occlusion_index != NONE)
					{
						long inner_occlusion_index = NONE;

						if (lens_flare->occlusion_inner_radius_scale_enum != _lens_flare_occlusion_inner_radius_scale_none)
						{
							occlusion_attachment_info.type = _rasterizer_occlusion_attachment_type_lens_flare_inner;
							inner_occlusion_index = rasterizer_occlusion_submit(&occlusion_attachment_info, &lens_flare_user_data, sizeof(lens_flare_user_data));
						}
						rasterizer_occlusion_link(occlusion_index, inner_occlusion_index);
						result = true;
					}
				}
			}
		}
	}

	return result;
}

void rasterizer_lens_flares_submit_occlusion_tests(void)
{
	rasterizer_profile_begin(_rasterizer_profile_lens_flare_submit);
	rasterizer_profile_insert_section_begin("lensflare occlusion", NULL);

	rasterizer_shader_submit_reset();
	rasterizer_set_target(global_window_parameters.rasterizer_target, 0, true);
	rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
	rasterizer_submit_stipple(1.0f);

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);

	rasterizer_submit_texture(0, NULL);
	rasterizer_submit_texture(1, NULL);
	rasterizer_submit_texture(2, NULL);
	rasterizer_submit_texture(3, NULL);

	global_d3d_device->SetPixelShader(NULL);

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen_transformed);
	rasterizer_submit_stream_and_declaration_flush();

	if (!rasterizer_screenshot_in_progress())
	{
		rasterizer_occlusion_iterate(render.player_window_index, k_lens_flare_occlusion_attachment_types, NULL, 0, true, rasterizer_lens_flare_submit_d3d_visibility_test_func);
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_lens_flare_submit);
}

long rasterizer_lens_flares_draw(long rasterizer_target)
{
	rasterizer_profile_begin(_rasterizer_profile_lens_flare);
	rasterizer_profile_insert_section_begin("lensflares draw", NULL);

	rasterizer_shader_submit_reset();
	rasterizer_set_target((short)rasterizer_target, 0, true);
	rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
	rasterizer_submit_stipple(1.0f);
	rasterizer_widget_begin(0, 6, 2);

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);

	rasterizer_submit_texture(0, NULL);
	rasterizer_submit_texture(1, NULL);
	rasterizer_submit_texture(2, NULL);
	rasterizer_submit_texture(3, NULL);

	global_d3d_device->SetPixelShader(lens_flare_pixel_shaders[_shader_lens_flare0]);

	real_vector4d old_ps_constants[2];

	global_d3d_device->GetPixelShaderConstantF(k_lens_flare_pixel_shader_constant, (float *)old_ps_constants, NUMBEROF(old_ps_constants));


	g_rasterizer_lens_flare_globals.z_buffer_enabled = false;
	g_rasterizer_lens_flare_globals.sun_count = 0;
	rasterizer_occlusion_iterate(render.player_window_index, k_lens_flare_outer_occlusion_attachment_types, NULL, 0, false, rasterizer_lens_flare_draw_func);
	rasterizer_submit_pixel_shader_constants(k_lens_flare_pixel_shader_constant, old_ps_constants, NUMBEROF(old_ps_constants), true);
	rasterizer_widget_end();

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_lens_flare);

	return rasterizer_target;
}

long rasterizer_sun_glows_occlude(long rasterizer_target)
{
	if (rasterizer_debug_options.ray_of_buddha)
	{
		for (long sun_index = 0; sun_index < g_rasterizer_lens_flare_globals.sun_count; sun_index++)
		{
			s_rasterizer_lens_flare_sun const *sun = &g_rasterizer_lens_flare_globals.suns[sun_index];

			rasterizer_sun_glow_occlude(sun->lens_flare_index, &sun->position, rasterizer_target);
		}
	}

	return rasterizer_target;
}

long rasterizer_sun_glows_draw(long rasterizer_target)
{
	if (rasterizer_debug_options.ray_of_buddha)
	{
		for (long sun_index = 0; sun_index < g_rasterizer_lens_flare_globals.sun_count; sun_index++)
		{
			s_rasterizer_lens_flare_sun const *sun = &g_rasterizer_lens_flare_globals.suns[sun_index];

			rasterizer_sun_glow_draw(sun->lens_flare_index, &sun->position, rasterizer_target);
		}
	}

	return rasterizer_target;
}

void rasterizer_lens_flares_clear_for_frame(void)
{
	rasterizer_occlusion_clear(NONE, k_lens_flare_occlusion_attachment_types, NONE);
}

void rasterizer_lens_flares_clear_for_player_window(long player_window_index)
{
	if (player_window_index != NONE)
	{
		rasterizer_occlusion_clear(player_window_index, k_lens_flare_occlusion_attachment_types, NONE);
	}
}

void rasterizer_lens_flares_clear_for_object(long object_index)
{
	if (object_index != NONE)
	{
		rasterizer_occlusion_clear(NONE, FLAG(_rasterizer_occlusion_attachment_type_object), DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index));
	}
}

void rasterizer_lens_flares_clear_for_effect(long effect_index)
{
	if (effect_index != NONE)
	{
		rasterizer_occlusion_clear(NONE, FLAG(_rasterizer_occlusion_attachment_type_effect), DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index));
	}
}

void rasterizer_lens_flares_clear_for_light(long light_index)
{
	if (light_index != NONE)
	{
		rasterizer_occlusion_clear(NONE, FLAG(_rasterizer_occlusion_attachment_type_light), DATUM_INDEX_TO_ABSOLUTE_INDEX(light_index));
	}
}

/* ---------- private code */

static void rasterizer_lens_flare_set_user_data(long lens_flare_index, real_point3d const *position, real_vector3d const *forward, real_rgb_color const *external_color, real brightness_scale, real function_input, real marker_scale, void *out_data)
{
	s_lens_flare_user_data *user_data = (s_lens_flare_user_data *)out_data;
	s_lens_flare_definition const *lens_flare = (s_lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, lens_flare_index);
	match_assert(THIS_FILE, 495, lens_flare);

	match_assert(THIS_FILE, 497, position);
	match_assert(THIS_FILE, 498, forward);
	match_assert(THIS_FILE, 499, external_color);
	match_assert(THIS_FILE, 500, out_data);

	user_data->lens_flare_index = lens_flare_index;
	user_data->position = *position;
	user_data->forward_i = (byte)PIN((1.0f + forward->i) * 128.0f, 0.0f, 255.0f);
	user_data->forward_j = (byte)PIN((1.0f + forward->j) * 128.0f, 0.0f, 255.0f);
	user_data->forward_k = (byte)PIN((1.0f + forward->k) * 128.0f, 0.0f, 255.0f);
	if (TEST_BIT(lens_flare->flags, _lens_flare_scale_by_marker_bit))
	{
		user_data->brightness = (byte)PIN(256.0f * brightness_scale, 0.0f, 255.0f);
		user_data->color = *(unsigned long *)&marker_scale;
	}
	else
	{
		user_data->brightness = (byte)PIN(256.0f * function_input, 0.0f, 255.0f);
		user_data->color = real_a_rgb_color_to_pixel32(brightness_scale, external_color);
	}
}

static void rasterizer_lens_flare_get_user_data(long *lens_flare_index, real_point3d *position, real_vector3d *forward, real_rgb_color *external_color, real *brightness_scale, real *function_input, real *marker_scale, void const *in_data)
{
	s_lens_flare_user_data const *user_data = (s_lens_flare_user_data const *)in_data;
	s_lens_flare_definition const *lens_flare = (s_lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, user_data->lens_flare_index);
	match_assert(THIS_FILE, 534, lens_flare);

	match_assert(THIS_FILE, 536, in_data);

	if (lens_flare_index)
	{
		*lens_flare_index = user_data->lens_flare_index;
	}
	if (position)
	{
		*position = user_data->position;
	}
	if (forward)
	{
		forward->i = user_data->forward_i / 127.5f - 1.0f;
		forward->j = user_data->forward_j / 127.5f - 1.0f;
		forward->k = user_data->forward_k / 127.5f - 1.0f;
	}
	if (TEST_BIT(lens_flare->flags, _lens_flare_scale_by_marker_bit))
	{
		if (external_color)
		{
			*external_color = global_real_argb_white->rgb;
		}
		if (brightness_scale)
		{
			*brightness_scale = user_data->brightness / 255.0f;
		}
		if (function_input)
		{
			*function_input = 1.0f;
		}
		if (marker_scale)
		{
			*marker_scale = *(real const *)&user_data->color;
		}
	}
	else
	{
		if (external_color)
		{
			pixel32_to_real_rgb_color(user_data->color & 0xFFFFFF, external_color);
		}
		if (brightness_scale)
		{
			*brightness_scale = (user_data->color >> 24) / 255.0f;
		}
		if (function_input)
		{
			*function_input = user_data->brightness / 255.0f;
		}
		if (marker_scale)
		{
			*marker_scale = 1.0f;
		}
	}
}

static long rasterizer_lens_flare_submit_d3d_visibility_test_func(void const *occlusion_data, void *user_data)
{
	long lens_flare_definition_index = NONE;
	real_point3d position;
	real_vector3d forward;
	real marker_scale = 1.0f;
	long result = 0;

	rasterizer_lens_flare_get_user_data(&lens_flare_definition_index, &position, &forward, NULL, NULL, NULL, &marker_scale, user_data);
	if (lens_flare_definition_index != NONE)
	{
		s_lens_flare_definition const *lens_flare = (s_lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, lens_flare_definition_index);

		if (!TEST_BIT(lens_flare->flags, _lens_flare_no_occlusion_test_bit))
		{
			real radius = lens_flare->occlusion_radius * marker_scale;
			real_vector4d center;
			real_vector2d axes;

			if (rasterizer_occlusion_get_attachment_type(occlusion_data) == _rasterizer_occlusion_attachment_type_lens_flare_inner)
			{
				real k_inner_radius_scale[k_lens_flare_occlusion_inner_radius_scale_count] = { 1.0f, 0.5f, 0.25f, 0.125f, 0.0625f, 0.03125f, 0.015625f };

				match_assert(THIS_FILE, 657, IN_RANGE(lens_flare->occlusion_inner_radius_scale_enum, 0, k_lens_flare_occlusion_inner_radius_scale_count - 1));
				radius *= k_inner_radius_scale[lens_flare->occlusion_inner_radius_scale_enum];
			}

			switch (lens_flare->occlusion_offset_direction)
			{
			case _lens_flare_occlusion_offset_toward_viewer:
				point_from_line3d(&position, &render.camera.forward, -radius, &position);
				break;
			case _lens_flare_occlusion_offset_marker_forward:
				point_from_line3d(&position, &forward, radius * k_sqrt2, &position);
				break;
			}

			if (rasterizer_debug_options.lens_flares_occlusion_debug)
			{
				real_matrix4x3 debug_marker = *global_identity4x3;

				debug_marker.position = position;
				render_debug_matrix(true, &debug_marker, 0.1f);
				render_debug_sphere(true, &position, radius, global_real_argb_yellow);
				if (TEST_BIT(lens_flare->flags, _lens_flare_scale_by_marker_bit) && lens_flare->reflections.count > 0)
				{
					s_lens_flare_reflection const *reflection = TAG_BLOCK_GET_ELEMENT(&lens_flare->reflections, 0, s_lens_flare_reflection);

					render_debug_sphere(true, &position, reflection->radius_upper_bounds * marker_scale, global_real_argb_white);
				}
			}

			if (rasterizer_widget_project_billboard(&position, radius, &center, &axes))
			{
				real_rectangle2d occlusion_bounds;
				real visible_pixels;

				occlusion_bounds.x0 = center.i - axes.i;
				occlusion_bounds.y0 = center.j - axes.j;
				occlusion_bounds.x1 = center.i + axes.i;
				occlusion_bounds.y1 = center.j + axes.j;
				visible_pixels = (occlusion_bounds.x1 - occlusion_bounds.x0) * (occlusion_bounds.y1 - occlusion_bounds.y0) / 4.0f * rasterizer_globals.height * rasterizer_globals.width;
				if (visible_pixels > 0.0f && visible_pixels <= 2147483648.0f)
				{
					s_lens_flare_occlusion_vertex quad[4];

					center.k = PIN(center.k, 0.0f, 1.0f);
					center.l = PIN(center.l, 0.0f, 1.0f);

					csmemset(quad, 0, sizeof(quad));
					quad[0].position.i = occlusion_bounds.x0;
					quad[0].position.j = occlusion_bounds.y0;
					quad[0].position.k = center.k;
					quad[0].position.l = center.l;
					quad[1].position.i = occlusion_bounds.x1;
					quad[1].position.j = occlusion_bounds.y0;
					quad[1].position.k = center.k;
					quad[1].position.l = center.l;
					quad[2].position.i = occlusion_bounds.x1;
					quad[2].position.j = occlusion_bounds.y1;
					quad[2].position.k = center.k;
					quad[2].position.l = center.l;
					quad[3].position.i = occlusion_bounds.x0;
					quad[3].position.j = occlusion_bounds.y1;
					quad[3].position.k = center.k;
					quad[3].position.l = center.l;

					if (!rasterizer_occlusion_set_sphere(&position, radius, (void *)occlusion_data))
					{
						rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, quad, sizeof(quad[0]));
					}
					result = (long)visible_pixels;
				}
			}
		}
	}

	return result;
}

static long rasterizer_lens_flare_draw_func(void const *occlusion, void *user_data)
{
	long lens_flare_definition_index = NONE;
	real_point3d position;
	real_vector3d forward;
	real_rgb_color external_color;
	real external_brightness;
	real external_input;
	real marker_scale;
	real game_time = game_time_get_safe_in_seconds();

	rasterizer_lens_flare_get_user_data(&lens_flare_definition_index, &position, &forward, &external_color, &external_brightness, &external_input, &marker_scale, user_data);
	if (lens_flare_definition_index != NONE)
	{
		s_lens_flare_definition const *lens_flare = (s_lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, lens_flare_definition_index);

		if (lens_flare->reflections.count > 0)
		{
			real occlusion_fraction = 1.0f;

			if (!TEST_BIT(lens_flare->flags, _lens_flare_no_occlusion_test_bit))
			{
				occlusion_fraction = rasterizer_occlusion_get_persistent_occlusion_fraction(occlusion, false);
			}

			if (occlusion_fraction > 0.0f)
			{
				real inner_occlusion_fraction = rasterizer_occlusion_get_persistent_occlusion_fraction(occlusion, true);
				real_vector3d eye_to_corona_vector;
				real eye_to_corona_distance;
				real_vector3d reflection_vector;
				real_rgb_color corona_color;
				real corona_brightness;
				real inner_corona_brightness;

				corona_color.red = 1.0f;
				corona_color.green = 1.0f;
				corona_color.blue = 1.0f;
				corona_brightness = 1.0f;
				inner_corona_brightness = 1.0f;

				vector_from_points3d(&render.camera.position, &position, &eye_to_corona_vector);
				eye_to_corona_distance = dot_product3d(&render.camera.forward, &eye_to_corona_vector);
				scale_vector3d(&render.camera.forward, eye_to_corona_distance, &reflection_vector);
				subtract_vectors3d(&reflection_vector, &eye_to_corona_vector, &reflection_vector);
				scale_vector3d(&reflection_vector, 2.0f, &reflection_vector);

				if (lens_flare->near_fade_distance != lens_flare->far_fade_distance)
				{
					real distance_scale = (eye_to_corona_distance - lens_flare->far_fade_distance) / (lens_flare->near_fade_distance - lens_flare->far_fade_distance);

					corona_brightness *= PIN(distance_scale, 0.0f, 1.0f);
				}

				if (lens_flare->runtime_cosine_falloff_angle != lens_flare->runtime_cosine_cutoff_angle)
				{
					real falloff_scale = 1.0f / (lens_flare->runtime_cosine_falloff_angle - lens_flare->runtime_cosine_cutoff_angle);
					real falloff_offset = -falloff_scale * lens_flare->runtime_cosine_cutoff_angle;

					corona_brightness *= PIN(-dot_product3d(&forward, &eye_to_corona_vector) * falloff_scale + falloff_offset, 0.0f, 1.0f);
				}

				corona_brightness *= PIN(external_brightness, 0.0f, 1.0f);
				inner_corona_brightness = corona_brightness * inner_occlusion_fraction;
				corona_brightness *= occlusion_fraction;

				if (!TEST_BIT(lens_flare->animation_flags, _lens_flare_animation_synchronized_bit))
				{
					unsigned long unique_id = (unsigned long)occlusion;
					unsigned long checksum;

					unique_id >>= 5;
					crc_new(&checksum);
					crc_checksum_buffer(&checksum, &unique_id, sizeof(unique_id));
					unique_id = checksum;
					game_time += (unique_id & 0xFF) / 256.0f;
					game_time += (unique_id >> 8) & 0xFF;
				}

				if (lens_flare->time_brightness_animation.count > 0)
				{
					c_function_definition const *function = TAG_BLOCK_GET_ELEMENT(&lens_flare->time_brightness_animation, 0, c_function_definition);

					corona_brightness *= function->evaluate_and_map_to_output_range(game_time, 0.0f);
				}

				if (corona_brightness > 0.0f)
				{
					real corona_rotation = rasterizer_lens_flare_evaluate_corona_rotation_function(lens_flare->corona_rotation_function, lens_flare->corona_rotation_function_scale, &position, &forward);
					real corona_screen_rotation = arctangent(dot_product3d(&eye_to_corona_vector, &render.projection.view_to_world.forward), dot_product3d(&eye_to_corona_vector, &render.projection.view_to_world.left));
					long reflection_index;

					if (lens_flare->time_color_animation.count > 0)
					{
						c_function_definition const *function = TAG_BLOCK_GET_ELEMENT(&lens_flare->time_color_animation, 0, c_function_definition);
						real_rgb_color animated_color;

						function->evaluate_color(function->evaluate(game_time, 0.0f), &animated_color);
						corona_color.red *= animated_color.red;
						corona_color.green *= animated_color.green;
						corona_color.blue *= animated_color.blue;
					}

					if (lens_flare->time_rotation_animation.count > 0)
					{
						c_function_definition const *function = TAG_BLOCK_GET_ELEMENT(&lens_flare->time_rotation_animation, 0, c_function_definition);

						corona_rotation += function->evaluate_and_map_to_output_range(game_time, 0.0f) * k_pi;
					}

					for (reflection_index = 0; reflection_index < lens_flare->reflections.count; reflection_index++)
					{
						s_lens_flare_reflection const *reflection = TAG_BLOCK_GET_ELEMENT(&lens_flare->reflections, reflection_index, s_lens_flare_reflection);
						real reflection_brightness = 1.0f;
						real reflection_radius = marker_scale;

						reflection_brightness *= PIN((reflection->brightness_upper_bounds - reflection->brightness_lower_bounds) * external_input + reflection->brightness_lower_bounds, 0.0f, 1.0f);
						reflection_radius *= (reflection->radius_upper_bounds - reflection->radius_lower_bounds) * external_input + reflection->radius_lower_bounds;
						if (!TEST_BIT(reflection->flags, _lens_flare_reflection_not_affected_by_inner_occlusion_bit))
						{
							reflection_brightness *= corona_brightness;
						}
						else
						{
							reflection_brightness *= inner_corona_brightness;
						}

						if (reflection_brightness > 0.0f && reflection_radius > 0.0f)
						{
							real_rgb_color reflection_color = corona_color;
							real_point3d reflection_position;
							real_vector2d reflection_scale;
							real reflection_rotation;
							bool failed;

							reflection_scale.i = 1.0f;
							reflection_scale.j = 1.0f;
							reflection_rotation = reflection->rotation_offset * k_degrees_to_radians;
							if (reflection_index == 0)
							{
								reflection_scale.i *= lens_flare->corona_radius_scale.i;
								reflection_scale.j *= lens_flare->corona_radius_scale.j;
								reflection_rotation += corona_rotation;
							}

							reflection_color.red *= reflection->tint_color.red;
							reflection_color.green *= reflection->tint_color.green;
							reflection_color.blue *= reflection->tint_color.blue;
							if (!TEST_BIT(reflection->flags, _lens_flare_reflection_ignore_external_color_bit))
							{
								reflection_color.red *= external_color.red;
								reflection_color.green *= external_color.green;
								reflection_color.blue *= external_color.blue;
							}

							if (TEST_BIT(reflection->flags, _lens_flare_reflection_rotate_from_center_of_screen_bit))
							{
								reflection_rotation += corona_screen_rotation;
							}
							if (TEST_BIT(reflection->flags, _lens_flare_reflection_radius_scaled_by_occlusion_bit))
							{
								reflection_radius *= PIN(occlusion_fraction * 0.5f + 0.5f, 0.0f, 1.0f);
							}
							if (TEST_BIT(reflection->flags, _lens_flare_reflection_radius_scaled_by_distance_bit))
							{
								reflection_radius *= eye_to_corona_distance;
							}

							point_from_line3d(&position, &reflection_vector, (reflection->offset), &reflection_position);
							failed = rasterizer_widget_set_texture(0, lens_flare->bitmap.index, reflection->bitmap_index, 0);
							if (!failed)
							{
								real_vector4d tint_factor[2];

								if (TEST_BIT(reflection->flags, _lens_flare_reflection_occluded_by_solid_objects_bit))
								{
									if (!g_rasterizer_lens_flare_globals.z_buffer_enabled)
									{
										rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
										g_rasterizer_lens_flare_globals.z_buffer_enabled = true;
									}
								}
								else if (g_rasterizer_lens_flare_globals.z_buffer_enabled)
								{
									rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
									g_rasterizer_lens_flare_globals.z_buffer_enabled = false;
								}

								tint_factor[0].i = reflection_color.red;
								tint_factor[0].j = reflection_color.green;
								tint_factor[0].k = reflection_color.blue;
								tint_factor[0].l = reflection_brightness;
								tint_factor[1].i = 0.0f;
								tint_factor[1].j = 0.0f;
								tint_factor[1].k = 0.0f;
								tint_factor[1].l = PIN(1.0f - reflection->modulation_factor, 0.0f, 1.0f);
								rasterizer_submit_pixel_shader_constants(k_lens_flare_pixel_shader_constant, tint_factor, NUMBEROF(tint_factor), true);

								rasterizer_widget_draw_sprite3d_rotated(&reflection_position,
									reflection_scale.i * reflection_radius,
									reflection_scale.j * reflection_radius,
									reflection_rotation == 0.0f ? 1.0f : cosine(reflection_rotation),
									reflection_rotation == 0.0f ? 0.0f : sine(reflection_rotation),
									real_a_rgb_color_to_pixel32(reflection_brightness, &reflection_color));
							}
						}
					}
				}

				if (TEST_BIT(lens_flare->flags, _lens_flare_sun_bit))
				{
					if (g_rasterizer_lens_flare_globals.sun_count < NUMBEROF(g_rasterizer_lens_flare_globals.suns))
					{
						s_rasterizer_lens_flare_sun *sun = &g_rasterizer_lens_flare_globals.suns[g_rasterizer_lens_flare_globals.sun_count++];

						sun->lens_flare_index = lens_flare_definition_index;
						sun->position = position;
					}
					else
					{
						static bool warned_about_too_many_suns = false;

						if (!warned_about_too_many_suns)
						{
							error(_error_log, "### WARNING too many suns submitted for this scene (max= %d)", NUMBEROF(g_rasterizer_lens_flare_globals.suns));
							warned_about_too_many_suns = true;
						}
					}
				}
			}
		}
	}

	return 0;
}

static real rasterizer_lens_flare_evaluate_corona_rotation_function(long function, real scale, real_point3d const *position, real_vector3d const *forward)
{
	real_vector3d temp_vector;
	real_vector3d v;
	real dx = 1.0f;
	real dy = 0.0f;
	real rotation = 0.0f;

	switch (function)
	{
	case _lens_flare_corona_rotation_function_none:
		break;
	case _lens_flare_corona_rotation_function_eye_in_light_space:
		cross_product3d(forward, &render.projection.view_to_world.forward, &temp_vector);
		cross_product3d(&temp_vector, forward, &temp_vector);
		v = render.camera.forward;
		dy = dot_product3d(&v, &temp_vector);
		dx = -dot_product3d(&v, forward);
		break;
	case _lens_flare_corona_rotation_function_light_in_eye_space:
		negate_vector3d(forward, &v);
		dy = dot_product3d(&v, &render.projection.view_to_world.forward);
		dx = -dot_product3d(&v, &render.projection.view_to_world.up);
		break;
	case _lens_flare_corona_rotation_function_eye_to_light_in_light_space:
		cross_product3d(forward, &render.projection.view_to_world.forward, &temp_vector);
		cross_product3d(&temp_vector, forward, &temp_vector);
		vector_from_points3d(&render.camera.position, position, &v);
		dy = dot_product3d(&v, &temp_vector);
		dx = -dot_product3d(&v, forward);
		break;
	case _lens_flare_corona_rotation_function_eye_to_light_in_eye_space:
		vector_from_points3d(&render.camera.position, position, &v);
		dy = dot_product3d(&v, &render.projection.view_to_world.forward);
		dx = -dot_product3d(&v, &render.projection.view_to_world.up);
		break;
	default:
		match_vassert(THIS_FILE, 1119, false, "### ERROR unsupported lens flare corona rotation function");
		break;
	}

	if (function != _lens_flare_corona_rotation_function_none && dy != 0.0f)
	{
		rotation = arctangent(dy, dx) * scale / k_pi;
	}

	return rotation;
}
