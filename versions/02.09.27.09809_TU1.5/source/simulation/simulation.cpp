/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "main/console.h"
#include "main/main_game.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_event_manager_view.h"
#include "networking/session/network_observer.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "saved_games/game_state_procs.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/simulation.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_watcher.h"
#include "simulation/simulation_world.h"
#include "units/unit_control.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\simulation.cpp"

enum e_simulation_abort_reason
{
	_simulation_abort_reason_stopped = 0,
	_simulation_abort_reason_reset_failed,
	_simulation_abort_reason_fatal_error,
	_simulation_abort_reason_lost_connection,
	_simulation_abort_reason_out_of_sync,
	_simulation_abort_reason_film_ended,
	k_simulation_abort_reason_count
};

/* ---------- types */

struct s_simulation_globals
{
	bool initialized;
	bool simulation_fatal_error;
	bool simulation_aborted;
	unsigned long simulation_aborted_timestamp;
	bool simulation_in_initial_state;
	bool simulation_reset_pending;
	bool simulation_reset_in_progress;
	bool gamestate_load_in_progress;
	c_simulation_world *world;
	c_simulation_watcher *watcher;
	c_simulation_type_collection *type_collection;
};

/* ---------- prototypes */

void simulation_clear_errors();
void simulation_describe_status(char *buffer, long buffer_length);

static void simulation_abort_immediate(e_simulation_abort_reason abort_reason);
static void simulation_reset_immediate();
static bool simulation_get_view_netdebug_data(c_simulation_view *view, long *rtt_msec, long *packet_rate, long *bandwidth_bps, long *packet_loss);
static void simulation_status_lines_update();
static void simulation_test_update();

/* ---------- globals */

char const *g_simulation_abort_reason_strings[k_simulation_abort_reason_count] =
{
	"stopped",
	"reset-failed",
	"fatal-error",
	"lost-connection",
	"out-of-sync",
	"film-ended"
};

bool g_simulation_status_world;
bool g_simulation_status_views;
bool g_simulation_disable_replicated_aim_assist;
long g_simulation_bandwidth_eater;
bool g_simulation_entity_validate;
s_status_line g_simulation_world_status_line;
s_status_line g_simulation_view_status_lines[k_simulation_world_maximum_views];
s_status_line g_simulation_view_send_status_lines[k_simulation_world_maximum_views];

static s_simulation_globals simulation_globals;

/* ---------- public code */

void simulation_initialize()
{
	match_assert(THIS_FILE, 180, !simulation_globals.initialized);

	if (network_memory_simulation_initialize(&simulation_globals.world, &simulation_globals.watcher, &simulation_globals.type_collection))
	{
		match_assert(THIS_FILE, 184, simulation_globals.world);
		match_assert(THIS_FILE, 185, simulation_globals.watcher);
		match_assert(THIS_FILE, 186, simulation_globals.type_collection);

		simulation_globals.type_collection->clear_types();

		long entity_type_count;
		long event_type_count;
		simulation_game_register_types(simulation_globals.type_collection, &entity_type_count, &event_type_count);
		simulation_globals.type_collection->finish_types(entity_type_count, event_type_count);

		status_lines_initialize(&g_simulation_world_status_line, &g_simulation_status_world, 1);
		for (long view_index = 0; view_index < k_simulation_world_maximum_views; view_index++)
		{
			status_lines_initialize(&g_simulation_view_status_lines[view_index], &g_simulation_status_views, 1);
			status_lines_initialize(&g_simulation_view_send_status_lines[view_index], &g_simulation_status_views, 1);
		}

		simulation_globals.initialized = true;
	}
}

void simulation_dispose()
{
	if (simulation_globals.initialized)
	{
		simulation_globals.world = NULL;
		simulation_globals.watcher = NULL;
		simulation_globals.type_collection = NULL;
		simulation_globals.initialized = false;
	}
}

void simulation_initialize_for_new_map()
{
	match_assert(THIS_FILE, 238, simulation_globals.initialized);

	if (main_game_reset_in_progress())
	{
	}
	else
	{
		c_simulation_distributed_world *distributed_world = NULL;

		simulation_globals.simulation_fatal_error = false;
		simulation_globals.simulation_aborted = false;
		if (game_is_distributed())
		{
			distributed_world = network_allocate_simulation_distributed_world();
		}

		match_assert(THIS_FILE, 264, simulation_globals.world);
		simulation_globals.world->initialize_world(simulation_globals.type_collection, simulation_globals.watcher, distributed_world);
		match_assert(THIS_FILE, 266, simulation_globals.world->exists());

		match_assert(THIS_FILE, 269, simulation_globals.watcher);
		simulation_globals.watcher->initialize_watcher(simulation_globals.world);
		simulation_globals.watcher->setup_connection();

		game_results_initialize_for_new_map();
		simulation_globals.simulation_in_initial_state = true;
	}
}

void simulation_dispose_from_old_map()
{
	match_assert(THIS_FILE, 288, simulation_globals.initialized);

	if (main_game_reset_in_progress())
	{
	}
	else
	{
		match_assert(THIS_FILE, 297, simulation_globals.watcher);
		simulation_globals.watcher->destroy_watcher();

		match_assert(THIS_FILE, 301, simulation_globals.world);
		simulation_globals.world->destroy_world();

		game_results_dispose_from_old_map();
	}

	network_memory_verify();
}

