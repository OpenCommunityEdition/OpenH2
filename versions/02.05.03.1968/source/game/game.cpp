/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "bink/bink_playback.h"
#include "cache/predicted_resources.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/runtime_state.h"
#include "cutscene/cinematics.h"
#include "cutscene/recorded_animations.h"
#include "editor/editor_stubs.h"
#include "effects/contrails.h"
#include "effects/decals.h"
#include "effects/effects.h"
#include "effects/particle_systems.h"
#include "effects/particles.h"
#include "effects/player_effects.h"
#include "effects/weather_particle_systems.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_rumble.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/controllers.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/first_person_weapons.h"
#include "interface/hud.h"
#include "interface/interface.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_game.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "networking/network_game_manager.h"
#include "networking/network_globals.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/voice_xbox.h"
#include "networking/tools/network_debug_dump.h"
#include "networking/tools/remote_command.h"
#include "networking/transport/transport.h"
#include "objects/lights.h"
#include "objects/object_placement.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/havok.h"
#include "physics/point_physics.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "shaders/old_shaders.h"
#include "sound/game_sound.h"
#include "sound/sound_classes.h"
#include "sound/sound_manager.h"
#include "structures/structure_precomputed_lighting.h"
#include "structures/structures.h"
#include "units/units.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cseries/cseries_platform.h"
#ifdef _XBOX
#include <xbdm.h>
#endif // _XBOX

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\game.cpp"

enum
{
	k_game_loss_ticks = 5 * TICKS_PER_SECOND,
	k_default_random_seed = 0xDEADBEEF
};

/* ---------- types */

struct game_globals_storage
{
	bool initializing;
	bool map_active;
	bool structure_bsp_active;
	bool game_lost;
	long game_loss_timer;
	bool players_are_double_speed;
	game_options options;
};

struct s_game_system
{
	char const *name;
	void (*initialize_proc)(void);
	void (*dispose_proc)(void);
	void (*initialize_for_new_map_proc)(void);
	void (*dispose_from_old_map_proc)(void);
	void (*initialize_for_new_structure_bsp_proc)(void);
	void (*dispose_from_old_structure_bsp_proc)(void);
};

/* ---------- prototypes */

static void game_globals_initialize_for_new_map(game_options const *options);
static void game_globals_dispose_from_old_map(void);
static void create_dummy_player(void);
static void create_players_non_networked(void);
static int __cdecl sort_controllers_ascending(void const *p1, void const *p2);
static void game_loss_update(void);
static void game_remote_debug_reporting_initialize(void);
static void game_remote_debug_reporting_dispose(void);

/* ---------- globals */

char const *global_campaign_difficulty_level_names[] =
{
	"easy",
	"normal",
	"heroic",
	"legendary"
};

static game_globals_storage *game_globals;

