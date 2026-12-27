/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "bink/bink_playback.h"
#include "editor/editor_stubs.h"
#include "effects/decals.h"
#include "effects/particle_system.h"
#include "effects/particle_systems.h"
#include "effects/player_effects.h"
#include "effects/weather_particle_systems.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "interface/interface.h"
#include "interface/terminal.h"
#include "interface/user_interface.h"
#include "main/console.h"
#include "main/loading.h"
#include "main/main.h"
#include "main/main_game.h"
#include "math/color_math.h"
#include "objects/lights.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_decals.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_primitive.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_draw.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_screen_effect.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_contrails.h"
#include "render/render_debug.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_lod.h"
#include "render/render_objects.h"
#include "render/render_sky.h"
#include "render/render_sprite.h"
#include "render/render_structure.h"
#include "render/render_submit.h"
#include "render/render_visibility.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "shell/shell.h"
#include "structures/structure_detail_objects.h"
#include "structures/structures.h"
#include "text/draw_string.h"

#include "cseries/cseries_platform.h"
#ifdef _XBOX
#include <d3d8perf.h>
#endif // _XBOX

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render.cpp"

/* ---------- macros */

#define render_decals_profile(decal_layer) render_decals(decal_layer)

/* ---------- prototypes */

static void render_player_window(render_window *window);
static void render_adjust_atmospheric_z(long visible_sky_index, render_fog *fog, real *z_near, real *z_far);
static void render_view(long player_window_index, render_camera const *render_camera, ::render_camera const *rasterizer_camera, long cluster_index, long leaf_index, bool lost_camera, real_rectangle2d const *frustum_bounds, long rasterizer_target, long user_index, char window_index, bool visible_sky_model, long visible_sky_index, render_fog const *fog, real_rgb_color const *ambient_color, bool has_mirror, long mirror_index);
static void render_prepare_for_window(void);
static void render_submit_lens_flares(bool draw_lens_flares);
static void render_decals(long layer);
static void render_nonplayer_window(render_window *window);
static void render_fullscreen_text(char const *text, real_rgb_color const *text_color, real_rgb_color const *shadow_color);

/* ---------- globals */

bool render_environment_enabled = true;
bool render_objects_enabled = true;
bool render_sky_enabled = true;
bool render_fog_enabled = true;
bool render_lens_flares_enabled = true;
bool render_lights_enabled = true;
bool render_decals_enabled = true;
bool render_contrails_enabled = true;
bool render_particles_enabled = true;
bool render_particle_systems_enabled = true;
bool render_weather_particle_systems_enabled = true;

render_parameters render;
struct render_globals render_globals;
bool render_old_rasterizer = false;
long global_profile_lights_total = 0;
long global_profile_lights_active = 0;
long global_profile_objects_lit = 0;
long global_profile_objects_shadow_casting = 0;

/* ---------- public code */

void render_initialize(void)
{
	render_globals.frame_index = 0;
	render_globals.view_index = 0;
	render_globals.scene_index = 0;
	render_globals.time_delta_since_tick_sec = 0.0f;
	csmemset(render_globals.camera_cluster_indices, NONE, sizeof(render_globals.camera_cluster_indices));
	csmemset(render_globals.camera_leaf_indices, NONE, sizeof(render_globals.camera_leaf_indices));
	render_objects_initialize();
	render_lod_initialize();
}

void render_initialize_for_new_map(void)
{
	render_objects_initialize_for_new_map();
}

void render_dispose_from_old_map(void)
{
	render_objects_dispose_from_old_map();
}

void render_dispose(void)
{
	render_objects_dispose();
}

