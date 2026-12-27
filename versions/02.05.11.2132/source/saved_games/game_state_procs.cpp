/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cutscene/recorded_animations.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "interface/hud_messaging.h"
#include "physics/havok.h"
#include "rasterizer/rasterizer_decals.h"
#include "render/render_objects.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_manager.h"
#include "structures/structure_detail_objects.h"

/* ---------- types */

typedef void (*game_state_before_save_proc)(void);
typedef void (*game_state_after_save_proc)(void);
typedef void (*game_state_before_load_proc)(void);
typedef void (*game_state_after_load_proc)(void);

static game_state_before_save_proc before_save_procs[] =
{
	havok_save_to_game_state
};

static game_state_after_save_proc after_save_procs[] =
{
	havok_load_from_game_state
};

static game_state_before_load_proc before_load_procs[] =
{
	havok_save_to_game_state,
	game_state_reset_mapping,
	game_sound_clear
};

static game_state_after_load_proc after_load_procs[] =
{
	scenario_reload_structure_bsp_if_necessary,
	sound_stop_all,
	game_sound_restore,
	observer_initialize_for_new_map,
	update_queues_reset_time,
	rasterizer_decals_update_function_pointers,
	render_objects_rendered_model_storage_reset,
	recorded_animations_clear_debug_storage,
	ai_debug_initialize_for_new_map,
	structure_detail_objects_flush,
	game_state_set_revert_time,
	players_remap_user_controllers,
	director_initialize_for_saved_game,
	scripted_hud_messages_clear,
	havok_load_from_game_state
};

/* ---------- public code */

void game_state_call_before_save_procs(void)
{
	for (short index = 0; index < NUMBEROF(before_save_procs); index++)
	{
		before_save_procs[index]();
	}
}

void game_state_call_after_save_procs(void)
{
	for (short index = 0; index < NUMBEROF(after_save_procs); index++)
	{
		after_save_procs[index]();
	}
}

void game_state_call_before_load_procs(void)
{
	for (short index = 0; index < NUMBEROF(before_load_procs); index++)
	{
		before_load_procs[index]();
	}
}

void game_state_call_after_load_procs(void)
{
	for (short index = 0; index < NUMBEROF(after_load_procs); index++)
	{
		after_load_procs[index]();
	}
}