static s_game_system const g_game_systems[] =
{
	{ "transport", transport_initialize, transport_dispose, NULL, NULL, NULL, NULL },
	{ "game_remote_debug_reporting", game_remote_debug_reporting_initialize, game_remote_debug_reporting_dispose, NULL, NULL, NULL, NULL },
	{ "runtime_state", runtime_state_initialize, runtime_state_dispose, runtime_state_initialize_for_new_map, runtime_state_dispose_from_old_map, NULL, NULL },
	{ "runtime_state", runtime_state_initialize, runtime_state_dispose, runtime_state_initialize_for_new_map, runtime_state_dispose_from_old_map, NULL, NULL },
	{ "network", network_initialize, network_dispose, NULL, NULL, NULL, NULL },
	{ "remote_command", remote_command_initialize, remote_command_dispose, NULL, NULL, NULL, NULL },
	{ "telnet_console", telnet_console_initialize, telnet_console_dispose, NULL, NULL, NULL, NULL },
	{ "console", console_initialize, console_dispose, NULL, NULL, NULL, NULL },
	{ "online", online_initialize, online_dispose, NULL, NULL, NULL, NULL },
	{ "voice", voice_initialize, voice_dispose, NULL, NULL, NULL, NULL },
	{ "saved_game_files", saved_game_files_initialize, saved_game_files_dispose, NULL, NULL, NULL, NULL },
	{ "input_abstraction", input_abstraction_initialize, input_abstraction_dispose, NULL, NULL, NULL, NULL },
	{ "bink_playback", bink_playback_initialize, bink_playback_dispose, NULL, NULL, NULL, NULL },
	{ "collision_log", collision_log_initialize, collision_log_dispose, NULL, NULL, NULL, NULL },
	{ "game_state", game_state_initialize, game_state_dispose, game_state_initialize_for_new_map, game_state_dispose_from_old_map, NULL, NULL },
	{ "game_time", game_time_initialize, game_time_dispose, game_time_initialize_for_new_map, game_time_dispose_from_old_map, NULL, NULL },
	{ "game_engine", game_engine_initialize, game_engine_dispose, game_engine_initialize_for_new_map, game_engine_dispose_from_old_map, NULL, NULL },
	{ "game_allegiance", game_allegiance_initialize, game_allegiance_dispose, game_allegiance_initialize_for_new_map, game_allegiance_dispose_from_old_map, NULL, NULL },
	{ "players", players_initialize, players_dispose, players_initialize_for_new_map, players_dispose_from_old_map, players_initialize_for_new_structure_bsp, players_dispose_from_old_structure_bsp },
	{ "player_control", player_control_initialize, player_control_dispose, player_control_initialize_for_new_map, player_control_dispose_from_old_map, NULL, NULL },
	{ "scenario", scenario_initialize, scenario_dispose, scenario_initialize_for_new_map, scenario_dispose_from_old_map, NULL, NULL },
	{ "objects", objects_initialize, objects_dispose, objects_initialize_for_new_map, objects_dispose_from_old_map, objects_initialize_for_new_structure_bsp, objects_dispose_from_old_structure_bsp },
	{ "rasterizer", rasterizer_initialize, rasterizer_dispose, rasterizer_initialize_for_new_map, rasterizer_dispose_from_old_map, rasterizer_initialize_for_new_structure_bsp, rasterizer_dispose_from_old_structure_bsp },
	{ "render", render_initialize, render_dispose, render_initialize_for_new_map, render_dispose_from_old_map, NULL, NULL },
	{ "structures", structures_initialize, structures_dispose, structures_initialize_for_new_map, structures_dispose_from_old_map, NULL, NULL },
	{ "breakable_surfaces", breakable_surfaces_initialize, breakable_surfaces_dispose, breakable_surfaces_initialize_for_new_map, breakable_surfaces_dispose_from_old_map, NULL, NULL },
	{ "director", director_initialize, director_dispose, director_initialize_for_new_map, director_dispose_from_old_map, NULL, NULL },
	{ "observer", observer_initialize, observer_dispose, observer_initialize_for_new_map, observer_dispose_from_old_map, observer_initialize_for_new_structure_bsp, observer_dispose_from_old_structure_bsp },
	{ "decals", decals_initialize, decals_dispose, decals_initialize_for_new_map, decals_dispose_from_old_map, decals_initialize_for_new_structure_bsp, decals_dispose_from_old_structure_bsp },
	{ "contrails", contrails_initialize, contrails_dispose, contrails_initialize_for_new_map, contrails_dispose_from_old_map, contrails_initialize_for_new_structure_bsp, contrails_dispose_from_old_structure_bsp },
	{ "particles", particles_initialize, particles_dispose, particles_initialize_for_new_map, particles_dispose_from_old_map, particles_initialize_for_new_structure_bsp, particles_dispose_from_old_structure_bsp },
	{ "effects", effects_initialize, effects_dispose, effects_initialize_for_new_map, effects_dispose_from_old_map, effects_initialize_for_new_structure_bsp, effects_dispose_from_old_structure_bsp },
	{ "weather_particle_systems", weather_particle_systems_initialize, weather_particle_systems_dispose, weather_particle_systems_initialize_for_new_map, weather_particle_systems_dispose_from_old_map, NULL, NULL },
	{ "particle_systems", particle_systems_initialize, particle_systems_dispose, particle_systems_initialize_for_new_map, particle_systems_dispose_from_old_map, particle_systems_initialize_for_new_structure_bsp, particle_systems_dispose_from_old_structure_bsp },
	{ "point_physics", point_physics_initialize, point_physics_dispose, point_physics_initialize_for_new_map, point_physics_dispose_from_old_map, NULL, NULL },
	{ "sound_classes", sound_classes_initialize, sound_classes_dispose, sound_classes_initialize_for_new_map, sound_classes_dispose_from_old_map, NULL, NULL },
	{ "sound", sound_initialize, sound_dispose, sound_initialize_for_new_map, sound_dispose_from_old_map, sound_initialize_for_new_structure_bsp, sound_dispose_from_old_structure_bsp },
	{ "game_sound", game_sound_initialize, game_sound_dispose, game_sound_initialize_for_new_map, game_sound_dispose_from_old_map, NULL, NULL },
	{ "rumble", rumble_initialize, rumble_dispose, rumble_initialize_for_new_map, rumble_dispose_from_old_map, NULL, NULL },
	{ "player_effect", player_effect_initialize, player_effect_dispose, player_effect_initialize_for_new_map, player_effect_dispose_from_old_map, NULL, NULL },
	{ "user_interface", user_interface_initialize, user_interface_dispose, user_interface_initialize_for_new_map, user_interface_dispose_from_old_map, NULL, NULL },
	{ "interface", interface_initialize, interface_dispose, interface_initialize_for_new_map, interface_dispose_from_old_map, NULL, NULL },
	{ "cheats", cheats_initialize, cheats_dispose, cheats_initialize_for_new_map, cheats_dispose_from_old_map, NULL, NULL },
	{ "cinematic", cinematic_initialize, cinematic_dispose, cinematic_initialize_for_new_map, cinematic_dispose_from_old_map, NULL, NULL },
	{ "hs", hs_initialize, hs_dispose, hs_initialize_for_new_map, hs_dispose_from_old_map, NULL, NULL },
	{ "recorded_animations", recorded_animations_initialize, recorded_animations_dispose, recorded_animations_initialize_for_new_map, recorded_animations_dispose_from_old_map, NULL, NULL },
	{ "object_placement", object_placement_initialize, object_placement_dispose, object_placement_initialize_for_new_map, object_placement_dispose_from_old_map, object_placement_initialize_for_new_structure_bsp, object_placement_dispose_from_old_structure_bsp },
	{ "ai", ai_initialize, ai_dispose, ai_initialize_for_new_map, ai_dispose_from_old_map, ai_initialize_for_new_structure_bsp, ai_dispose_from_old_structure_bsp },
	{ "havok", havok_initialize, havok_dispose, havok_initialize_for_new_map, havok_dispose_from_old_map, havok_initialize_for_new_structure_bsp, havok_dispose_from_old_structure_bsp },
	{ "editor", editor_initialize, editor_dispose, editor_initialize_for_new_map, editor_dispose_from_old_map, editor_initialize_for_new_structure_bsp, editor_dispose_from_old_structure_bsp },
	{ "precomputed_lighting", precomputed_lighting_initialize, precomputed_lighting_dispose, precomputed_lighting_initialize_for_new_map, precomputed_lighting_dispose_from_old_map, precomputed_lighting_initialize_for_new_structure_bsp, precomputed_lighting_dispose_from_old_structure_bsp },
	{ "predicted_resources", predicted_resources_initialize, predicted_resources_dispose, predicted_resources_initialize_for_new_map, predicted_resources_dispose_from_old_map, predicted_resources_initialize_for_new_structure_bsp, predicted_resources_dispose_from_old_structure_bsp },
};

