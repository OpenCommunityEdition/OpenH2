/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/profile_render.h"
#include "bink/bink_playback.h"
#include "cache/geometry_cache.h"
#include "camera/director.h"
#include "data_mining/data_mining.h"
#include "debug/menu/debug_menu_main.h"
#include "decorators/decorators.h"
#include "effects/beam_definitions.h"
#include "effects/decals.h"
#include "effects/player_effects.h"
#include "game/game_engine.h"
#include "game/players.h"
#ifndef TAG_BUILD
#include "ime/ime_interface.h"
#endif
#include "interface/interface.h"
#include "interface/terminal.h"
#include "interface/user_interface.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "main/loading.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_time.h"
#include "networking/network_utilities.h"
#include "objects/lights.h"
#include "objects/widgets/liquid.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok_memory.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug_draw.h"
#include "rasterizer/rasterizer_decals.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_screen_effect.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_contrails.h"
#include "render/render_debug.h"
#include "render/render_debug_commands.h"
#include "render/render_debug_structure.h"
#include "render/render_first_person.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_objects.h"
#include "render/render_primitive.h"
#include "render/render_sky.h"
#include "render/render_submit.h"
#include "render/render_texture_camera.h"
#include "render/render_visibility.h"
#include "render/render_visibility_collection.h"
#include "render/render_visible_geometry.h"
#include "render/render_water.h"
#include "render/render_weather.h"
#include "render/shader_extern_info.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "shaders/shader_postprocess_definitions.h"
#include "shell/shell.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "text/draw_string.h"
#include "text/font_cache.h"
#include "units/units.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "..\\render\\render.cpp"

/* ---------- macros */

/* ---------- prototypes */

#ifndef TAG_BUILD
/* ime/ime_interface.cpp and the ImeUi.cpp of the DirectX SDK */
void ImeUi_RenderUI(bool draw_composition_attributes, bool draw_other_ui);

/* VSPerf.h of Visual Studio's profiler */
enum
{
	PROFILE_GLOBALLEVEL = 1,
	PROFILE_CURRENTID = 0xFFFFFFFF
};

extern "C" __declspec(dllimport) int __stdcall StartProfile(int level, unsigned int id);
extern "C" __declspec(dllimport) int __stdcall StopProfile(int level, unsigned int id);
extern "C" __declspec(dllimport) int __stdcall CommentMarkProfileA(long marker, char const *comment);
#endif


static void render_view(long player_window_index, render_camera const *render_camera, ::render_camera const *rasterizer_camera, bool is_texture_camera, long cluster_index, long leaf_index, bool lost_camera, real_rectangle2d const *frustum_bounds, long rasterizer_target, long user_index, e_controller_index controller_index, bool visible_sky_model, long visible_sky_index, s_render_fog const *fog, bool has_mirror, long mirror_index, c_rasterizer_autoexposure_settings *autoexposure_settings, bool vision_mode, render_screen_flash *screen_flash);
static void render_prepare_for_window(void);
static void render_view_visibility_compute(long user_index);
static void render_submit_lens_flares(bool draw_lens_flares);
static void render_submit_lens_flare_occlusion_tests(bool draw_lens_flares);
static void render_decals(long layer);
static void render_frame_begin(long player_window_count);
static void render_nonplayer_window(render_window *window);
static void render_fullscreen_text(char const *text, real_rgb_color const *text_color, real_rgb_color const *shadow_color);

/* ---------- globals */

real g_shader_and_mipmap_lod_scale = 0.85f;

/* What render_set_quality chooses. All names but the first are made up, after the code that uses them; what the ones marked with a question mark do is unknown: nothing in these programs reads them. */
unsigned long g_render_quality_unknown0 = 4; /* ? */
unsigned long g_shadow_buffer_resolution = 256;
unsigned long g_render_quality_unknown1 = 1; /* ? */
unsigned long g_dynamic_environment_map_resolution = 128;
unsigned long g_autoexposure_width = 64;
unsigned long g_autoexposure_height = 48;
unsigned long g_autoexposure_gamma_lut_width = 64;
unsigned long g_autoexposure_gamma_lut_height = 64;
real g_sun_glow_scale = 0.2f;
unsigned long g_render_quality_unknown2 = 128; /* ? */
unsigned long g_render_quality_unknown3 = 4; /* ? */
unsigned long g_motion_sensor_resolution = 128;
unsigned long g_active_camo_divisor = 2;
unsigned long g_particle_distortion_divisor = 2;
unsigned long g_convolution_target_height = 360;
unsigned long g_bloom_target_height = 180;

bool render_environment_enabled = true;
bool render_objects_enabled = true;
bool render_instanced_geometry_enabled = true;
bool render_sky_enabled = true;
bool render_fog_enabled = true;
bool render_patchy_fog_enabled = true;
bool render_lens_flares_enabled = true;
bool render_decals_enabled = true;
bool render_colonies_enabled = true;
bool render_contrails_enabled = true;
bool render_particles_enabled = true;
bool render_particle_systems_enabled = true;
bool render_weather_particle_systems_enabled = true;

render_parameters render = { 0 };
s_render_globals render_globals = { 0 };
bool render_old_dof = false;
bool render_disable_screen_effects_not_first_person = false;
bool shader_submit_record_globals_active = false;
bool shader_submit_record_globals_active_verbose = false;
long global_profile_lights_total = 0;
long global_profile_lights_active = 0;
long global_profile_objects_lit = 0;
long global_profile_objects_shadow_casting = 0;
long g_low_quality_bitmaps = 0; /* the name is made up; bitmaps leave out their largest mipmap then */
#ifndef TAG_BUILD
/* a debug key asks Visual Studio's profiler to record the next frame; both names are made up */
byte g_render_profile_next_frame = false;
static long g_render_profile_frames_left = 0;
#endif

/* ---------- code */

void render_initialize(void)
{
	render_globals.frame_index = 0;
	render_globals.view_index = 0;
	render_globals.scene_index = 0;
	render_globals.render_time = 0.0f;
	csmemset(render_globals.camera_cluster_indices, NONE, sizeof(render_globals.camera_cluster_indices));
	csmemset(render_globals.camera_leaf_indices, NONE, sizeof(render_globals.camera_leaf_indices));

	c_render_primitive_list::initialize_for_game();
	system_debug_memory_internal("after c_render_primitive_list::initialize_for_game()", THIS_FILE, 193);
	render_objects_initialize();
	shader_initialize_for_game();
	c_weather_scripting::allocate_save_game_data();
}

