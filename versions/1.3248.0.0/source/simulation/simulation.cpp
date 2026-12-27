#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation.cpp"

enum e_simulation_abort_reason
{
	_simulation_abort_reason_exiting_in_game = 0,
	_simulation_abort_reason_failed_to_find_next_map,
	_simulation_abort_reason_reset_failed,
	_simulation_abort_reason_fatal_error,
	_simulation_abort_reason_lost_connection,
	_simulation_abort_reason_out_of_sync,
	_simulation_abort_reason_film_ended,
	_simulation_abort_reason_film_playback_error,
	_simulation_abort_reason_booted,
	_simulation_abort_reason_banned,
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
	bool simulation_reset_in_progress;
	bool gamestate_load_in_progress;
	bool recording_film;
	bool save_and_exit_pending;
	c_simulation_world *world;
	c_simulation_watcher *watcher;
	c_simulation_type_collection *type_collection;
};

/* ---------- prototypes */

void simulation_clear_errors();
void simulation_describe_status(char *buffer, long buffer_length);

/* ---------- globals */

char const *g_simulation_abort_reason_strings[k_simulation_abort_reason_count] =
{
	"exiting-in-game",
	"failed-to-find-next-map",
	"reset-failed",
	"fatal-error",
	"lost-connection",
	"out-of-sync",
	"film-ended",
	"film-playback-error",
	"booted",
	"banned"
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

void simulation_notify_gamestate_flush(long game_state_proc_flags)
{
	if (simulation_globals.initialized && !TEST_FLAG(game_state_proc_flags, _dont_rebuild_havok_bit))
	{
		match_assert(THIS_FILE, 585, simulation_globals.world);
		simulation_globals.world->notify_gamestate_flush();
	}
}

c_simulation_world *simulation_get_world()
{
	match_assert(THIS_FILE, 673, simulation_globals.initialized);
	match_assert(THIS_FILE, 674, simulation_globals.world);
	match_assert(THIS_FILE, 675, simulation_globals.world->exists());

	return simulation_globals.world;
}

c_simulation_type_collection *simulation_get_type_collection()
{
	match_assert(THIS_FILE, 695, simulation_globals.initialized);
	match_assert(THIS_FILE, 696, simulation_globals.type_collection);

	return simulation_globals.type_collection;
}

bool simulation_aborted()
{
	return simulation_globals.initialized && simulation_globals.simulation_aborted;
}

void simulation_process_input(unsigned long user_action_mask, player_action const *user_actions)
{
	match_assert(THIS_FILE, 1001, simulation_globals.initialized);
	match_assert(THIS_FILE, 1002, simulation_globals.world);
	match_assert(THIS_FILE, 1003, game_in_progress());

	if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
	{
		simulation_globals.world->process_input(user_action_mask, user_actions);
	}
}

void simulation_process_actor_control(long simulation_actor_index, unit_control_data const *actor_control)
{
	match_assert(THIS_FILE, 1019, simulation_globals.initialized);
	match_assert(THIS_FILE, 1020, simulation_globals.world);
	match_assert(THIS_FILE, 1021, game_in_progress());

	if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
	{
		simulation_globals.world->process_actor_control(simulation_actor_index, actor_control);
	}
}

void simulation_fatal_error()
{
	match_assert(THIS_FILE, 1379, simulation_globals.initialized);

	NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: fatal error raised at time [%d]", game_time_get()));

	simulation_globals.simulation_fatal_error = true;
}

void simulation_clear_errors()
{
	match_assert(THIS_FILE, 1390, simulation_globals.initialized);

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:global: clearing pending errors"));

	simulation_globals.simulation_aborted = false;
	simulation_globals.simulation_fatal_error = false;
}

c_simulation_view *simulation_get_remote_view_by_channel(long channel_index)
{
	c_simulation_view *view = NULL;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1408, simulation_globals.world);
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

	match_assert(THIS_FILE, 1425, view!=NULL);
	view->notify_closed();
}

