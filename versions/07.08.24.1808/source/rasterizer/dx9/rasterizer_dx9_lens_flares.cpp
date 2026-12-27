/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "effects/lens_flare_definitions.h"
#include "game/game_globals.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_lens_flares.h"
#include "rasterizer/dx9/rasterizer_dx9_porn_dof.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_lens_flares.cpp"

/* All parts of the sun glow are drawn unless this is turned off. */
#define SUN_GLOW_ENABLED true

/* New in 2007: the stencil counts the pixels of the sun that nothing hides, and then lets only those through. The names are made up. */
enum
{
	_rasterizer_stencil_mode_write_sun = 7,
	_rasterizer_stencil_mode_reject_sun
};

/* ---------- globals */

static real_rectangle2d g_sun_occlusion_bounds;
static D3DSURFACE_DESC9 g_sun_glow_surface_desc;
static real_rectangle2d g_sun_glow_bounds;

static profile_section rasterizer_sun_glow_occlude_profile= { "rasterizer_sun_glow_occlude", NONE, true };
static profile_section rasterizer_sun_glow_draw_profile= { "rasterizer_sun_glow_draw", NONE, true };

/* ---------- public code */

long rasterizer_sun_glow_occlude(
	long lens_flare_index,
	real_point3d const *point,
	long rasterizer_target)
{
	RECT sourceRect;
	s_lens_flare_definition const *definition;
	real_vector4d center;
	real_vector2d axes;
	real_vector3d eye_to_corona_vector;
	real brightness;
	real_point3d adjusted_position;
	real cosine_angle;

	profile_enter(rasterizer_sun_glow_occlude_profile);

	global_d3d_texture_sun_glow_primary->GetLevelDesc(0, &g_sun_glow_surface_desc);

	if (SUN_GLOW_ENABLED)
	{
		definition= (s_lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, lens_flare_index);
		match_assert(THIS_FILE, 44, definition);

		vector_from_points3d(&global_window_parameters.camera.position, point, &eye_to_corona_vector);
		normalize3d(&eye_to_corona_vector);
		cosine_angle= dot_product3d(&global_window_parameters.camera.forward, &eye_to_corona_vector);
		brightness= PIN((cosine_angle - 0.70710677f) / (1.0f - 0.70710677f), 0.0f, 1.0f);
		point_from_line3d(&global_window_parameters.camera.position, &eye_to_corona_vector, global_window_parameters.camera.z_far / cosine_angle, &adjusted_position);

		if (rasterizer_widget_project_billboard(&adjusted_position, definition->occlusion_radius, &center, &axes))
		{
			g_sun_occlusion_bounds.x0= center.i - g_sun_glow_surface_desc.Width / (2.0f * rasterizer_globals.width);
			g_sun_occlusion_bounds.y0= center.j - g_sun_glow_surface_desc.Height / (2.0f * rasterizer_globals.height);
			g_sun_occlusion_bounds.x1= center.i + g_sun_glow_surface_desc.Width / (2.0f * rasterizer_globals.width);
			g_sun_occlusion_bounds.y1= center.j + g_sun_glow_surface_desc.Height / (2.0f * rasterizer_globals.height);

			if (g_sun_occlusion_bounds.x0 < 1.0f &&
				g_sun_occlusion_bounds.y0 < 1.0f &&
				g_sun_occlusion_bounds.x1 > -1.0f &&
				g_sun_occlusion_bounds.y1 > -1.0f)
			{
				rasterizer_submit_global_vertex_shader(10);

				sourceRect.left= (long)(rasterizer_globals.width * g_sun_occlusion_bounds.x0 / 2.0f + rasterizer_globals.width / 2);
				sourceRect.top= (long)(rasterizer_globals.height - (rasterizer_globals.height * g_sun_occlusion_bounds.y1 / 2.0f + rasterizer_globals.height / 2));
				sourceRect.right= (long)(rasterizer_globals.width * g_sun_occlusion_bounds.x1 / 2.0f + rasterizer_globals.width / 2);
				sourceRect.bottom= (long)(rasterizer_globals.height - (rasterizer_globals.height * g_sun_occlusion_bounds.y0 / 2.0f + rasterizer_globals.height / 2));

				center.k= 1.0f;
				center.l= 1.0f;

				if (SUN_GLOW_ENABLED)
				{
					rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
					rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
					rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, 0);
					rasterizer_set_stencil_mode(_rasterizer_stencil_mode_write_sun);
					rasterizer_draw_quad(&g_sun_occlusion_bounds, center.k, 0xFFFFFF00);
				}
			}
		}
	}

	profile_exit(rasterizer_sun_glow_occlude_profile);

	return rasterizer_target;
}