void render_frame(long frame_type, long window_count, long player_window_count, render_window const *windows, real time_delta_since_tick_sec)
{
	rasterizer_frame_begin_parameters parameters;
	long window_index;

	render_globals.frame_type = frame_type;
	render_globals.frame_index++;
	render_globals.time_delta_since_tick_sec = time_delta_since_tick_sec;
	render_globals.player_window_count = player_window_count;

	render_visibility_reset_visible_clusters_for_frame();
	render_submit_profile_reset();
	render_lod_frame_begin(player_window_count);

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.frame_type = frame_type;
	parameters.time = game_time_get() / 30.0f;
	rasterizer_frame_begin(&parameters);

	user_interface_render_begin();

	for (window_index = 0; window_index < window_count; window_index++)
	{
		render_window *window = (render_window *)&windows[window_index];

		if (window->window_type == _render_window_type_player)
		{
			render_player_window(window);
		}
		else
		{
			render_nonplayer_window(window);
		}
	}

	user_interface_render_end();
	rasterizer_postprocess_frame();
	rasterizer_frame_end();
	render_lod_frame_end();

	render_globals.frame_type = _render_frame_none;
}

void render_frame_present(bitmap_data *screenshot_bitmap)
{
	rasterizer_present(screenshot_bitmap);
}

static void render_player_window(render_window *window)
{
	long cluster_index;
	long leaf_index;
	bool lost_camera;
	bool visible_sky_model;
	long visible_sky_index;
	render_fog fog;
	real_rgb_color ambient_color;
	real_rectangle2d frustum_bounds;
	render_mirror render_mirror;
	bool has_mirror;

	match_assert(THIS_FILE, 293, (render_globals.player_window_count >= 0) && (render_globals.player_window_count <= MAXIMUM_PLAYER_WINDOWS));
	match_assert(THIS_FILE, 294, (window->player_window_index >= 0) && (window->player_window_index < render_globals.player_window_count));

	render_lod_player_window_begin(window->player_window_index);

	cluster_index = render_globals.camera_cluster_indices[window->player_window_index];
	leaf_index = render_globals.camera_leaf_indices[window->player_window_index];

	if (render_structure_find_camera(&window->render_camera, &cluster_index, &leaf_index))
	{
		render_globals.camera_cluster_indices[window->player_window_index] = cluster_index;
		render_globals.camera_leaf_indices[window->player_window_index] = leaf_index;
		lost_camera = false;
	}
	else
	{
		lost_camera = true;
	}

	visible_sky_model = structure_get_sky(cluster_index, &visible_sky_index);

	csmemset(&fog, 0, sizeof(fog));
	scenario_get_atmospheric_fog(window->user_index, (short)visible_sky_index, &window->render_camera.position, &fog, &ambient_color);
	structure_get_planar_fog((short)cluster_index, &fog);
	render_adjust_atmospheric_z(visible_sky_index, &fog, &window->render_camera.z_near, &window->render_camera.z_far);

	render_camera_build_viewport_frustum_bounds(&window->render_camera, &frustum_bounds);

	match_assert(THIS_FILE, 335, !memcmp(&window->render_camera.viewport_bounds, &window->rasterizer_camera.viewport_bounds, sizeof(rectangle2d)));
	match_assert(THIS_FILE, 336, !memcmp(&window->render_camera.window_bounds, &window->rasterizer_camera.window_bounds, sizeof(rectangle2d)));

	has_mirror = false;

	if (render_globals.player_window_count == 1)
	{
		render_projection view_projection;

		render_camera_build_projection(&window->render_camera, &frustum_bounds, &view_projection);

		if (render_structure_find_mirror(&window->render_camera, &view_projection, cluster_index, &render_mirror))
		{
			render_camera mirror_camera;

			render_camera_mirror(&window->render_camera, &render_mirror, &mirror_camera);
			render_view(
				NONE,
				&mirror_camera,
				NULL,
				render_mirror.cluster_index,
				render_mirror.leaf_index,
				false,
				&frustum_bounds,
				_rasterizer_window_target_render_secondary,
				NONE,
				CHAR_MAX,
				visible_sky_model,
				visible_sky_index,
				&fog,
				&ambient_color,
				false,
				NONE);
			has_mirror = true;
		}
	}

	if (rasterizer_dynamic_reflect_rendering_enabled())
	{
		long face_index;

		rasterizer_dynamic_reflect_find_camera_position();

		for (face_index = 0; face_index < 6; face_index++)
		{
			render_camera face_camera;

			rasterizer_dynamic_reflect_begin_face(face_index, &face_camera);
			render_view(
				NONE,
				&face_camera,
				NULL,
				cluster_index,
				leaf_index,
				lost_camera,
				NULL,
				_rasterizer_window_target_dynamic_environment_map,
				NONE,
				CHAR_MAX,
				visible_sky_model,
				visible_sky_index,
				&fog,
				&ambient_color,
				has_mirror,
				face_index);
			rasterizer_dynamic_reflect_end_face(face_index);
		}

		rasterizer_dynamic_reflect_clear_camera_position();
	}

	render_view(
		window->player_window_index,
		&window->render_camera,
		&window->rasterizer_camera,
		cluster_index,
		leaf_index,
		lost_camera,
		&frustum_bounds,
		_rasterizer_window_target_render_primary,
		window->user_index,
		window->window_index,
		visible_sky_model,
		visible_sky_index,
		&fog,
		&ambient_color,
		has_mirror,
		NONE);

	render_lod_player_window_end();
}