void render_initialize_for_new_map(void)
{
	render_globals.render_time = 0.0f;
	render_globals.cinematic_shadow_count = 0;

	c_render_primitive_list::initialize_for_map();
	render_objects_initialize_for_new_map();
	render_texture_camera_initialize_for_new_map();
	render_sky_initialize_for_new_map();
}

void render_dispose_from_old_map(void)
{
	c_render_primitive_list::dispose_from_map();
	render_objects_dispose_from_old_map();
}

void render_dispose(void)
{
	c_render_primitive_list::dispose_from_game();
	render_objects_dispose();
}

double render_time_get(void)
{
	return render_globals.render_time;
}

void render_time_set(double render_time)
{
	match_assert(THIS_FILE, 246, render_time>=0.0f);

	render_globals.render_time = render_time;
}

void render_time_advance(real seconds_elapsed)
{
	render_globals.render_time += seconds_elapsed;
}

void render_frame(long frame_type, long window_count, long player_window_count, long player_window_arrangement, render_window const *windows)
{
	static profile_section profile_section_render_frame = { "render_frame", NONE, true };
	long window_index;

	profile_enter(profile_section_render_frame);

	/* the renderer needs the memory of the physics update */
	bool havok_was_initialized = is_havok_update_memory_initialized();

	if (havok_was_initialized)
	{
		havok_memory_update_dispose();
	}

	render_globals.frame_type = frame_type;
	render_globals.frame_index++;
	render_globals.player_window_count = player_window_count;
	render_globals.player_window_arrangement = player_window_arrangement;

	render_frame_begin(player_window_count);
	rasterizer_submit_render_target(global_d3d_surface_render_primary, (void const *)NONE, true);

	rasterizer_frame_begin_parameters parameters;
	csmemset(&parameters, 0, sizeof(parameters));
	parameters.frame_type = frame_type;
	parameters.time = render_time_get();
	rasterizer_frame_begin(&parameters);

#ifndef TAG_BUILD
	user_interface_render_begin();

#endif
	for (window_index = 0; window_index < window_count; window_index++)
	{
		render_window *window = (render_window *)&windows[window_index];

		if (window->window_type == _render_window_type_player)
		{
			if (!render_texture_camera_window(window) || !g_render_texture_camera_view)
			{
				rasterizer_occlusion_player_window_begin(window->player_window_index);
				render_player_window(window, false);
				rasterizer_occlusion_player_window_end();
				rasterizer_globals.camera_forward = render.camera.forward;
			}
		}
		else
		{
			render_nonplayer_window(window);
		}
	}

#ifndef TAG_BUILD
	user_interface_render_end();
#endif
	rasterizer_postprocess_frame();
#ifndef TAG_BUILD
	if (c_ime_interface::exists())
	{
		ImeUi_RenderUI(true, true);
	}
#endif
	rasterizer_frame_end();

	if (havok_was_initialized)
	{
		havok_memory_update_initialize();
	}

	render_globals.frame_type = _render_frame_none;

	profile_exit(profile_section_render_frame);
}

void render_frame_present(bitmap_data *screenshot_bitmap)
{
	rasterizer_present(screenshot_bitmap, false);
#ifndef TAG_BUILD
	CommentMarkProfileA(0, "frame_end");
	if (g_render_profile_frames_left != 0 && --g_render_profile_frames_left == 0)
	{
		StopProfile(PROFILE_GLOBALLEVEL, PROFILE_CURRENTID);
	}
	if (g_render_profile_next_frame)
	{
		StartProfile(PROFILE_GLOBALLEVEL, PROFILE_CURRENTID);
		g_render_profile_frames_left = 1;
		g_render_profile_next_frame = false;
	}
#endif
}

void render_frame_present_depth_buffer(bitmap_data *depth_bitmap)
{
	rasterizer_present(depth_bitmap, true);
}

bool render_structure_find_camera(render_camera const *camera, long *out_cluster_index, long *out_leaf_index)
{
	structure_bsp const *structure = global_structure_bsp_get();
	bool result = false;

	match_assert(THIS_FILE, 402, out_cluster_index);
	match_assert(THIS_FILE, 403, out_leaf_index);

	long leaf_index = bsp3d_test_point(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 406, structure)->collision_bsp, 0, collision_bsp)->bsp3d, 0, &camera->position);

	if (leaf_index != NONE)
	{
		*out_leaf_index = leaf_index;
		*out_cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 411, structure)->leaves, leaf_index, structure_leaf)->cluster_index;
		result = true;
	}
	else if (*out_leaf_index < 0 || *out_leaf_index >= structure->leaves.count ||
		*out_cluster_index < 0 || *out_cluster_index >= structure->clusters.count)
	{
		*out_leaf_index = NONE;
		*out_cluster_index = NONE;
	}

	return result;
}