void simulation_reset()
{
	match_assert(THIS_FILE, 327, simulation_globals.world);
	match_assert(THIS_FILE, 328, !simulation_globals.world->is_authority());

	if (simulation_globals.simulation_in_initial_state)
	{
		simulation_invalidate();
	}
	else
	{
		simulation_globals.simulation_reset_pending = true;
	}
}

void simulation_invalidate()
{
	simulation_globals.simulation_in_initial_state = false;
}

bool simulation_reset_in_progress()
{
	return simulation_globals.simulation_reset_in_progress;
}

void simulation_abort_reset()
{
	match_assert(THIS_FILE, 375, simulation_globals.world);
	match_assert(THIS_FILE, 376, simulation_globals.world->is_authority());

	simulation_globals.simulation_reset_pending = false;
}

void simulation_prepare_to_load_saved_game(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 387, simulation_globals.initialized);

	simulation_globals.gamestate_load_in_progress = true;
}

void simulation_initialize_for_saved_game(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 397, simulation_globals.initialized);

	if (TEST_FLAG(game_state_proc_flags, _flush_networking_bit))
	{
		if (simulation_globals.world->is_playback())
		{
		}
		else
		{
			network_life_cycle_end();
			if (game_simulation_get() == _game_simulation_local && simulation_globals.world->is_local())
			{
				simulation_globals.world->disconnect();
				simulation_clear_errors();
			}
			else
			{
				simulation_dispose_from_old_map();

				if (game_is_predicted())
				{
					match_assert(THIS_FILE, 439, game_simulation_get()==_game_simulation_distributed_client);
					game_simulation_set(_game_simulation_distributed_server);
					if (game_engine_running())
					{
						game_engine_promote_to_simulation_authority();
					}
				}

				if (game_is_distributed())
				{
					game_engine_detach_from_simulation();
					objects_detach_from_simulation();
					breakable_surfaces_detach_from_simulation();
				}

				game_simulation_set(_game_simulation_local);
				simulation_initialize_for_new_map();
			}
		}

		match_assert(THIS_FILE, 472, simulation_globals.world->is_local());
		match_assert(THIS_FILE, 473, !network_life_cycle_in_game_session(NULL));
	}

	simulation_globals.world->delete_all_players();
	simulation_globals.watcher->handle_new_gamestate(game_state_proc_flags);
	simulation_globals.world->recreate_players();
	simulation_globals.gamestate_load_in_progress = false;
}

void simulation_notify_gamestate_flush(long game_state_proc_flags)
{
	if (simulation_globals.initialized && !TEST_FLAG(game_state_proc_flags, _dont_rebuild_havok_bit))
	{
		match_assert(THIS_FILE, 501, simulation_globals.world);
		simulation_globals.world->notify_gamestate_flush();
	}
}

void simulation_notify_players_created()
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 515, simulation_globals.watcher);

		if (simulation_globals.gamestate_load_in_progress)
		{
		}
		else if (simulation_globals.world->is_playback())
		{
		}
		else
		{
			simulation_globals.watcher->handle_player_creation();
		}
	}
}

void simulation_player_joined_game(long player_index)
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 539, simulation_globals.world);

		if (simulation_globals.gamestate_load_in_progress)
		{
		}
		else if (simulation_globals.world->is_playback())
		{
		}
		else
		{
			simulation_globals.world->create_player(player_index);
		}
	}
}

void simulation_player_left_game(long player_index)
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 563, simulation_globals.world);

		if (simulation_globals.gamestate_load_in_progress)
		{
		}
		else if (simulation_globals.world->is_playback())
		{
		}
		else
		{
			simulation_globals.world->delete_player(player_index);
		}
	}
}

c_simulation_world *simulation_get_world()
{
	match_assert(THIS_FILE, 584, simulation_globals.initialized);
	match_assert(THIS_FILE, 585, simulation_globals.world);
	match_assert(THIS_FILE, 586, simulation_globals.world->exists());

	return simulation_globals.world;
}

c_simulation_type_collection *simulation_get_type_collection()
{
	match_assert(THIS_FILE, 593, simulation_globals.initialized);
	match_assert(THIS_FILE, 594, simulation_globals.type_collection);

	return simulation_globals.type_collection;
}

long simulation_time_get_maximum_available(bool *match_remote_time)
{
	long time_available = LONG_MAX;

	match_assert(THIS_FILE, 605, match_remote_time);
	*match_remote_time = false;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 610, simulation_globals.world);
		if (simulation_globals.world->exists())
		{
			time_available = simulation_globals.world->time_get_available(match_remote_time);
		}
	}

	return time_available;
}