static void render_adjust_atmospheric_z(long visible_sky_index, render_fog *fog, real *z_near, real *z_far)
{
	static bool warned = false;

	if (fog->atmospheric_maximum_distance != 0.0f && visible_sky_index == NONE)
	{
		fog->planar_maximum_distance = MIN(fog->planar_maximum_distance, fog->atmospheric_maximum_distance);
	}

	if (fog->atmospheric_maximum_density == 1.0f && fog->atmospheric_maximum_distance != 0.0f)
	{
		*z_far = MIN(*z_far, fog->atmospheric_maximum_distance);
	}

	if (fog->planar_mode == _render_fog_planar_mode_immersed && fog->planar_maximum_distance != 0.0f)
	{
		*z_far = MIN(*z_far, fog->planar_maximum_distance);
	}

	if (*z_far <= *z_near)
	{
		if (!warned)
		{
			error(_error_silent, "### ERROR something is wrong with the fog Z values in the sky tag or the fog tag");
			warned = true;
		}

		*z_far = *z_near + 0.01f;
	}
}

static void render_view(long player_window_index, render_camera const *render_camera, ::render_camera const *rasterizer_camera, long cluster_index, long leaf_index, bool lost_camera, real_rectangle2d const *frustum_bounds, long rasterizer_target, long user_index, char window_index, bool visible_sky_model, long visible_sky_index, render_fog const *fog, real_rgb_color const *ambient_color, bool has_mirror, long mirror_index)
{
	rasterizer_window_begin_parameters parameters;
	bool success = true;

	match_assert(THIS_FILE, 478, render_camera);

	if (!rasterizer_camera)
	{
		rasterizer_camera = render_camera;
	}

	render_globals.view_index++;

	match_assert(THIS_FILE, 488, fog);

	render.player_window_index = player_window_index;
	render.camera_cluster_index = cluster_index;
	render.leaf_index = leaf_index;
	render.lost_camera = lost_camera;
	render.user_index = user_index;
	render.window_index = window_index;
	render.visible_sky_model = visible_sky_model;
	render.visible_sky_index = visible_sky_index;
	render.fog = *fog;
	render.ambient_color = *ambient_color;
	render.camera = *render_camera;
	render_camera_build_projection(&render.camera, frustum_bounds, &render.projection);

	render_prepare_for_window();

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.camera = *rasterizer_camera;
	render_camera_build_projection(&parameters.camera, frustum_bounds, &parameters.projection);
	parameters.rasterizer_target = (short)rasterizer_target;
	parameters.has_mirror = has_mirror;
	parameters.player_window_index = (short)player_window_index;
	parameters.mirror_index = (short)mirror_index;
	parameters.clear_mode = _rasterizer_window_clear_accumulate;
	parameters.fog = render.fog;
	parameters.ambient_color = render.ambient_color;
	player_effect_get_screen_flash(user_index, &parameters.screen_flash);

	success = rasterizer_window_begin(&parameters);

	if (!success)
	{
	}
	else if (bink_playback_in_progress())
	{
		bink_playback_render();
	}
	else
	{
		render_lod_view_begin();
		render_visibility_compute(&render.camera, render.camera_cluster_index, &render.projection);
		render_visibility_add_current_visible_clusters_to_frame_visible_clusters();
		rasterizer_render_scene();

		rasterizer_profile_begin(_rasterizer_profile_interface);
		rasterizer_profile_insert_section_begin("interface", NULL);
		interface_draw_screen();
		rasterizer_screen_flash();
		user_interface_render((e_window_index)window_index, &rasterizer_camera->viewport_bounds);
		rasterizer_profile_insert_section_end();
		rasterizer_profile_end(_rasterizer_profile_interface);

		rasterizer_profile_begin(_rasterizer_profile_debug);
		rasterizer_profile_insert_section_begin("debug", NULL);
		render_debug_begin();
		render_scene_geometry_profile(0, _render_layer_error_report);
		render_debug();
		render_debug_end();
		rasterizer_profile_insert_section_end();
		rasterizer_profile_end(_rasterizer_profile_debug);

		render_lod_view_end();
	}

	rasterizer_window_end();
}