void render_player_window(render_window *window, bool is_texture_camera)
{
	real_rectangle2d frustum_bounds;
	long cluster_index;
	long leaf_index;
	bool lost_camera;
	bool visible_sky_model;
	long visible_sky_index;
	s_render_fog fog;
	bool has_mirror = false;
	e_controller_index controller_index = k_no_controller;
	bool vision_mode_enabled = false;
	render_screen_flash screen_flash;

	screen_flash.color = *global_real_argb_black;
	screen_flash.intensity = 0.0f;
	screen_flash.type = _render_screen_flash_type_none;

	match_assert(THIS_FILE, 459, (render_globals.player_window_count >= 0) && (render_globals.player_window_count <= MAXIMUM_PLAYER_WINDOWS));
	match_assert(THIS_FILE, 460, (window->player_window_index >= 0) && (window->player_window_index < render_globals.player_window_count));

	render_globals.player_window_index = window->player_window_index;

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

	{
		real_rgb_color clear_color = global_real_argb_white->rgb;
		bool clear_color_active = false;
		visible_sky_model = structure_get_sky(cluster_index, &visible_sky_index, &clear_color, &clear_color_active);

		scenario_get_fog(cluster_index, &window->render_camera.position, &window->render_camera.forward, visible_sky_model, render_fog_enabled, &fog);
		if (clear_color_active)
		{
			fog.clear_color = clear_color;
		}
	}

	if (fog.view_max_distance_valid && fog.view_max_distance < window->render_camera.z_far && fog.view_max_distance > window->render_camera.z_near)
	{
		window->render_camera.z_far = fog.view_max_distance;
	}

	render_camera_build_viewport_frustum_bounds(&window->render_camera, &frustum_bounds);

	match_assert(THIS_FILE, 518, !memcmp(&window->render_camera.viewport_bounds, &window->rasterizer_camera.viewport_bounds, sizeof(rectangle2d)));
	match_assert(THIS_FILE, 519, !memcmp(&window->render_camera.window_bounds, &window->rasterizer_camera.window_bounds, sizeof(rectangle2d)));

	if (window->user_index != NONE)
	{
		long player_index = player_index_from_user_index(window->user_index);
		player_datum *player = player_get(player_index);

		controller_index = player->controller_index;

		bool draw_screen_flash = render_disable_screen_effects_not_first_person ? director_get_perspective(window->user_index) != _director_perspective_first_person : true;

		if (draw_screen_flash)
		{
			player_effect_get_screen_flash(window->user_index, &screen_flash);
		}
	}

	if (vision_mode_enabled)
	{
		scenario_get_fog_vision_mode_hack(rasterizer_debug_options.vision_distance, &fog);
	}

	if (window->render_camera.vertical_field_of_view > _real_epsilon)
	{
		render_view(
			window->player_window_index,
			&window->render_camera,
			&window->rasterizer_camera,
			is_texture_camera,
			cluster_index,
			leaf_index,
			lost_camera,
			&frustum_bounds,
			_rasterizer_target_render_primary,
			window->user_index,
			controller_index,
			visible_sky_model,
			visible_sky_index,
			&fog,
			has_mirror,
			NONE,
			&window->autoexposure_settings,
			vision_mode_enabled,
			&screen_flash);
	}
	else
	{
		error(_error_silent, "Tried to render a view with a field of view of %f", window->render_camera.vertical_field_of_view);
	}
}

static void render_view(
	long player_window_index,
	render_camera const *render_camera,
	::render_camera const *rasterizer_camera,
	bool is_texture_camera,
	long cluster_index,
	long leaf_index,
	bool lost_camera,
	real_rectangle2d const *frustum_bounds,
	long rasterizer_target,
	long user_index,
	e_controller_index controller_index,
	bool visible_sky_model,
	long visible_sky_index,
	s_render_fog const *fog,
	bool has_mirror,
	long mirror_index,
	c_rasterizer_autoexposure_settings *autoexposure_settings,
	bool vision_mode,
	render_screen_flash *screen_flash)
{
	bool success = true;

	match_assert(THIS_FILE, 737, render_camera);

	if (!rasterizer_camera)
	{
		rasterizer_camera = render_camera;
	}

	render_globals.view_index++;

	match_assert(THIS_FILE, 747, fog);

	render.player_window_index = player_window_index;
	render.camera_cluster_index = cluster_index;
	render.leaf_index = leaf_index;
	render.lost_camera = lost_camera;
	render.user_index = user_index;
	render.controller_index = controller_index;
	render.visible_sky_model = visible_sky_model;
	render.visible_sky_index = visible_sky_index;
	render.fog = *fog;
	render.is_ui_view = false;
	render.camera = *render_camera;
	render_camera_build_projection(&render.camera, frustum_bounds, &render.projection);

	render_prepare_for_window();

	rasterizer_window_begin_parameters parameters;
	csmemset(&parameters, 0, sizeof(parameters));
	parameters.camera = *rasterizer_camera;
	if (parameters.camera.enlarge_view)
	{
		real_rectangle2d fake_frustum_bounds;

		render_camera_build_viewport_frustum_bounds(&parameters.camera, &fake_frustum_bounds);
		render_camera_build_projection(&parameters.camera, &fake_frustum_bounds, &parameters.projection);
	}
	else
	{
		render_camera_build_projection(&parameters.camera, frustum_bounds, &parameters.projection);
	}
	parameters.rasterizer_target = (short)rasterizer_target;
	parameters.has_mirror = has_mirror;
	parameters.is_texture_camera = is_texture_camera;
	parameters.window_index = (short)player_window_index;
	parameters.mirror_index = (short)mirror_index;
	parameters.clear_mode = _rasterizer_window_clear_fog_color;
	parameters.clear_color = fog->clear_color;
	parameters.fog = render.fog;
	parameters.fog_valid = true;
	parameters.screen_flash = *screen_flash;
	parameters.autoexposure_settings = autoexposure_settings;
	parameters.vision_mode = vision_mode;

	success = rasterizer_window_begin(&parameters);
	rasterizer_xbox_setup_window_level_of_detail_constants();

	if (!success)
	{
	}
#ifndef TAG_BUILD
	else if (bink_playback_in_progress())
	{
		bink_playback_render();
	}
#endif
	else
	{
		geometry_cache_clear_structure_block_pending_count();
		c_beam_definition::begin_window();
		c_first_person_model_renderer::begin_scene();

		render_view_visibility_compute(user_index);
		rasterizer_render_scene(is_texture_camera);

		bool success = true;
		IDirect3DSurface9 *pPassTarget = NULL;

		if (rasterizer_back_buffer_copy_enabled())
		{
			pPassTarget = global_d3d_surface_screenshot;
			pPassTarget->AddRef();
		}
		else
		{
			RASTERIZER_DX9_CALL(global_d3d_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pPassTarget));
		}
		rasterizer_submit_render_target(pPassTarget, (void const *)NONE, true);
		if (pPassTarget)
		{
			pPassTarget->Release();
			pPassTarget = NULL;
		}

		rasterizer_profile_begin(_rasterizer_profile_interface);
		rasterizer_profile_insert_section_begin("interface", NULL);
		rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
		rasterizer_set_stipple_mode(_rasterizer_stipple_mode_disabled);
#ifndef TAG_BUILD
		interface_draw_screen();
#endif
		rasterizer_screen_flash();

		if (rasterizer_back_buffer_copy_enabled())
		{
			pPassTarget = global_d3d_surface_screenshot;
			pPassTarget->AddRef();
		}
		else
		{
			RASTERIZER_DX9_CALL(global_d3d_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pPassTarget));
		}
		rasterizer_submit_render_target(pPassTarget, (void const *)NONE, true);
		if (pPassTarget)
		{
			pPassTarget->Release();
			pPassTarget = NULL;
		}