/* ---------- code */

void telnet_console_initialize(void)
{
}

void telnet_console_dispose(void)
{
}

void game_initialize(void)
{
	game_state_initialize();
	game_globals = (game_globals_storage *)game_state_malloc("game globals", NULL, sizeof(game_globals_storage));
	csmemset(game_globals, 0, sizeof(game_globals_storage));
	real_math_reset_precision();

	for (long system_index = 0; system_index < NUMBEROF(g_game_systems); system_index++)
	{
		match_assert(THIS_FILE, 268, g_game_systems[system_index].initialize_proc);
		g_game_systems[system_index].initialize_proc();
		system_debug_memory(csprintf(temporary, "after initializing %s", g_game_systems[system_index].name));
	}
}

void game_dispose(void)
{
	for (long system_index = NUMBEROF(g_game_systems) - 1; system_index >= 0; system_index--)
	{
		match_assert(THIS_FILE, 287, g_game_systems[system_index].dispose_proc);
		g_game_systems[system_index].dispose_proc();
	}
}

void game_initialize_for_new_map(game_options const *options)
{
	match_assert(THIS_FILE, 298, options);
	match_assert(THIS_FILE, 301, main_game_loaded());
	match_assert(THIS_FILE, 302, strcmp(options->map_name, main_game_loaded_map_name())==0);
	match_assert(THIS_FILE, 305, !game_globals->initializing);
	match_assert(THIS_FILE, 306, !game_globals->map_active);
	match_assert(THIS_FILE, 307, !game_globals->structure_bsp_active);

	real_math_reset_precision();
	global_random_seed_allow_use();
	game_globals->initializing = true;
	game_globals_initialize_for_new_map(options);

	for (long system_index = 0; system_index < NUMBEROF(g_game_systems); system_index++)
	{
		if (g_game_systems[system_index].initialize_for_new_map_proc)
		{
			g_game_systems[system_index].initialize_for_new_map_proc();
		}
	}

	game_globals->initializing = false;
	game_globals->map_active = true;
	global_random_seed_disallow_use();
}