void simulation_add_view_to_world(long view_type, s_machine_identifier const *remote_machine_identifier, long remote_machine_index, char const *remote_machine_name)
{
	c_simulation_view *view;
	c_simulation_distributed_view *distributed_view;
	long view_datum_index = network_memory_allocate_simulation_view(&view, &distributed_view);

	if (view_datum_index != NONE)
	{
		match_assert(THIS_FILE, 1445, view);
		match_assert(THIS_FILE, 1446, simulation_globals.world);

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

bool simulation_get_machine_is_host(s_machine_identifier const *machine_identifier)
{
	match_assert(THIS_FILE, 1595, simulation_globals.watcher);

	return simulation_globals.watcher->get_machine_is_host(machine_identifier);
}

bool simulation_get_machine_connectivity(s_machine_identifier const *machine_identifier)
{
	match_assert(THIS_FILE, 1603, simulation_globals.watcher);

	return simulation_globals.watcher->get_machine_connectivity(machine_identifier);
}

/* Only game_results.cpp asks for it, the name is ours. */
bool simulation_get_machine_bandwidth_events(s_machine_identifier const *machine_identifier, long bandwidth_event_type_count, long *bandwidth_event_counters)
{
	bool success = false;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1666, simulation_globals.world);
		if (simulation_globals.world->exists())
		{
			c_simulation_view *view = simulation_globals.world->get_client_view_by_machine_identifier(machine_identifier);

			if (view && view->get_bandwidth_events(bandwidth_event_type_count, bandwidth_event_counters))
			{
				success = true;
			}
		}
	}

	return success;
}

void simulation_debug_render()
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 2122, simulation_globals.world);
		simulation_globals.world->debug_render();
	}
}

void simulation_describe_status(char *buffer, long buffer_length)
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 2136, simulation_globals.watcher);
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
		match_assert(THIS_FILE, 2154, simulation_globals.watcher);
		status = simulation_globals.watcher->describe_status_simple();
	}

	return status;
}

void simulation_abort_immediate(e_simulation_abort_reason abort_reason);

void simulation_end(long reason)
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation: ending simulation [reason %d]", reason));
	simulation_abort_immediate(static_cast<e_simulation_abort_reason>(reason));
}

void simulation_update_dispose(struct simulation_update *update)
{
	match_assert(THIS_FILE, 1146, update);
	c_simulation_world::dispose_update(update);
}

void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_profile_section_scoped
{
public:
	explicit c_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_profile_section_scoped()
	{
		profile_exit();
	}
};

void simulation_build_machine_update(bool *machine_update_valid, simulation_machine_update *machine_update)
{
	c_profile_section_scoped profile(L"sim_build_machine_update");

	match_assert(THIS_FILE, 1159, simulation_globals.initialized);
	match_assert(THIS_FILE, 1160, simulation_globals.world);
	match_assert(THIS_FILE, 1161, simulation_globals.world->runs_simulation());
	match_assert(THIS_FILE, 1162, simulation_globals.watcher);
	match_assert(THIS_FILE, 1163, game_in_progress());
	simulation_globals.watcher->generate_machine_update(machine_update_valid, machine_update);
}

void simulation_queue_player_update(simulation_player_update const *player_update);

void simulation_build_player_updates()
{
	long player_update_count = 0;
	simulation_player_update player_updates[k_maximum_simulation_player_updates];

	match_assert(THIS_FILE, 1177, simulation_globals.initialized);
	match_assert(THIS_FILE, 1178, simulation_globals.world);
	match_assert(THIS_FILE, 1179, simulation_globals.world->runs_simulation());
	match_assert(THIS_FILE, 1180, simulation_globals.watcher);
	match_assert(THIS_FILE, 1181, game_in_progress());
	simulation_globals.watcher->generate_player_updates(&player_update_count, NUMBEROF(player_updates), player_updates);
	for (long i = 0; i < player_update_count; i++)
	{
		simulation_queue_player_update(&player_updates[i]);
	}
}

bool simulation_save_and_exit_pending()
{
	return simulation_globals.save_and_exit_pending;
}

void simulation_set_save_and_exit_pending(bool pending)
{
	simulation_globals.save_and_exit_pending = pending;
}

void players_notify_simulation_going_active();

void simulation_notify_going_active()
{
	if (game_is_campaign() && game_is_cooperative())
	{
		players_notify_simulation_going_active();
	}
}

void simulation_notify_reset_complete()
{
	if (!game_is_playback())
	{
		match_assert(THIS_FILE, 398, simulation_globals.simulation_reset_in_progress);
		if (simulation_globals.world->is_authority())
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation: not calling send_player_acknowledgements() on reset complete as we have become the authority"));
		}
		else
		{
			simulation_globals.world->send_player_acknowledgements(true);
		}
	}
	simulation_globals.simulation_reset_in_progress = false;
}

void simulation_queue_game_global_event(long event_type);
void simulation_queue_gamestates_delete_insert(c_static_flags<2048> const *gamestate_clear_data);
void simulation_gamestate_entities_build_delete_flags(c_static_flags<2048> *flags);
static void simulation_reset_immediate();