#ifndef TAG_BUILD
		user_interface_render(controller_index, k_no_window, &rasterizer_camera->viewport_bounds);
#endif
		rasterizer_interface_draw();
		rasterizer_profile_insert_section_end();
		rasterizer_profile_end(_rasterizer_profile_interface);

		rasterizer_profile_begin(_rasterizer_profile_debug);
		rasterizer_profile_insert_section_begin("debug", NULL);
		render_debug_begin(true);
		render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_error_report);
		render_debug_structure_draw();
		render_debug_clients();
		render_debug_end(true);
		rasterizer_profile_insert_section_end();
		rasterizer_profile_end(_rasterizer_profile_debug);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	}

	rasterizer_window_end();
}

static void render_prepare_for_window(void)
{
	render_objects_prepare_for_window();
	render_sky_prepare_for_window();
	lights_prepare_for_window();
}

static void render_view_visibility_compute(long user_index)
{
	rasterizer_profile_insert_section_begin("scene visibility", global_real_argb_green);

	c_decorator_placement_definition const &decorators = c_decorator_placement_definition::get();
	long datum_index = user_index != NONE ? player_index_from_user_index(user_index) : NONE;

	if (datum_index != NONE && director_get_perspective(user_index) == _director_perspective_first_person)
	{
		datum_index = player_get(datum_index)->unit_index;
	}
	else
	{
		datum_index = NONE;
	}

	render_visibility_camera_collection_compute(&render.camera, render.camera_cluster_index, &render.projection, datum_index);
	render_visibility_add_current_visible_clusters_to_frame_visible_clusters();

	if (render.split_screen_lod.draw_decorators)
	{
		decorators.process_visibility(&render.camera);
	}

	rasterizer_profile_insert_section_end();
}

/* Only the game calls this one; its name is a guess. In 2004 its first part was in render_scene. */
void render_first_person(long scene_type, bool draw_transparent_geometry, bool draw_lens_flares, bool draw_bloom, long render_pass, long depth_range, real depth)
{
	static real first_person_z_far = 1.0f;
	static real first_person_z_near = 0.015625f;

	global_rasterizer_state.first_person = true;

	if (render.user_index != NONE && director_get_perspective(render.user_index) == _director_perspective_first_person)
	{
		long unit_index = player_get_unit_index_from_user_index(render.user_index);

		if (unit_index != NONE)
		{
			long weapon_index = unit_get_current_primary_weapon(unit_index);

			if (weapon_index != NONE)
			{
				weapon_datum *weapon = weapon_get(weapon_index);

				if (weapon->definition_index != NONE)
				{
					weapon_definition *definition = weapon_definition_get(weapon->definition_index);

					if (definition->weapon.first_person_scope_size.i != 0.0f && definition->weapon.first_person_scope_size.j != 0.0f)
					{
						rasterizer_fullscreen_quad_copy_center_to_sun_glow(&definition->weapon.first_person_scope_size);
					}
				}
			}
		}
	}

	real_rectangle2d frustum_bounds;

	rasterizer_set_target(_rasterizer_target_render_primary, 0, true);
	rasterizer_clear(FLAG(_rasterizer_clear_stencil_bit), 0, 1.0f, 0);
	rasterizer_sun_glows_occlude(_rasterizer_target_render_primary);
	rasterizer_clear(FLAG(_rasterizer_clear_z_bit), 0, 1.0f, 0);

	real z_near = rasterizer_globals.clip_planes.z_near;
	real z_far = rasterizer_globals.clip_planes.z_far;

	rasterizer_globals.clip_planes.z_near = global_window_parameters.camera.z_near = render.camera.z_near = first_person_z_near;
	rasterizer_globals.clip_planes.z_far = global_window_parameters.camera.z_far = render.camera.z_far = first_person_z_far;
	render_camera_build_viewport_frustum_bounds(&render.camera, &frustum_bounds);
	render_camera_build_projection(&render.camera, &frustum_bounds, &render.projection);
	rasterizer_setup_windows_vertex_shader_constants(false, render.camera, render.projection, NONE);
	global_window_parameters.projection = render.projection;

	c_first_person_model_renderer::render_visible_sections(render_pass, false);
	c_first_person_model_renderer::render_lit_sections(render_pass);
	c_first_person_model_renderer::render_visible_sections(render_pass, true);

	global_rasterizer_state.first_person = false;
	g_rasterizer_stencil_in_use = false;
	rasterizer_set_stencil_mode(9);
	rasterizer_set_target(_rasterizer_target_render_primary, 0, true);
	rasterizer_clear(FLAG(_rasterizer_clear_target_alpha_bit), 0, 1.0f, 0);
	rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);

	if (draw_bloom && depth_range != _render_scene_depth_range_near)
	{
		render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_selfibloomination);
	}

	rasterizer_globals.clip_planes.z_near = render.camera.z_near = z_near;
	rasterizer_globals.clip_planes.z_far = render.camera.z_far = z_far;
	render_camera_build_viewport_frustum_bounds(&render.camera, &frustum_bounds);
	render_camera_build_projection(&render.camera, &frustum_bounds, &render.projection);
	rasterizer_setup_windows_vertex_shader_constants(false, render.camera, render.projection, NONE);
	global_window_parameters.projection = render.projection;
}