static void render_prepare_for_window(void)
{
	build_sprite_prepare_for_window();
	render_objects_prepare_for_window();
	render_sky_prepare_for_window();
	lights_update();
}

void render_scene(long scene_type, bool draw_transparent_geometry, bool draw_lens_flares, bool draw_bloom, long geometry_depth_range, long depth_range, real depth)
{
	rasterizer_scene_begin_parameters parameters;

	render_globals.scene_index++;

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.scene_index = render_globals.scene_index;
	parameters.depth_range = depth_range;
	parameters.depth = depth;
	rasterizer_scene_begin(&parameters);

	render_structure_build_visible_geometry(geometry_depth_range);
	render_objects_submit_visible_objects(geometry_depth_range);
	render_submit_scene(0);

#ifdef _XBOX
	if (depth_range == _render_scene_depth_range_near)
	{
		rasterizer_dof_prepare_fake_far_plane(depth);
	}
#endif // _XBOX

	if (scene_type == _render_scene_type_bumpaccum)
	{
		render_scene_geometry_profile(0, _render_layer_bumpaccum);
	}
	else if (scene_type == _render_scene_type_debug_view)
	{
		render_scene_geometry_profile(0, _render_layer_debug_view);
	}
	else
	{
		if (scene_type == _render_scene_type_untextured)
		{
			render_scene_geometry_profile(0, _render_layer_texaccum);
			render_submit_lens_flares(draw_lens_flares);
		}
		else
		{
			render_scene_geometry_profile(0, _render_layer_bumpaccum);
			render_scene_geometry_profile(0, _render_layer_texaccum);
			render_submit_lens_flares(draw_lens_flares);
			render_decals_profile(_decal_layer_primary);
			render_decals_profile(_decal_layer_secondary);
			render_decals_profile(_decal_layer_alpha_tested);
		}

		if (scene_type == _render_scene_type_normal)
		{
			render_scene_geometry_profile(0, _render_layer_lightmap_indirect);
			render_scene_geometry_profile(0, _render_layer_lightmap_shadow);
			rasterizer_profile_begin(_rasterizer_profile_lightmap);
			render_scene_geometry_profile(0, _render_layer_lightmap_diffuse);
			rasterizer_profile_end(_rasterizer_profile_lightmap);
			render_scene_geometry_profile(0, _render_layer_environment_map);
			render_scene_geometry_profile(0, _render_layer_self_illumination);
			render_lights();
			render_decals_profile(_decal_layer_light);
		}

		render_sky();

		render_scene_geometry_profile(0, _render_layer_fog);
		render_scene_geometry_profile(0, _render_layer_transparent);
		editor_render();
		game_engine_post_rasterize_objects();
		weather_particle_systems_render();
		render_particles();
		particle_systems_render();
		render_contrails_normal();

		if (draw_transparent_geometry)
		{
			rasterizer_transparent_geometry_draw(true);
			render_decals_profile(_decal_layer_water);
			structure_render_detail_objects();
			rasterizer_transparent_geometry_draw(false);
			rasterizer_transparent_geometry_stop();
		}

		rasterizer_postprocess_scene(scene_type, draw_lens_flares, draw_bloom);
	}

	rasterizer_scene_end();
}