long rasterizer_sun_glow_draw(
	long lens_flare_index,
	real_point3d const *point,
	long rasterizer_target)
{
	bool success= true;
	RECT sourceRect;
	s_lens_flare_definition const *definition;
	real_vector4d center;
	real_vector2d axes;
	real_vector3d eye_to_corona_vector;
	real brightness;
	real_point3d adjusted_position;
	real cosine_angle;

	profile_enter(rasterizer_sun_glow_draw_profile);

	match_assert(THIS_FILE, 123, global_d3d_device);

	if (SUN_GLOW_ENABLED)
	{
		definition= (s_lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, lens_flare_index);
		match_assert(THIS_FILE, 129, definition);

		vector_from_points3d(&global_window_parameters.camera.position, point, &eye_to_corona_vector);
		normalize3d(&eye_to_corona_vector);
		cosine_angle= dot_product3d(&global_window_parameters.camera.forward, &eye_to_corona_vector);
		brightness= PIN((cosine_angle - 0.70710677f) / (1.0f - 0.70710677f), 0.0f, 1.0f);
		point_from_line3d(&global_window_parameters.camera.position, &eye_to_corona_vector, global_window_parameters.camera.z_far / cosine_angle, &adjusted_position);

		if (rasterizer_widget_project_billboard(&adjusted_position, definition->occlusion_radius, &center, &axes))
		{
			g_sun_glow_bounds.x0= center.i - g_sun_glow_surface_desc.Width / (2.0f * rasterizer_globals.width);
			g_sun_glow_bounds.y0= center.j - g_sun_glow_surface_desc.Height / (2.0f * rasterizer_globals.height);
			g_sun_glow_bounds.x1= center.i + g_sun_glow_surface_desc.Width / (2.0f * rasterizer_globals.width);
			g_sun_glow_bounds.y1= center.j + g_sun_glow_surface_desc.Height / (2.0f * rasterizer_globals.height);

			if (g_sun_glow_bounds.x0 < 1.0f &&
				g_sun_glow_bounds.y0 < 1.0f &&
				g_sun_glow_bounds.x1 > -1.0f &&
				g_sun_glow_bounds.y1 > -1.0f)
			{
				long target;

				rasterizer_submit_global_vertex_shader(10);

				sourceRect.left= (long)(rasterizer_globals.width * g_sun_glow_bounds.x0 / 2.0f + rasterizer_globals.width / 2);
				sourceRect.top= (long)(rasterizer_globals.height - (rasterizer_globals.height * g_sun_glow_bounds.y1 / 2.0f + rasterizer_globals.height / 2));
				sourceRect.right= (long)(rasterizer_globals.width * g_sun_glow_bounds.x1 / 2.0f + rasterizer_globals.width / 2);
				sourceRect.bottom= (long)(rasterizer_globals.height - (rasterizer_globals.height * g_sun_glow_bounds.y0 / 2.0f + rasterizer_globals.height / 2));

				rasterizer_submit_render_target(global_d3d_surface_render_primary, global_d3d_surface_render_z, true);

				target= NONE;
				center.k= 1.0f;
				center.l= 1.0f;

				if (SUN_GLOW_ENABLED)
				{
					real_rectangle2d clear_bounds;

					rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
					rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
					rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
					rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
					rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
					rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
					global_d3d_device->SetPixelShader(lens_flare_pixel_shaders[_shader_sun_clear]);

					/* ten pixels more on each side */
					clear_bounds.x0= g_sun_glow_bounds.x0 - 10.0f / rasterizer_globals.width;
					clear_bounds.x1= g_sun_glow_bounds.x1 + 10.0f / rasterizer_globals.width;
					clear_bounds.y0= g_sun_glow_bounds.y0 - 10.0f / rasterizer_globals.height;
					clear_bounds.y1= g_sun_glow_bounds.y1 + 10.0f / rasterizer_globals.height;
					rasterizer_draw_quad(&clear_bounds, center.k, 0);
				}

				if (SUN_GLOW_ENABLED)
				{
					rasterizer_set_texture_direct(0, global_rasterizer_data->glow.index, 0, 0.0f);
					rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
					rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
					rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
					rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
					rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
					rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
					rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
					rasterizer_set_stencil_mode(_rasterizer_stencil_mode_reject_sun);
					global_d3d_device->SetPixelShader(lens_flare_pixel_shaders[_shader_sun_texture]);
					rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
					rasterizer_draw_quad(&g_sun_glow_bounds, center.k, 0xFFFFFF00);
				}

				rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);

				if (SUN_GLOW_ENABLED)
				{
					global_d3d_device->StretchRect(global_d3d_surface_render_primary, &sourceRect, global_d3d_surface_sun_glow_secondary, NULL, D3DTEXF_LINEAR);
					rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
					target= rasterizer_supablur(1.0f, 1.0f, 0.0f, _rasterizer_target_sun_glow_secondary, _rasterizer_target_sun_glow_primary, NONE, NONE, true, false, 1.0f, 1.0f);
				}

				if (SUN_GLOW_ENABLED)
				{
					short num_passes= 16;
					short pass;

					rasterizer_set_target((short)rasterizer_target, 0, false);
					rasterizer_set_target_as_texture(0, (short)target, 0);
					rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
					rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
					rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
					rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
					rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
					rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
					rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
					rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
					rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
					rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
					rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
					rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
					rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
					rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
					global_d3d_device->SetPixelShader(lens_flare_pixel_shaders[_shader_sun_glow]);

					brightness*= PIN(1.0f - global_window_parameters.fog.sky_fog_alpha, 0.0f, 1.0f);

					for (pass= 0; pass < 16; pass++)
					{
						real r= (real)pass / 16.0f;
						real_rectangle2d sun_bounds;
						real_argb_color sun_color;
						real pass_brightness;

						r*= 80.0f;
						r-= 4.0f;
						r/= 640.0f;

						sun_bounds.x0= g_sun_glow_bounds.x0 - r;
						sun_bounds.x1= g_sun_glow_bounds.x1 + r;
						sun_bounds.y1= g_sun_glow_bounds.y0 - r;
						sun_bounds.y0= g_sun_glow_bounds.y1 + r;

						pass_brightness= brightness / (pass + 1);
						sun_color.red= pass_brightness * 0.733333f;
						sun_color.green= pass_brightness * 0.733333f;
						sun_color.blue= pass_brightness * 0.5f;
						sun_color.alpha= 1.0f;
						rasterizer_draw_quad(&sun_bounds, 0.0f, real_argb_color_to_pixel32(&sun_color));
					}
				}
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_sun_glow_draw failed");
	}

	profile_exit(rasterizer_sun_glow_draw_profile);

	return rasterizer_target;
}