void render_scene(long scene_type, bool draw_transparent_geometry, bool draw_lens_flares, bool draw_bloom, long render_pass, long depth_range, real depth)
{
	static profile_section profile_section_render_scene = { "render_scene", NONE, true };

	profile_enter(profile_section_render_scene);

	render_globals.scene_index++;

	{
		rasterizer_scene_begin_parameters parameters;
		csmemset(&parameters, 0, sizeof(parameters));
		parameters.scene_index = render_globals.scene_index;
		parameters.depth_range = depth_range;
		parameters.depth = depth;
		rasterizer_scene_begin(&parameters);
	}

	if (!game_engine_suppress_render_scene())
	{
		if (global_window_parameters.fog.draw_sky && depth_range != _render_scene_depth_range_near && scene_type != _render_scene_type_ui)
		{
			rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
			render_sky();
		}

		render_submit_create_visible_render_primitives(render_pass);

		real FogCalcInAlphaTrue[4] = { 1.0f, 0.0f, global_window_parameters.camera.z_far - global_window_parameters.camera.z_near, 1.0f };
		rasterizer_submit_pixel_shader_constants(16, FogCalcInAlphaTrue, 1, true);

		/* the macro is a block itself. Without braces here the static variables keep the numbers that their names have in the maps, which come from our objects and prove nothing. */
		if (scene_type == _render_scene_type_debug_view)
			render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_debug_view)
		else
		{
			if (scene_type == _render_scene_type_normal || scene_type == _render_scene_type_ui)
			{
				if (rasterizer_globals.unknownE1)
				{
					g_rasterizer_z_target_mode = 2;
				}

				render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_lightmap_indirect);
				render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_sh_prt);
				g_rasterizer_z_target_mode = 0;
				render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_environment_map);
				render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_decal);
				render_decals(_decal_layer_lit_alpha_blend_prelight);
				render_lightmap_shadows(depth_range);
				render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_selfillumination);
				render_lights_new();
				render_decals(_decal_layer_lit_alpha_blend);
				render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_overlay);
				render_decals(_decal_layer_double_multiply);
				render_decals(_decal_layer_multiply);
				render_decals(_decal_layer_max);
				render_decals(_decal_layer_add);
				render_decals(_decal_layer_error);
			}
			else
			{
				render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_lightmap_indirect);
				render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_sh_prt);
				render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_overlay);
			}

			if (scene_type != _render_scene_type_ui)
			{
				if (render_fog_enabled && depth_range != _render_scene_depth_range_near)
				{
					render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_fog);

					if (!rasterizer_globals.unknownE1)
					{
						real FogCalcInAlphaTrue[4] = { 1.0f, 0.0f, global_window_parameters.camera.z_far - global_window_parameters.camera.z_near, 1.0f };

						rasterizer_set_target(_rasterizer_target_z, 0, true);
						global_d3d_device->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0xFFFFFFFF, 1.0f, 0);
						g_rasterizer_z_target_mode = 1;
						rasterizer_submit_pixel_shader_constants(16, FogCalcInAlphaTrue, 1, true);
						render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_lightmap_indirect);
						render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_sh_prt);
					}
					else
					{
						bool success = true;

						RASTERIZER_DX9_CALL(global_d3d_device->StretchRect(global_d3d_surface_render_z_as_target_z, NULL, global_d3d_surface_z_as_target, NULL, D3DTEXF_LINEAR));
					}
				}

				g_rasterizer_z_target_mode = 0;

				if (render_fog_enabled && depth_range != _render_scene_depth_range_near)
				{
					rasterizer_fog_draw_fullscreen_atmospheric_fog();
				}

				if (rasterizer_debug_options.water)
				{
					c_water_renderer::reset_refraction_state();

					if (!TEST_BIT(render.fog.camera_immersion_flags, _scenario_atmospheric_fog_camera_immersion_disable_water_bit))
					{
						bool alpha_layer_is_empty = c_render_primitive_list::get_primitive_list_by_type(_render_primitive_list_type_visible)->layer_is_empty(_render_layer_water_alpha);

						render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_water_alpha);
						c_water_renderer::render_water(true, alpha_layer_is_empty);
					}
					else
					{
						c_water_renderer::render_water(false, false);
					}
				}

				if (render_fog_enabled && render_patchy_fog_enabled && depth_range != _render_scene_depth_range_near)
				{
					if (render.fog.patchy_fog_sort_behind_transparents)
					{
						rasterizer_fog_draw_fullscreen_patchy_fog(true, true);
					}
					else if (render_section_visibility_get_model_group_count() > 0)
					{
						rasterizer_fog_draw_fullscreen_patchy_fog(true, false);
					}
				}

				if (depth_range != _render_scene_depth_range_near)
				{
					render_submit_lens_flares(draw_lens_flares);

					if (!rasterizer_debug_options.lens_flares_occluded_by_active_camo)
					{
						render_submit_lens_flare_occlusion_tests(draw_lens_flares);
					}
				}
			}

			if (scene_type != _render_scene_type_ui)
			{
				liquid_render_submit_all();
				c_weather_renderer::render_weather();
			}

			render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_transparent);

			if (scene_type != _render_scene_type_ui)
			{
				game_engine_render();
				render_contrails_normal();
			}

			if (draw_transparent_geometry)
			{
				rasterizer_transparent_geometry_draw();
				rasterizer_transparent_geometry_stop();
			}

			if (rasterizer_debug_options.lens_flares_occluded_by_active_camo && depth_range != _render_scene_depth_range_near)
			{
				render_submit_lens_flare_occlusion_tests(draw_lens_flares);
			}

			if (scene_type != _render_scene_type_ui)
			{
				if (render_fog_enabled && render_patchy_fog_enabled && depth_range != _render_scene_depth_range_near)
				{
					if (render.fog.patchy_fog_sort_behind_transparents)
					{
						/* it has been drawn already */
					}
					else if (render_section_visibility_get_model_group_count() > 0)
					{
						rasterizer_fog_draw_fullscreen_patchy_fog(false, true);
					}
					else
					{
						rasterizer_fog_draw_fullscreen_patchy_fog(true, true);
					}
				}
			}

			if (draw_bloom && depth_range != _render_scene_depth_range_near)
			{
				render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_selfibloomination);
			}

			if (depth_range != _render_scene_depth_range_near)
			{
				rasterizer_occlusion_update_visibility_test_results();
			}

			if (draw_lens_flares)
			{
				rasterizer_lens_flares_draw(_rasterizer_target_render_primary);
			}

			rasterizer_submit_renderstate(D3DRS_FILLMODE, D3DFILL_SOLID);
			rasterizer_render_debug();
			render_debug_decal_recent_instances();
			rasterizer_submit_renderstate(D3DRS_FILLMODE, rasterizer_debug_options.wireframe_enabled ? D3DFILL_WIREFRAME : D3DFILL_SOLID);