void game_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 342, main_game_loaded());
	match_assert(THIS_FILE, 343, !game_globals->initializing);
	match_assert(THIS_FILE, 344, game_globals->map_active);
	match_assert(THIS_FILE, 345, !game_globals->structure_bsp_active);

	for (long system_index = NUMBEROF(g_game_systems) - 1; system_index >= 0; system_index--)
	{
		if (g_game_systems[system_index].dispose_from_old_map_proc)
		{
			g_game_systems[system_index].dispose_from_old_map_proc();
		}
	}

	game_globals_dispose_from_old_map();
	game_globals->map_active = false;
}

void game_initialize_for_new_structure_bsp(void)
{
	match_assert(THIS_FILE, 367, game_options_verify(&game_globals->options));
	match_assert(THIS_FILE, 368, game_globals->map_active);
	match_assert(THIS_FILE, 369, !game_globals->structure_bsp_active);
	match_assert(THIS_FILE, 370, global_structure_bsp_index!=NONE);

	global_random_seed_allow_use();

	for (long system_index = 0; system_index < NUMBEROF(g_game_systems); system_index++)
	{
		if (g_game_systems[system_index].initialize_for_new_structure_bsp_proc)
		{
			g_game_systems[system_index].initialize_for_new_structure_bsp_proc();
		}
	}

	global_random_seed_disallow_use();
	game_globals->structure_bsp_active = true;
}

void game_dispose_from_old_structure_bsp(void)
{
	match_assert(THIS_FILE, 398, game_options_verify(&game_globals->options));
	match_assert(THIS_FILE, 399, game_globals->map_active);
	match_assert(THIS_FILE, 400, game_globals->structure_bsp_active);
	match_assert(THIS_FILE, 401, global_structure_bsp_index!=NONE);

	for (long system_index = NUMBEROF(g_game_systems) - 1; system_index >= 0; system_index--)
	{
		if (g_game_systems[system_index].dispose_from_old_structure_bsp_proc)
		{
			g_game_systems[system_index].dispose_from_old_structure_bsp_proc();
		}
	}

	game_globals->structure_bsp_active = false;
}

static void game_globals_initialize_for_new_map(game_options const *options)
{
	match_assert(THIS_FILE, 422, game_options_verify(options));

	csmemcpy(&game_globals->options, options, sizeof(game_options));
	game_globals->options.load_level_only = false;

	if (game_is_multiplayer() || game_globals->options.game_variant.game_engine_index != _game_engine_none)
	{
		game_engine_variant_cleanup(&game_globals->options.game_variant);
	}

	set_random_seed(game_globals->options.random_seed);
	game_globals->game_lost = false;
}

static void game_globals_dispose_from_old_map(void)
{
}

void game_create_objects(void)
{
	match_assert(THIS_FILE, 458, game_options_verify(&game_globals->options));
	match_assert(THIS_FILE, 459, game_globals->map_active);

	global_random_seed_allow_use();
	object_placement_create_objects(game_globals->options.game_mode);
	lights_place(game_globals->options.game_mode);
	ai_place(game_globals->options.game_mode);
	global_random_seed_disallow_use();
}