void simulation_update()
{
	if (simulation_globals.initialized && !simulation_globals.simulation_aborted && game_in_progress())
	{
		match_assert(THIS_FILE, 631, simulation_globals.world);
		match_assert(THIS_FILE, 632, simulation_globals.watcher);

		if (!simulation_globals.simulation_aborted && simulation_globals.simulation_fatal_error)
		{
			simulation_abort_immediate(_simulation_abort_reason_fatal_error);
		}

		if (!simulation_globals.simulation_aborted && simulation_globals.simulation_reset_pending)
		{
			simulation_reset_immediate();
		}

		if (!simulation_globals.simulation_aborted && !simulation_globals.watcher->maintain_connection())
		{
			simulation_abort_immediate(_simulation_abort_reason_lost_connection);
		}

		if (!simulation_globals.simulation_aborted)
		{
			simulation_globals.world->update();
		}

		if (!simulation_globals.simulation_aborted && simulation_globals.world->is_out_of_sync())
		{
			simulation_abort_immediate(_simulation_abort_reason_out_of_sync);
		}

		if (!simulation_globals.simulation_aborted && game_is_authoritative() && game_is_finished_immediate())
		{
			if (!game_is_networked() || game_is_playback())
			{
				main_menu_launch_postgame();
			}
		}
	}

	simulation_status_lines_update();
	simulation_test_update();
}

void simulation_update_pregame()
{
	match_assert(THIS_FILE, 711, !simulation_in_progress());

	if (simulation_globals.initialized && game_in_progress() && !simulation_globals.simulation_aborted && simulation_globals.watcher->need_to_generate_updates())
	{
		struct simulation_update update;

		simulation_build_update(&update);
		match_assert(THIS_FILE, 729, !update.simulation_in_progress);
		simulation_apply_before_game(&update);
		simulation_record_update(&update);
	}
}

void simulation_start()
{
	match_assert(THIS_FILE, 744, game_in_progress());

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 748, simulation_globals.world);

		if (!simulation_globals.world->attached_to_map())
		{
			simulation_globals.world->attach_to_map();
		}
	}
}

void simulation_stop()
{
	match_assert(THIS_FILE, 762, game_in_progress());

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 766, simulation_globals.world);

		if (simulation_globals.world->attached_to_map() && !simulation_globals.simulation_reset_in_progress && !main_game_reset_in_progress())
		{
			simulation_globals.world->detach_from_map();
		}
	}
}

void simulation_end()
{
	simulation_abort_immediate(_simulation_abort_reason_stopped);
}

bool simulation_in_progress()
{
	bool in_progress = false;

	if (simulation_globals.initialized)
	{
		in_progress = game_in_progress();
		in_progress = in_progress && game_get_active_structure_bsp_index() != NONE;
		in_progress = in_progress && !simulation_globals.simulation_aborted;

		match_assert(THIS_FILE, 811, simulation_globals.world);
		in_progress = in_progress && simulation_globals.world->get_state() == _simulation_world_state_active;
	}

	return in_progress;
}

bool simulation_starting_up()
{
	bool starting_up = false;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 826, simulation_globals.world);
		if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
		{
			starting_up = !simulation_globals.world->is_active();
		}
	}

	return starting_up;
}

bool simulation_aborted()
{
	return simulation_globals.initialized && simulation_globals.simulation_aborted;
}

void simulation_process_input(unsigned long user_action_mask, player_action const *user_actions)
{
	match_assert(THIS_FILE, 848, simulation_globals.initialized);
	match_assert(THIS_FILE, 849, simulation_globals.world);
	match_assert(THIS_FILE, 850, game_in_progress());

	if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
	{
		simulation_globals.world->process_input(user_action_mask, user_actions);
	}
}

void simulation_process_actor_control(long simulation_actor_index, unit_control_data const *actor_control)
{
	match_assert(THIS_FILE, 866, simulation_globals.initialized);
	match_assert(THIS_FILE, 867, simulation_globals.world);
	match_assert(THIS_FILE, 868, game_in_progress());

	if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
	{
		simulation_globals.world->process_actor_control(simulation_actor_index, actor_control);
	}
}

void simulation_build_update(struct simulation_update *update)
{
	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_simulation);

	match_assert(THIS_FILE, 886, simulation_globals.initialized);
	match_assert(THIS_FILE, 887, simulation_globals.world);
	match_vassert(THIS_FILE, 888, !simulation_globals.simulation_aborted, "simulation aborted inside game update!");
	match_assert(THIS_FILE, 889, simulation_globals.world->exists());
	match_assert(THIS_FILE, 890, game_in_progress());

	match_assert(THIS_FILE, 892, update);
	csmemset(update, 0, sizeof(*update));
	simulation_globals.world->build_update(update);

	if (simulation_globals.world->is_authority() && !simulation_globals.world->is_playback())
	{
	}
	else if (simulation_globals.world->is_out_of_sync())
	{
	}
	else if (update->update_number != simulation_globals.world->get_next_update_number())
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:global: OUT OF SYNC, update number differs, update [#%d] != next [#%d]", update->update_number, simulation_globals.world->get_next_update_number()));
		simulation_globals.world->go_out_of_sync();
	}
	else if (update->verify_game_time != simulation_globals.world->get_time())
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:global: OUT OF SYNC, update time differs, update [#%d] time [%d] != local time %d", update->update_number, update->verify_game_time, simulation_globals.world->get_time()));
		simulation_globals.world->go_out_of_sync();
	}
	else if (update->verify_random_seed != get_random_seed())
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:global: OUT OF SYNC, random seed differs, update [#%d] time [%d] seed [0x%08X] (local seed [0x%08X])", update->update_number, update->verify_game_time, update->verify_random_seed, get_random_seed()));
		simulation_globals.world->go_out_of_sync();
	}

	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_simulation);
}