bool simulation_reset_in_progress()
{
	return simulation_globals.simulation_reset_in_progress;
}

void simulation_reset()
{
	match_assert(THIS_FILE, 355, simulation_globals.world);
	match_assert(THIS_FILE, 356, !simulation_globals.world->is_authority());

	if (simulation_globals.simulation_in_initial_state)
	{
		simulation_globals.simulation_in_initial_state = false;
	}
	else
	{
		simulation_reset_immediate();
	}
}

static void simulation_reset_immediate()
{
	match_assert(THIS_FILE, 1786, simulation_globals.initialized);
	if (simulation_globals.simulation_reset_in_progress)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation: calling simulation_reset_immediate() with a simulation reset already in progress"));
	}
	simulation_globals.simulation_reset_in_progress = true;

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation: resetting simulation world"));
	match_assert(THIS_FILE, 1798, simulation_globals.world);
	simulation_globals.world->reset_world();
	if (simulation_globals.world->runs_simulation())
	{
		simulation_queue_game_global_event(4);
		c_static_flags<2048> gamestate_clear_data;
		simulation_gamestate_entities_build_delete_flags(&gamestate_clear_data);
		simulation_queue_gamestates_delete_insert(&gamestate_clear_data);
		simulation_queue_game_global_event(6);
	}
	else
	{
		simulation_globals.simulation_reset_in_progress = false;
	}
}

void simulation_gamestate_entities_dispose();
void s3d_film_start();
void s3d_film_stop();

c_simulation_world *simulation_try_and_get_world()
{
	c_simulation_world *world = NULL;
	if (simulation_globals.initialized && simulation_globals.world && simulation_globals.world->exists())
	{
		world = simulation_globals.world;
	}
	return world;
}

void simulation_dispose()
{
	simulation_gamestate_entities_dispose();
	if (simulation_globals.initialized)
	{
		simulation_globals.world = NULL;
		simulation_globals.watcher = NULL;
		simulation_globals.type_collection = NULL;
		simulation_globals.initialized = false;
	}
}

void simulation_invalidate()
{
	simulation_globals.simulation_in_initial_state = false;
}

void simulation_prepare_to_load_saved_game(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 433, simulation_globals.initialized);

	simulation_globals.gamestate_load_in_progress = true;
}

void simulation_notify_players_created()
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 599, simulation_globals.watcher);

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
		match_assert(THIS_FILE, 623, simulation_globals.world);

		if (simulation_globals.gamestate_load_in_progress)
		{
		}
		else if (simulation_globals.world->is_playback())
		{
		}
		else
		{
			simulation_globals.world->create_player(player_index, game_simulation_get());
		}
	}
}

void simulation_player_left_game(long player_index)
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 647, simulation_globals.world);

		if (simulation_globals.gamestate_load_in_progress)
		{
		}
		else if (simulation_globals.world->is_playback())
		{
		}
		else if (!simulation_globals.world->player_exists(player_index, NULL))
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation: player %d does not have a simulation player to delete, not deleting", player_index));
		}
		else
		{
			simulation_globals.world->delete_player(player_index);
		}
	}
}

void simulation_start()
{
	match_assert(THIS_FILE, 871, game_in_progress());

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 875, simulation_globals.world);

		if (!simulation_globals.world->attached_to_map())
		{
			simulation_globals.world->attach_to_map();
		}
	}
	s3d_film_start();
}

void simulation_stop()
{
	match_assert(THIS_FILE, 891, game_in_progress());

	s3d_film_stop();
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 897, simulation_globals.world);

		if (simulation_globals.world->attached_to_map() && !simulation_globals.simulation_reset_in_progress && !main_game_reset_in_progress())
		{
			simulation_globals.world->detach_from_map();
		}
	}
}

bool simulation_starting_up()
{
	bool starting_up = false;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 960, simulation_globals.world);
		if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
		{
			starting_up = !simulation_globals.world->is_active() || game_time_get() < 10;
		}
	}

	return starting_up;
}

bool simulation_startup_delayed()
{
	bool starting_up = false;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 978, simulation_globals.world);
		if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
		{
			starting_up = !simulation_globals.world->is_active() && game_time_get() > 300;
		}
	}

	return starting_up;
}