void game_frame(real dt)
{
	real adjusted_dt = game_globals->players_are_double_speed ? 0.5f * dt : dt;

	match_assert(THIS_FILE, 480, game_globals->map_active);
	match_assert(THIS_FILE, 481, game_globals->structure_bsp_active);

	profile_attribute_enter_private(_profile_system_frame, _profile_frame_subsystem_game_frame);
	collision_log_begin_period(_collision_period_render_frame);

	if (adjusted_dt > 0.0f)
	{
		particles_update(adjusted_dt);
		contrails_update(adjusted_dt);
		particle_systems_update(adjusted_dt);
		decals_update();
		widgets_update(adjusted_dt);
		game_sound_update(adjusted_dt);
		scenario_frame_update(adjusted_dt);
		rasterizer_frame_update(adjusted_dt);
		numeric_countdown_timer_update();
	}

	collision_log_end_period();
	profile_attribute_exit_private(_profile_system_frame, _profile_frame_subsystem_game_frame);
}

void remove_quitting_players_from_game(void)
{
	if (game_is_multiplayer())
	{
		long current_game_time = game_time_get();
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();

			if (player->quit_out_of_game_time != NONE && !player->quit_out_of_game)
			{
				if (current_game_time == player->quit_out_of_game_time)
				{
					player->quit_out_of_game = true;

					if (player->unit_index != NONE)
					{
						unit_kill_no_statistics(player->unit_index);
					}
				}
				else if (current_game_time > player->quit_out_of_game_time && !player->quit_out_of_game)
				{
					error(_error_silent, "player %x failed to quit, wanted %d is %d", player_iterator.get_index(), player->quit_out_of_game_time, current_game_time);
				}
			}
		}
	}
}

void game_tick(void)
{
	static profile_section profile_section_game_update = { "game_update", NONE, true };

	real game_dt = game_globals->players_are_double_speed ? 1.0f / (2 * TICKS_PER_SECOND) : 1.0f / TICKS_PER_SECOND;

	match_assert(THIS_FILE, 550, game_globals && game_globals->map_active && game_globals->structure_bsp_active);

	profile_game_tick_start();
	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_game);
	profile_enter(profile_section_game_update);
	collision_log_begin_period(_collision_period_game_tick);
	real_math_reset_precision();
	game_state_preserve();
	global_random_seed_allow_use();
	online_update();
	voice_update();
	remove_quitting_players_from_game();
	game_allegiance_update();
	units_update();
	ai_update();
	players_update_before_game();
	effects_update(game_dt);
	first_person_weapons_update();
	game_engine_update();
	editor_update();
	hs_update();
	recorded_animations_update();
	objects_update();
	players_update_after_game();
	game_loss_update();
	game_save_update();
	hud_update();
	player_effect_update();
	havok_update(game_dt);
	global_random_seed_disallow_use();
	collision_log_end_period();
	profile_exit(profile_section_game_update);
	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_game);
	profile_game_tick_end();
}

void game_options_new(game_options *options)
{
	csmemset(options, 0, sizeof(game_options));
	options->game_mode = _game_mode_campaign;
	options->random_seed = k_default_random_seed;
	options->campaign_difficulty = _campaign_difficulty_level_normal;
	options->campaign_player_count = 1;
	options->campaign_allow_persistent_storage = false;
}

bool game_options_verify(game_options const *options)
{
	bool valid = true;

	match_assert(THIS_FILE, 622, options);

	valid = valid && options->game_mode >= _game_mode_none && options->game_mode < k_game_mode_count;
	valid = valid && csstrnlen(options->map_name, sizeof(options->map_name)) > 0;

	if (options->game_mode == _game_mode_campaign)
	{
		valid = valid && options->campaign_difficulty >= 0 && options->campaign_difficulty < k_campaign_difficulty_levels_count;
		valid = valid && options->campaign_player_count >= 1 && options->campaign_player_count <= k_maximum_campaign_players;
	}

	return valid;
}