#ifdef TAG_BUILD
			rasterizer_sun_glows_occlude(_rasterizer_target_render_primary);
#else
			if (scene_type != _render_scene_type_ui)
			{
				c_render_primitive_list::reset_primitive_list(_visibility_collection_type_camera);
				render_first_person(scene_type, draw_transparent_geometry, draw_lens_flares, draw_bloom, render_pass, depth_range, depth);
			}
			else
			{
				rasterizer_sun_glows_occlude(_rasterizer_target_render_primary);
			}

#endif
			rasterizer_submit_renderstate(D3DRS_FILLMODE, D3DFILL_SOLID);

			if (depth_range != _render_scene_depth_range_near)
			{
				if (scene_type != _render_scene_type_ui)
				{
					rasterizer_postprocess_scene(scene_type, draw_lens_flares, draw_bloom);
				}
			}
#ifdef TAG_BUILD
			else
			{
				match_assert(THIS_FILE, 1406, false);
			}
#endif
		}
	}

	rasterizer_scene_end();

	profile_exit(profile_section_render_scene);
}

static void render_submit_lens_flares(bool draw_lens_flares)
{
	if (draw_lens_flares && render_lens_flares_enabled)
	{
		lights_submit_lens_flares();
		render_sky_submit_lens_flares();
	}
}

static void render_submit_lens_flare_occlusion_tests(bool draw_lens_flares)
{
	rasterizer_profile_begin(_rasterizer_profile_occlusion_tests);
	rasterizer_profile_insert_section_begin("occlusion tests", NULL);
	if (draw_lens_flares && render_lens_flares_enabled)
	{
		rasterizer_lens_flares_submit_occlusion_tests();
	}
	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_occlusion_tests);
}

static void render_decals(long layer)
{
	if (render_decals_enabled)
	{
		rasterizer_decals_begin(layer);
		render_visible_clusters_iterate(rasterizer_decals_draw, 0);
		rasterizer_decals_end();
	}
}

void render_effects(bool enable)
{
	render_decals_enabled = render_colonies_enabled = render_contrails_enabled = render_particles_enabled = render_particle_systems_enabled = render_weather_particle_systems_enabled = enable;
}

void render_scene_geometry(long collection_type, long render_layer, long unused)
{
	static profile_section profile_section_render_scene_geometry = { "render_scene_geometry", NONE, true };

	profile_enter(profile_section_render_scene_geometry);

	match_assert(THIS_FILE, 1486, (collection_type>=0) && (collection_type<k_number_collection_types));
	match_assert(THIS_FILE, 1487, (render_layer>=0) && (render_layer<k_number_of_render_layers));

	if (render_layer == _render_layer_debug_view)
	{
	}
	else if (render_layer_begin(render_layer))
	{
		render_layer_draw();
		render_layer_end();
	}

	profile_exit(profile_section_render_scene_geometry);
}

void initialize_default_shader_extern_info(shader_extern_info *info)
{
	info->change_color_count = 0;
	info->context = NONE;
	info->context_interface = NULL;
	info->effect_amount = 0;
	info->active_camo_amount = 0;
	info->skinning_memory_index = NONE;

	info->lighting.ambient_color.n[0] = 0.09f;
	info->lighting.distant_lights[0].color.n[0] = 0.12f;
	info->lighting.distant_lights[1].color.n[0] = 0.09f;
	info->lighting.ambient_color.n[1] = 0.09f;
	info->lighting.distant_lights[0].color.n[1] = 0.12f;
	info->lighting.distant_lights[1].color.n[1] = 0.09f;
	info->lighting.ambient_color.n[2] = 0.09f;
	info->lighting.distant_lights[0].color.n[2] = 0.12f;
	info->lighting.distant_lights[1].color.n[2] = 0.09f;

	info->lighting.radiosity_accuracy = 0.4f;
	info->lighting.shadow_opacity = 0.4f;

	real_euler_angles2d direction;
	direction.pitch = -0.4f * _pi;
	direction.yaw = 0.0f;
	vector3d_from_euler_angles2d(&info->lighting.distant_lights[0].direction, &direction);
	negate_vector3d(&info->lighting.distant_lights[0].direction, &info->lighting.distant_lights[1].direction);
	info->lighting.shadow_vector = info->lighting.distant_lights[0].direction;
	info->lighting.cinematic_light_index = NONE;
}

static void render_frame_begin(long player_window_count)
{
	bool repeating_frame = false;

	repeating_frame = visibility_collection_get_global_camera_collection()->m_valid;
	render_submit_profile_reset();
	render_update_debug_commands();
	rasterizer_memory_reset();
	if (!repeating_frame)
	{
		render_visibility_reset_visible_clusters_for_frame();
	}

	if (rasterizer_globals.unknownE1)
	{
		rasterizer_submit_render_target(global_d3d_surface_render_z_as_target_z, (void const *)NONE, true);
		global_d3d_device->Clear(0, NULL, D3DCLEAR_TARGET, 0xFFFFFFFF, 1.0f, 0);
	}
}