void simulation_build_machine_update(bool *machine_update_valid, simulation_machine_update *machine_update)
{
	match_assert(THIS_FILE, 947, simulation_globals.initialized);
	match_assert(THIS_FILE, 948, simulation_globals.world);
	match_assert(THIS_FILE, 949, simulation_globals.world->runs_simulation());
	match_assert(THIS_FILE, 950, simulation_globals.watcher);
	match_assert(THIS_FILE, 951, game_in_progress());

	simulation_globals.watcher->generate_machine_update(machine_update_valid, machine_update);
}

void simulation_build_player_updates(long *player_update_count, long maximum_player_update_count, simulation_player_update *player_updates)
{
	match_assert(THIS_FILE, 965, simulation_globals.initialized);
	match_assert(THIS_FILE, 966, simulation_globals.world);
	match_assert(THIS_FILE, 967, simulation_globals.world->runs_simulation());
	match_assert(THIS_FILE, 968, simulation_globals.watcher);
	match_assert(THIS_FILE, 969, game_in_progress());

	simulation_globals.watcher->generate_player_updates(player_update_count, maximum_player_update_count, player_updates);
}

void simulation_apply_before_game(struct simulation_update const *update)
{
	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_simulation);

	match_assert(THIS_FILE, 983, update);
	match_assert(THIS_FILE, 984, simulation_globals.initialized);
	match_assert(THIS_FILE, 985, simulation_globals.world);
	match_assert(THIS_FILE, 986, game_in_progress());

	for (long simulation_actor_index = 0; simulation_actor_index < k_network_maximum_actors_per_simulation; simulation_actor_index++)
	{
		if (TEST_FLAG(update->valid_actor_mask, simulation_actor_index) && unit_try_and_get(update->actor_unit_indices[simulation_actor_index]))
		{
			unit_control(update->actor_unit_indices[simulation_actor_index], &update->actor_control[simulation_actor_index]);
		}
	}

	if (update->machine_update_valid)
	{
		players_set_machines(update->machine_update.machine_valid_mask, update->machine_update.machine_identifiers);
	}

	for (long player_index = 0; player_index < update->player_update_count; player_index++)
	{
		if (simulation_players_apply_update(&update->player_updates[player_index]))
		{
		}
		else
		{
			simulation_fatal_error();
			break;
		}
	}

	if (update->flush_gamestate && !simulation_globals.world->is_authority())
	{
		simulation_globals.world->synchronous_gamestate_flush();
	}

	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_simulation);
}

void simulation_apply_after_game(struct simulation_update const *update)
{
}

void simulation_record_update(struct simulation_update const *update)
{
	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_simulation);

	match_assert(THIS_FILE, 1058, update);
	match_assert(THIS_FILE, 1059, simulation_globals.initialized);
	match_assert(THIS_FILE, 1060, simulation_globals.world);
	match_assert(THIS_FILE, 1061, game_in_progress());

	NETWORK_EVENT(_network_event_level_verbose, ("simulation: record update #%ld", update->update_number));

	if (simulation_globals.world->is_authority())
	{
		simulation_globals.world->distribute_update(update);
	}
	simulation_globals.world->advance_update(update);

	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_simulation);
}

void simulation_prepare_to_send()
{
	match_assert(THIS_FILE, 1091, simulation_globals.initialized);
	match_assert(THIS_FILE, 1092, simulation_globals.world);

	if (!simulation_globals.simulation_aborted && simulation_globals.world->exists() && game_in_progress())
	{
		simulation_globals.world->process_pending_updates();
	}
}

void simulation_fatal_error()
{
	match_assert(THIS_FILE, 1109, simulation_globals.initialized);

	NETWORK_EVENT(_network_event_level_error, ("simulation:global: fatal error raised at time [%d]", game_time_get()));

	simulation_globals.simulation_fatal_error = true;
}

void simulation_clear_errors()
{
	match_assert(THIS_FILE, 1120, simulation_globals.initialized);

	NETWORK_EVENT(_network_event_level_message, ("simulation:global: clearing pending errors"));

	simulation_globals.simulation_aborted = false;
	simulation_globals.simulation_fatal_error = false;
}

c_simulation_view *simulation_get_remote_view_by_channel(long channel_index)
{
	c_simulation_view *view = NULL;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1138, simulation_globals.world);
		if (simulation_globals.world->exists())
		{
			view = simulation_globals.world->get_view_by_channel(channel_index);
		}
	}

	return view;
}

void simulation_notify_channel_closure(void *simulation_context)
{
	c_simulation_view *view = (c_simulation_view *)simulation_context;

	match_assert(THIS_FILE, 1155, view!=NULL);
	view->notify_closed();
}

