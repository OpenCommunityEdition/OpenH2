/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <ctype.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "main/main.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "memory/data_compress.h"
#include "networking/messages/network_messages.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_encoding.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_event_manager.h"
#include "objects/object_placement.h"
#include "physics/breakable_surfaces.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/simulation.h"
#include "simulation/simulation_actors.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_watcher.h"
#include "simulation/simulation_world.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\simulation\\simulation_world.cpp"

enum
{
	k_simulation_maximum_queued_updates = 128,
	k_synchronous_gamestate_write_buffer_size = 0x40000,
	k_synchronous_gamestate_decompression_scratch_size = 0x10000
};

enum e_join_progress
{
	_join_progress_waiting = 0,
	_join_progress_ready,
	_join_progress_complete,
	_join_progress_failed,
	k_join_progress_count
};

/* ---------- types */

struct s_simulation_queued_update
{
	struct simulation_update update;
	s_simulation_queued_update *next;
};

/* ---------- public code */

void c_simulation_world::initialize_world(c_simulation_type_collection *type_collection, c_simulation_watcher *watcher, c_simulation_distributed_world *distributed_world)
{
	match_assert(THIS_FILE, 64, type_collection);
	match_assert(THIS_FILE, 65, watcher);
	match_assert(THIS_FILE, 66, m_world_type==_simulation_world_type_none);

	m_watcher = watcher;

	switch (game_simulation_get())
	{
	case _game_simulation_local:
		m_world_type = _simulation_world_type_local;
		break;
	case _game_simulation_synchronous_server:
		m_world_type = _simulation_world_type_synchronous_authority;
		break;
	case _game_simulation_synchronous_client:
		m_world_type = _simulation_world_type_synchronous_client;
		break;
	case _game_simulation_distributed_server:
		m_world_type = _simulation_world_type_distributed_authority;
		break;
	case _game_simulation_distributed_client:
		m_world_type = _simulation_world_type_distributed_client;
		break;
	default:
		match_unreachable(THIS_FILE, 105);
		break;
	}

	match_assert(THIS_FILE, 110, m_world_type>_simulation_world_type_none && m_world_type<k_simulation_world_type_count);

	m_world_state = _simulation_world_state_none;
	m_time_running = false;
	m_time_immediate_update = false;
	m_attached_to_map = false;
	m_out_of_sync = false;
	m_next_update_number = 0;
	m_gamestate_flushed = false;
	m_unsuccessful_join_attempts = 0;
	m_last_active_timestamp = network_time_get();
	m_next_view_establishment_identifier = 0;
	m_total_join_time = 0;

	if (is_distributed())
	{
		match_assert(THIS_FILE, 128, distributed_world);

		m_distributed_world = distributed_world;
		m_distributed_world->m_entity_manager.initialize();
		m_distributed_world->m_event_manager.initialize(&m_distributed_world->m_entity_manager);
		m_distributed_world->m_entity_database.initialize(this, &m_distributed_world->m_entity_manager, type_collection);
		m_distributed_world->m_event_handler.initialize(this, &m_distributed_world->m_event_manager, type_collection, &m_distributed_world->m_entity_database);
	}
	else
	{
		m_synchronous_gamestate_read_in_progress = false;
		m_synchronous_gamestate_write_progress = NONE;
		m_synchronous_gamestate_write_buffer = NULL;
		m_synchronous_catchup_initiation_failure_timestamp = NONE;
	}

	if (!runs_simulation())
	{
		m_update_queue_length = 0;
		m_update_queue_head = NULL;
		m_update_queue_tail = NULL;
		update_queue_reset();
	}

	m_view_count = 0;
	csmemset(m_views, 0, sizeof(m_views));
	m_local_machine_identifier_valid = false;
	m_local_machine_index = NONE;

	change_state_disconnected();
}

void c_simulation_world::reset_world()
{
	match_assert(THIS_FILE, 173, !is_authority());

	m_time_immediate_update = false;
	m_out_of_sync = false;
	m_gamestate_flushed = false;

	if (is_distributed())
	{
		match_assert(THIS_FILE, 185, m_distributed_world);

		m_distributed_world->m_entity_manager.reset();
		m_distributed_world->m_event_manager.reset();
		m_distributed_world->m_entity_database.reset();
		m_distributed_world->m_event_handler.reset();
		delete_all_actors();
	}

	if (!runs_simulation())
	{
		update_queue_reset();
	}
}

void c_simulation_world::destroy_world()
{
	match_assert(THIS_FILE, 206, m_world_type!=_simulation_world_type_none);

	disconnect();

	if (!is_distributed())
	{
		match_assert(THIS_FILE, 214, m_synchronous_gamestate_write_progress==NONE);
		match_assert(THIS_FILE, 215, m_synchronous_gamestate_write_buffer==NULL);
	}

	match_assert(THIS_FILE, 219, !time_running());

	match_assert(THIS_FILE, 222, m_view_count>=0 && m_view_count<=k_simulation_world_maximum_views);
	while (m_view_count > 0)
	{
		simulation_remove_view_from_world(m_views[m_view_count - 1]);
	}

	delete_all_players();
	delete_all_actors();

	if (is_distributed())
	{
		match_assert(THIS_FILE, 235, m_distributed_world);

		m_distributed_world->m_event_handler.destroy();
		m_distributed_world->m_entity_database.destroy();
		m_distributed_world->m_entity_manager.destroy();
		m_distributed_world->m_event_manager.destroy();
	}

	m_watcher = NULL;
	m_distributed_world = NULL;
	m_world_type = _simulation_world_type_none;
}

void c_simulation_world::update()
{
	match_assert(THIS_FILE, 255, exists());

	if (is_authority())
	{
		if (!is_connected() && !is_joining() && !is_dead())
		{
			update_authority_join_initiate();
		}

		if (m_world_state == _simulation_world_state_joining)
		{
			update_authority_join_progress();
		}

		if (m_world_state == _simulation_world_state_active)
		{
			update_authority_active();
		}

		if (m_world_state == _simulation_world_state_handoff)
		{
			update_authority_handoff();
		}

		update_player_activation();
	}
	else
	{
		if (!is_connected() && !is_joining() && !is_dead())
		{
			update_client_join_initiate();
		}

		if (is_joining())
		{
			update_client_join_progress();
		}

		if (!is_active() && !is_dead())
		{
			update_client_failure();
		}

		if (is_connected() || is_joining())
		{
			update_client_disconnection();
		}

		send_player_acknowledgements(false);
	}

	if (m_world_type == _simulation_world_type_synchronous_client && m_time_immediate_update)
	{
		match_assert(THIS_FILE, 333, m_world_state==_simulation_world_state_joining);
	}
	else
	{
		match_assert(THIS_FILE, 338, time_running()==is_active());
	}

	s_simulation_world_view_iterator iterator;
	c_simulation_view *view;
	iterator_begin(&iterator, ULONG_MAX);
	while (iterator_next(&iterator, &view))
	{
		match_assert(THIS_FILE, 349, view);
		view->update();
	}
}

void c_simulation_world::process_input(unsigned long user_action_mask, player_action const *user_actions)
{
	match_assert(THIS_FILE, 362, exists());

	if (runs_simulation())
	{
		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (TEST_BIT(user_action_mask, user_index))
			{
				c_simulation_player *local_user = find_player_by_machine(&m_local_machine_identifier, user_index);
				if (local_user)
				{
					local_user->handle_local_input(&user_actions[user_index]);
				}
			}
		}
	}
	else if (m_world_type == _simulation_world_type_synchronous_client)
	{
		c_simulation_view *view = get_authority_view();
		match_assert(THIS_FILE, 389, view);
		view->dispatch_synchronous_actions(user_action_mask, user_actions);
	}
	else if (is_playback())
	{
	}
}

void c_simulation_world::process_actor_control(long simulation_actor_index, unit_control_data const *actor_control)
{
	match_assert(THIS_FILE, 405, exists());
	match_assert(THIS_FILE, 406, simulation_actor_index>=0 && simulation_actor_index<k_network_maximum_actors_per_simulation);

	if (is_authority() && m_actors[simulation_actor_index].exists())
	{
		m_actors[simulation_actor_index].handle_authority_control(actor_control);
	}
}

void c_simulation_world::build_player_actions(struct simulation_update *update)
{
	match_assert(THIS_FILE, 428, update);
	match_assert(THIS_FILE, 429, runs_simulation());

	update->valid_player_mask = 0;
	update->valid_actor_mask = 0;

	long player_index;
	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (m_players[player_index].exists() && m_players[player_index].generate_action(&update->player_actions[player_index]))
		{
			match_assert(THIS_FILE, 443, player_action_valid(&update->player_actions[player_index]));
			SET_BIT(update->valid_player_mask, player_index, true);
		}
	}

	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		c_simulation_player *player = &m_players[player_index];
		s_player_prediction prediction;
		if (player->exists() && player->is_predictive() && player->generate_prediction(&prediction))
		{
			simulation_game_process_player_prediction(player->get_player_index(), &prediction);
		}
	}

	long actor_index;
	for (actor_index = 0; actor_index < k_network_maximum_actors_per_simulation; actor_index++)
	{
		if (m_actors[actor_index].exists() && m_actors[actor_index].generate_control(&update->actor_unit_indices[actor_index], &update->actor_control[actor_index]))
		{
			match_assert(THIS_FILE, 478, unit_try_and_get(update->actor_unit_indices[actor_index])!=NULL);
			unit_control_verify(&update->actor_control[actor_index]);
			SET_BIT(update->valid_actor_mask, actor_index, true);
		}
	}
}

void c_simulation_world::build_update(struct simulation_update *update)
{
	if (runs_simulation())
	{
		update->update_number = get_next_update_number();
		update->verify_game_time = get_time();
		update->verify_random_seed = get_random_seed();
		simulation_build_machine_update(&update->machine_update_valid, &update->machine_update);
		simulation_build_player_updates(&update->player_update_count, k_maximum_simulation_player_updates, update->player_updates);
		update->simulation_in_progress = simulation_in_progress();
		if (update->simulation_in_progress)
		{
			build_player_actions(update);
			if (is_distributed())
			{
			}

			if (is_authority() && m_gamestate_flushed)
			{
				update->flush_gamestate = true;
				m_gamestate_flushed = false;
			}
		}
	}
	else
	{
		update_queue_retrieve_update(update);
	}
}

void c_simulation_world::process_pending_updates()
{
	match_assert(THIS_FILE, 550, exists());

	if (is_distributed() && is_authority())
	{
		match_assert(THIS_FILE, 556, m_distributed_world);
		m_distributed_world->m_entity_database.process_pending_updates();
	}
}

void c_simulation_world::distribute_update(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 567, update);
	match_assert(THIS_FILE, 568, is_authority());

	if (m_world_type == _simulation_world_type_synchronous_authority)
	{
		synchronous_authority_dispatch_update(update);
	}
	else if (m_world_type == _simulation_world_type_distributed_authority)
	{
		distributed_authority_dispatch_player_actions(update->valid_player_mask, update->player_actions);
		distributed_authority_dispatch_actor_control(update->valid_actor_mask, update->actor_control);
	}
}

void c_simulation_world::advance_update(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 594, update);

	m_next_update_number = update->update_number + 1;
}

void c_simulation_world::go_out_of_sync()
{
	match_assert(THIS_FILE, 604, exists());
	match_assert(THIS_FILE, 605, !runs_simulation());
	match_assert(THIS_FILE, 606, m_time_running);

	if (network_globals.allow_out_of_sync)
	{
	}
	else
	{
		m_out_of_sync = true;
	}
}