static void render_submit_lens_flares(bool draw_lens_flares)
{
	if (draw_lens_flares && render_lens_flares_enabled)
	{
		lights_submit_lens_flares();
		render_sky_submit_lens_flares();
		rasterizer_lens_flares_submit_occlusion_tests();
	}
}

static void render_decals(long layer)
{
	if (render_decals_enabled)
	{
		rasterizer_decals_begin(layer);
		render_visible_clusters_iterate(rasterizer_decals_draw);
		rasterizer_decals_end();
	}
}

void render_effects(bool enable)
{
	render_decals_enabled = render_contrails_enabled = render_particles_enabled = render_particle_systems_enabled = render_weather_particle_systems_enabled = enable;
}

void render_scene_geometry(long scene_type, long render_layer)
{
	static profile_section profile_section_render_scene_geometry = { "render_scene_geometry", NONE, true };

	profile_enter(profile_section_render_scene_geometry);

	match_assert(THIS_FILE, 791, (scene_type>=0) && (scene_type<NUMBER_OF_RENDER_SCENE_TYPES));
	match_assert(THIS_FILE, 792, (render_layer>=0) && (render_layer<k_number_of_render_layers));

	if (render_old_rasterizer || render_layer == _render_layer_debug_view)
	{
		rasterizer_pass_begin(render_layer);

		if (rasterizer_pass_needs_geometry())
		{
			if (render_environment_enabled)
			{
				rasterizer_environment_draw(scene_type);
			}
			if (render_objects_enabled)
			{
				rendered_models_draw(scene_type);
			}
		}

		rasterizer_pass_end();
	}
	else if (render_layer_begin(render_layer))
	{
		render_layer_draw();
		render_layer_end();
	}

	profile_exit(profile_section_render_scene_geometry);
}

static void render_nonplayer_window(render_window *window)
{
	rasterizer_window_begin_parameters rasterizer_parameters;

	render.player_window_index = NONE;
	render.camera = window->render_camera;
	render_camera_build_projection(&render.camera, NULL, &render.projection);

	csmemset(&rasterizer_parameters, 0, sizeof(rasterizer_parameters));
	rasterizer_parameters.camera = window->rasterizer_camera;
	render_camera_build_projection(&rasterizer_parameters.camera, NULL, &rasterizer_parameters.projection);
	rasterizer_parameters.rasterizer_target = _rasterizer_window_target_render_primary;
	if (window->window_type == _render_window_type_console)
	{
		rasterizer_parameters.clear_mode = _rasterizer_window_clear_none;
	}
	else
	{
		rasterizer_parameters.clear_mode = _rasterizer_window_clear_color;
		rasterizer_parameters.clear_color = *global_real_rgb_black;
	}
	rasterizer_parameters.player_window_index = NONE;
	rasterizer_window_begin(&rasterizer_parameters);
	rasterizer_profile_begin(_rasterizer_profile_interface_overlay);

	switch (window->window_type)
	{
		case _render_window_type_console:
			interface_draw_fullscreen_overlays();
			rasterizer_debug_draw();
			break;
		case _render_window_type_game_engine:
			game_engine_nonplayer_post_rasterize();
			break;
		default:
			match_unreachable(THIS_FILE, 886);
	}

	rasterizer_profile_end(_rasterizer_profile_interface_overlay);
	rasterizer_window_end();
}