bool game_options_match(game_options const *options1, game_options const *options2)
{
	bool match = true;

	match_assert(THIS_FILE, 642, options1 && options2);

	match = match && strcmp(options1->map_name, options2->map_name) == 0;
	match = match && options1->game_mode == options2->game_mode;

	if (match)
	{
		switch (options1->game_mode)
		{
		case _game_mode_campaign:
			match = match && options1->campaign_player_count == options2->campaign_player_count;
			match = match && options1->campaign_difficulty == options2->campaign_difficulty;
			break;
		case _game_mode_multiplayer:
			match = match && options1->multiplayer_player_count == options2->multiplayer_player_count;
			match = match && csmemcmp(&options1->game_variant, &options2->game_variant, sizeof(game_variant));
			break;
		}
	}

	return match;
}

static void create_dummy_player(void)
{
	long player_index = player_new(0, 0, _controller0, true, NULL);

	match_assert(THIS_FILE, 708, player_index!=NONE);
}

static void create_players_non_networked(void)
{
	long player_index;
	long player_count;
	bool occupied_controllers[k_number_of_controllers];
	char desired_controllers[k_number_of_controllers];

	match_assert(THIS_FILE, 723, !game_is_networked());

	if (game_is_campaign())
	{
		player_count = game_globals->options.campaign_player_count;
	}
	else if (game_is_multiplayer())
	{
		player_count = game_globals->options.multiplayer_player_count;
	}
	else
	{
		player_count = 1;
	}

	match_assert(THIS_FILE, 738, player_count>0 && player_count<=k_number_of_controllers);

	for (char controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
	{
		occupied_controllers[controller_index] = false;
		desired_controllers[controller_index] = k_no_controller;
	}

	for (player_index = 0; player_index < player_count; player_index++)
	{
		char controller_index = user_interface_controller_get_controller_for_campaign_player(player_index);

		if (controller_index == k_no_controller)
		{
			for (char test_controller_index = 0; test_controller_index < k_number_of_controllers; test_controller_index++)
			{
				if (input_has_gamepad(test_controller_index) && !occupied_controllers[test_controller_index])
				{
					controller_index = test_controller_index;
					break;
				}
			}
		}

		if (controller_index == k_no_controller)
		{
			controller_index = _controller0;
		}

		match_assert(THIS_FILE, 786, controller_index>=0 && controller_index<k_number_of_controllers);

		if (occupied_controllers[controller_index])
		{
			for (char test_controller_index = 0; test_controller_index < k_number_of_controllers; test_controller_index++)
			{
				if (!occupied_controllers[test_controller_index])
				{
					controller_index = test_controller_index;
					break;
				}
			}
		}

		match_assert(THIS_FILE, 805, controller_index>=0 && controller_index<k_number_of_controllers);
		match_assert(THIS_FILE, 806, !occupied_controllers[controller_index]);

		desired_controllers[player_index] = controller_index;
		occupied_controllers[controller_index] = true;
	}

	qsort(desired_controllers, NUMBEROF(desired_controllers), sizeof(desired_controllers[0]), sort_controllers_ascending);

	for (player_index = 0; player_index < player_count; player_index++)
	{
		char controller_index = desired_controllers[player_index];
		long new_player_index;

		match_assert(THIS_FILE, 822, controller_index>=0 && controller_index<k_number_of_controllers);

		new_player_index = player_new(0, player_index, controller_index, true, NULL);

		match_assert(THIS_FILE, 824, new_player_index!=NONE);
	}
}

static int __cdecl sort_controllers_ascending(void const *p1, void const *p2)
{
	short a = *(short const *)p1;
	short b = *(short const *)p2;
	int ret;

	if (a == k_no_controller && b != k_no_controller)
	{
		ret = 1;
	}
	else if (a != k_no_controller && b == k_no_controller)
	{
		ret = -1;
	}
	else if (a > b)
	{
		ret = 1;
	}
	else if (a < b)
	{
		ret = -1;
	}
	else
	{
		ret = 0;
	}

	return ret;
}

void game_create_players(word local_machine_index, network_player *network_players)
{
	switch (game_mode_get())
	{
	case _game_mode_ui_shell:
	case _game_mode_editor:
		create_dummy_player();
		break;
	default:
		if (local_machine_index >= 0 && local_machine_index < 4)
		{
			long player_index;
			network_player *player;

			match_assert(THIS_FILE, 847, network_players);

			for (player_index = 0, player = network_players; player_index < k_maximum_players && network_player_is_valid(player); player_index++, player++)
			{
				network_game_spawn_player(player);
			}

			match_assert(THIS_FILE, 859, players_count()>0);
		}
		else
		{
			match_assert(THIS_FILE, 863, network_players==NULL);
			create_players_non_networked();
		}
		break;
	}

	if (game_engine_running())
	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			game_engine_player_added(player_iterator.get_index());
		}
	}
}