void simulation_add_view_to_world(long view_type, s_machine_identifier const *remote_machine_identifier, long remote_machine_index, char const *remote_machine_name)
{
	c_simulation_view *view;
	c_simulation_distributed_view *distributed_view;
	long view_datum_index = network_memory_allocate_simulation_view(&view, &distributed_view);

	if (view_datum_index != NONE)
	{
		match_assert(THIS_FILE, 1175, view);
		match_assert(THIS_FILE, 1176, simulation_globals.world);

		view->initialize_view(view_datum_index, view_type, distributed_view, remote_machine_identifier, remote_machine_index, remote_machine_name);
		view->attach_to_world(simulation_globals.world);
	}
}

void simulation_remove_view_from_world(c_simulation_view *view)
{
	if (view)
	{
		if (view->exists())
		{
			if (view->get_observer_channel() != NONE)
			{
				view->detach_observer_channel();
			}

			if (view->get_world())
			{
				view->detach_from_world();
			}

			view->destroy_view();
		}

		network_memory_delete_simulation_view(view);
	}
}

bool simulation_update_write_to_buffer(struct simulation_update const *update, long buffer_size, byte *buffer, long *out_update_length)
{
	c_bitstream encoded_update(buffer, buffer_size);
	bool success = false;

	match_assert(THIS_FILE, 1224, update);
	match_assert(THIS_FILE, 1225, buffer);
	match_assert(THIS_FILE, 1226, out_update_length);

	encoded_update.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	simulation_update_encode(&encoded_update, update);
	*out_update_length = (encoded_update.get_space_used_in_bits() + 7) / 8;
	encoded_update.finish_writing(NULL);

	if (encoded_update.begin_consistency_check())
	{
		struct simulation_update decoded_update;

		csmemset(&decoded_update, 0, sizeof(decoded_update));
		if (simulation_update_decode(&encoded_update, &decoded_update))
		{
			encoded_update.finish_consistency_check();
			if (simulation_update_compare(update, &decoded_update))
			{
				success = true;
			}
		}
	}
	else
	{
		success = true;
	}

	return success;
}

bool simulation_update_read_from_buffer(struct simulation_update *update, long buffer_size, byte const *buffer)
{
	c_bitstream decoded_update((byte *)buffer, buffer_size);
	bool success = false;

	match_assert(THIS_FILE, 1270, update);
	match_assert(THIS_FILE, 1271, buffer);

	csmemset(update, 0, sizeof(*update));
	decoded_update.begin_reading();
	if (simulation_update_decode(&decoded_update, update))
	{
		decoded_update.finish_reading();
		success = true;
	}

	return success;
}

bool simulation_get_machine_is_host(s_machine_identifier const *machine_identifier)
{
	match_assert(THIS_FILE, 1291, simulation_globals.watcher);

	return simulation_globals.watcher->get_machine_is_host(machine_identifier);
}

bool simulation_get_machine_connectivity(s_machine_identifier const *machine_identifier)
{
	match_assert(THIS_FILE, 1299, simulation_globals.watcher);

	return simulation_globals.watcher->get_machine_connectivity(machine_identifier);
}

bool simulation_get_machine_active_in_game(s_machine_identifier const *machine_identifier)
{
	bool active = false;

	match_assert(THIS_FILE, 1309, machine_identifier);

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1313, simulation_globals.world);
		if (simulation_globals.world->exists())
		{
			s_machine_identifier local_machine_identifier;

			match_assert(THIS_FILE, 1319, simulation_globals.world->is_authority());
			simulation_globals.world->get_machine_identifier(&local_machine_identifier);
			if (csmemcmp(machine_identifier, &local_machine_identifier, sizeof(s_machine_identifier)) == 0)
			{
				active = true;
			}
			else
			{
				c_simulation_view *view = simulation_globals.world->get_client_view_by_machine_identifier(machine_identifier);
				if (view)
				{
					active = view->active();
				}
			}
		}
	}
	else
	{
		active = true;
	}

	return active;
}

bool simulation_get_machine_bandwidth_event_counters(s_machine_identifier const *machine_identifier, long bandwidth_event_type_count, long *bandwidth_event_counters)
{
	bool success = false;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1362, simulation_globals.world);
		if (simulation_globals.world->exists())
		{
			c_simulation_view *view = simulation_globals.world->get_client_view_by_machine_identifier(machine_identifier);
			if (view != NULL && view->observer_channel_get_bandwidth_event_counters(bandwidth_event_type_count, bandwidth_event_counters))
			{
				success = true;
			}
		}
	}

	return success;
}

bool simulation_boot_machine(s_machine_identifier const *machine_identifier, bool notify)
{
	match_assert(THIS_FILE, 1383, machine_identifier);

	return simulation_globals.watcher->boot_machine(machine_identifier, notify);
}

void simulation_debug_render()
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1672, simulation_globals.world);
		simulation_globals.world->debug_render();
	}
}

void simulation_describe_status(char *buffer, long buffer_length)
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1686, simulation_globals.watcher);
		simulation_globals.watcher->describe_status(buffer, buffer_length);
	}
	else
	{
		csstrnzcpy(buffer, "", buffer_length);
	}
}

e_simulation_status simulation_get_status()
{
	e_simulation_status status = _simulation_state_unknown;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1704, simulation_globals.watcher);
		status = simulation_globals.watcher->describe_status_simple();
	}

	return status;
}