void c_simulation_world::notify_gamestate_flush()
{
	match_assert(THIS_FILE, 626, exists());

	if (is_authority())
	{
		m_gamestate_flushed = true;
	}
}

void c_simulation_world::attach_to_map()
{
	match_assert(THIS_FILE, 643, !m_attached_to_map);
	match_assert(THIS_FILE, 644, m_view_count==0);

	m_attached_to_map = true;
}

void c_simulation_world::detach_from_map()
{
	match_assert(THIS_FILE, 654, m_attached_to_map);

	remove_all_views();
	m_attached_to_map = false;
}

void c_simulation_world::time_start(long next_update_number)
{
	match_assert(THIS_FILE, 666, exists());
	match_assert(THIS_FILE, 667, !m_time_running);
	match_assert(THIS_FILE, 670, m_local_machine_index!=NONE);
	match_assert(THIS_FILE, 673, next_update_number>=0);

	m_next_update_number = next_update_number;
	if (!runs_simulation())
	{
		update_queue_start(next_update_number);
	}

	m_time_running = true;
}

void c_simulation_world::time_stop()
{
	match_assert(THIS_FILE, 691, exists());
	match_assert(THIS_FILE, 692, m_time_running);

	m_time_running = false;
	if (!runs_simulation())
	{
		update_queue_stop();
	}
}

long c_simulation_world::time_get_available(bool *match_remote_time)
{
	long updates_available = 0;

	match_assert(THIS_FILE, 711, exists());
	match_assert(THIS_FILE, 712, match_remote_time);

	*match_remote_time = false;
	if (m_time_running)
	{
		updates_available = LONG_MAX;
		switch (m_world_type)
		{
		case _simulation_world_type_local:
			break;
		case _simulation_world_type_synchronous_authority:
			updates_available = synchronous_authority_get_maximum_updates();
			break;
		case _simulation_world_type_distributed_authority:
			break;
		case _simulation_world_type_synchronous_client:
			updates_available = update_queue_get_available_updates();
			*match_remote_time = true;
			break;
		case _simulation_world_type_distributed_client:
			break;
		default:
			match_unreachable(THIS_FILE, 761);
			break;
		}
	}

	return updates_available;
}

void c_simulation_world::time_set_immediate_update(bool immediate_update)
{
	match_assert(THIS_FILE, 773, exists());

	m_time_immediate_update = immediate_update;
	if (m_time_immediate_update)
	{
		match_assert(THIS_FILE, 782, m_world_type==_simulation_world_type_synchronous_client);

		bool match_remote_time;
		while (time_get_available(&match_remote_time) > 0)
		{
			game_tick();
		}
	}
}

void c_simulation_world::get_machine_identifier(s_machine_identifier *identifier) const
{
	match_assert(THIS_FILE, 798, identifier);
	match_assert(THIS_FILE, 799, m_local_machine_identifier_valid);

	*identifier = m_local_machine_identifier;
}

void c_simulation_world::set_machine_identifier(s_machine_identifier const *identifier)
{
	match_assert(THIS_FILE, 809, identifier);

	m_local_machine_identifier = *identifier;
	m_local_machine_identifier_valid = true;
}

long c_simulation_world::get_machine_index() const
{
	return m_local_machine_index;
}

void c_simulation_world::set_machine_index(long machine_index)
{
	match_assert(THIS_FILE, 827, m_local_machine_identifier_valid);
	match_assert(THIS_FILE, 828, machine_index>=0 && machine_index<k_network_maximum_machines_per_session);

	m_local_machine_index = machine_index;
}

long c_simulation_world::attach_view(c_simulation_view *view)
{
	match_assert(THIS_FILE, 840, exists());

	match_assert(THIS_FILE, 842, view);
	match_assert(THIS_FILE, 843, view->exists());
	match_assert(THIS_FILE, 844, view->get_world()==NULL);
	match_assert(THIS_FILE, 845, view->get_world_view_index()==NONE);

	match_assert(THIS_FILE, 847, m_view_count<k_simulation_world_maximum_views);

	long view_index;
	for (view_index = 0; view_index < k_simulation_world_maximum_views; view_index++)
	{
		if (m_views[view_index] == NULL)
		{
			m_views[view_index] = view;
			m_view_count++;
			break;
		}
	}

	match_assert(THIS_FILE, 859, view_index>=0 && view_index<k_simulation_world_maximum_views);

	return view_index;
}

void c_simulation_world::detach_view(c_simulation_view *view, long view_index)
{
	match_assert(THIS_FILE, 869, exists());

	match_assert(THIS_FILE, 871, view);
	match_assert(THIS_FILE, 872, view->exists());
	match_assert(THIS_FILE, 873, view->get_world()==this);

	match_assert(THIS_FILE, 875, m_view_count>0);
	match_assert(THIS_FILE, 876, view_index>=0 && view_index<k_simulation_world_maximum_views);
	match_assert(THIS_FILE, 877, m_views[view_index]==view);

	m_views[view_index] = NULL;
	m_view_count--;
}

void c_simulation_world::remove_all_views()
{
	match_assert(THIS_FILE, 892, exists());

	s_simulation_world_view_iterator iterator;
	c_simulation_view *view;
	iterator_begin(&iterator, ULONG_MAX);
	while (iterator_next(&iterator, &view))
	{
		match_assert(THIS_FILE, 897, view);
		match_assert(THIS_FILE, 898, view->exists());
		match_assert(THIS_FILE, 899, view->get_world()==this);

		simulation_remove_view_from_world(view);
	}

	match_assert(THIS_FILE, 907, m_view_count==0);
	for (long view_index = 0; view_index < k_simulation_world_maximum_views; view_index++)
	{
		match_assert(THIS_FILE, 910, m_views[view_index]==NULL);
	}
}

long c_simulation_world::get_view_count() const
{
	return m_view_count;
}

void c_simulation_world::iterator_begin(s_simulation_world_view_iterator *iterator, unsigned long view_type_mask) const
{
	match_assert(THIS_FILE, 928, iterator);
	match_assert(THIS_FILE, 929, view_type_mask==NONE || (view_type_mask!=0 && VALID_BITS(view_type_mask, k_simulation_view_type_count)));

	iterator->view_type_mask = view_type_mask;
	iterator->next_world_view_index = 0;
}

bool c_simulation_world::iterator_next(s_simulation_world_view_iterator *iterator, c_simulation_view **view) const
{
	bool success = false;

	match_assert(THIS_FILE, 944, iterator);
	match_assert(THIS_FILE, 945, view);

	while (iterator->next_world_view_index >= 0 && iterator->next_world_view_index < k_simulation_world_maximum_views)
	{
		c_simulation_view *test_view = m_views[iterator->next_world_view_index];
		iterator->next_world_view_index++;

		if (test_view && TEST_BIT(iterator->view_type_mask, test_view->view_type()))
		{
			*view = test_view;
			success = true;
			break;
		}
	}

	return success;
}

void c_simulation_world::create_player(long player_index)
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	player_datum *player = player_get(player_index);
	bool local_player = player->user_index != NONE;
	long player_type = NONE;

	NETWORK_EVENT(_network_event_level_verbose, ("simulation:players: create player 0x%08X", player_index));

	match_assert(THIS_FILE, 973, player_absolute_index>=0 && player_absolute_index<NUMBEROF(m_players));

	match_assert(THIS_FILE, 976, !TEST_BIT(player->flags, _player_left_game_bit));
	match_assert(THIS_FILE, 977, player->machine_index>=0 && player->machine_index<k_maximum_machines);
	match_assert(THIS_FILE, 978, player->machine_user_index>=0 && player->machine_user_index<k_number_of_users);

#ifdef DEBUG
	{
		unsigned long gamestate_machine_valid_mask;
		s_machine_identifier gamestate_machine_identifiers[k_maximum_machines];
		players_get_machines(&gamestate_machine_valid_mask, gamestate_machine_identifiers);

		match_assert(THIS_FILE, 987, TEST_BIT(gamestate_machine_valid_mask, player->machine_index));
		match_assert(THIS_FILE, 988, memcmp(&player->machine_identifier, &gamestate_machine_identifiers[player->machine_index], sizeof(player->machine_identifier))==0);
	}

	{
		bool machines_match = csmemcmp(&m_local_machine_identifier, &player->machine_identifier, sizeof(s_machine_identifier)) == 0;
		match_assert(THIS_FILE, 996, machines_match==local_player);
	}
#endif

	switch (game_simulation_get())
	{
	case _game_simulation_local:
		player_type = _simulation_player_type_local_authoritative;
		break;
	case _game_simulation_synchronous_client:
	case _game_simulation_synchronous_server:
		player_type = local_player ? _simulation_player_type_local_authoritative : _simulation_player_type_remote_synchronous;
		break;
	case _game_simulation_distributed_client:
		player_type = local_player ? _simulation_player_type_local_predicted : _simulation_player_type_remote_replicated;
		break;
	case _game_simulation_distributed_server:
		player_type = local_player ? _simulation_player_type_local_authoritative : _simulation_player_type_remote_predicted;
		break;
	default:
		match_unreachable(THIS_FILE, 1022);
		break;
	}

	if (local_player)
	{
		director_reset_user_game_camera(player->user_index);
	}

	{
		c_simulation_player *simulation_player = &m_players[player_absolute_index];
		match_assert(THIS_FILE, 1038, !simulation_player->exists());
		simulation_player->initialize(this, player_absolute_index, player_index, player_type, &player->player_identifier, &player->machine_identifier);
	}
}

void c_simulation_world::delete_player(long player_index)
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	match_assert(THIS_FILE, 1052, player_absolute_index>=0 && player_absolute_index<NUMBEROF(m_players));

	c_simulation_player *player = &m_players[player_absolute_index];
	match_assert(THIS_FILE, 1055, player->exists());

	player->destroy();

	s_simulation_world_view_iterator iterator;
	c_simulation_view *view;
	iterator_begin(&iterator, k_simulation_view_mask_client);
	while (iterator_next(&iterator, &view))
	{
		match_assert(THIS_FILE, 1066, view);
		if (view->established())
		{
			view->force_unacknowledge_player(player_absolute_index);
		}
	}
}

void c_simulation_world::mark_player_pending_deletion(long player_index)
{
	match_assert(THIS_FILE, 1085, exists());
	match_assert(THIS_FILE, 1086, is_authority());

	match_assert(THIS_FILE, 1088, player_index>=0 && player_index<NUMBEROF(m_players));

	c_simulation_player *player = &m_players[player_index];
	match_assert(THIS_FILE, 1091, player->exists());

	if (player->active())
	{
		player->set_active(false);
	}
	player->set_pending_deletion(true);
}

void c_simulation_world::deactivate_all_players()
{
	match_assert(THIS_FILE, 1108, exists());
	match_assert(THIS_FILE, 1109, is_authority());

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (m_players[player_index].exists() && m_players[player_index].active())
		{
			m_players[player_index].set_active(false);
		}
	}
}

bool c_simulation_world::player_exists(long player_index, s_player_identifier *player_identifier) const
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	bool player_exists = false;

	match_assert(THIS_FILE, 1132, exists());

	if (player_absolute_index >= 0 && player_absolute_index < NUMBEROF(m_players))
	{
		c_simulation_player const *player = &m_players[player_absolute_index];
		if (player->exists())
		{
			if (player_identifier)
			{
				player->get_identifier(player_identifier);
			}
			player_exists = true;
		}
	}

	return player_exists;
}

