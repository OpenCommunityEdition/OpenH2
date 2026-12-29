/* ---------- headers */

#include "cseries/cseries_windows.h"
#include "render/render_layers.h"
#include "render/render_texture_camera.h"
#include "rasterizer/rasterizer_globals.h"
#include "visibility/visibility_collection.h"
#include "tu_memset.inc"
#undef THIS_FILE

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#define READ_VALUES scanf_s
#else
#define READ_VALUES scanf
#endif

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- globals */

bool g_catch_exceptions = true;
bool profile_global_enable;
render_parameters render;
s_render_globals render_globals;
real g_shader_and_mipmap_lod_scale;
bool g_render_texture_camera_view;
static long capture;
static bool active, enabled;
static c_visibility_collection collection;
s_rasterizer_globals rasterizer_globals;
static_assert(sizeof(render_window) == 0x118);
static_assert(sizeof(rasterizer_frame_begin_parameters) == 24);
static_assert(offsetof(rasterizer_frame_begin_parameters, time) == 8);
static_assert(offsetof(render_parameters, split_screen_lod) == 0x27C);

/* ---------- test services */

#ifdef DEBUG
bool is_debugger_present(void) { return false; }
#endif
void display_assert(char const *, char const *, long, bool) { CHECK(false); }
void system_exit(int) { CHECK(false); }
void profile_enter_private(profile_section *) { CHECK(false); }
void profile_exit_private(profile_section *) { CHECK(false); }

static bool is_havok_update_memory_initialized(void) { return active; }
static void havok_memory_update_dispose(void) { printf("dispose "); }
static void havok_memory_update_initialize(void) { printf("initialize "); }
c_visibility_collection *visibility_collection_get_global_camera_collection(void) { return &collection; }
static void render_submit_profile_reset(void) { printf("profile "); }
static void render_update_debug_commands(void) { printf("debug "); }
static void rasterizer_memory_reset(void) { printf("memory "); }
static void render_visibility_reset_visible_clusters_for_frame(void) { printf("clusters "); }
void rasterizer_frame_begin(rasterizer_frame_begin_parameters const *parameters)
{
	CHECK(parameters->frame_type == _render_frame_normal && parameters->time == 1.25);
	printf("begin ");
}

static void user_interface_render_begin(void) { printf("ui "); }
bool render_texture_camera_window(render_window const *window)
{
	printf("camera%ld ", window->player_window_index);
	return window->player_window_index == capture;
}
static void rasterizer_occlusion_player_window_begin(long index) { printf("occlusion%ld ", index); }
void render_player_window(render_window *window, bool is_texture_camera)
{
	CHECK(window->window_type == _render_window_type_player && !is_texture_camera);
	printf("player%ld ", window->player_window_index);
}
static void rasterizer_occlusion_player_window_end(void) { printf("end-occlusion "); }
static void render_nonplayer_window(render_window *window)
{
	CHECK(window->window_type == _render_window_type_console);
	printf("console ");
}
static void user_interface_render_end(void) { printf("end-ui "); }
static void rasterizer_postprocess_frame(void) { printf("postprocess "); }
void rasterizer_frame_end(void) { printf("end "); }
bool render_layer_begin(long layer) { printf("layer%ld ", layer); return enabled; }
void render_layer_draw(void) { printf("draw "); }
void render_layer_end(void) { printf("end "); }

/* ---------- code */

#include "tu_render.inc"

int main(void)
{
	render_globals.render_time = 1.25;
	long count, havok, repeat, view, arrangement;
	while (READ_VALUES("%ld %ld %ld %ld %ld %ld", &count, &havok, &repeat, &capture, &view, &arrangement) == 6)
	{
		CHECK(count >= 1 && count <= MAXIMUM_PLAYER_WINDOWS);
		active = havok != 0;
		collection.m_valid = repeat != 0;
		g_render_texture_camera_view = view != 0;
		render_window windows[MAXIMUM_PLAYER_WINDOWS + 1] = {};
		for (long index = 0; index < count; index++)
		{
			windows[index].window_type = _render_window_type_player;
			windows[index].player_window_index = index;
			windows[index].user_index = index;
		}
		windows[count].window_type = _render_window_type_console;
		windows[count].player_window_index = NONE;
		windows[count].user_index = NONE;
		render_frame(_render_frame_normal, count + 1, count, arrangement, windows);
		CHECK(render_globals.frame_type == _render_frame_none);
		printf("%ld %ld %ld\n", render_globals.frame_index, render_globals.player_window_count,
			render_globals.player_window_arrangement);
		render_compute_split_screen_lod_parameters(count, NULL);
		render_split_screen_lod_parameters const &lod = render.split_screen_lod;
		printf("%ld %d %d %d %d %d %d %.9g %.9g %.9g\n", lod.maximum_level_of_detail,
			lod.light_shadows_enabled, lod.splitscreen_lights_only, lod.draw_environment_maps,
			lod.draw_overlays, lod.draw_selfibloomination, lod.draw_decorators,
			lod.object_screen_pixels_scale, lod.window_scale, g_shader_and_mipmap_lod_scale);
	}
	CHECK(feof(stdin));
	for (long draw = 0; draw <= 1; draw++)
	{
		enabled = draw != 0;
		for (long layer = 0; layer < k_number_of_render_layers; layer++)
		{
			render_scene_geometry(_visibility_collection_type_camera, layer, NONE);
			printf("\n");
		}
	}
	return 0;
}