bool simulation_update_player_netdebug_data(long player_index, s_simulation_player_netdebug_data *netdebug_data)
{
	bool updated = false;

	match_assert(THIS_FILE, 1755, netdebug_data);

	if (simulation_globals.initialized)
	{
		player_datum *player = player_get(player_index);
		s_simulation_player_netdebug_data previous_data = *netdebug_data;

		csmemset(netdebug_data, 0, sizeof(s_simulation_player_netdebug_data));
		if (!TEST_FLAG(player->flags, _player_left_game_bit))
		{
			s_machine_identifier const *machine_identifier = players_get_machine_identifier(player->machine_index);
			long simulation_machine_index = simulation_globals.watcher->get_machine_index_by_identifier(machine_identifier);

			if (simulation_machine_index != NONE && simulation_globals.world->is_authority())
			{
				if (simulation_machine_index == simulation_globals.world->get_machine_index())
				{
					{
						c_network_observer *observer = simulation_globals.watcher->get_observer();
						long estimated_bps;
						bool estimate_valid;
						long maximum_throughput_bps;
						long congestion_bps;
						real transmission_rate;
						long transmission_bps;

						netdebug_data->is_host = true;
						if (observer)
						{
							if (observer->get_global_status(&estimated_bps, &estimate_valid, &maximum_throughput_bps, &congestion_bps, &transmission_rate, &transmission_bps))
							{
								netdebug_data->host_estimated_bps = estimated_bps * 10 / 1024;
								netdebug_data->host_transmission_rate = real_to_long_round(10.0f * transmission_rate);
								netdebug_data->host_transmission_bps = transmission_bps * 10 / 1024;
							}
						}
					}

					{
						long client_count = 0;
						long client_rtt_msec[k_network_maximum_machines_per_session];
						long client_packet_rate[k_network_maximum_machines_per_session];
						long client_bandwidth_bps[k_network_maximum_machines_per_session];
						long client_packet_loss[k_network_maximum_machines_per_session];
						s_simulation_world_view_iterator iterator;
						c_simulation_view *client_view;

						simulation_globals.world->iterator_begin(&iterator, UNSIGNED_LONG_MAX);
						while (simulation_globals.world->iterator_next(&iterator, &client_view))
						{
							match_assert(THIS_FILE, 1817, client_count<k_network_maximum_machines_per_session);
							if (simulation_get_view_netdebug_data(client_view, &client_rtt_msec[client_count], &client_packet_rate[client_count], &client_bandwidth_bps[client_count], &client_packet_loss[client_count]))
							{
								client_count++;
							}
						}

						if (client_count > 0)
						{
							netdebug_data->client_rtt_msec = network_bandwidth_compute_average(client_count, client_rtt_msec);
							netdebug_data->client_packet_rate = network_bandwidth_compute_average(client_count, client_packet_rate);
							netdebug_data->client_bandwidth_bps = network_bandwidth_compute_average(client_count, client_bandwidth_bps);
							netdebug_data->client_packet_loss = network_bandwidth_compute_average(client_count, client_packet_loss);
						}
					}
				}
				else
				{
					c_simulation_view *view = simulation_globals.world->get_client_view_by_machine_index(simulation_machine_index);
					long client_rtt_msec;
					long client_packet_rate;
					long client_bandwidth_bps;
					long client_packet_loss;

					if (simulation_get_view_netdebug_data(view, &client_rtt_msec, &client_packet_rate, &client_bandwidth_bps, &client_packet_loss))
					{
						netdebug_data->client_rtt_msec = client_rtt_msec;
						netdebug_data->client_packet_rate = client_packet_rate;
						netdebug_data->client_bandwidth_bps = client_bandwidth_bps;
						netdebug_data->client_packet_loss = client_packet_loss;
					}
				}
			}
		}

		updated = csmemcmp(&previous_data, netdebug_data, sizeof(s_simulation_player_netdebug_data)) != 0;
	}

	return updated;
}

bool simulation_format_player_netdebug_data(long player_index, s_simulation_player_netdebug_data const *netdebug_data, long *filled_bar_count)
{
	bool display_status = false;
	long bar_count = g_network_configuration.simulation.netdebug.bar_maximum_count;

	match_assert(THIS_FILE, 1869, netdebug_data);

	if (simulation_globals.initialized && simulation_globals.watcher->in_online_networked_session())
	{
		display_status = true;
	}

	for (long axis_index = 0; axis_index < NUMBEROF(g_network_configuration.simulation.netdebug.axis_bounds); axis_index++)
	{
		long const *axis_bounds = g_network_configuration.simulation.netdebug.axis_bounds[axis_index];
		real axis_value;
		real axis_strength;

		switch (axis_index)
		{
		case _simulation_netdebug_axis_round_trip_time:
			axis_value = (real)netdebug_data->client_rtt_msec;
			break;
		case _simulation_netdebug_axis_packet_rate:
			axis_value = (real)netdebug_data->client_packet_rate / 10.0f;
			break;
		case _simulation_netdebug_axis_bandwidth_bps:
			axis_value = ((real)netdebug_data->client_bandwidth_bps / 10.0f) * 1024.0f;
			break;
		case _simulation_netdebug_axis_packet_loss:
			axis_value = (real)netdebug_data->client_packet_loss;
			break;
		default:
			match_unreachable(THIS_FILE, 1910);
			break;
		}

		if (axis_bounds[0] > axis_bounds[1])
		{
			if (axis_value >= (real)axis_bounds[0])
			{
				axis_strength = 1.0f;
			}
			else if (axis_value <= (real)axis_bounds[1])
			{
				axis_strength = 0.0f;
			}
			else
			{
				axis_strength = (axis_value - (real)axis_bounds[1]) / (real)(axis_bounds[0] - axis_bounds[1]);
			}
		}
		else
		{
			if (axis_value <= (real)axis_bounds[0])
			{
				axis_strength = 1.0f;
			}
			else if (axis_value >= (real)axis_bounds[1])
			{
				axis_strength = 0.0f;
			}
			else
			{
				axis_strength = ((real)axis_bounds[1] - axis_value) / (real)(axis_bounds[1] - axis_bounds[0]);
			}
		}

		long axis_bars = real_to_long_round((real)(g_network_configuration.simulation.netdebug.bar_maximum_count - 1) * axis_strength) + 1;
		bar_count = MIN(bar_count, axis_bars);
	}

	match_assert(THIS_FILE, 1953, filled_bar_count);
	*filled_bar_count = bar_count;

	return display_status;
}