bool c_simulation_world::player_is_in_game(long player_index, s_player_identifier const *player_identifier) const
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	bool player_in_game = false;

	match_assert(THIS_FILE, 1156, exists());

	if (player_absolute_index >= 0 && player_absolute_index < NUMBEROF(m_players))
	{
		c_simulation_player const *player = &m_players[player_absolute_index];
		if (player->exists())
		{
			s_player_identifier world_player_identifier;
			player->get_identifier(&world_player_identifier);
			if (csmemcmp(player_identifier, &world_player_identifier, sizeof(s_player_identifier)) == 0 && m_watcher->get_player_is_in_game(player_absolute_index, player_identifier))
			{
				player_in_game = true;
			}
		}
	}

	return player_in_game;
}

bool c_simulation_world::player_is_active(long player_index) const
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	bool active = false;

	match_assert(THIS_FILE, 1192, exists());
	match_assert(THIS_FILE, 1193, player_absolute_index>=0 && player_absolute_index<NUMBEROF(m_players));

	c_simulation_player const *player = &m_players[player_absolute_index];
	if (player->exists())
	{
		active = player->active();
	}

	return active;
}

unsigned long c_simulation_world::get_player_exists_mask() const
{
	long player_index;
	unsigned long existing_mask = 0;

	match_assert(THIS_FILE, 1211, exists());
	match_assert(THIS_FILE, 1212, is_authority());

	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		c_simulation_player const *player = &m_players[player_index];
		if (player->exists())
		{
			SET_BIT(existing_mask, player_index, true);
		}
	}

	return existing_mask;
}

unsigned long c_simulation_world::get_player_in_game_mask() const
{
	match_assert(THIS_FILE, 1231, exists());
	match_assert(THIS_FILE, 1232, is_authority());
	match_assert(THIS_FILE, 1233, m_watcher);

	return m_watcher->get_player_in_game_mask();
}

unsigned long c_simulation_world::get_player_active_mask() const
{
	long player_index;
	unsigned long active_mask = 0;

	match_assert(THIS_FILE, 1245, exists());
	match_assert(THIS_FILE, 1246, is_authority());

	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		c_simulation_player const *player = &m_players[player_index];
		if (player->exists() && player->active())
		{
			SET_BIT(active_mask, player_index, true);
		}
	}

	return active_mask;
}

long c_simulation_world::synchronous_authority_get_maximum_updates()
{
	c_simulation_view *oldest_view = NULL;
	c_simulation_view *blocked_view = NULL;
	long maximum_queue_length = LONG_MAX;
	long maximum_updates = LONG_MAX;

	{
		s_simulation_world_view_iterator iterator;
		c_simulation_view *view;
		iterator_begin(&iterator, FLAG(_simulation_view_type_synchronous_to_remote_client));
		while (iterator_next(&iterator, &view))
		{
			match_assert(THIS_FILE, 1278, view);

			if (!view->active())
			{
			}
			else
			{
				long acknowledged_update_number = view->synchronous_client_get_acknowledged_update_number();
				if (acknowledged_update_number < maximum_queue_length)
				{
					oldest_view = view;
					maximum_queue_length = acknowledged_update_number;
				}
			}
		}
	}

	if (oldest_view)
	{
		long pending_updates = get_next_update_number() - 1 - maximum_queue_length;
		long available_updates = k_simulation_maximum_queued_updates - pending_updates;

		match_vassert(THIS_FILE, 1304, pending_updates>=0, "simulation world believes its clients are all in the future!");

		if (available_updates <= 0)
		{
			maximum_updates = 0;
			blocked_view = oldest_view;
		}
		else
		{
			maximum_updates = available_updates;
		}
	}

	{
		s_simulation_world_view_iterator iterator;
		c_simulation_view *view;
		iterator_begin(&iterator, FLAG(_simulation_view_type_synchronous_to_remote_client));
		while (iterator_next(&iterator, &view))
		{
			bool block = view == blocked_view;

			match_assert(THIS_FILE, 1330, view);
			view->synchronous_client_block(block);
		}
	}

	return maximum_updates;
}

void c_simulation_world::synchronous_authority_dispatch_update(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 1346, is_authority());

	s_simulation_world_view_iterator iterator;
	c_simulation_view *view;
	iterator_begin(&iterator, FLAG(_simulation_view_type_synchronous_to_remote_client));
	while (iterator_next(&iterator, &view))
	{
		match_assert(THIS_FILE, 1352, view);
		view->dispatch_synchronous_update(update);
	}
}

bool c_simulation_world::handle_playback_update(struct simulation_update const *update)
{
	bool success = false;

	return success;
}

bool c_simulation_world::handle_synchronous_update(struct simulation_update const *update)
{
	bool success = false;

	match_assert(THIS_FILE, 1405, exists());
	match_assert(THIS_FILE, 1406, m_world_type==_simulation_world_type_synchronous_client);
	match_assert(THIS_FILE, 1407, m_time_running);

	match_assert(THIS_FILE, 1409, update);

	long expected_update_number = update_queue_get_next_expected_update_number();

	if (synchronous_gamestate_write_in_progress())
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:world: OUT OF SYNC: server update arrived while gamestate transfer was incomplete"));
		go_out_of_sync();
	}
	else if (update->update_number < expected_update_number)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:world: synchronous-update discarded (expected #%ld, got old #%ld)", expected_update_number, update->update_number));
	}
	else if (update->update_number != expected_update_number)
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:world: OUT OF SYNC: missed a server update (expected #%ld, got #%ld)", expected_update_number, update->update_number));
		go_out_of_sync();
	}
	else if (is_active() || m_time_immediate_update)
	{
		if (update_queue_handle_server_update(update))
		{
			if (m_time_immediate_update)
			{
				bool match_remote_time;

				NETWORK_EVENT(_network_event_level_message, ("simulation:world: processing immediate updates (%d at update #%d time #%d)", time_get_available(&match_remote_time), get_next_update_number(), game_time_get()));

				while (game_in_progress() && !simulation_aborted() && !m_out_of_sync && time_get_available(&match_remote_time) > 0)
				{
					game_tick();
				}
			}

			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:world: synchronous-update #%ld couldn't be inserted into update queue", update->update_number));
			simulation_fatal_error();
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:world: OUT OF SYNC: server update arrived while world was unable to process it (state %d)", get_state()));
		go_out_of_sync();
	}

	return success;
}

long c_simulation_world::control_stream_get_unit_index(long control_index) const
{
	long unit_index = NONE;

	if (control_index < k_maximum_players)
	{
		long player_index = control_index;
		player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, player_index);
		if (player)
		{
			unit_index = player->unit_index;
		}
	}
	else if (control_index < k_maximum_players + k_network_maximum_actors_per_simulation)
	{
		long simulation_actor_index = control_index - k_maximum_players;
		match_assert(THIS_FILE, 1500, simulation_actor_index>=0 && simulation_actor_index<k_network_maximum_actors_per_simulation);

		if (m_actors[simulation_actor_index].exists())
		{
			unit_index = m_actors[simulation_actor_index].get_unit_index();
		}
	}

	return unit_index;
}

void c_simulation_world::distributed_authority_dispatch_player_actions(unsigned long player_valid_mask, player_action const *player_actions)
{
	match_assert(THIS_FILE, 1517, player_actions);
	match_assert(THIS_FILE, 1518, is_authority());

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		s_player_motion player_motion;
		if (m_players[player_index].exists() && TEST_BIT(player_valid_mask, player_index) && m_players[player_index].build_motion_data(&player_actions[player_index], false, &player_motion))
		{
			long control_index = m_players[player_index].get_control_index();
			s_machine_identifier player_machine_identifier;
			m_players[player_index].get_machine_identifier(&player_machine_identifier);

			s_simulation_world_view_iterator iterator;
			c_simulation_view *view;
			iterator_begin(&iterator, FLAG(_simulation_view_type_distributed_to_remote_client));
			while (iterator_next(&iterator, &view))
			{
				match_assert(THIS_FILE, 1548, view);

				s_machine_identifier view_machine_identifier;
				view->get_machine_identifier(&view_machine_identifier);
				if (csmemcmp(&view_machine_identifier, &player_machine_identifier, sizeof(s_machine_identifier)) != 0)
				{
					c_replication_control_view *control_view = view->get_control_view();
					if (control_view)
					{
						control_view->send_motion(control_index, &player_motion);
					}
				}
			}
		}
	}
}

void c_simulation_world::distributed_authority_dispatch_actor_control(unsigned long actor_valid_mask, unit_control_data const *actor_control)
{
	match_assert(THIS_FILE, 1578, actor_control);
	match_assert(THIS_FILE, 1579, is_authority());

	for (long actor_index = 0; actor_index < k_network_maximum_actors_per_simulation; actor_index++)
	{
		s_player_motion actor_motion;
		if (m_actors[actor_index].exists() && TEST_BIT(actor_valid_mask, actor_index) && m_actors[actor_index].build_motion_data(&actor_control[actor_index], &actor_motion))
		{
			long control_index = m_actors[actor_index].get_control_index();

			s_simulation_world_view_iterator iterator;
			c_simulation_view *view;
			iterator_begin(&iterator, FLAG(_simulation_view_type_distributed_to_remote_client));
			while (iterator_next(&iterator, &view))
			{
				c_replication_control_view *control_view = view->get_control_view();
				if (control_view)
				{
					control_view->send_motion(control_index, &actor_motion);
				}
			}
		}
	}
}

void c_simulation_world::update_authority_join_initiate()
{
	match_assert(THIS_FILE, 1619, exists());
	match_assert(THIS_FILE, 1620, is_authority());
	match_assert(THIS_FILE, 1621, !is_connected() && !is_joining() && !is_dead());

	if (is_local())
	{
		change_state_joining(0);
		change_state_active();
	}
	else
	{
		unsigned long joining_machine_mask = m_watcher->get_machine_valid_mask();
		change_state_joining(joining_machine_mask);
	}
}

