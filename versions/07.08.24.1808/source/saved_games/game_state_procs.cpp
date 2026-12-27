/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "bink/bink_playback.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cutscene/recorded_animations.h"
#include "effects/decals.h"
#include "game/game_save.h"
#include "game/player_training.h"
#include "game/players.h"
#include "interface/hud_messaging.h"
#include "objects/object_placement.h"
#include "objects/objects.h"
#include "physics/havok.h"
#include "rasterizer/rasterizer_decals.h"
#include "render/render_objects.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "simulation/simulation.h"
#include "sound/game_sound.h"
#include "sound/sound_manager.h"
#include "structures/structure_detail_objects.h"

/* ---------- types */

typedef void (*game_state_before_save_proc)(long);
typedef void (*game_state_after_save_proc)(long);
typedef void (*game_state_before_load_proc)(long);
typedef void (*game_state_after_load_proc)(long);

#ifdef TAG_BUILD
/* ---------- prototypes */

/* visibility_portal_activation.cpp */
void portal_activation_initialize_for_saved_game(long game_state_proc_flags);
#endif

/* ---------- globals */

static game_state_before_save_proc before_save_procs[] =
{
	havok_save_to_game_state,
#ifndef TAG_BUILD
	simulation_notify_gamestate_flush,
#endif
	observer_initialize_before_saved_game,
	player_training_handle_saved_game
};

static game_state_after_save_proc after_save_procs[] =
{
	havok_load_from_game_state
};

static game_state_before_load_proc before_load_procs[] =
{
	havok_save_to_game_state,
	game_state_reset_mapping,
	game_sound_clear,
#ifndef TAG_BUILD
	bink_playback_prepare_for_game_state_load,
	simulation_prepare_to_load_saved_game
#endif
};

static game_state_after_load_proc after_load_procs[] =
{
	game_state_restore_internal,
	object_placement_restore,
	sound_stop_all,
	game_sound_restore,
	observer_initialize_for_saved_game,
	players_initialize_for_saved_game,
#ifndef TAG_BUILD
	simulation_initialize_for_saved_game,
#endif
	rasterizer_decals_update_function_pointers,
	render_objects_reset_render_state,
	recorded_animations_clear_debug_storage,
#ifndef TAG_BUILD
	ai_debug_initialize_for_new_map,
#endif
	structure_detail_objects_flush,
	game_state_set_revert_time,
	director_initialize_for_saved_game,
	hud_messaging_initialize_for_saved_game,
	havok_load_from_game_state,
#ifndef TAG_BUILD
	ai_initialize_for_saved_game,
#endif
	decals_update_indices,
	observer_initialize_after_load_saved_game,
	game_save_initialize_for_saved_game,
#ifdef TAG_BUILD
	portal_activation_initialize_for_saved_game,
	game_state_after_load_objects_setup_structure_bsp_fake_lightprobes
#endif
};

/* ---------- public code */

#ifdef TAG_BUILD
/* The tools have no hud. The name is a guess: this procedure has the place that hud_messaging_initialize_for_saved_game had in 2004. */
void hud_messaging_initialize_for_saved_game(long game_state_proc_flags)
{
}
#endif

void game_state_call_before_save_procs(long game_state_proc_flags)
{
	for (short index = 0; index < NUMBEROF(before_save_procs); index++)
	{
		before_save_procs[index](game_state_proc_flags);
	}
}

void game_state_call_after_save_procs(long game_state_proc_flags)
{
	for (short index = 0; index < NUMBEROF(after_save_procs); index++)
	{
		after_save_procs[index](game_state_proc_flags);
	}
}

void game_state_call_before_load_procs(long game_state_proc_flags)
{
	for (short index = 0; index < NUMBEROF(before_load_procs); index++)
	{
		before_load_procs[index](game_state_proc_flags);
	}
}

void game_state_call_after_load_procs(long game_state_proc_flags)
{
	for (short index = 0; index < NUMBEROF(after_load_procs); index++)
	{
		after_load_procs[index](game_state_proc_flags);
	}
}