/* ---------- private code */

static void simulation_abort_immediate(e_simulation_abort_reason abort_reason)
{
	match_assert(THIS_FILE, 1394, abort_reason>=0&&abort_reason<k_simulation_abort_reason_count);

	match_assert(THIS_FILE, 1396, simulation_globals.initialized);
	match_assert(THIS_FILE, 1397, simulation_globals.world);

	if (simulation_globals.world->exists() && !simulation_globals.simulation_aborted)
	{
		NETWORK_EVENT(abort_reason != _simulation_abort_reason_stopped ? _network_event_level_error : _network_event_level_message, ("simulation:global: simulation aborted, reason='%s', at time [#%d]", g_simulation_abort_reason_strings[abort_reason], game_time_get()));

		simulation_globals.simulation_aborted = true;
		simulation_globals.simulation_aborted_timestamp = network_time_get();
		simulation_globals.world->change_state_dead();
	}
}

static void simulation_reset_immediate()
{
	bool success = true;

	match_assert(THIS_FILE, 1427, simulation_globals.initialized);
	match_assert(THIS_FILE, 1428, simulation_globals.simulation_reset_pending);
	match_assert(THIS_FILE, 1429, !simulation_globals.simulation_reset_in_progress);

	simulation_globals.simulation_reset_in_progress = true;

	NETWORK_EVENT(_network_event_level_message, ("simulation: resetting game world"));

	match_assert(THIS_FILE, 1436, simulation_globals.world);
	simulation_globals.world->reset_world();
	main_game_reset_map();

	simulation_globals.simulation_reset_pending = false;
	simulation_globals.simulation_reset_in_progress = false;

	if (!success)
	{
		NETWORK_EVENT(_network_event_level_critical, ("simulation: unable to reset game world"));

		simulation_abort_immediate(_simulation_abort_reason_reset_failed);
	}
}

static bool simulation_get_view_netdebug_data(c_simulation_view *view, long *rtt_msec, long *packet_rate, long *bandwidth_bps, long *packet_loss)
{
	c_network_observer *observer = simulation_globals.watcher->get_observer();
	bool retrieved_data = false;

	match_assert(THIS_FILE, 1721, rtt_msec);
	match_assert(THIS_FILE, 1722, packet_rate);
	match_assert(THIS_FILE, 1723, bandwidth_bps);
	match_assert(THIS_FILE, 1724, packet_loss);

	if (view && observer)
	{
		long observer_index = view->get_observer_channel();
		long current_rtt_msec;
		real current_packet_rate;
		long current_throughput_bps;
		long current_packet_loss_percentage;

		if (observer->get_simple_status(observer_index, &current_rtt_msec, &current_packet_rate, &current_throughput_bps, &current_packet_loss_percentage))
		{
			*rtt_msec = current_rtt_msec;
			*packet_rate = real_to_long_round(10.0f * current_packet_rate);
			*bandwidth_bps = current_throughput_bps * 10 / 1024;
			*packet_loss = real_to_long_round((real)current_packet_loss_percentage);
			retrieved_data = true;
		}
	}

	return retrieved_data;
}