void c_simulation_world::update_authority_join_progress()
{
	unsigned long machine_valid_mask = m_watcher->get_machine_valid_mask();
	unsigned long join_client_machine_mask = 0;
	unsigned long join_connected_machine_mask = 0;
	unsigned long join_established_machine_mask = 0;
	unsigned long join_waiting_machine_mask = 0;
	unsigned long join_in_progress_machine_mask = 0;
	unsigned long join_complete_machine_mask = 0;
	unsigned long join_blocking_machine_mask;
	long join_wait_time_msec = network_time_since(m_world_state_data.joining.join_start_timestamp);

	match_assert(THIS_FILE, 1656, exists());
	match_assert(THIS_FILE, 1657, is_authority());
	match_assert(THIS_FILE, 1658, !is_local());
	match_assert(THIS_FILE, 1659, m_world_state==_simulation_world_state_joining);

	for (long machine_index = 0; machine_index < k_network_maximum_machines_per_session; machine_index++)
	{
		if (TEST_BIT(machine_valid_mask, machine_index) && machine_index != get_machine_index())
		{
			c_simulation_view *view = get_client_view_by_machine_index(machine_index);
			SET_BIT(join_client_machine_mask, machine_index, true);

			if (view && !view->is_dead(NULL))
			{
				SET_BIT(join_connected_machine_mask, machine_index, true);
				match_assert(THIS_FILE, 1675, !view->active());

				if (view->established())
				{
					SET_BIT(join_established_machine_mask, machine_index, true);
					if (TEST_BIT(m_world_state_data.joining.join_client_machine_mask, machine_index))
					{
						if (update_joining_view(view) == _join_progress_waiting)
						{
							SET_BIT(join_in_progress_machine_mask, machine_index, true);
						}
						else
						{
							SET_BIT(join_complete_machine_mask, machine_index, true);
						}
					}
					else
					{
						SET_BIT(join_waiting_machine_mask, machine_index, true);
					}
				}
				else
				{
					update_establishing_view(view);
				}
			}
		}
	}

	join_blocking_machine_mask = join_client_machine_mask & ~join_complete_machine_mask & m_world_state_data.joining.join_client_machine_mask;
	if (join_blocking_machine_mask == 0 || join_wait_time_msec >= g_network_configuration.simulation.world.join_timeout)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"simulation:world: update_authority_join: JOIN-%s, clients total/conn/est/wait/join/complete 0x%04X/0x%04X/0x%04X/0x%04X/0x%04X/0x%04X join-client/block 0x%04X/0x%04X after %dms",
			join_waiting_machine_mask == 0 ? "COMPLETE" : "TIMEOUT",
			join_client_machine_mask,
			join_connected_machine_mask,
			join_established_machine_mask,
			join_waiting_machine_mask,
			join_in_progress_machine_mask,
			join_complete_machine_mask,
			m_world_state_data.joining.join_client_machine_mask,
			join_blocking_machine_mask,
			join_wait_time_msec));

		change_state_active();
	}
}

void c_simulation_world::update_authority_active()
{
	match_assert(THIS_FILE, 1742, exists());
	match_assert(THIS_FILE, 1743, is_authority());
	match_assert(THIS_FILE, 1744, m_world_state==_simulation_world_state_active);

	if (!is_local())
	{
		match_assert(THIS_FILE, 1751, m_local_machine_index>=0 && m_local_machine_index<k_network_maximum_machines_per_session);

		// the names of the locals from here on are guesses
		unsigned long active_machine_mask = FLAG(m_local_machine_index);

		s_simulation_world_view_iterator iterator;
		c_simulation_view *view;
		iterator_begin(&iterator, k_simulation_view_mask_client);
		while (iterator_next(&iterator, &view))
		{
			match_assert(THIS_FILE, 1758, view);

			if (!view->is_dead(NULL))
			{
				if (view->active())
				{
					SET_BIT(active_machine_mask, view->get_machine_index(), true);
				}
				else if (view->get_view_establishment_mode() == _simulation_view_establishment_mode_active)
				{
				}
				else if (view->established())
				{
					update_joining_view(view);
				}
				else
				{
					update_establishing_view(view);
				}
			}
		}

		bool in_online_session = false;
		if (m_watcher->in_online_networked_session())
		{
			in_online_session = true;
		}

		if (in_online_session)
		{
			unsigned long session_machine_mask = m_watcher->get_machine_valid_mask();
			unsigned long missing_machine_mask = session_machine_mask & ~active_machine_mask;
			unsigned long blocking_machine_mask = missing_machine_mask & m_world_state_data.active_client_machine_mask;
			bool simulation_interrupted = false;

			if (blocking_machine_mask != 0 && session_machine_mask != 0)
			{
				long blocking_machine_count = 0;
				long session_machine_count = 0;
				for (long machine_index = 0; machine_index < k_network_maximum_machines_per_session; machine_index++)
				{
					session_machine_count += TEST_BIT(session_machine_mask, machine_index);
					blocking_machine_count += TEST_BIT(blocking_machine_mask, machine_index);
				}
				match_assert(THIS_FILE, 1809, session_machine_count>0);

				real blocking_machine_fraction = (real)blocking_machine_count / (real)session_machine_count;
				if (blocking_machine_fraction - g_network_configuration.simulation.world.blocking_client_fraction_to_pause > -_real_epsilon)
				{
					if (join_timeout_expired())
					{
						NETWORK_EVENT(_network_event_level_message, ("simulation:world: join timeout expired, booting blocking clients (currently 0x%04X, tracking 0x%04X, session 0x%04X, blocking 0x%04X)", active_machine_mask, m_world_state_data.active_client_machine_mask, session_machine_mask, blocking_machine_mask));

						m_watcher->boot_machines(blocking_machine_mask, false);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_message, ("simulation:world: pausing active simulation to wait for clients (currently 0x%04X, tracking 0x%04X, session 0x%04X, blocking 0x%04X)", active_machine_mask, m_world_state_data.active_client_machine_mask, session_machine_mask, blocking_machine_mask));

						iterator_begin(&iterator, k_simulation_view_mask_client);
						while (iterator_next(&iterator, &view))
						{
							match_assert(THIS_FILE, 1837, view);

							if (!view->is_dead(NULL))
							{
								NETWORK_EVENT(_network_event_level_message, ("simulation:world: pausing active client view %s by killing it, it didn't actually fail to join, this is just the simplest way", view->get_view_description()));

								view->failed_to_join();
								verify_player_activation();
							}
						}

						change_state_joining(m_world_state_data.active_client_machine_mask);
					}

					simulation_interrupted = true;
				}
			}

			if (!simulation_interrupted)
			{
				match_assert(THIS_FILE, 1872, m_world_state==_simulation_world_state_active);

				m_world_state_data.active_client_machine_mask = (m_world_state_data.active_client_machine_mask | active_machine_mask) & session_machine_mask;
			}
		}
	}
}

void c_simulation_world::update_authority_handoff()
{
	match_assert(THIS_FILE, 1889, exists());
	match_assert(THIS_FILE, 1890, is_authority());
	match_assert(THIS_FILE, 1891, m_world_state==_simulation_world_state_handoff);

	s_simulation_world_view_iterator iterator;
	c_simulation_view *view;
	iterator_begin(&iterator, ULONG_MAX);
	while (iterator_next(&iterator, &view))
	{
		match_assert(THIS_FILE, 1897, view);

		if (!view->is_dead(NULL) && view->get_view_establishment_mode() > _simulation_view_establishment_mode_established)
		{
			NETWORK_EVENT(_network_event_level_message, ("simulation:world: update_authority_handoff: view %s being paused for handoff (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_established));

			view->set_view_establishment(_simulation_view_establishment_mode_established, view->get_view_establishment_identifier());
		}
	}
}

void c_simulation_world::update_client_join_initiate()
{
	c_simulation_view *view = get_authority_view();

	match_assert(THIS_FILE, 1924, exists());
	match_assert(THIS_FILE, 1925, !is_authority());
	match_assert(THIS_FILE, 1926, !is_connected() && !is_joining() && !is_dead());

	if (view && view->get_channel() != NONE && !view->is_dead(NULL))
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:world: client join initiated over remote authority view %s (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_connected));

		view->set_view_establishment(_simulation_view_establishment_mode_connected, NONE);
		change_state_joining(0);
	}
}

void c_simulation_world::update_client_join_progress()
{
	c_simulation_view *view = get_authority_view();
	bool abort_join = false;

	match_assert(THIS_FILE, 1951, exists());
	match_assert(THIS_FILE, 1952, !is_authority());
	match_assert(THIS_FILE, 1953, is_joining());

	if (!view)
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:world: client join aborted, remote authority view has been deleted"));
		abort_join = true;
	}
	else if (view->active())
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:world: client join complete, going active"));
		change_state_active();
	}
	else
	{
		long join_time = network_time_since(m_world_state_data.joining.join_start_timestamp);
		if (join_time >= g_network_configuration.simulation.world.join_timeout)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:world: client join timeout, aborting after %d>%dmsec", join_time, g_network_configuration.simulation.world.join_timeout));
			abort_join = true;
		}
	}

	if (abort_join)
	{
		disconnect();
	}
}

void c_simulation_world::update_client_failure()
{
	long time_since_last_active = network_time_since(m_last_active_timestamp);
	bool simulation_failed = false;

	match_assert(THIS_FILE, 1996, exists());
	match_assert(THIS_FILE, 1997, !is_authority());
	match_assert(THIS_FILE, 1998, !is_active());

	if (m_unsuccessful_join_attempts >= g_network_configuration.simulation.world.client_join_failure_count)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:world: client activation failed %d times after %d msec, simulation has failed, world is dying", m_unsuccessful_join_attempts, time_since_last_active));
		simulation_failed = true;
	}
	else if (time_since_last_active >= g_network_configuration.simulation.world.client_activation_failure_timeout)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:world: client not yet active after %d > %d msec (%d join failures), simulation has failed, world is dying", time_since_last_active, g_network_configuration.simulation.world.client_activation_failure_timeout, m_unsuccessful_join_attempts));
		simulation_failed = true;
	}

	if (simulation_failed)
	{
		change_state_dead();
	}
}

void c_simulation_world::update_client_disconnection()
{
	bool disconnected = false;

	match_assert(THIS_FILE, 2031, exists());
	match_assert(THIS_FILE, 2032, !is_authority());
	match_assert(THIS_FILE, 2033, is_connected() || is_joining());

	c_simulation_view *view = get_authority_view();
	if (!view)
	{
		disconnected = true;
	}
	else if (!view->established())
	{
		if (is_joining())
		{
		}
		else
		{
			disconnected = true;
		}
	}

	if (disconnected)
	{
		disconnect();
	}
}