void game_initial_pulse(void)
{
	game_engine_game_starting();
}

void game_set_players_are_double_speed(bool players_are_double_speed)
{
	game_globals->players_are_double_speed = players_are_double_speed;
}

bool game_players_are_double_speed(void)
{
	return game_globals->players_are_double_speed;
}

game_options const *game_options_get(void)
{
	match_assert(THIS_FILE, 907, game_globals && (game_globals->initializing || game_globals->map_active));

	return &game_globals->options;
}

short game_difficulty_level_get(void)
{
	return game_is_campaign() ? game_options_get()->campaign_difficulty : _campaign_difficulty_level_normal;
}

short game_difficulty_level_get_ignore_easy(void)
{
	return MAX(game_difficulty_level_get(), _campaign_difficulty_level_normal);
}

long game_mode_get(void)
{
	return game_options_get()->game_mode;
}

bool game_is_ui_shell(void)
{
	return game_options_get()->game_mode == _game_mode_ui_shell;
}

bool game_is_multiplayer(void)
{
	return game_options_get()->game_mode == _game_mode_multiplayer;
}

bool game_is_campaign(void)
{
	return game_options_get()->game_mode == _game_mode_campaign;
}

bool game_is_cooperative(void)
{
	return game_is_campaign() && game_options_get()->campaign_player_count > 1;
}

bool game_is_networked(void)
{
	return game_connection_is_networked(game_connection_get());
}

bool game_coop_allow_respawn(void)
{
	return true;
}

long game_coop_player_count(void)
{
	return game_is_campaign() ? game_options_get()->campaign_player_count : 0;
}

void game_lost(void)
{
	match_assert(THIS_FILE, 975, game_globals && game_globals->map_active);

	if (!game_globals->game_lost)
	{
		game_globals->game_lost = true;
		game_globals->game_loss_timer = k_game_loss_ticks;
	}
}

bool game_is_lost(void)
{
	match_assert(THIS_FILE, 990, game_globals && game_globals->map_active);

	return game_globals->game_lost;
}

static void game_loss_update(void)
{
	if (game_is_campaign())
	{
		if (players_all_are_dead())
		{
			game_lost();
		}
		else if (game_is_cooperative() && !game_coop_allow_respawn() && players_any_are_dead())
		{
			game_lost();
		}

		if (game_globals->game_lost)
		{
			if (game_globals->game_loss_timer > 0)
			{
				game_globals->game_loss_timer--;
			}
			else
			{
				main_lost_map();
			}
		}
	}
}

static void game_remote_debug_reporting_initialize(void)
{
#ifdef _XBOX
	char *title_string = "halo2";
	char *build_identifier_string = "02.05.03.1968__symbols";
#else // _XBOX
	char *title_string = "blamlib";
	char *build_identifier_string = "02.05.03.1968__debug";
#endif // _XBOX
	char system_identifier_string[32];
	DWORD system_identifier_string_length = sizeof(system_identifier_string);

#ifdef _XBOX
	if (DmGetXboxName(system_identifier_string, &system_identifier_string_length) != XBDM_NOERR)
#else // _XBOX
	if (!GetUserName(system_identifier_string, &system_identifier_string_length))
#endif // _XBOX
	{
		strncpy(system_identifier_string, "unknown_system", sizeof(system_identifier_string) - 1);
	}

	system_identifier_string[sizeof(system_identifier_string) - 1] = '\0';
	netdebug_initialize(title_string, build_identifier_string, system_identifier_string);
}

static void game_remote_debug_reporting_dispose(void)
{
	netdebug_dispose();
}
