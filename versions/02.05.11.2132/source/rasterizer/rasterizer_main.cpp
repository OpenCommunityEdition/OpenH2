/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_primitive.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_main.cpp"

/* ---------- public code */

void rasterizer_initialize_for_new_map(void)
{
	s_game_globals *game_globals= scenario_get_game_globals();

	match_assert(THIS_FILE, 28, game_globals);
	global_rasterizer_data= game_globals->rasterizer_data.count ?
		TAG_BLOCK_GET_ELEMENT(&game_globals->rasterizer_data, 0, s_game_globals_rasterizer_data) : NULL;
	match_assert(THIS_FILE, 30, global_rasterizer_data);

	rasterizer_lens_flares_reset_for_new_map();
	rasterizer_text_cache_flush();
	rasterizer_cinematics_initialize_for_new_map();
	rasterizer_global_bloom_initialize_for_new_map();
	rasterizer_set_near_clip_distance(0.0f);
	c_rasterizer_primitive_list::initialize_for_map();
	global_rasterizer_state.model= NULL;
	global_rasterizer_state.pass_index= _render_layer_none;
}

void rasterizer_initialize_for_new_structure_bsp(void)
{
	rasterizer_flush_palettes_for_new_bsp();
}

void rasterizer_dispose_from_old_structure_bsp(void)
{
}

void rasterizer_dispose_from_old_map(void)
{
	c_rasterizer_primitive_list::dispose_from_map();
	rasterizer_cinematics_dispose_from_old_map();
	rasterizer_text_cache_flush();
	global_rasterizer_data= NULL;
}

void rasterizer_frame_update(real dt)
{
	global_frame_parameters.dt= dt;
	if (!rasterizer_recreate_device())
	{
		error(_error_immediate, "rasterizer_recreate_device failed, rasterizer is dead, have a nice day");
	}
	rasterizer_plasma_lights_update(dt);
}

bool rasterizer_lightmaps_available(void)
{
	bool lightmaps_available= stencilshadow_control.lightmaps && global_structure_lightmap_get();

	lightmaps_available= lightmaps_available && !render_default_lighting;

	return lightmaps_available;
}