/* The name is a guess: the argument is the level of detail of the settings, 0 is the best one. */
void render_set_quality(long level_of_detail)
{
	g_shader_and_mipmap_lod_scale = 0.85f;
	render.split_screen_lod.light_shadows_enabled = true;
	render.split_screen_lod.splitscreen_lights_only = false;
	render.split_screen_lod.window_scale = 1.0f;
	render.split_screen_lod.maximum_level_of_detail = 4;
	render.split_screen_lod.draw_environment_maps = true;
	render.split_screen_lod.draw_selfibloomination = true;
	render.split_screen_lod.draw_overlays = true;
	render.split_screen_lod.draw_decorators = true;
	render.split_screen_lod.object_screen_pixels_scale = 1.0f;

	switch (level_of_detail)
	{
		default:
		{
			g_low_quality_bitmaps = 0;
			render_fog_enabled = true;
			g_render_quality_unknown0 = 4;
			g_shadow_buffer_resolution = 1024;
			g_render_quality_unknown1 = 1;
			g_dynamic_environment_map_resolution = 128;
			g_autoexposure_width = 64;
			g_autoexposure_height = 48;
			g_autoexposure_gamma_lut_width = 64;
			g_autoexposure_gamma_lut_height = 64;
			g_sun_glow_scale = 0.2f;
			g_render_quality_unknown2 = 128;
			g_render_quality_unknown3 = 4;
			g_motion_sensor_resolution = 128;
			g_active_camo_divisor = 2;
			g_particle_distortion_divisor = 2;
			g_convolution_target_height = 480;
			g_bloom_target_height = 360;
			rasterizer_set_bloom_quality(2);
			break;
		}
		case 1:
		{
			g_low_quality_bitmaps = 0;
			g_render_quality_unknown0 = 4;
			g_shadow_buffer_resolution = 512;
			g_render_quality_unknown1 = 1;
			g_dynamic_environment_map_resolution = 128;
			g_autoexposure_width = 64;
			g_autoexposure_height = 48;
			g_autoexposure_gamma_lut_width = 64;
			g_autoexposure_gamma_lut_height = 64;
			g_sun_glow_scale = 0.2f;
			g_render_quality_unknown2 = 128;
			g_render_quality_unknown3 = 4;
			g_motion_sensor_resolution = 128;
			g_active_camo_divisor = 2;
			g_particle_distortion_divisor = 2;
			g_convolution_target_height = 240;
			g_bloom_target_height = 180;
			rasterizer_set_bloom_quality(1);
			break;
		}
		case 2:
		{
			g_low_quality_bitmaps = 1;
			g_shader_and_mipmap_lod_scale = 0.3f;
			render.split_screen_lod.light_shadows_enabled = false;
			render.split_screen_lod.splitscreen_lights_only = false;
			render.split_screen_lod.window_scale = 0.5f;
			render.split_screen_lod.maximum_level_of_detail = 3;
			render.split_screen_lod.draw_environment_maps = false;
			render.split_screen_lod.draw_overlays = false;
			render.split_screen_lod.draw_decorators = false;
			render.split_screen_lod.object_screen_pixels_scale = 0.8f;
			g_render_quality_unknown0 = 4;
			g_shadow_buffer_resolution = 256;
			g_render_quality_unknown1 = 1;
			g_dynamic_environment_map_resolution = 128;
			g_autoexposure_width = 64;
			g_autoexposure_height = 48;
			g_autoexposure_gamma_lut_width = 64;
			g_autoexposure_gamma_lut_height = 64;
			g_sun_glow_scale = 0.2f;
			g_render_quality_unknown2 = 128;
			g_render_quality_unknown3 = 4;
			g_motion_sensor_resolution = 128;
			g_active_camo_divisor = 2;
			g_particle_distortion_divisor = 2;
			g_convolution_target_height = 240;
			g_bloom_target_height = 180;
			rasterizer_set_bloom_quality(1);
			break;
		}
	}
}

void render_ui_view(short x0, short y0, short x1, short y1, real_vector3d *camera_forward, real_vector3d *camera_up, real_point3d *camera_position, real camera_field_of_view)
{
	location camera_location;
	real_rectangle2d frustum_bounds;
	rasterizer_window_begin_parameters parameters;

	match_assert(THIS_FILE, 1711, camera_field_of_view < _pi - _real_epsilon);
	match_assert(THIS_FILE, 1712, camera_field_of_view > _real_epsilon);

	scenario_location_from_point(&camera_location, camera_position);

	parameters.camera.up = *camera_up;
	parameters.camera.forward = *camera_forward;
	parameters.camera.position = *camera_position;
	parameters.camera.z_near = rasterizer_clip_defaults.z_near;
	parameters.camera.z_far = rasterizer_clip_defaults.z_far;
	parameters.camera.mirrored = false;
	parameters.camera.vertical_field_of_view = camera_field_of_view;
	parameters.camera.field_of_view_scale = 1.0f;
	set_rectangle2d(&parameters.camera.viewport_bounds, x0, y0, x1, y1);
	parameters.camera.window_bounds = parameters.camera.viewport_bounds;
	parameters.camera.enlarge_view = false;
	parameters.camera.jitter_view = false;
	parameters.autoexposure_settings = NULL;
	parameters.window_index = NONE;
	parameters.rasterizer_target = _rasterizer_target_render_primary;
	parameters.has_mirror = false;
	parameters.clear_mode = _rasterizer_window_clear_none;
	csmemset(&parameters.fog, 0, sizeof(parameters.fog));
	parameters.screen_flash.type = _render_screen_flash_type_none;
	parameters.screen_effect.type = 0;
	parameters.vision_mode = false;
	parameters.is_texture_camera = false;
	render_camera_build_viewport_frustum_bounds(&parameters.camera, &frustum_bounds);
	render_camera_build_projection(&parameters.camera, &frustum_bounds, &parameters.projection);

	render.force_highest_level_of_detail = true;
	render_globals.view_index++;
	render.player_window_index = parameters.window_index;
	render.camera_cluster_index = 0;
	render.leaf_index = 0;
	render.lost_camera = false;
	render.user_index = NONE;
	render.controller_index = k_no_controller;
	render.visible_sky_model = false;
	render.visible_sky_index = NONE;
	render.fog = parameters.fog;
	render.is_ui_view = true;
	render.camera = parameters.camera;
	render_camera_build_projection(&render.camera, &frustum_bounds, &render.projection);

	render_prepare_for_window();

	IDirect3DSurface9 *pPassTarget = NULL;

	if (rasterizer_back_buffer_copy_enabled())
	{
		pPassTarget = global_d3d_surface_screenshot;
		pPassTarget->AddRef();
	}
	else
	{
		global_d3d_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pPassTarget);
	}

	rasterizer_window_begin(&parameters);

	RECT uiLocation;
	uiLocation.left = x0;
	uiLocation.right = x1;
	uiLocation.top = y0;
	uiLocation.bottom = y1;

	bool success = true;
	RASTERIZER_DX9_CALL(global_d3d_device->StretchRect(pPassTarget, &uiLocation, global_d3d_surface_render_primary, &uiLocation, D3DTEXF_LINEAR));

	rasterizer_globals.unknownD5 = false;
	rasterizer_set_target(_rasterizer_target_render_primary, 0, true);
	rasterizer_clear(FLAG(_rasterizer_clear_z_bit), 0, 1.0f, 0);
	render_scene(_render_scene_type_ui, true, false, false, _render_pass_all, _render_scene_depth_range_all, 0.0f);
	rasterizer_globals.unknownD5 = true;

	RASTERIZER_DX9_CALL(global_d3d_device->StretchRect(global_d3d_surface_render_primary, &uiLocation, pPassTarget, &uiLocation, D3DTEXF_LINEAR));

	rasterizer_window_end();

	render.is_ui_view = false;
	pPassTarget->Release();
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
	rasterizer_parameters.rasterizer_target = _rasterizer_target_render_primary;
	if (window->window_type == _render_window_type_console)
	{
		rasterizer_parameters.clear_mode = _rasterizer_window_clear_none;
	}
	else
	{
		rasterizer_parameters.clear_mode = _rasterizer_window_clear_color;
		rasterizer_parameters.clear_color = *global_real_rgb_black;
	}
	rasterizer_parameters.window_index = NONE;
	rasterizer_window_begin(&rasterizer_parameters);

	switch (window->window_type)
	{
		case _render_window_type_console:
		{
			static profile_section profile_section_render_debug = { "render_debug", NONE, true };

			rasterizer_submit_renderstate(D3DRS_FILLMODE, D3DFILL_SOLID);
#ifndef TAG_BUILD
			interface_draw_fullscreen_overlays();
#endif

			profile_attribute_enter_private(_profile_system_frame, _profile_frame_subsystem_render_debug);
			profile_enter(profile_section_render_debug);

			render_debug_begin(false);
			terminal_draw();
			status_line_draw();
			main_time_frame_rate_display();
			profile_render();
			rasterizer_profile_artist_mode_display();
			render_submit_profile_render();
			render_debug_debug_menu();
			font_cache_debug_render();
			data_mine_render_mission_segment();
#ifndef TAG_BUILD
			bandwidth_profiler_render();
#endif
			render_debug_end(false);

			profile_exit(profile_section_render_debug);
			profile_attribute_exit_private(_profile_system_frame, _profile_frame_subsystem_render_debug);
			break;
		}
		default:
			match_unreachable(THIS_FILE, 1891);
	}

	rasterizer_window_end();
}