void render_frame_pregame(render_window const *window)
{
	rasterizer_frame_begin_parameters parameters;
	rasterizer_window_begin_parameters rasterizer_parameters;

	render_globals.frame_type = _render_frame_pregame;
	render_globals.frame_index++;

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.frame_type = render_globals.frame_type;
	rasterizer_frame_begin(&parameters);

	csmemset(&rasterizer_parameters, 0, sizeof(rasterizer_parameters));
	render.camera = window->render_camera;
	render_camera_build_projection(&render.camera, NULL, &render.projection);
	rasterizer_parameters.camera = window->rasterizer_camera;
	render_camera_build_projection(&rasterizer_parameters.camera, NULL, &rasterizer_parameters.projection);
	rasterizer_parameters.rasterizer_target = _rasterizer_window_target_render_primary;
	rasterizer_parameters.clear_mode = _rasterizer_window_clear_color;
	rasterizer_parameters.clear_color = *global_real_rgb_black;
	rasterizer_window_begin(&rasterizer_parameters);

	if (bink_playback_in_progress())
	{
		bink_playback_render();
	}
	else
	{
		real progress;

		user_interface_render_begin();
		user_interface_render(_console_window, &window->rasterizer_camera.viewport_bounds);
		user_interface_render_end();

		if (!main_game_change_in_progress())
		{
			char const *text = NULL;

			if (main_halted_with_errors())
			{
				text = error_get();
			}
			render_fullscreen_text(text, global_real_rgb_white, NULL);
		}

		terminal_draw();
		status_line_draw();

		if (main_blocking_load_in_progress(&progress))
		{
			rasterizer_progress_bar_display(progress);
		}
	}

	rasterizer_window_end();
	rasterizer_frame_end();

	render_globals.frame_type = _render_frame_none;
}

static void render_fullscreen_text(char const *text, real_rgb_color const *text_color, real_rgb_color const *shadow_color)
{
	rectangle2d bounds;
	point2d cursor;
	real_argb_color argb_color;
	real_argb_color shadow_argb_color_storage;
	short height_adjust = -4;
	short line_feed = -1;
	real_argb_color const *shadow_reference = NULL;

	cursor.x = 0;
	cursor.y = 0;

	argb_color.rgb = !text_color ? *global_real_rgb_white : *text_color;
	argb_color.alpha = 1.0f;
	if (shadow_color)
	{
		shadow_argb_color_storage.rgb = *shadow_color;
		shadow_argb_color_storage.alpha = 1.0f;
		shadow_reference = &shadow_argb_color_storage;
	}

	draw_string_set_draw_mode(_terminal_font, _text_style_plain, _text_justification_left, 0, &argb_color, shadow_reference);
	draw_string_set_tab_stops(NULL, 0);
	rasterizer_get_frame_bounds(&bounds);

	rasterizer_draw_string(&bounds, NULL, &cursor, height_adjust, shell_get_version());
	bounds.y0 = cursor.y + line_feed;

	if (text)
	{
		rasterizer_draw_string(&bounds, NULL, &cursor, height_adjust, text);
		bounds.y0 = cursor.y + line_feed;
	}
}

void render_blank_frame(char const *text, real_rgb_color const *background_color, real_rgb_color const *text_color, real_rgb_color const *shadow_color, long first_line, long line_count)
{
	rasterizer_window_begin_parameters window_parameters;

	{
		rasterizer_frame_begin_parameters parameters;

		csmemset(&parameters, 0, sizeof(parameters));
		parameters.frame_type = _render_frame_blank;
		rasterizer_frame_begin(&parameters);
	}

	csmemset(&window_parameters, 0, sizeof(window_parameters));
	window_parameters.rasterizer_target = _rasterizer_window_target_render_primary;
	window_parameters.clear_mode = _rasterizer_window_clear_color;
	window_parameters.clear_color = !background_color ? *global_real_rgb_black : *background_color;
	render_camera_build(&window_parameters.camera, NULL, NULL);
	render_view_compute_fullscreen_bounds(&window_parameters.camera.viewport_bounds, &window_parameters.camera.window_bounds);
	render_camera_build_projection(&window_parameters.camera, NULL, &window_parameters.projection);
	render.camera = window_parameters.camera;
	rasterizer_window_begin(&window_parameters);
	{
		rasterizer_scene_begin_parameters scene_parameters;

		csmemset(&scene_parameters, 0, sizeof(scene_parameters));
		rasterizer_scene_begin(&scene_parameters);
	}
	render_fullscreen_text(text, text_color, shadow_color);
	rasterizer_transparent_geometry_draw(true);
	rasterizer_transparent_geometry_draw(false);
	rasterizer_debug_draw();
	rasterizer_scene_end();
	rasterizer_window_end();
	rasterizer_frame_end();
}