bool simulation_boot_machine(s_machine_identifier const *machine_identifier, bool notify, long reason)
{
	match_assert(THIS_FILE, 1690, machine_identifier);

	if (game_is_playback())
		return true;
	return simulation_globals.watcher->boot_machine(machine_identifier, notify, reason);
}

#undef memset
bool simulation_update_read_from_buffer(struct simulation_update *update, long buffer_size, byte const *buffer)
{
	c_bitstream decoded_update((byte *)buffer, buffer_size);
	bool success = false;

	match_assert(THIS_FILE, 1570, update);
	match_assert(THIS_FILE, 1571, buffer);

	memset(update, 0, sizeof(*update));
	decoded_update.begin_reading();
	if (!simulation_update_decode(&decoded_update, update))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation: failed to read simulation update, decode failed"));
	}
	else
	{
		decoded_update.finish_reading();
		success = true;
	}

	return success;
}

bool simulation_update_write_to_buffer(struct simulation_update const *update, long buffer_size, byte *buffer, long *out_update_length)
{
	c_bitstream encoded_update(buffer, buffer_size);
	bool success = false;

	match_assert(THIS_FILE, 1495, update);
	match_assert(THIS_FILE, 1496, buffer);
	match_assert(THIS_FILE, 1497, out_update_length);

	encoded_update.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	simulation_update_encode(&encoded_update, update);
	encoded_update.finish_writing(NULL);
	long encoded_length = (encoded_update.get_space_used_in_bits() + 7) / 8;

	if (encoded_update.overflowed())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation: simulation update encode overflowed [size %d]", encoded_length));
		match_vassert(THIS_FILE, 1512, false, "simulation_update_write_to_buffer() overflowed");
	}
	else if (encoded_update.begin_consistency_check())
	{
		struct simulation_update decoded_update;
		memset(&decoded_update, 0, sizeof(decoded_update));
		if (simulation_update_decode(&encoded_update, &decoded_update))
		{
			encoded_update.finish_consistency_check();
			if (!simulation_update_compare(update, &decoded_update))
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation: simulation update invalid, simulation_update_compare failed for consistency check (simulation_update_write_to_buffer)"));
				match_vassert(THIS_FILE, 1529, false, "simulation update decoded to different byte pattern");
			}
			else
			{
				success = true;
			}

			decoded_update.bookkeeping_simulation_queue.dispose();
			decoded_update.game_simulation_queue.dispose();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation: failed to decode simulation update for consistency check (simulation_update_write_to_buffer)"));
			match_vassert(THIS_FILE, 1544, false, "simulation update failed to decode");
		}
	}
	else
	{
		success = true;
	}

	if (success)
		*out_update_length = encoded_length;
	return success;
}

bool simulation_record_film_update(struct simulation_update const *update);

void simulation_record_update(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 1327, update);
	match_assert(THIS_FILE, 1328, simulation_globals.initialized);
	match_assert(THIS_FILE, 1329, simulation_globals.world);
	match_assert(THIS_FILE, 1330, game_in_progress());

	if (simulation_globals.recording_film)
	{
		simulation_record_film_update(update);
	}

	if (simulation_globals.world->is_authority())
	{
		simulation_globals.world->distribute_update(update);
	}
	simulation_globals.world->advance_update(update);
}

void simulation_prepare_to_send()
{
	match_assert(THIS_FILE, 1360, simulation_globals.initialized);
	match_assert(THIS_FILE, 1361, simulation_globals.world);

	if (!simulation_globals.simulation_aborted && simulation_globals.world->exists() && game_in_progress())
	{
		simulation_globals.world->process_pending_updates();
		simulation_globals.world->send_synchronous_updates();
	}
}


void objects_process_pending_deletions();

void simulation_apply_before_game(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 1203, update);
	match_assert(THIS_FILE, 1204, simulation_globals.initialized);
	match_assert(THIS_FILE, 1205, simulation_globals.world);
	match_assert(THIS_FILE, 1206, game_in_progress());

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

	c_data_iterator<player_datum> iterator;
	iterator.begin(player_data);
	while (iterator.next())
	{
		long player_index = iterator.get_index();
		long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
		if (update->valid_player_prediction_mask.test(player_absolute_index))
		{
			simulation_game_process_player_prediction(player_index, &update->player_prediction[player_absolute_index]);
		}
	}

	c_simulation_world::apply_simulation_queue(&update->bookkeeping_simulation_queue);
	if (update->game_simulation_queue.queued_count() > 0)
	{
		match_assert(THIS_FILE, 1263, update->game_simulation_queue.queued_size_in_bytes() > 0);
		match_assert(THIS_FILE, 1264, update->flags.test(_simulation_update_simulation_in_progress_bit) || update->flags.test(_simulation_update_game_simulation_queue_requires_application_bit));

		c_simulation_world::apply_simulation_queue(&update->game_simulation_queue);
		if (!update->flags.test(_simulation_update_simulation_in_progress_bit))
		{
			objects_process_pending_deletions();
		}
	}
	else
	{
		match_assert(THIS_FILE, 1293, update->game_simulation_queue.queued_size_in_bytes() == 0);
	}
}