void render_fullscreen_text_proc(s_render_fullscreen_text_context *context)
{
	render_fullscreen_text(context->text, context->text_color, context->shadow_color);
}

static void render_fullscreen_text(char const *text, real_rgb_color const *text_color, real_rgb_color const *shadow_color)
{
	short height_adjust = -4;
	short line_feed = -1;
	real_argb_color text_argb_color;
	real_argb_color shadow_argb_color_storage;
	real_argb_color const *shadow_reference = NULL;
	point2d cursor;
	rectangle2d bounds;

	cursor.x = 0;
	cursor.y = 0;

	text_argb_color.rgb = !text_color ? *global_real_rgb_white : *text_color;
	text_argb_color.alpha = 1.0f;
	if (shadow_color)
	{
		shadow_argb_color_storage.rgb = *shadow_color;
		shadow_argb_color_storage.alpha = 1.0f;
		shadow_reference = &shadow_argb_color_storage;
	}

	draw_string_set_draw_mode(_terminal_font, _text_style_plain, _text_justification_left, 0, &text_argb_color, shadow_reference);
	draw_string_set_tab_stops(NULL, 0);
	rasterizer_get_frame_bounds(&bounds);

	rasterizer_draw_string(&bounds, NULL, &cursor, height_adjust, shell_get_version());
	bounds.y0 = cursor.y + line_feed;

	if (text)
	{
#ifdef TAG_BUILD
		rasterizer_draw_utf8_string(&bounds, NULL, &cursor, height_adjust, text, NULL);
#else
		rasterizer_draw_string(&bounds, NULL, &cursor, height_adjust, text);
#endif
		bounds.y0 = cursor.y + line_feed;
	}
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
	rasterizer_parameters.rasterizer_target = _rasterizer_target_render_primary;
	rasterizer_parameters.clear_mode = _rasterizer_window_clear_color;
	rasterizer_parameters.clear_color = *global_real_rgb_black;
	rasterizer_window_begin(&rasterizer_parameters);

#ifndef TAG_BUILD
	if (bink_playback_in_progress())
	{
		bink_playback_render();
	}

	user_interface_render_begin();
	user_interface_render(k_no_controller, _console_window, &window->rasterizer_camera.viewport_bounds);
	user_interface_render_end();
#endif
	rasterizer_interface_draw();

	real progress;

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
	main_time_frame_rate_display();

	if (main_blocking_load_in_progress(&progress))
	{
		rasterizer_progress_bar_display(progress);
	}

	rasterizer_window_end();
	rasterizer_frame_end();

	render_globals.frame_type = _render_frame_none;
}

void render_blank_frame(void (*render_proc)(void *context), void *context, real_rgb_color const *background_color)
{
	rasterizer_frame_begin_parameters frame_parameters;
	rasterizer_window_begin_parameters window_parameters;

	render_globals.frame_index++;

	csmemset(&frame_parameters, 0, sizeof(frame_parameters));
	frame_parameters.frame_type = _render_frame_blank;
	rasterizer_frame_begin(&frame_parameters);

	csmemset(&window_parameters, 0, sizeof(window_parameters));
	window_parameters.rasterizer_target = _rasterizer_target_render_primary;
	window_parameters.clear_mode = _rasterizer_window_clear_color;
	window_parameters.clear_color = !background_color ? *global_real_rgb_black : *background_color;
	render_camera_build(&window_parameters.camera, NULL, NULL, NULL);
	render_view_compute_fullscreen_bounds(&window_parameters.camera.viewport_bounds, &window_parameters.camera.window_bounds);
	render_camera_build_projection(&window_parameters.camera, NULL, &window_parameters.projection);
	render.camera = window_parameters.camera;
	rasterizer_window_begin(&window_parameters);

	if (render_proc)
	{
		render_proc(context);
	}

	rasterizer_window_end();
	rasterizer_frame_end();
}