long c_simulation_world::update_joining_view(c_simulation_view *view)
{
	long join_result = _join_progress_waiting;

	match_assert(THIS_FILE, 2071, exists());
	match_assert(THIS_FILE, 2072, is_authority());
	match_assert(THIS_FILE, 2073, view);
	match_assert(THIS_FILE, 2074, view->established());
	match_assert(THIS_FILE, 2075, view->is_client_view());
	match_assert(THIS_FILE, 2076, !view->active());

	if (view->client_in_game())
	{
		match_assert(THIS_FILE, 2082, view_has_acknowledged_active_players(view));
	}

	if (view->get_view_establishment_mode() < _simulation_view_establishment_mode_ready)
	{
		bool join_ready = false;
		switch (view->view_type())
		{
		case _simulation_view_type_synchronous_to_remote_client:
			join_ready = true;
			break;
		case _simulation_view_type_distributed_to_remote_client:
			join_ready = view_has_acknowledged_active_players(view);
			break;
		default:
			match_unreachable(THIS_FILE, 2106);
			break;
		}

		if (join_ready)
		{
			NETWORK_EVENT(_network_event_level_message, ("simulation:world: ready to join, advancing remote client view %s (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_ready));

			view->set_view_establishment(_simulation_view_establishment_mode_ready, view->get_view_establishment_identifier());
			verify_player_activation();
		}
	}

	if (view->get_view_establishment_mode() == _simulation_view_establishment_mode_ready)
	{
		bool join_initiated = false;
		switch (view->view_type())
		{
		case _simulation_view_type_synchronous_to_remote_client:
			if (get_time() == 0)
			{
				join_initiated = true;
			}
			else
			{
				long catchup_view_count = 0;
				bool attempt_catchup = true;

				s_simulation_world_view_iterator iterator;
				c_simulation_view *other_view;
				iterator_begin(&iterator, FLAG(_simulation_view_type_synchronous_to_remote_client));
				while (iterator_next(&iterator, &other_view))
				{
					match_assert(THIS_FILE, 2150, other_view);
					if (other_view->synchronous_catchup_in_progress())
					{
						catchup_view_count++;
					}
				}

				if (catchup_view_count >= g_network_configuration.simulation.world.maximum_catchup_views)
				{
					attempt_catchup = false;
				}

				if (m_synchronous_catchup_initiation_failure_timestamp != NONE && network_time_since(m_synchronous_catchup_initiation_failure_timestamp) < g_network_configuration.simulation.world.catchup_failure_timeout)
				{
					attempt_catchup = false;
				}

				if (attempt_catchup)
				{
					if (view->synchronous_catchup_initiate())
					{
						join_initiated = true;
					}
					else
					{
						long attempt_count = view->synchronous_catchup_attempt_count();
						m_synchronous_catchup_initiation_failure_timestamp = network_time_get();

						NETWORK_EVENT(_network_event_level_message, ("simulation:world: view %s synchronous-catchup failed to initiate (%d others), %d attempts have now failed", view->get_view_description(), catchup_view_count, attempt_count));

						if (attempt_count >= g_network_configuration.simulation.world.maximum_catchup_attempts)
						{
							NETWORK_EVENT(_network_event_level_warning, ("simulation:world: view %s synchronous-catchup %d>%d attempts have failed, giving up", view->get_view_description(), attempt_count, g_network_configuration.simulation.world.maximum_catchup_attempts));

							join_result = _join_progress_failed;
						}
					}
				}
			}
			break;
		case _simulation_view_type_distributed_to_remote_client:
			join_initiated = view->distributed_join_initiate();
			break;
		default:
			match_unreachable(THIS_FILE, 2207);
			break;
		}

		if (join_initiated)
		{
			NETWORK_EVENT(_network_event_level_message, ("simulation:world: initiated join process, advancing remote client view %s (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_joining));

			view->set_view_establishment(_simulation_view_establishment_mode_joining, view->get_view_establishment_identifier());
		}
	}

	if (view->get_view_establishment_mode() == _simulation_view_establishment_mode_joining)
	{
		if (!view->client_join_is_finished())
		{
			join_result = _join_progress_waiting;
		}
		else if (!view_has_acknowledged_active_players(view))
		{
			join_result = _join_progress_waiting;
		}
		else
		{
			join_result = _join_progress_ready;
		}
	}

	if (join_result == _join_progress_ready && view->get_view_establishment_mode() == _simulation_view_establishment_mode_joining && is_active())
	{
		switch (view->view_type())
		{
		case _simulation_view_type_synchronous_to_remote_client:
			if (view->synchronous_catchup_in_progress())
			{
				view->synchronous_catchup_complete();
			}
			break;
		case _simulation_view_type_distributed_to_remote_client:
			if (view->distributed_join_in_progress())
			{
				view->distributed_join_complete();
			}
			break;
		default:
			match_unreachable(THIS_FILE, 2262);
			break;
		}

		NETWORK_EVENT(_network_event_level_message, ("simulation:world: go active, advancing remote client view %s (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_active));

		view->set_view_establishment(_simulation_view_establishment_mode_active, view->get_view_establishment_identifier());
		verify_player_activation();
	}

	if (view->client_in_game())
	{
		match_assert(THIS_FILE, 2282, view_has_acknowledged_active_players(view));
	}

	if (join_result == _join_progress_failed)
	{
		view->failed_to_join();
	}

	return join_result;
}

void c_simulation_world::update_establishing_view(c_simulation_view *view)
{
	match_assert(THIS_FILE, 2298, exists());
	match_assert(THIS_FILE, 2299, is_authority());
	match_assert(THIS_FILE, 2300, view);
	match_assert(THIS_FILE, 2301, !view->established());

	if (view->get_view_establishment_mode() == _simulation_view_establishment_mode_established)
	{
	}
	else if (view->ready_to_establish())
	{
		long new_establishment_identifier = m_next_view_establishment_identifier++;

		NETWORK_EVENT(_network_event_level_message, ("simulation:world: simulation connected, go established - advancing remote client view %s (mode %d -> %d, new identifier %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_established, new_establishment_identifier));

		view->set_view_establishment(_simulation_view_establishment_mode_established, new_establishment_identifier);
	}
	else if (view->get_view_establishment_mode() == _simulation_view_establishment_mode_connected)
	{
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:world: view ready to connect, advancing remote client view %s (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_connected));

		view->set_view_establishment(_simulation_view_establishment_mode_connected, NONE);
	}
}

#ifdef DEBUG
void c_simulation_world::verify_player_activation() const
{
	if (is_authority())
	{
		long player_index;
		unsigned long player_acknowledged_mask = get_acknowledged_player_mask();

		for (player_index = 0; player_index < k_maximum_players; player_index++)
		{
			c_simulation_player const *player = &m_players[player_index];
			if (player->exists() && player->active())
			{
				match_assert(THIS_FILE, 2356, TEST_BIT(player_acknowledged_mask, player_index));

				s_player_identifier player_identifier;
				player->get_identifier(&player_identifier);
				match_assert(THIS_FILE, 2360, m_watcher->get_player_is_in_game(player_index, &player_identifier));
			}
		}
	}
}
#endif

void c_simulation_world::update_player_activation()
{
	long player_index;
	unsigned long player_acknowledged_mask = get_acknowledged_player_mask();

	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		c_simulation_player *player = &m_players[player_index];
		if (player->exists() && !player->active())
		{
			s_player_identifier player_identifier;
			player->get_identifier(&player_identifier);

			if (m_watcher->get_player_is_in_game(player_index, &player_identifier) && TEST_BIT(player_acknowledged_mask, player_index) && !player->pending_deletion())
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:world: player %d going active", player_index));

				player->set_active(true);
			}
		}
	}

	verify_player_activation();
}

bool c_simulation_world::join_timeout_expired() const
{
	match_assert(THIS_FILE, 2414, is_authority());

	long total_join_time = m_total_join_time;
	if (m_world_state == _simulation_world_state_joining)
	{
		total_join_time += network_time_since(m_world_state_data.joining.join_start_timestamp);
	}

	return total_join_time >= g_network_configuration.simulation.world.maximum_total_join_time;
}

bool c_simulation_world::view_has_acknowledged_active_players(c_simulation_view const *view) const
{
	unsigned long view_acknowledged_player_mask = view->get_acknowledged_player_mask();
	unsigned long player_active_mask = get_player_active_mask();

	match_assert(THIS_FILE, 2438, view);

	bool acknowledged_all_players = (view_acknowledged_player_mask & player_active_mask) == player_active_mask;

	return acknowledged_all_players;
}

void c_simulation_world::get_player_machine(long player_index, s_machine_identifier *machine_identifier) const
{
	match_assert(THIS_FILE, 2449, player_index>=0 && player_index<k_maximum_players);
	match_assert(THIS_FILE, 2450, machine_identifier);

	match_assert(THIS_FILE, 2452, m_players[player_index].exists());
	m_players[player_index].get_machine_identifier(machine_identifier);
}

c_simulation_player *c_simulation_world::find_player_by_machine(s_machine_identifier const *machine_identifier, long user_index)
{
	long machine_index = NONE;
	c_simulation_player *player = NULL;

	match_assert(THIS_FILE, 2470, machine_identifier);
	match_assert(THIS_FILE, 2471, user_index>=0 && user_index<k_number_of_users);

	{
		unsigned long machine_valid_mask;
		s_machine_identifier machine_identifiers[k_maximum_machines];
		players_get_machines(&machine_valid_mask, machine_identifiers);

		for (long test_machine_index = 0; test_machine_index < k_maximum_machines; test_machine_index++)
		{
			if (TEST_BIT(machine_valid_mask, test_machine_index) && csmemcmp(machine_identifier, &machine_identifiers[test_machine_index], sizeof(s_machine_identifier)) == 0)
			{
				machine_index = test_machine_index;
				break;
			}
		}
	}

	if (machine_index != NONE)
	{
		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (m_players[player_index].exists())
			{
				long player_datum_index = m_players[player_index].get_player_index();
				::player_datum *player_datum = DATUM_GET(player_data, player_datum_index, ::player_datum);
				if (player_datum->machine_index == machine_index && player_datum->machine_user_index == user_index)
				{
					match_assert(THIS_FILE, 2509, !TEST_BIT(player_datum->flags, _player_left_game_bit));

					player = &m_players[player_index];
					match_assert(THIS_FILE, 2515, player->exists());
					break;
				}
			}
		}
	}

	return player;
}

unsigned long c_simulation_world::get_acknowledged_player_mask() const
{
	unsigned long player_acknowledged_mask = 0;

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (m_players[player_index].exists())
		{
			SET_BIT(player_acknowledged_mask, player_index, true);
		}
	}

	{
		s_simulation_world_view_iterator iterator;
		c_simulation_view *view;
		iterator_begin(&iterator, k_simulation_view_mask_client);
		while (iterator_next(&iterator, &view))
		{
			match_assert(THIS_FILE, 2552, view);

			if (view->client_in_game())
			{
				player_acknowledged_mask &= view->get_acknowledged_player_mask();
			}
			else
			{
				match_assert(THIS_FILE, 2560, !view->active());
			}
		}
	}

	return player_acknowledged_mask;
}

void c_simulation_world::send_player_acknowledgements(bool force_acknowledgement)
{
	match_assert(THIS_FILE, 2575, exists());
	match_assert(THIS_FILE, 2576, !is_authority());
	match_assert(THIS_FILE, 2577, m_watcher);

	c_simulation_view *view = get_authority_view();
	if (view && view->established())
	{
		s_network_message_player_acknowledge message;
		unsigned long machine_valid_mask;
		s_machine_identifier machine_identifiers[k_network_maximum_machines_per_session];
		if (m_watcher->get_pending_acknowledgement(force_acknowledgement, &machine_valid_mask, machine_identifiers, &message.player_valid_mask, &message.player_in_game_mask, message.player_identifiers))
		{
			static c_network_event event;
			if (event.query(_network_event_level_message))
			{
				char acknowledgement_status[1024];
				event.generate("simulation:players: sent acknowledgement (%s: machines 0x%04X players 0x%04X/0x%04X) (watcher: %s)",
					force_acknowledgement ? "FORCED" : "PENDING",
					machine_valid_mask,
					message.player_valid_mask,
					message.player_in_game_mask,
					m_watcher->get_acknowledgement_status(sizeof(acknowledgement_status), acknowledgement_status));
			}

			view->send_message(_network_message_player_acknowledge, sizeof(message), &message);
		}
	}
}

void c_simulation_world::delete_all_players()
{
	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (m_players[player_index].exists())
		{
			m_players[player_index].destroy();
		}
	}
}

long c_simulation_world::create_actor(long simulation_actor_index, long unit_index)
{
	long new_actor_index = simulation_actor_index;

	match_assert(THIS_FILE, 2634, is_distributed());

	if (new_actor_index == NONE)
	{
		for (long test_actor_index = 0; test_actor_index < k_network_maximum_actors_per_simulation; test_actor_index++)
		{
			if (!m_actors[test_actor_index].exists())
			{
				new_actor_index = test_actor_index;
				break;
			}
		}
	}

	if (new_actor_index != NONE)
	{
		match_assert(THIS_FILE, 2653, new_actor_index>=0 && new_actor_index<k_network_maximum_actors_per_simulation);
		match_assert(THIS_FILE, 2654, !m_actors[new_actor_index].exists());

		m_actors[new_actor_index].initialize(this, new_actor_index, unit_index);
	}

	return new_actor_index;
}

void c_simulation_world::delete_actor(long simulation_actor_index)
{
	match_assert(THIS_FILE, 2667, is_distributed());
	match_assert(THIS_FILE, 2668, simulation_actor_index>=0 && simulation_actor_index<k_network_maximum_actors_per_simulation);
	match_assert(THIS_FILE, 2669, m_actors[simulation_actor_index].exists());

	m_actors[simulation_actor_index].destroy();
}

bool c_simulation_world::actor_exists(long simulation_actor_index) const
{
	match_assert(THIS_FILE, 2680, is_distributed());
	match_assert(THIS_FILE, 2681, simulation_actor_index>=0 && simulation_actor_index<k_network_maximum_actors_per_simulation);

	return m_actors[simulation_actor_index].exists();
}

void c_simulation_world::delete_all_actors()
{
	for (long actor_index = 0; actor_index < k_network_maximum_actors_per_simulation; actor_index++)
	{
		if (m_actors[actor_index].exists())
		{
			m_actors[actor_index].destroy();
		}
	}
}

void c_simulation_world::recreate_players()
{
	delete_all_players();

	c_data_iterator<player_datum> iterator;
	iterator.begin(player_data);
	while (iterator.next())
	{
		player_datum *player = iterator.get_datum();
		if (!TEST_BIT(player->flags, _player_left_game_bit))
		{
			create_player(iterator.get_index());
		}
	}
}

void c_simulation_world::handle_synchronous_client_actions(s_machine_identifier const *remote_machine_identifier, unsigned long valid_user_mask, player_action const *user_actions)
{
	match_assert(THIS_FILE, 2738, remote_machine_identifier);
	match_assert(THIS_FILE, 2739, memcmp(remote_machine_identifier, &m_local_machine_identifier, sizeof(m_local_machine_identifier))!=0);

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (TEST_BIT(valid_user_mask, user_index))
		{
			c_simulation_player *local_user = find_player_by_machine(remote_machine_identifier, user_index);
			if (local_user)
			{
				local_user->handle_remote_synchronous_input(&user_actions[user_index]);
			}
		}
	}
}

bool c_simulation_world::synchronous_gamestate_write_in_progress() const
{
	bool write_in_progress = false;

	if (exists() && !is_authority() && !is_distributed())
	{
		write_in_progress = m_synchronous_gamestate_write_progress != NONE;
	}

	return write_in_progress;
}

void c_simulation_world::synchronous_gamestate_flush()
{
	match_assert(THIS_FILE, 2775, exists());
	match_assert(THIS_FILE, 2776, m_world_type==_simulation_world_type_synchronous_client);

	game_state_call_before_save_procs(0);
	game_state_call_after_save_procs(0);
}

void c_simulation_world::synchronous_gamestate_read_begin(long *gamestate_size)
{
	match_assert(THIS_FILE, 2790, exists());
	match_assert(THIS_FILE, 2791, m_world_type==_simulation_world_type_synchronous_authority);
	match_assert(THIS_FILE, 2792, !m_synchronous_gamestate_read_in_progress);

	game_state_call_before_save_procs(0);
	m_synchronous_gamestate_read_in_progress = true;

	match_assert(THIS_FILE, 2807, gamestate_size);
	game_state_get_buffer_address(gamestate_size);
}

void c_simulation_world::synchronous_gamestate_read(long gamestate_block_offset, long gamestate_block_size, void const **gamestate_data)
{
	long gamestate_size;
	void const *gamestate_buffer = game_state_get_buffer_address(&gamestate_size);

	match_assert(THIS_FILE, 2822, exists());
	match_assert(THIS_FILE, 2823, m_world_type==_simulation_world_type_synchronous_authority);
	match_assert(THIS_FILE, 2824, m_synchronous_gamestate_read_in_progress);

	match_assert(THIS_FILE, 2826, gamestate_block_offset>=0);
	match_assert(THIS_FILE, 2827, gamestate_block_size>0);
	match_assert(THIS_FILE, 2828, gamestate_block_offset+gamestate_block_size<=gamestate_size);

	match_assert(THIS_FILE, 2830, gamestate_data);
	*gamestate_data = offset_pointer(gamestate_buffer, gamestate_block_offset);
}

void c_simulation_world::synchronous_gamestate_read_end()
{
	match_assert(THIS_FILE, 2840, exists());
	match_assert(THIS_FILE, 2841, m_world_type==_simulation_world_type_synchronous_authority);
	match_assert(THIS_FILE, 2842, m_synchronous_gamestate_read_in_progress);

	m_synchronous_gamestate_read_in_progress = false;
	game_state_call_after_save_procs(0);
}

bool c_simulation_world::synchronous_gamestate_write_begin()
{
	bool success = false;

	match_assert(THIS_FILE, 2859, exists());
	match_assert(THIS_FILE, 2860, m_world_type==_simulation_world_type_synchronous_client);
	match_assert(THIS_FILE, 2861, !synchronous_gamestate_write_in_progress());
	match_assert(THIS_FILE, 2862, m_synchronous_gamestate_write_buffer==NULL);

	m_synchronous_gamestate_write_buffer = texture_cache_malloc(k_synchronous_gamestate_write_buffer_size, _texture_cache_allocation_more_reliable, THIS_FILE, 2864, NULL, NULL, NULL);
	if (m_synchronous_gamestate_write_buffer)
	{
		m_synchronous_gamestate_write_progress = 0;
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:world:gamestate: OUT OF MEMORY allocating gamestate write buffer (%d bytes)", k_synchronous_gamestate_write_buffer_size));
	}

	return success;
}

bool c_simulation_world::synchronous_gamestate_write_compressed(long gamestate_block_offset, long gamestate_block_size, void const *gamestate_data)
{
	bool success = false;

	match_assert(THIS_FILE, 2888, exists());
	match_assert(THIS_FILE, 2889, m_world_type==_simulation_world_type_synchronous_client);

	if (synchronous_gamestate_write_in_progress())
	{
		if (m_synchronous_gamestate_write_progress == gamestate_block_offset)
		{
			match_assert(THIS_FILE, 2895, gamestate_block_offset+gamestate_block_size >= gamestate_block_offset);

			if (m_synchronous_gamestate_write_buffer && gamestate_block_offset >= 0 && gamestate_block_size > 0 && gamestate_block_offset + gamestate_block_size <= k_synchronous_gamestate_write_buffer_size)
			{
				void *destination = offset_pointer(m_synchronous_gamestate_write_buffer, gamestate_block_offset);
				csmemcpy(destination, gamestate_data, gamestate_block_size);
				m_synchronous_gamestate_write_progress = m_synchronous_gamestate_write_progress + gamestate_block_size;
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:world:gamestate: gamestate offset/size %d/%d overflowed buffer [0, %d)", gamestate_block_offset, gamestate_block_size, k_synchronous_gamestate_write_buffer_size));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:world:gamestate: out-of-order gamestate offset/size [%d]/[%d] != expected [%d]", gamestate_block_offset, gamestate_block_size, m_synchronous_gamestate_write_progress));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:world:gamestate: no gamestate transfer in progress, ignoring block offset/size [%d]/[%d]", gamestate_block_offset, gamestate_block_size));
	}

	return success;
}

bool c_simulation_world::synchronous_gamestate_write_decompress(long compressed_size)
{
	bool success = false;

	match_assert(THIS_FILE, 2939, exists());
	match_assert(THIS_FILE, 2940, m_world_type==_simulation_world_type_synchronous_client);

	if (synchronous_gamestate_write_in_progress())
	{
		if (m_synchronous_gamestate_write_progress == compressed_size && m_synchronous_gamestate_write_buffer)
		{
			long gamestate_size;
			void const *buffer = game_state_get_buffer_address(&gamestate_size);
			unsigned long gamestate_decompressed_size;
			char scratch_buffer[k_synchronous_gamestate_decompression_scratch_size];

			game_state_call_before_load_procs(0);
			if (runtime_data_decompress(m_synchronous_gamestate_write_buffer, compressed_size, (void *)buffer, &gamestate_decompressed_size, gamestate_size, sizeof(scratch_buffer), scratch_buffer) && gamestate_decompressed_size == gamestate_size)
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:world:gamestate: successfully decompressed gamestate (%d -> %d bytes, time #%d)", compressed_size, gamestate_decompressed_size, game_time_get()));
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:world:gamestate: gamestate didn't decompress successfully"));
				{
					NETWORK_EVENT(_network_event_level_critical, ("simulation:world:gamestate: networking trashed your gamestate, you might crash now"));
				}
				main_halt_and_display_errors();
			}
			game_state_call_after_load_procs(0);

			synchronous_gamestate_write_end();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:world:gamestate: can't decompress, haven't received all compressed gamestate yet ([%d] != expected [%d] bytes)", m_synchronous_gamestate_write_progress, compressed_size));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:world:gamestate: no gamestate transfer in progress, can't decompress"));
	}

	return success;
}

