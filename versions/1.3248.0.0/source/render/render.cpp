#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render.cpp"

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
void render_prepare_for_window(void);
static void render_view_visibility_compute(long user_index);
static void render_submit_lens_flares(bool draw_lens_flares);
void render_submit_lens_flare_occlusion_tests(bool draw_lens_flares);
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
	memset(render_globals.camera_cluster_indices, NONE, sizeof(render_globals.camera_cluster_indices));
	memset(render_globals.camera_leaf_indices, NONE, sizeof(render_globals.camera_leaf_indices));

	c_render_primitive_list::initialize_for_game();
	system_debug_memory_internal("after c_render_primitive_list::initialize_for_game()", THIS_FILE, 180);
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
	match_assert(THIS_FILE, 233, render_time>=0.0f);

	render_globals.render_time = render_time;
}

void render_time_advance(real seconds_elapsed)
{
	render_globals.render_time += seconds_elapsed;
}

bool render_structure_find_camera(render_camera const *camera, long *out_cluster_index, long *out_leaf_index)
{
	structure_bsp const *structure = global_structure_bsp_get();
	bool result = false;

	match_assert(THIS_FILE, 555, out_cluster_index);
	match_assert(THIS_FILE, 556, out_leaf_index);

	long leaf_index = bsp3d_test_point(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 559, structure)->collision_bsp, 0, collision_bsp)->bsp3d, 0, &camera->position);

	if (leaf_index != NONE)
	{
		*out_leaf_index = leaf_index;
		*out_cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 564, structure)->leaves, leaf_index, structure_leaf)->cluster_index;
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

/* Only the game calls this one; its name is a guess. In 2004 its first part was in render_scene. */

void render_submit_lens_flare_occlusion_tests(bool draw_lens_flares)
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

void render_effects(bool enable)
{
	render_decals_enabled = render_colonies_enabled = render_contrails_enabled = render_particles_enabled = render_particle_systems_enabled = render_weather_particle_systems_enabled = enable;
}

/* The name is a guess: the argument is the level of detail of the settings, 0 is the best one. */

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

	memset(&parameters, 0, sizeof(parameters));
	parameters.frame_type = render_globals.frame_type;
	rasterizer_frame_begin(&parameters);

	memset(&rasterizer_parameters, 0, sizeof(rasterizer_parameters));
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

	memset(&frame_parameters, 0, sizeof(frame_parameters));
	frame_parameters.frame_type = _render_frame_blank;
	rasterizer_frame_begin(&frame_parameters);

	memset(&window_parameters, 0, sizeof(window_parameters));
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

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);

void render_scene_geometry(long collection_type, long render_layer, long unused)
{
	profile_enter(L"render_scene_geometry");

	match_assert(THIS_FILE, 1628, (collection_type>=0) && (collection_type<k_number_collection_types));
	match_assert(THIS_FILE, 1629, (render_layer>=0) && (render_layer<k_number_of_render_layers));

	if (render_layer == _render_layer_debug_view)
	{
	}
	else if (render_layer_begin(render_layer))
	{
		render_layer_draw();
		render_layer_end();
	}

	profile_exit();
}

void render_prepare_for_window(void)
{
	render_objects_prepare_for_window();
	render_sky_prepare_for_window();
	lights_prepare_for_window();
}