void game_results_set_game_end_reason(long reason);
void *shell_get_game_engine();
void shell_set_restart_override(long reason, void *data);

void simulation_abort_immediate(e_simulation_abort_reason abort_reason)
{
	match_assert(THIS_FILE, 1710, abort_reason>=0&&abort_reason<k_simulation_abort_reason_count);
	match_assert(THIS_FILE, 1712, simulation_globals.initialized);
	match_assert(THIS_FILE, 1713, simulation_globals.world);

	if (simulation_globals.world->exists() && !simulation_globals.simulation_aborted)
	{
		NETWORK_EVENT(abort_reason == _simulation_abort_reason_exiting_in_game ? _network_event_level_message : _network_event_level_error, ("simulation:global: simulation aborted, reason='%s', at time [#%d]", g_simulation_abort_reason_strings[abort_reason], game_time_get()));

		simulation_globals.simulation_aborted = true;
		simulation_globals.simulation_aborted_timestamp = network_time_get();
		simulation_globals.world->change_state_dead();
		game_results_set_game_end_reason(abort_reason + 7);
	}

	if (shell_get_game_engine())
	{
		long restart_override = 0;
		switch (abort_reason)
		{
		case _simulation_abort_reason_booted:
			restart_override = 6;
			break;
		case _simulation_abort_reason_out_of_sync:
			restart_override = 7;
			break;
		case _simulation_abort_reason_banned:
			restart_override = 13;
			break;
		}
		shell_set_restart_override(restart_override, NULL);
	}
}

void simulation_gamestate_entities_dispose_from_old_map();
void saved_film_stop_recording();

void simulation_dispose_from_old_map()
{
	match_assert(THIS_FILE, 313, simulation_globals.initialized);

	if (!main_game_reset_in_progress())
	{
		match_assert(THIS_FILE, 322, simulation_globals.watcher);
		simulation_globals.watcher->destroy_watcher();
		match_assert(THIS_FILE, 326, simulation_globals.world);
		simulation_globals.world->destroy_world();
		game_results_dispose_from_old_map();
		simulation_gamestate_entities_dispose_from_old_map();
		if (simulation_globals.recording_film)
		{
			saved_film_stop_recording();
			simulation_globals.recording_film = false;
		}
	}
	network_memory_verify();
}

void simulation_status_lines_update();
void simulation_update_out_of_sync();
bool simulation_fill_film_updates();

void simulation_update()
{
	c_profile_section_scoped profile(L"simulation_update");
	if (simulation_globals.initialized && !simulation_globals.simulation_aborted && game_in_progress())
	{
		match_assert(THIS_FILE, 743, simulation_globals.world);
		match_assert(THIS_FILE, 744, simulation_globals.watcher);

		if (!simulation_globals.simulation_aborted && simulation_globals.simulation_fatal_error)
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation: fatal error raised, aborting simulation"));
			simulation_abort_immediate(_simulation_abort_reason_fatal_error);
		}
		if (!simulation_globals.simulation_aborted && !simulation_globals.watcher->maintain_connection())
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation: watcher connection lost, aborting simulation"));
			simulation_abort_immediate(_simulation_abort_reason_lost_connection);
		}
		if (!simulation_globals.simulation_aborted)
		{
			simulation_globals.world->update();
		}
		simulation_update_out_of_sync();
		if (!simulation_globals.simulation_aborted && game_is_authoritative() && game_is_finished_immediate())
		{
			if (!game_is_networked() || game_is_playback())
			{
				main_menu_launch_postgame();
			}
		}

		if (!simulation_globals.simulation_aborted && simulation_globals.world->is_playback() && game_playback_get() == 1 && !simulation_fill_film_updates())
		{
			bool match_remote_time;
			if (simulation_globals.world->time_get_available(&match_remote_time) == 0)
			{
				simulation_abort_immediate(_simulation_abort_reason_film_ended);
			}
		}
	}

	simulation_status_lines_update();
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