void c_simulation_world::synchronous_gamestate_write_end()
{
	match_assert(THIS_FILE, 3000, exists());
	match_assert(THIS_FILE, 3001, m_world_type==_simulation_world_type_synchronous_client);
	match_assert(THIS_FILE, 3002, synchronous_gamestate_write_in_progress());

	match_assert(THIS_FILE, 3004, m_synchronous_gamestate_write_progress!=NONE);
	match_assert(THIS_FILE, 3005, m_synchronous_gamestate_write_buffer!=NULL);

	texture_cache_free(m_synchronous_gamestate_write_buffer, THIS_FILE, 3008);
	m_synchronous_gamestate_write_buffer = NULL;
	m_synchronous_gamestate_write_progress = NONE;
}

void c_simulation_world::update_queue_reset()
{
	match_assert(THIS_FILE, 3019, exists());
	match_assert(THIS_FILE, 3020, !m_time_running);
	match_assert(THIS_FILE, 3021, !runs_simulation());

	s_simulation_queued_update *update = m_update_queue_head;
	s_simulation_queued_update *next_update;
	while (update)
	{
		network_heap_verify_block(THIS_FILE, 3030, _network_memory_block_simulation_synchronous_client, update);
		next_update = update->next;
		network_heap_free_block(THIS_FILE, 3033, _network_memory_block_simulation_synchronous_client, update);
		update = next_update;
	}

	m_update_queue_head = NULL;
	m_update_queue_tail = NULL;
	m_update_queue_length = 0;
	m_update_queue_latest_update_number_received = NONE;
	m_update_queue_next_update_number_to_dequeue = 0;
}

void c_simulation_world::update_queue_start(long next_update_number)
{
	match_assert(THIS_FILE, 3053, exists());
	match_assert(THIS_FILE, 3054, !m_time_running);
	match_assert(THIS_FILE, 3055, !runs_simulation());

	update_queue_reset();
	match_assert(THIS_FILE, 3059, m_update_queue_length==0);

	m_update_queue_latest_update_number_received = next_update_number - 1;
	m_update_queue_next_update_number_to_dequeue = next_update_number;

	NETWORK_EVENT(_network_event_level_message, ("simulation:world: update queue started at #%d (expected: #%d)", m_update_queue_latest_update_number_received, m_update_queue_next_update_number_to_dequeue));
}

void c_simulation_world::update_queue_stop()
{
	match_assert(THIS_FILE, 3075, exists());
	match_assert(THIS_FILE, 3076, !m_time_running);
	match_assert(THIS_FILE, 3077, !runs_simulation());

	update_queue_reset();
}