static void simulation_status_lines_update()
{
	if (g_simulation_status_world && simulation_globals.initialized)
	{
		s_status_line *line = &g_simulation_world_status_line;
		c_simulation_world *world = simulation_globals.world;

		match_assert(THIS_FILE, 1970, world);
		if (world->exists())
		{
			long world_type = world->get_world_type();
			long world_state = world->get_state();
			char textbuf[256];

			line->flags.set(_status_line_inhibit_drawing_bit, false);
			line->flags.set(_status_line_left_justify_bit, true);
			csnzprintf(textbuf, sizeof(textbuf), "%s", c_simulation_world::get_type_string(world_type));

			if (world_state == _simulation_world_state_joining)
			{
				long join_time_elapsed;
				long join_time_to_abort;
				long join_attempt_count;
				long join_attempt_maximum;
				long join_client_establishing_count;
				long join_client_waiting_count;
				long join_client_joining_count;
				long join_client_complete_count;
				long join_client_total_count;
				long join_time_to_failure;

				world->get_join_status(&join_time_elapsed, &join_time_to_abort, &join_attempt_count, &join_attempt_maximum, &join_client_establishing_count, &join_client_waiting_count, &join_client_joining_count, &join_client_complete_count, &join_client_total_count, &join_time_to_failure);
				csnzappendf(textbuf, sizeof(textbuf), " %s@%d", c_simulation_world::get_state_string(world_state), join_time_elapsed);
				if (world->is_authority())
				{
					csnzappendf(textbuf, sizeof(textbuf), " cli-%d/%d/%d/%d/%d", join_client_establishing_count, join_client_waiting_count, join_client_joining_count, join_client_complete_count, join_client_total_count);
				}
			}
			else if (world_state == _simulation_world_state_disconnected)
			{
				long time_elapsed;
				long time_to_failure;

				world->get_disconnected_status(&time_elapsed, &time_to_failure);
				csnzappendf(textbuf, sizeof(textbuf), " %s@%d", c_simulation_world::get_state_string(world_state), time_elapsed);
			}
			else
			{
				csnzappendf(textbuf, sizeof(textbuf), " %s", c_simulation_world::get_state_string(world_state));
			}

			{
				long failure_count;
				long failure_timeout;

				if (world->get_failure_status(&failure_count, &failure_timeout))
				{
					csnzappendf(textbuf, sizeof(textbuf), " fail-%d time-%d", failure_count, failure_timeout);
				}
			}

			csnzappendf(textbuf, sizeof(textbuf), " %d view%s", world->get_view_count(), world->get_view_count() == 1 ? "" : "s");

			if (!world->runs_simulation())
			{
				long next_update_dequeue;
				long last_update_received;

				world->get_update_queue_status(&next_update_dequeue, &last_update_received);
				csnzappendf(textbuf, sizeof(textbuf), " upd %d/%d", next_update_dequeue, last_update_received);
			}

			if (world_type == _simulation_world_type_synchronous_client)
			{
				long gamestate_write_progress;

				world->get_synchronous_client_status(&gamestate_write_progress);
				if (gamestate_write_progress != NONE)
				{
					csnzappendf(textbuf, sizeof(textbuf), " gs%.1fk", gamestate_write_progress / 1024.0f);
				}
			}

			line->text.print("world: %s", textbuf);
		}
		else
		{
			line->flags.set(_status_line_inhibit_drawing_bit, true);
		}
	}

	if (g_simulation_status_views && simulation_globals.initialized)
	{
		for (long view_index = 0; view_index < k_simulation_world_maximum_views; view_index++)
		{
			s_status_line *line = &g_simulation_view_status_lines[view_index];
			s_status_line *send_line = &g_simulation_view_send_status_lines[view_index];

			line->flags.set(_status_line_inhibit_drawing_bit, true);
			send_line->flags.set(_status_line_inhibit_drawing_bit, true);
		}

		if (simulation_globals.world->exists())
		{
			s_simulation_world_view_iterator iterator;
			c_simulation_view *view;

			match_assert(THIS_FILE, 2057, simulation_globals.world);
			simulation_globals.world->iterator_begin(&iterator, UNSIGNED_LONG_MAX);
			while (simulation_globals.world->iterator_next(&iterator, &view))
			{
				long view_index = view->get_world_view_index();
				long view_type = view->view_type();
				s_status_line *line = &g_simulation_view_status_lines[view_index];
				s_status_line *send_line = &g_simulation_view_send_status_lines[view_index];
				s_simulation_view_statistics statistics;
				char textbuf[256];

				match_assert(THIS_FILE, 2091, view_index>=0 && view_index<k_simulation_world_maximum_views);

				line->flags.set(_status_line_inhibit_drawing_bit, false);
				line->flags.set(_status_line_left_justify_bit, true);
				send_line->flags.set(_status_line_inhibit_drawing_bit, false);
				send_line->flags.set(_status_line_left_justify_bit, true);

				view->get_statistics(&statistics);
				csnzprintf(textbuf, sizeof(textbuf), "%s mode%d/%d remote%d/%d", c_simulation_view::get_type_string(view_type), view->get_view_establishment_mode(), view->get_view_establishment_identifier(), view->get_remote_establishment_mode(), view->get_remote_establishment_identifier());
				line->text.print("view %s: %s", view->get_view_description(), textbuf);
				send_line->text.print("events%d/%d/%d updates%d/%d creations%d/%d deletions%d/%d",
					statistics.event.events_pending,
					statistics.event.events_in_transit,
					statistics.event.events_sent,
					statistics.entity.updates_pending,
					statistics.entity.updates_sent,
					statistics.entity.creations_pending,
					statistics.entity.creations_sent,
					statistics.entity.deletions_pending,
					statistics.entity.deletions_sent);
			}
		}
	}
}

static void simulation_test_update()
{
	if (g_simulation_bandwidth_eater > 0)
	{
		for (long event_index = 0; event_index < g_simulation_bandwidth_eater; event_index++)
		{
			s_game_engine_event_data test_event;

			game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_unused1, &test_event);
			simulation_action_multiplayer_event(&test_event);
		}
	}
}