bool c_simulation_world::update_queue_handle_server_update(struct simulation_update const *update)
{
	s_simulation_queued_update *new_update = NULL;
	bool success = false;

	match_assert(THIS_FILE, 3091, update);

	match_assert(THIS_FILE, 3093, exists());
	match_assert(THIS_FILE, 3094, m_time_running);
	match_assert(THIS_FILE, 3095, !runs_simulation());

	match_assert(THIS_FILE, 3098, update->update_number==update_queue_get_next_expected_update_number());
	match_assert(THIS_FILE, 3099, m_update_queue_tail==NULL || (update->update_number==m_update_queue_tail->update.update_number+1));

	s_simulation_queued_update *update_node = (s_simulation_queued_update *)network_heap_allocate_block(THIS_FILE, 3105, _network_memory_block_simulation_synchronous_client, sizeof(s_simulation_queued_update));
	if (update_node)
	{
		if (m_update_queue_tail == NULL)
		{
			m_update_queue_head = update_node;
		}
		else
		{
			network_heap_verify_block(THIS_FILE, 3115, _network_memory_block_simulation_synchronous_client, m_update_queue_tail);
			m_update_queue_tail->next = update_node;
		}

		update_node->next = NULL;
		m_update_queue_tail = update_node;
		m_update_queue_length++;
		new_update = update_node;
	}

	if (new_update)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("simulation:world: update queue received #%d (previously received: #%d)", update->update_number, m_update_queue_next_update_number_to_dequeue));

		new_update->update = *update;
		m_update_queue_latest_update_number_received = update->update_number;
		success = true;
	}
	else
	{
		static c_network_event event;
		if (event.query(_network_event_level_error))
		{
			char heapbuf[1024];
			event.generate("simulation:world: OUT OF MEMORY allocating stored update [#%d] (queue [#%d]/[#%d] length [%d]) [%s]", update->update_number, m_update_queue_next_update_number_to_dequeue, m_update_queue_latest_update_number_received, m_update_queue_length, network_heap_describe(heapbuf, sizeof(heapbuf)));
		}
	}

	return success;
}

void c_simulation_world::update_queue_retrieve_update(struct simulation_update *update)
{
	match_assert(THIS_FILE, 3160, update);
	match_assert(THIS_FILE, 3161, exists());
	match_assert(THIS_FILE, 3162, m_time_running);
	match_assert(THIS_FILE, 3163, !runs_simulation());

	match_assert(THIS_FILE, 3166, m_update_queue_next_update_number_to_dequeue<=m_update_queue_latest_update_number_received);
	match_assert(THIS_FILE, 3167, m_update_queue_length>0);
	match_assert(THIS_FILE, 3168, m_update_queue_head!=NULL);

	s_simulation_queued_update *update_node = m_update_queue_head;
	network_heap_verify_block(THIS_FILE, 3172, _network_memory_block_simulation_synchronous_client, update_node);
	match_assert(THIS_FILE, 3173, update_node->update.update_number==m_update_queue_next_update_number_to_dequeue);

	csmemcpy(update, &update_node->update, sizeof(struct simulation_update));

	m_update_queue_head = update_node->next;
	if (m_update_queue_tail == update_node)
	{
		m_update_queue_tail = NULL;
	}

	network_heap_free_block(THIS_FILE, 3183, _network_memory_block_simulation_synchronous_client, update_node);
	m_update_queue_length--;
	m_update_queue_next_update_number_to_dequeue++;

	if (m_update_queue_length > 0)
	{
		match_assert(THIS_FILE, 3190, m_update_queue_head!=NULL);
		network_heap_verify_block(THIS_FILE, 3191, _network_memory_block_simulation_synchronous_client, m_update_queue_head);
		match_assert(THIS_FILE, 3192, m_update_queue_head->update.update_number==m_update_queue_next_update_number_to_dequeue);
	}
}

long c_simulation_world::update_queue_get_available_updates() const
{
	match_assert(THIS_FILE, 3203, exists());
	match_assert(THIS_FILE, 3204, m_time_running);
	match_assert(THIS_FILE, 3205, !runs_simulation());

	long available_updates = m_update_queue_latest_update_number_received - m_update_queue_next_update_number_to_dequeue + 1;
	match_assert(THIS_FILE, 3208, m_update_queue_length==available_updates);

	return available_updates;
}

long c_simulation_world::update_queue_get_next_expected_update_number() const
{
	return m_update_queue_latest_update_number_received + 1;
}

c_simulation_view *c_simulation_world::get_authority_view()
{
	c_simulation_view *view = NULL;

	match_assert(THIS_FILE, 3226, exists());

	s_simulation_world_view_iterator iterator;
	iterator_begin(&iterator, k_simulation_view_mask_authority);
	if (iterator_next(&iterator, &view))
	{
		match_assert(THIS_FILE, 3232, view!=NULL);
	}

	return view;
}

c_simulation_view *c_simulation_world::get_client_view_by_machine_index(long remote_machine_index)
{
	c_simulation_view *view = NULL;

	match_assert(THIS_FILE, 3250, exists());

	s_simulation_world_view_iterator iterator;
	c_simulation_view *test_view;
	iterator_begin(&iterator, k_simulation_view_mask_client);
	while (iterator_next(&iterator, &test_view))
	{
		match_assert(THIS_FILE, 3256, test_view!=NULL);
		if (test_view->get_machine_index() == remote_machine_index)
		{
			view = test_view;
			break;
		}
	}

	return view;
}

c_simulation_view *c_simulation_world::get_client_view_by_machine_identifier(s_machine_identifier const *remote_machine_identifier)
{
	c_simulation_view *view = NULL;

	match_assert(THIS_FILE, 3275, exists());
	match_assert(THIS_FILE, 3276, remote_machine_identifier);

	s_simulation_world_view_iterator iterator;
	c_simulation_view *test_view;
	iterator_begin(&iterator, k_simulation_view_mask_client);
	while (iterator_next(&iterator, &test_view))
	{
		match_assert(THIS_FILE, 3284, test_view!=NULL);

		s_machine_identifier test_view_identifier;
		test_view->get_machine_identifier(&test_view_identifier);
		if (csmemcmp(&test_view_identifier, remote_machine_identifier, sizeof(s_machine_identifier)) == 0)
		{
			view = test_view;
			break;
		}
	}

	return view;
}

c_simulation_view *c_simulation_world::get_view_by_channel(long channel_index)
{
	c_simulation_view *view = NULL;

	match_assert(THIS_FILE, 3305, exists());

	s_simulation_world_view_iterator iterator;
	c_simulation_view *test_view;
	iterator_begin(&iterator, ULONG_MAX);
	while (iterator_next(&iterator, &test_view))
	{
		match_assert(THIS_FILE, 3310, test_view!=NULL);
		if (test_view->get_channel() == channel_index)
		{
			view = test_view;
			break;
		}
	}

	return view;
}

c_simulation_view *c_simulation_world::get_view_by_observer(long observer_channel_index)
{
	c_simulation_view *view = NULL;

	match_assert(THIS_FILE, 3329, exists());

	s_simulation_world_view_iterator iterator;
	c_simulation_view *test_view;
	iterator_begin(&iterator, ULONG_MAX);
	while (iterator_next(&iterator, &test_view))
	{
		match_assert(THIS_FILE, 3334, test_view!=NULL);
		if (test_view->get_observer_channel() == observer_channel_index)
		{
			view = test_view;
			break;
		}
	}

	return view;
}

long c_simulation_world::get_machine_index_by_identifier(s_machine_identifier const *remote_machine_identifier) const
{
	match_assert(THIS_FILE, 3349, exists());
	match_assert(THIS_FILE, 3350, m_watcher);

	return m_watcher->get_machine_index_by_identifier(remote_machine_identifier);
}

bool c_simulation_world::relinquish_authority()
{
	bool success = false;

	match_assert(THIS_FILE, 3362, exists());
	match_assert(THIS_FILE, 3363, !is_local());
	match_assert(THIS_FILE, 3364, is_authority());

	NETWORK_EVENT(_network_event_level_message, ("simulation:world: relinquishing authority"));

	switch (m_world_type)
	{
	case _simulation_world_type_synchronous_authority:
	case _simulation_world_type_distributed_authority:
	{
		long new_game_simulation;
		if (m_world_type == _simulation_world_type_synchronous_authority)
		{
			new_game_simulation = _game_simulation_synchronous_client;
		}
		else
		{
			new_game_simulation = _game_simulation_distributed_client;
		}

		c_simulation_watcher *watcher = m_watcher;
		c_simulation_distributed_world *distributed_world = m_distributed_world;
		long local_machine_index = get_machine_index();
		s_machine_identifier local_machine_identifier;
		get_machine_identifier(&local_machine_identifier);
		bool attached_to_map = m_attached_to_map;

		destroy_world();

		if (game_results_get_game_recording())
		{
			game_results_stop_recording();
		}

		match_assert(THIS_FILE, 3408, !game_results_get_game_updating());
		match_assert(THIS_FILE, 3409, !game_results_get_game_recording());

		game_simulation_set(new_game_simulation);
		simulation_invalidate();
		initialize_world(simulation_get_type_collection(), watcher, distributed_world);
		set_machine_identifier(&local_machine_identifier);
		set_machine_index(local_machine_index);
		recreate_players();

		if (attached_to_map)
		{
			attach_to_map();
		}

		success = true;
	}
	break;
	default:
		match_unreachable(THIS_FILE, 3439);
		break;
	}

	return success;
}

bool c_simulation_world::claim_authority()
{
	bool success = false;

	NETWORK_EVENT(_network_event_level_message, ("simulation:world: claiming authority"));

	match_assert(THIS_FILE, 3454, exists());
	match_assert(THIS_FILE, 3455, !is_local());
	match_assert(THIS_FILE, 3456, !is_authority());

	switch (m_world_type)
	{
	case _simulation_world_type_synchronous_client:
		if (synchronous_gamestate_write_in_progress())
		{
		}
		else
		{
			c_simulation_watcher *watcher = m_watcher;
			c_simulation_distributed_world *distributed_world = m_distributed_world;
			long local_machine_index = get_machine_index();
			s_machine_identifier local_machine_identifier;
			get_machine_identifier(&local_machine_identifier);
			bool attached_to_map = m_attached_to_map;

			destroy_world();

			match_assert(THIS_FILE, 3487, game_results_get_game_recording()==game_engine_running());

			game_simulation_set(_game_simulation_synchronous_server);
			initialize_world(simulation_get_type_collection(), watcher, distributed_world);
			set_machine_identifier(&local_machine_identifier);
			set_machine_index(local_machine_index);
			recreate_players();

			if (attached_to_map)
			{
				attach_to_map();
			}

			simulation_abort_reset();
			change_state_joining(0);
			change_state_active();
			success = true;
		}
		break;
	case _simulation_world_type_distributed_client:
		match_assert(THIS_FILE, 3525, !game_is_dedicated());

		disconnect();

		match_assert(THIS_FILE, 3532, !game_results_get_game_updating());
		match_assert(THIS_FILE, 3533, !game_results_get_game_recording());

		match_assert(THIS_FILE, 3536, m_world_type==_simulation_world_type_distributed_client);
		m_world_type = _simulation_world_type_distributed_authority;
		game_simulation_set(_game_simulation_distributed_server);

		match_assert(THIS_FILE, 3541, m_distributed_world);
		m_distributed_world->m_entity_manager.make_all_local();

		recreate_players();
		game_create_missing_objects();
		object_placement_create_bsp_objects();
		breakable_surfaces_initialize_for_distributed_networking();

		if (game_engine_running())
		{
			game_engine_promote_to_simulation_authority();
		}

		if (game_engine_running())
		{
			game_results_start_recording();
		}

		simulation_abort_reset();
		success = true;
		break;
	default:
		match_unreachable(THIS_FILE, 3578);
		break;
	}

	return success;
}

void c_simulation_world::disconnect()
{
	if (is_connected() || is_joining() || m_view_count > 0)
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:world: disconnected (state %s, %d views)", get_state_string(m_world_state), m_view_count));
	}

	remove_all_views();

	if (is_connected() || is_joining())
	{
		change_state_disconnected();
	}
}

void c_simulation_world::handle_view_establishment(c_simulation_view *view, bool established)
{
	if (established && view == get_authority_view())
	{
		match_assert(THIS_FILE, 3618, !is_authority());

		simulation_reset();
		send_player_acknowledgements(true);
	}
}

void c_simulation_world::handle_view_activation(c_simulation_view *view, bool active)
{
	if (active && view == get_authority_view() && is_joining())
	{
		update_client_join_progress();
	}
}

void c_simulation_world::change_state_internal(long new_state)
{
	match_assert(THIS_FILE, 3663, exists());
	match_assert(THIS_FILE, 3664, new_state>_simulation_world_type_none && new_state<k_simulation_world_state_count);
	match_assert(THIS_FILE, 3665, new_state!=m_world_state);

	if (!is_local())
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:world: state %s -> %s", get_state_string(m_world_state), get_state_string(new_state)));
	}

	if (new_state == _simulation_world_state_active)
	{
		match_assert(THIS_FILE, 3675, time_running());
	}
	else
	{
		time_set_immediate_update(false);
		if (time_running())
		{
			time_stop();
		}
	}

	switch (m_world_state)
	{
	case _simulation_world_state_joining:
		if (is_authority())
		{
			m_total_join_time += network_time_since(m_world_state_data.joining.join_start_timestamp);
		}

		if (new_state == _simulation_world_state_active)
		{
		}
		else
		{
			if (synchronous_gamestate_write_in_progress())
			{
				synchronous_gamestate_write_end();
			}

			m_unsuccessful_join_attempts++;

			NETWORK_EVENT(_network_event_level_message, ("simulation:world: recording an unsuccessful join (now %d failures)", m_unsuccessful_join_attempts));
		}
		break;
	case _simulation_world_state_active:
		m_last_active_timestamp = network_time_get();
		break;
	}

	match_assert(THIS_FILE, 3721, !synchronous_gamestate_write_in_progress());

	m_world_state = new_state;
}

void c_simulation_world::change_state_joining(unsigned long joining_client_machine_mask)
{
	match_assert(THIS_FILE, 3733, exists());

	match_assert(THIS_FILE, 3737, (!is_connected() && !is_dead()) || is_active());

	change_state_internal(_simulation_world_state_joining);
	m_world_state_data.joining.join_start_timestamp = network_time_get();
	m_world_state_data.joining.join_client_machine_mask = joining_client_machine_mask;
}

void c_simulation_world::change_state_active()
{
	match_assert(THIS_FILE, 3750, exists());

	match_assert(THIS_FILE, 3753, is_joining());

	m_unsuccessful_join_attempts = 0;

	if (time_running())
	{
		match_assert(THIS_FILE, 3765, m_world_type==_simulation_world_type_synchronous_client);
		match_assert(THIS_FILE, 3766, m_time_immediate_update);

		time_set_immediate_update(false);
	}
	else
	{
		time_start(m_next_update_number);
	}

	change_state_internal(_simulation_world_state_active);
	m_world_state_data.active_client_machine_mask = 0;
}

void c_simulation_world::change_state_disconnected()
{
	match_assert(THIS_FILE, 3788, exists());
	match_assert(THIS_FILE, 3789, m_world_state!=_simulation_world_state_dead);

	if (m_world_state != _simulation_world_state_disconnected)
	{
		change_state_internal(_simulation_world_state_disconnected);
		m_world_state_data.disconnected_timestamp = network_time_get();
	}
}

void c_simulation_world::change_state_dead()
{
	match_assert(THIS_FILE, 3804, exists());

	if (!is_dead())
	{
		disconnect();
		change_state_internal(_simulation_world_state_dead);
	}
}

void c_simulation_world::change_state_handoff()
{
	match_assert(THIS_FILE, 3822, exists());
	match_assert(THIS_FILE, 3823, is_authority());

	if (is_active())
	{
		change_state_internal(_simulation_world_state_handoff);
	}
	else
	{
		change_state_leaving();
	}
}

void c_simulation_world::change_state_leaving()
{
	match_assert(THIS_FILE, 3843, exists());

	if ((is_connected() || is_joining()) && m_world_state != _simulation_world_state_leaving)
	{
		change_state_internal(_simulation_world_state_leaving);
	}
}

char const *c_simulation_world::get_type_string(long world_type)
{
	char const *type_string = "<unknown>";

	switch (world_type)
	{
	case _simulation_world_type_none:
		type_string = "none";
		break;
	case _simulation_world_type_local:
		type_string = "local";
		break;
	case _simulation_world_type_synchronous_authority:
		type_string = "sync-server";
		break;
	case _simulation_world_type_synchronous_client:
		type_string = "sync-client";
		break;
	case _simulation_world_type_distributed_authority:
		type_string = "dist-server";
		break;
	case _simulation_world_type_distributed_client:
		type_string = "dist-client";
		break;
	}

	return type_string;
}

char const *c_simulation_world::get_state_string(long world_state)
{
	char const *state_string = "<unknown>";

	switch (world_state)
	{
	case _simulation_world_state_none:
		state_string = "none";
		break;
	case _simulation_world_state_dead:
		state_string = "dead";
		break;
	case _simulation_world_state_disconnected:
		state_string = "disconnected";
		break;
	case _simulation_world_state_joining:
		state_string = "joining";
		break;
	case _simulation_world_state_active:
		state_string = "active";
		break;
	case _simulation_world_state_handoff:
		state_string = "handoff";
		break;
	case _simulation_world_state_leaving:
		state_string = "leaving";
		break;
	}

	return state_string;
}

bool c_simulation_world::get_failure_status(long *failure_count, long *failure_timeout) const
{
	bool potential_failure = false;

	match_assert(THIS_FILE, 3944, failure_count);
	match_assert(THIS_FILE, 3945, failure_timeout);
	match_assert(THIS_FILE, 3946, exists());

	if (!is_active() && !is_dead())
	{
		*failure_count = m_unsuccessful_join_attempts;
		*failure_timeout = network_time_since(m_last_active_timestamp);
		potential_failure = true;
	}

	return potential_failure;
}

void c_simulation_world::get_join_status(long *join_time_elapsed, long *join_time_to_abort, long *join_attempt_count, long *join_attempt_maximum, long *join_client_establishing_count, long *join_client_waiting_count, long *join_client_joining_count, long *join_client_complete_count, long *join_client_total_count, long *join_time_to_failure) const
{
	long time_since_last_active = network_time_since(m_last_active_timestamp);

	match_assert(THIS_FILE, 3972, join_time_elapsed);
	match_assert(THIS_FILE, 3973, join_time_to_abort);
	match_assert(THIS_FILE, 3974, join_attempt_count);
	match_assert(THIS_FILE, 3975, join_attempt_maximum);
	match_assert(THIS_FILE, 3976, join_client_establishing_count);
	match_assert(THIS_FILE, 3977, join_client_waiting_count);
	match_assert(THIS_FILE, 3978, join_client_joining_count);
	match_assert(THIS_FILE, 3979, join_client_complete_count);
	match_assert(THIS_FILE, 3980, join_client_total_count);
	match_assert(THIS_FILE, 3981, join_time_to_failure);
	match_assert(THIS_FILE, 3982, exists());
	match_assert(THIS_FILE, 3983, m_world_state==_simulation_world_state_joining);

	*join_time_elapsed = network_time_since(m_world_state_data.joining.join_start_timestamp);
	*join_time_to_abort = g_network_configuration.simulation.world.join_timeout - *join_time_elapsed;
	*join_time_to_failure = g_network_configuration.simulation.world.client_activation_failure_timeout - time_since_last_active;
	*join_attempt_count = 0;
	*join_attempt_maximum = 0;
	*join_client_establishing_count = 0;
	*join_client_waiting_count = 0;
	*join_client_joining_count = 0;
	*join_client_complete_count = 0;
	*join_client_total_count = 0;

	if (is_authority())
	{
		*join_client_total_count = m_view_count;

		s_simulation_world_view_iterator iterator;
		c_simulation_view *view;
		iterator_begin(&iterator, k_simulation_view_mask_client);
		while (iterator_next(&iterator, &view))
		{
			match_assert(THIS_FILE, 4009, view);

			if (!view->is_dead(NULL))
			{
				if (view->established())
				{
					if (view->get_view_establishment_mode() == _simulation_view_establishment_mode_joining)
					{
						if (view->client_join_is_finished())
						{
							(*join_client_complete_count)++;
						}
						else
						{
							(*join_client_joining_count)++;
						}
					}
					else
					{
						(*join_client_waiting_count)++;
					}
				}
				else
				{
					(*join_client_establishing_count)++;
				}
			}
		}
	}
	else
	{
		*join_attempt_count = m_unsuccessful_join_attempts;
		*join_attempt_maximum = g_network_configuration.simulation.world.client_join_failure_count;
	}
}

void c_simulation_world::get_disconnected_status(long *disconnected_time_elapsed, long *disconnected_time_to_failure) const
{
	long time_since_last_active = network_time_since(m_last_active_timestamp);

	match_assert(THIS_FILE, 4057, disconnected_time_elapsed);
	match_assert(THIS_FILE, 4058, disconnected_time_to_failure);
	match_assert(THIS_FILE, 4059, exists());
	match_assert(THIS_FILE, 4060, m_world_state==_simulation_world_state_disconnected);

	*disconnected_time_elapsed = network_time_since(m_world_state_data.disconnected_timestamp);
	*disconnected_time_to_failure = g_network_configuration.simulation.world.client_activation_failure_timeout - time_since_last_active;
}

void c_simulation_world::get_update_queue_status(long *next_update_dequeue, long *last_update_received) const
{
	match_assert(THIS_FILE, 4072, next_update_dequeue);
	match_assert(THIS_FILE, 4073, last_update_received);
	match_assert(THIS_FILE, 4074, exists());
	match_assert(THIS_FILE, 4075, !runs_simulation());

	*next_update_dequeue = m_update_queue_next_update_number_to_dequeue;
	*last_update_received = m_update_queue_latest_update_number_received;
}

void c_simulation_world::get_synchronous_client_status(long *gamestate_write_progress) const
{
	match_assert(THIS_FILE, 4086, gamestate_write_progress);
	match_assert(THIS_FILE, 4087, exists());
	match_assert(THIS_FILE, 4088, m_world_type==_simulation_world_type_synchronous_client);

	*gamestate_write_progress = m_synchronous_gamestate_write_progress;
}

void c_simulation_world::debug_render()
{
	if (is_distributed())
	{
		match_assert(THIS_FILE, 4102, m_distributed_world);
		m_distributed_world->m_entity_database.debug_render();
	}
}
