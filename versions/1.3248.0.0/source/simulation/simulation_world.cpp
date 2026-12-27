#include "mcc/vista.h"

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
#include "memory/bitstream.h"
#include "simulation/simulation_encoding.h"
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

#undef memcmp
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_world.cpp"

enum
{
	k_simulation_maximum_queued_updates = 256,
	k_simulation_queue_block_type = 13,
	_update_queue_node_update = 0,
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
	long node_type;
	struct simulation_update update;
	s_simulation_queued_update *next;
};

static_assert(sizeof(s_simulation_queued_update) == 0x14C0, "s_simulation_queued_update");

void simulation_update_dispose(struct simulation_update *update);
void determinism_debug_manager_notify_world_state_change();

/* ---------- public code */

void c_simulation_world::update()
{
	match_assert(THIS_FILE, 310, exists());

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
		match_assert(THIS_FILE, 395, time_running()==is_active());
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

void c_simulation_world::advance_update(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 714, update);

	m_next_update_number = update->update_number + 1;
}

void c_simulation_world::attach_to_map()
{
	match_assert(THIS_FILE, 792, !m_attached_to_map);
	match_assert(THIS_FILE, 793, m_view_count==0);

	m_attached_to_map = true;
}

void c_simulation_world::detach_from_map()
{
	match_assert(THIS_FILE, 803, m_attached_to_map);

	remove_all_views();
	m_attached_to_map = false;
}

void c_simulation_world::time_start(long next_update_number)
{
	match_assert(THIS_FILE, 815, exists());
	match_assert(THIS_FILE, 816, !m_time_running);
	if (!is_playback())
	{
		match_assert(THIS_FILE, 826, m_local_machine_index!=NONE);
	}
	match_assert(THIS_FILE, 830, next_update_number>=0);

	m_next_update_number = next_update_number;
	if (!runs_simulation())
	{
		update_queue_start(next_update_number);
	}

	m_time_running = true;
}

void c_simulation_world::time_stop()
{
	match_assert(THIS_FILE, 848, exists());
	match_assert(THIS_FILE, 849, m_time_running);

	m_time_running = false;
	if (!runs_simulation())
	{
		update_queue_stop();
	}
}

long c_simulation_world::time_get_available(bool *match_remote_time)
{
	long updates_available = 0;

	match_assert(THIS_FILE, 868, exists());
	match_assert(THIS_FILE, 869, match_remote_time);

	*match_remote_time = false;
	if (m_time_running)
	{
		updates_available = LONG_MAX;
		switch (m_world_type)
		{
		case _simulation_world_type_local:
			break;
		case _simulation_world_type_playback:
			updates_available = update_queue_get_available_updates();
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
			match_unreachable(THIS_FILE, 918);
			break;
		}
	}

	return updates_available;
}

void c_simulation_world::time_set_immediate_update(bool immediate_update)
{
	match_assert(THIS_FILE, 930, exists());

	m_time_immediate_update = immediate_update;
	if (m_time_immediate_update)
	{
		match_assert(THIS_FILE, 939, m_world_type==_simulation_world_type_synchronous_client);

		bool match_remote_time;
		while (time_get_available(&match_remote_time) > 0)
		{
			game_tick();
		}
	}
}

void c_simulation_world::get_machine_identifier(s_machine_identifier *identifier) const
{
	match_assert(THIS_FILE, 955, identifier);
	match_assert(THIS_FILE, 956, m_local_machine_identifier_valid);

	*identifier = m_local_machine_identifier;
}

void c_simulation_world::set_machine_identifier(s_machine_identifier const *identifier)
{
	match_assert(THIS_FILE, 966, identifier);

	m_local_machine_identifier = *identifier;
	m_local_machine_identifier_valid = true;
}

long c_simulation_world::get_machine_index() const
{
	return m_local_machine_index;
}

void c_simulation_world::set_machine_index(long machine_index)
{
	match_assert(THIS_FILE, 984, m_local_machine_identifier_valid);
	match_assert(THIS_FILE, 985, machine_index>=0 && machine_index<k_network_maximum_machines_per_session);

	m_local_machine_index = machine_index;
}

long c_simulation_world::attach_view(c_simulation_view *view)
{
	match_assert(THIS_FILE, 997, exists());

	match_assert(THIS_FILE, 999, view);
	match_assert(THIS_FILE, 1000, view->exists());
	match_assert(THIS_FILE, 1001, view->get_world()==NULL);
	match_assert(THIS_FILE, 1002, view->get_world_view_index()==NONE);

	match_assert(THIS_FILE, 1004, m_view_count<k_simulation_world_maximum_views);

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

	match_assert(THIS_FILE, 1016, view_index>=0 && view_index<k_simulation_world_maximum_views);

	return view_index;
}

void c_simulation_world::detach_view(c_simulation_view *view, long view_index)
{
	match_assert(THIS_FILE, 1026, exists());

	match_assert(THIS_FILE, 1028, view);
	match_assert(THIS_FILE, 1029, view->exists());
	match_assert(THIS_FILE, 1030, view->get_world()==this);

	match_assert(THIS_FILE, 1032, m_view_count>0);
	match_assert(THIS_FILE, 1033, view_index>=0 && view_index<k_simulation_world_maximum_views);
	match_assert(THIS_FILE, 1034, m_views[view_index]==view);

	m_views[view_index] = NULL;
	m_view_count--;
}

void c_simulation_world::remove_all_views()
{
	match_assert(THIS_FILE, 1049, exists());

	s_simulation_world_view_iterator iterator;
	c_simulation_view *view;
	iterator_begin(&iterator, ULONG_MAX);
	while (iterator_next(&iterator, &view))
	{
		match_assert(THIS_FILE, 897, view);
		match_assert(THIS_FILE, 1055, view->exists());
		match_assert(THIS_FILE, 1056, view->get_world()==this);

		simulation_remove_view_from_world(view);
	}

	match_assert(THIS_FILE, 1064, m_view_count==0);
	for (long view_index = 0; view_index < k_simulation_world_maximum_views; view_index++)
	{
		match_assert(THIS_FILE, 1067, m_views[view_index]==NULL);
	}
}

void c_simulation_world::iterator_begin(s_simulation_world_view_iterator *iterator, unsigned long view_type_mask)
{
	match_assert(THIS_FILE, 1085, iterator);
	match_assert(THIS_FILE, 1086, view_type_mask==NONE || (view_type_mask!=0 && VALID_BITS(view_type_mask, k_simulation_view_type_count)));

	iterator->view_type_mask = view_type_mask;
	iterator->next_world_view_index = 0;
}

bool c_simulation_world::iterator_next(s_simulation_world_view_iterator *iterator, c_simulation_view **view) const
{
	bool success = false;

	match_assert(THIS_FILE, 1101, iterator);
	match_assert(THIS_FILE, 1102, view);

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

void c_simulation_world::delete_player(long player_index)
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	match_assert(THIS_FILE, 1222, player_absolute_index>=0 && player_absolute_index<NUMBEROF(m_players));

	c_simulation_player *player = &m_players[player_absolute_index];
	match_assert(THIS_FILE, 1225, player->exists());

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

bool c_simulation_world::player_exists(long player_index, s_player_identifier *player_identifier) const
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	bool player_exists = false;

	match_assert(THIS_FILE, 1302, exists());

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

bool c_simulation_world::player_is_active(long player_index) const
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	bool active = false;

	match_assert(THIS_FILE, 1362, exists());
	match_assert(THIS_FILE, 1363, player_absolute_index>=0 && player_absolute_index<NUMBEROF(m_players));

	c_simulation_player const *player = &m_players[player_absolute_index];
	if (player->exists())
	{
		active = player->active();
	}

	return active;
}

unsigned long c_simulation_world::get_player_active_mask() const
{
	long player_index;
	unsigned long active_mask = 0;

	match_assert(THIS_FILE, 1415, exists());
	match_assert(THIS_FILE, 1416, is_authority());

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
			if (view->active() || view->client_in_game())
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

		match_vassert(THIS_FILE, 1474, pending_updates>=0, "simulation world believes its clients are all in the future!");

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

			view->synchronous_client_block(block);
		}
	}

	return maximum_updates;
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
		match_assert(THIS_FILE, 1692, simulation_actor_index>=0 && simulation_actor_index<k_network_maximum_actors_per_simulation);

		if (m_actors[simulation_actor_index].exists())
		{
			unit_index = m_actors[simulation_actor_index].get_unit_index();
		}
	}

	return unit_index;
}

void c_simulation_world::update_authority_join_initiate()
{
	match_assert(THIS_FILE, 1811, exists());
	match_assert(THIS_FILE, 1812, is_authority());
	match_assert(THIS_FILE, 1813, !is_connected() && !is_joining() && !is_dead());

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

void simulation_queue_game_global_event(long event_type);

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

	match_assert(THIS_FILE, 1848, exists());
	match_assert(THIS_FILE, 1849, is_authority());
	match_assert(THIS_FILE, 1850, !is_local());
	match_assert(THIS_FILE, 1851, m_world_state==_simulation_world_state_joining);

	for (long machine_index = 0; machine_index < k_network_maximum_machines_per_session; machine_index++)
	{
		if (TEST_BIT(machine_valid_mask, machine_index) && machine_index != get_machine_index())
		{
			c_simulation_view *view = get_client_view_by_machine_index(machine_index);
			SET_BIT(join_client_machine_mask, machine_index, true);

			if (view && !view->is_dead(NULL))
			{
				SET_BIT(join_connected_machine_mask, machine_index, true);
				match_assert(THIS_FILE, 1867, !view->active());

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
			"networking:simulation:world: update_authority_join: JOIN-%s, clients total/conn/est/wait/join/complete 0x%04X/0x%04X/0x%04X/0x%04X/0x%04X/0x%04X join-client/block 0x%04X/0x%04X after %dms",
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

		if (is_synchronous())
		{
			simulation_queue_game_global_event(8);
		}
		change_state_active();
	}
}

void c_simulation_world::update_authority_active()
{
	match_assert(THIS_FILE, 1939, exists());
	match_assert(THIS_FILE, 1940, is_authority());
	match_assert(THIS_FILE, 1941, m_world_state==_simulation_world_state_active);

	if (!is_local())
	{
		match_assert(THIS_FILE, 1949, m_local_machine_index>=0 && m_local_machine_index<k_network_maximum_machines_per_session);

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
				match_assert(THIS_FILE, 2010, session_machine_count>0);

				real blocking_machine_fraction = (real)blocking_machine_count / (real)session_machine_count;
				if (blocking_machine_fraction - g_network_configuration.simulation.world.blocking_client_fraction_to_pause > -_real_epsilon)
				{
					if (join_timeout_expired())
					{
						NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: join timeout expired, booting blocking clients (currently 0x%04X, tracking 0x%04X, session 0x%04X, blocking 0x%04X)", active_machine_mask, m_world_state_data.active_client_machine_mask, session_machine_mask, blocking_machine_mask));

						m_watcher->boot_machines(blocking_machine_mask, false);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: pausing active simulation to wait for clients (currently 0x%04X, tracking 0x%04X, session 0x%04X, blocking 0x%04X)", active_machine_mask, m_world_state_data.active_client_machine_mask, session_machine_mask, blocking_machine_mask));

						iterator_begin(&iterator, k_simulation_view_mask_client);
						while (iterator_next(&iterator, &view))
						{
							match_assert(THIS_FILE, 1837, view);

							if (!view->is_dead(NULL))
							{
								NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: pausing active client view %s by killing it, it didn't actually fail to join, this is just the simplest way", view->get_view_description()));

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
				match_assert(THIS_FILE, 2082, m_world_state==_simulation_world_state_active);

				m_world_state_data.active_client_machine_mask = (m_world_state_data.active_client_machine_mask | active_machine_mask) & session_machine_mask;
			}
		}
	}
}

void c_simulation_world::update_authority_handoff()
{
	match_assert(THIS_FILE, 2119, exists());
	match_assert(THIS_FILE, 2120, is_authority());
	match_assert(THIS_FILE, 2121, m_world_state==_simulation_world_state_handoff);

	s_simulation_world_view_iterator iterator;
	c_simulation_view *view;
	iterator_begin(&iterator, ULONG_MAX);
	while (iterator_next(&iterator, &view))
	{
		match_assert(THIS_FILE, 1897, view);

		if (!view->is_dead(NULL) && view->get_view_establishment_mode() > _simulation_view_establishment_mode_established)
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: update_authority_handoff: view %s being paused for handoff (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_established));

			view->set_view_establishment(_simulation_view_establishment_mode_established, view->get_view_establishment_identifier());
		}
	}
}

void c_simulation_world::update_client_join_initiate()
{
	c_simulation_view *view = get_authority_view();

	match_assert(THIS_FILE, 2154, exists());
	match_assert(THIS_FILE, 2155, !is_authority());
	match_assert(THIS_FILE, 2156, !is_connected() && !is_joining() && !is_dead());

	if (view && view->get_channel() != NONE && !view->is_dead(NULL))
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: client join initiated over remote authority view %s (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_connected));

		view->set_view_establishment(_simulation_view_establishment_mode_connected, NONE);
		change_state_joining(0);
	}
}

void c_simulation_world::update_client_join_progress()
{
	c_simulation_view *view = get_authority_view();
	bool abort_join = false;

	match_assert(THIS_FILE, 2181, exists());
	match_assert(THIS_FILE, 2182, !is_authority());
	match_assert(THIS_FILE, 2183, is_joining());

	if (!view)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: client join aborted, remote authority view has been deleted"));
		abort_join = true;
	}
	else if (view->active())
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: client join complete, going active"));
		change_state_active();
	}
	else
	{
		long join_time = network_time_since(m_world_state_data.joining.join_start_timestamp);
		if (join_time >= g_network_configuration.simulation.world.join_timeout)
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:world: client join timeout, aborting after %d>%dmsec", join_time, g_network_configuration.simulation.world.join_timeout));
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

	match_assert(THIS_FILE, 2226, exists());
	match_assert(THIS_FILE, 2227, !is_authority());
	match_assert(THIS_FILE, 2228, !is_active());

	if (m_unsuccessful_join_attempts >= g_network_configuration.simulation.world.client_join_failure_count)
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:world: client activation failed %d times after %d msec, simulation has failed, world is dying", m_unsuccessful_join_attempts, time_since_last_active));
		simulation_failed = true;
	}
	else if (time_since_last_active >= g_network_configuration.simulation.world.client_activation_failure_timeout)
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:world: client not yet active after %d > %d msec (%d join failures), simulation has failed, world is dying", time_since_last_active, g_network_configuration.simulation.world.client_activation_failure_timeout, m_unsuccessful_join_attempts));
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

	match_assert(THIS_FILE, 2261, exists());
	match_assert(THIS_FILE, 2262, !is_authority());
	match_assert(THIS_FILE, 2263, is_connected() || is_joining());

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

	match_assert(THIS_FILE, 2301, exists());
	match_assert(THIS_FILE, 2302, is_authority());
	match_assert(THIS_FILE, 2303, view);
	match_assert(THIS_FILE, 2304, view->established());
	match_assert(THIS_FILE, 2305, view->is_client_view());
	match_assert(THIS_FILE, 2306, !view->active());

	if (view->client_in_game())
	{
		match_assert(THIS_FILE, 2312, view_has_acknowledged_active_players(view));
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
			match_unreachable(THIS_FILE, 2336);
			break;
		}

		if (join_ready)
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: ready to join, advancing remote client view %s (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_ready));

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
							NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:world: view %s synchronous-catchup %d>%d attempts have failed, giving up", view->get_view_description(), attempt_count, g_network_configuration.simulation.world.maximum_catchup_attempts));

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
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: initiated join process, advancing remote client view %s (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_joining));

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
			match_unreachable(THIS_FILE, 2394);
			break;
		}

		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: go active, advancing remote client view %s (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_active));

		view->set_view_establishment(_simulation_view_establishment_mode_active, view->get_view_establishment_identifier());
		verify_player_activation();
	}

	if (view->client_in_game())
	{
		match_assert(THIS_FILE, 2472, view_has_acknowledged_active_players(view));
	}

	if (join_result == _join_progress_failed)
	{
		view->failed_to_join();
	}

	return join_result;
}

void c_simulation_world::update_establishing_view(c_simulation_view *view)
{
	match_assert(THIS_FILE, 2488, exists());
	match_assert(THIS_FILE, 2489, is_authority());
	match_assert(THIS_FILE, 2490, view);
	match_assert(THIS_FILE, 2491, !view->established());

	if (view->get_view_establishment_mode() == _simulation_view_establishment_mode_established)
	{
	}
	else if (view->ready_to_establish())
	{
		long new_establishment_identifier = m_next_view_establishment_identifier++;

		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: simulation connected, go established - advancing remote client view %s (mode %d -> %d, new identifier %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_established, new_establishment_identifier));

		view->set_view_establishment(_simulation_view_establishment_mode_established, new_establishment_identifier);
	}
	else if (view->get_view_establishment_mode() == _simulation_view_establishment_mode_connected)
	{
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: view ready to connect, advancing remote client view %s (mode %d -> %d)", view->get_view_description(), view->get_view_establishment_mode(), _simulation_view_establishment_mode_connected));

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
				match_assert(THIS_FILE, 2546, TEST_BIT(player_acknowledged_mask, player_index));

				s_player_identifier player_identifier;
				player->get_identifier(&player_identifier);
				match_assert(THIS_FILE, 2550, m_watcher->get_player_is_in_game(player_index, &player_identifier));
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
				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: player %d going active", player_index));

				player->set_active(true);
			}
		}
	}

	verify_player_activation();
}

bool c_simulation_world::join_timeout_expired() const
{
	match_assert(THIS_FILE, 2604, is_authority());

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

	match_assert(THIS_FILE, 2628, view);

	bool acknowledged_all_players = (view_acknowledged_player_mask & player_active_mask) == player_active_mask;

	return acknowledged_all_players;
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
				match_assert(THIS_FILE, 2750, !view->active());
			}
		}
	}

	return player_acknowledged_mask;
}

void c_simulation_world::send_player_acknowledgements(bool force_acknowledgement)
{
	match_assert(THIS_FILE, 2765, exists());
	match_assert(THIS_FILE, 2766, !is_authority());
	match_assert(THIS_FILE, 2767, m_watcher);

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
				event.generate("networking:simulation:players: sent acknowledgement (%s: machines 0x%04X players 0x%04X/0x%04X) (watcher: %s)",
					force_acknowledgement ? "FORCED" : "PENDING",
					machine_valid_mask,
					message.player_valid_mask,
					message.player_in_game_mask,
					m_watcher->get_acknowledgement_status(sizeof(acknowledgement_status), acknowledgement_status));
			}

			view->send_message(_network_message_player_acknowledge, sizeof(message), &message, false);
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

bool c_simulation_world::synchronous_gamestate_write_in_progress() const
{
	bool write_in_progress = false;

	if (exists() && !is_authority() && !is_distributed())
	{
		write_in_progress = m_synchronous_gamestate_write_progress != NONE;
	}

	return write_in_progress;
}

void c_simulation_world::synchronous_gamestate_write_end()
{
	match_assert(THIS_FILE, 3193, exists());
	match_assert(THIS_FILE, 3194, m_world_type==_simulation_world_type_synchronous_client);
	match_assert(THIS_FILE, 3195, synchronous_gamestate_write_in_progress());

	match_assert(THIS_FILE, 3197, m_synchronous_gamestate_write_progress!=NONE);
	match_assert(THIS_FILE, 3198, m_synchronous_gamestate_write_buffer!=NULL);

	texture_cache_free(m_synchronous_gamestate_write_buffer, THIS_FILE, 3201);
	m_synchronous_gamestate_write_buffer = NULL;
	m_synchronous_gamestate_write_progress = NONE;
}

void c_simulation_world::update_queue_reset()
{
	match_assert(THIS_FILE, 3212, exists());
	match_assert(THIS_FILE, 3213, !m_time_running);
	match_assert(THIS_FILE, 3214, !runs_simulation());

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: update queue reset"));
	s_simulation_queued_update *update = m_update_queue_head;
	s_simulation_queued_update *next_update;
	while (update)
	{
		network_heap_verify_block(THIS_FILE, 3225, k_simulation_queue_block_type, update);
		next_update = update->next;
		if (update->node_type == _update_queue_node_update)
		{
			simulation_update_dispose(&update->update);
		}
		network_heap_free_block(THIS_FILE, 3233, k_simulation_queue_block_type, update);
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
	match_assert(THIS_FILE, 3253, exists());
	match_assert(THIS_FILE, 3254, !m_time_running);
	match_assert(THIS_FILE, 3255, !runs_simulation());

	update_queue_reset();
	match_assert(THIS_FILE, 3259, m_update_queue_length==0);

	m_update_queue_latest_update_number_received = next_update_number - 1;
	m_update_queue_next_update_number_to_dequeue = next_update_number;

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: update queue started at #%d (expected: #%d)", m_update_queue_latest_update_number_received, m_update_queue_next_update_number_to_dequeue));
}

void c_simulation_world::update_queue_stop()
{
	match_assert(THIS_FILE, 3275, exists());
	match_assert(THIS_FILE, 3276, !m_time_running);
	match_assert(THIS_FILE, 3277, !runs_simulation());

	update_queue_reset();
}

long c_simulation_world::update_queue_get_available_updates() const
{
	match_assert(THIS_FILE, 3411, exists());
	match_assert(THIS_FILE, 3412, m_time_running);
	match_assert(THIS_FILE, 3413, !runs_simulation());

	long available_updates = m_update_queue_latest_update_number_received - m_update_queue_next_update_number_to_dequeue + 1;
	match_assert(THIS_FILE, 3416, m_update_queue_length==available_updates);

	return available_updates;
}

c_simulation_view *c_simulation_world::get_authority_view()
{
	c_simulation_view *view = NULL;

	match_assert(THIS_FILE, 3434, exists());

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

	match_assert(THIS_FILE, 3458, exists());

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

c_simulation_view *c_simulation_world::get_view_by_channel(long channel_index)
{
	c_simulation_view *view = NULL;

	match_assert(THIS_FILE, 3513, exists());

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

	match_assert(THIS_FILE, 3537, exists());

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
	match_assert(THIS_FILE, 3557, exists());
	match_assert(THIS_FILE, 3558, m_watcher);

	return m_watcher->get_machine_index_by_identifier(remote_machine_identifier);
}

void c_simulation_world::disconnect()
{
	if (is_connected() || is_joining() || m_view_count > 0)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: disconnected (state %s, %d views)", get_state_string(m_world_state), m_view_count));
	}

	remove_all_views();

	if (is_connected() || is_joining())
	{
		change_state_disconnected();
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
	match_assert(THIS_FILE, 3954, exists());
	match_assert(THIS_FILE, 3955, new_state>_simulation_world_state_none && new_state<k_simulation_world_state_count);
	match_assert(THIS_FILE, 3956, new_state!=m_world_state);

	if (!is_local())
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: state %s -> %s", get_state_string(m_world_state), get_state_string(new_state)));
	}

	if (new_state == _simulation_world_state_active)
	{
		match_assert(THIS_FILE, 3966, time_running());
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

			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world: recording an unsuccessful join (now %d failures)", m_unsuccessful_join_attempts));
		}
		break;
	case _simulation_world_state_active:
		m_last_active_timestamp = network_time_get();
		break;
	}

	match_assert(THIS_FILE, 4013, !synchronous_gamestate_write_in_progress());

	determinism_debug_manager_notify_world_state_change();
	m_world_state = new_state;
}

void c_simulation_world::change_state_joining(unsigned long joining_client_machine_mask)
{
	match_assert(THIS_FILE, 4028, exists());

	match_assert(THIS_FILE, 4032, (!is_connected() && !is_dead()) || is_active());

	change_state_internal(_simulation_world_state_joining);
	m_world_state_data.joining.join_start_timestamp = network_time_get();
	m_world_state_data.joining.join_client_machine_mask |= joining_client_machine_mask;
}

void c_simulation_world::change_state_active()
{
	match_assert(THIS_FILE, 4045, exists());

	match_assert(THIS_FILE, 4048, is_joining());

	m_unsuccessful_join_attempts = 0;

	if (time_running())
	{
		match_assert(THIS_FILE, 4062, m_world_type==_simulation_world_type_synchronous_client);
		match_assert(THIS_FILE, 4063, m_time_immediate_update);

		time_set_immediate_update(false);
	}
	else
	{
		time_start(m_next_update_number);
	}

	change_state_internal(_simulation_world_state_active);
	m_world_state_data.active_client_machine_mask = 0;
}

__declspec(noinline) void c_simulation_world::change_state_disconnected()
{
	match_assert(THIS_FILE, 4085, exists());
	match_assert(THIS_FILE, 4086, m_world_state!=_simulation_world_state_dead);

	if (m_world_state != _simulation_world_state_disconnected)
	{
		change_state_internal(_simulation_world_state_disconnected);
		m_world_state_data.disconnected_timestamp = network_time_get();
	}
}

void c_simulation_world::change_state_dead()
{
	match_assert(THIS_FILE, 4101, exists());

	if (!is_dead())
	{
		disconnect();
		change_state_internal(_simulation_world_state_dead);
	}
}

void c_simulation_world::change_state_leaving()
{
	match_assert(THIS_FILE, 4140, exists());

	if ((is_connected() || is_joining()) && m_world_state != _simulation_world_state_leaving)
	{
		change_state_internal(_simulation_world_state_leaving);
	}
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

	match_assert(THIS_FILE, 4251, failure_count);
	match_assert(THIS_FILE, 4252, failure_timeout);
	match_assert(THIS_FILE, 4253, exists());

	if (!is_active() && !is_dead())
	{
		*failure_count = m_unsuccessful_join_attempts;
		*failure_timeout = network_time_since(m_last_active_timestamp);
		potential_failure = true;
	}

	return potential_failure;
}

void c_simulation_world::get_disconnected_status(long *disconnected_time_elapsed, long *disconnected_time_to_failure) const
{
	long time_since_last_active = network_time_since(m_last_active_timestamp);

	match_assert(THIS_FILE, 4364, disconnected_time_elapsed);
	match_assert(THIS_FILE, 4365, disconnected_time_to_failure);
	match_assert(THIS_FILE, 4366, exists());
	match_assert(THIS_FILE, 4367, m_world_state==_simulation_world_state_disconnected);

	*disconnected_time_elapsed = network_time_since(m_world_state_data.disconnected_timestamp);
	*disconnected_time_to_failure = g_network_configuration.simulation.world.client_activation_failure_timeout - time_since_last_active;
}

void c_simulation_world::process_actor_control(long simulation_actor_index, unit_control_data const *actor_control)
{
	match_assert(THIS_FILE, 462, exists());
	match_assert(THIS_FILE, 463, simulation_actor_index>=0 && simulation_actor_index<k_network_maximum_actors_per_simulation);

	if (is_authority() && m_actors[simulation_actor_index].exists())
	{
		m_actors[simulation_actor_index].handle_authority_control(actor_control);
	}
}

void c_simulation_world::mark_player_pending_deletion(long player_index)
{
	match_assert(THIS_FILE, 1255, exists());
	match_assert(THIS_FILE, 1256, is_authority());

	match_assert(THIS_FILE, 1258, player_index>=0 && player_index<NUMBEROF(m_players));

	c_simulation_player *player = &m_players[player_index];
	match_assert(THIS_FILE, 1261, player->exists());

	if (player->active())
	{
		player->set_active(false);
	}
	player->set_pending_deletion(true);
}

void c_simulation_world::deactivate_all_players()
{
	match_assert(THIS_FILE, 1278, exists());
	match_assert(THIS_FILE, 1279, is_authority());

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (m_players[player_index].exists() && m_players[player_index].active())
		{
			m_players[player_index].set_active(false);
		}
	}
}

unsigned long c_simulation_world::get_player_exists_mask() const
{
	long player_index;
	unsigned long existing_mask = 0;

	match_assert(THIS_FILE, 1381, exists());
	match_assert(THIS_FILE, 1382, is_authority());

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
	match_assert(THIS_FILE, 1401, exists());
	match_assert(THIS_FILE, 1402, is_authority());
	match_assert(THIS_FILE, 1403, m_watcher);

	return m_watcher->get_player_in_game_mask();
}

void c_simulation_world::distributed_authority_dispatch_actor_control(unsigned long actor_valid_mask, unit_control_data const *actor_control)
{
	match_assert(THIS_FILE, 1770, actor_control);
	match_assert(THIS_FILE, 1771, is_authority());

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

long c_simulation_world::create_actor(long simulation_actor_index, long unit_index)
{
	long new_actor_index = simulation_actor_index;

	match_assert(THIS_FILE, 2827, is_distributed());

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
		match_assert(THIS_FILE, 2846, new_actor_index>=0 && new_actor_index<k_network_maximum_actors_per_simulation);
		match_assert(THIS_FILE, 2847, !m_actors[new_actor_index].exists());

		m_actors[new_actor_index].initialize(this, new_actor_index, unit_index);
	}

	return new_actor_index;
}

void c_simulation_world::delete_actor(long simulation_actor_index)
{
	match_assert(THIS_FILE, 2860, is_distributed());
	match_assert(THIS_FILE, 2861, simulation_actor_index>=0 && simulation_actor_index<k_network_maximum_actors_per_simulation);
	match_assert(THIS_FILE, 2862, m_actors[simulation_actor_index].exists());

	m_actors[simulation_actor_index].destroy();
}

bool c_simulation_world::actor_exists(long simulation_actor_index) const
{
	match_assert(THIS_FILE, 2873, is_distributed());
	match_assert(THIS_FILE, 2874, simulation_actor_index>=0 && simulation_actor_index<k_network_maximum_actors_per_simulation);

	return m_actors[simulation_actor_index].exists();
}

void c_simulation_world::synchronous_gamestate_flush()
{
	match_assert(THIS_FILE, 2968, exists());
	match_assert(THIS_FILE, 2969, m_world_type==_simulation_world_type_synchronous_client);

	game_state_call_before_save_procs(0);
	game_state_call_after_save_procs(0);
}

void c_simulation_world::synchronous_gamestate_read_begin(long *gamestate_size)
{
	match_assert(THIS_FILE, 2983, exists());
	match_assert(THIS_FILE, 2984, m_world_type==_simulation_world_type_synchronous_authority);
	match_assert(THIS_FILE, 2985, !m_synchronous_gamestate_read_in_progress);

	game_state_call_before_save_procs(0);
	m_synchronous_gamestate_read_in_progress = true;

	match_assert(THIS_FILE, 3000, gamestate_size);
	game_state_get_buffer_address(gamestate_size);
}

void c_simulation_world::synchronous_gamestate_read(long gamestate_block_offset, long gamestate_block_size, void const **gamestate_data)
{
	long gamestate_size;
	void const *gamestate_buffer = game_state_get_buffer_address(&gamestate_size);

	match_assert(THIS_FILE, 3015, exists());
	match_assert(THIS_FILE, 3016, m_world_type==_simulation_world_type_synchronous_authority);
	match_assert(THIS_FILE, 3017, m_synchronous_gamestate_read_in_progress);

	match_assert(THIS_FILE, 3019, gamestate_block_offset>=0);
	match_assert(THIS_FILE, 3020, gamestate_block_size>0);
	match_assert(THIS_FILE, 3021, gamestate_block_offset+gamestate_block_size<=gamestate_size);

	match_assert(THIS_FILE, 3023, gamestate_data);
	*gamestate_data = offset_pointer(gamestate_buffer, gamestate_block_offset);
}

void c_simulation_world::synchronous_gamestate_read_end()
{
	match_assert(THIS_FILE, 3033, exists());
	match_assert(THIS_FILE, 3034, m_world_type==_simulation_world_type_synchronous_authority);
	match_assert(THIS_FILE, 3035, m_synchronous_gamestate_read_in_progress);

	m_synchronous_gamestate_read_in_progress = false;
	game_state_call_after_save_procs(0);
}

bool c_simulation_world::synchronous_gamestate_write_decompress(long compressed_size)
{
	bool success = false;

	match_assert(THIS_FILE, 3132, exists());
	match_assert(THIS_FILE, 3133, m_world_type==_simulation_world_type_synchronous_client);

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
				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:world:gamestate: successfully decompressed gamestate (%d -> %d bytes, time #%d)", compressed_size, gamestate_decompressed_size, game_time_get()));
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:world:gamestate: gamestate didn't decompress successfully"));
				{
					NETWORK_EVENT(_network_event_level_critical, ("networking:simulation:world:gamestate: networking trashed your gamestate, you might crash now"));
				}
				main_halt_and_display_errors();
			}
			game_state_call_after_load_procs(0);

			synchronous_gamestate_write_end();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:world:gamestate: can't decompress, haven't received all compressed gamestate yet ([%d] != expected [%d] bytes)", m_synchronous_gamestate_write_progress, compressed_size));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:world:gamestate: no gamestate transfer in progress, can't decompress"));
	}

	return success;
}

void c_simulation_world::change_state_handoff()
{
	match_assert(THIS_FILE, 4119, exists());
	match_assert(THIS_FILE, 4120, is_authority());

	if (is_active())
	{
		change_state_internal(_simulation_world_state_handoff);
	}
	else
	{
		change_state_leaving();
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
	case _simulation_world_type_playback:
		type_string = "playback";
		break;
	case _simulation_world_type_synchronous_authority:
		type_string = "sync-game-server";
		break;
	case _simulation_world_type_synchronous_client:
		type_string = "sync-game-client";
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

void c_simulation_world::get_join_status(long *join_time_elapsed, long *join_time_to_abort, long *join_attempt_count, long *join_attempt_maximum, long *join_client_establishing_count, long *join_client_waiting_count, long *join_client_joining_count, long *join_client_complete_count, long *join_client_total_count, long *join_time_to_failure) const
{
	long time_since_last_active = network_time_since(m_last_active_timestamp);

	match_assert(THIS_FILE, 4279, join_time_elapsed);
	match_assert(THIS_FILE, 4280, join_time_to_abort);
	match_assert(THIS_FILE, 4281, join_attempt_count);
	match_assert(THIS_FILE, 4282, join_attempt_maximum);
	match_assert(THIS_FILE, 4283, join_client_establishing_count);
	match_assert(THIS_FILE, 4284, join_client_waiting_count);
	match_assert(THIS_FILE, 4285, join_client_joining_count);
	match_assert(THIS_FILE, 4286, join_client_complete_count);
	match_assert(THIS_FILE, 4287, join_client_total_count);
	match_assert(THIS_FILE, 4288, join_time_to_failure);
	match_assert(THIS_FILE, 4289, exists());
	match_assert(THIS_FILE, 4290, m_world_state==_simulation_world_state_joining);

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

bool c_simulation_world::update_queue_handle_server_update(struct simulation_update const *update)
{
	struct simulation_update *new_update = NULL;
	bool success = false;

	match_assert(THIS_FILE, 3291, update);

	match_assert(THIS_FILE, 3293, exists());
	match_assert(THIS_FILE, 3294, m_time_running);
	match_assert(THIS_FILE, 3295, !runs_simulation());

	match_assert(THIS_FILE, 3298, update->update_number==update_queue_get_next_expected_update_number());
	match_assert(THIS_FILE, 3299, m_update_queue_tail==NULL || (update->update_number==m_update_queue_tail->update.update_number+1));

	s_simulation_queued_update *update_node = (s_simulation_queued_update *)network_heap_allocate_block(THIS_FILE, 3305, k_simulation_queue_block_type, sizeof(s_simulation_queued_update));
	if (update_node)
	{
		if (m_update_queue_tail == NULL)
		{
			m_update_queue_head = update_node;
		}
		else
		{
			network_heap_verify_block(THIS_FILE, 3315, k_simulation_queue_block_type, m_update_queue_tail);
			m_update_queue_tail->next = update_node;
		}

		update_node->node_type = _update_queue_node_update;
		update_node->next = NULL;
		m_update_queue_tail = update_node;
		m_update_queue_length++;
		new_update = &update_node->update;
	}

	if (new_update)
	{
		*new_update = *update;
		m_update_queue_latest_update_number_received = update->update_number;
		success = true;
	}
	else
	{
		static c_network_event event;
		if (event.query(_network_event_level_error))
		{
			char heapbuf[1024];
			event.generate("networking:simulation:world: OUT OF MEMORY allocating stored update [#%d] (queue [#%d]/[#%d] length [%d]) [%s]", update->update_number, m_update_queue_next_update_number_to_dequeue, m_update_queue_latest_update_number_received, m_update_queue_length, network_heap_describe(heapbuf, sizeof(heapbuf)));
		}
	}

	return success;
}

void c_simulation_world::update_queue_retrieve_update(struct simulation_update *update)
{
	match_assert(THIS_FILE, 3364, update);
	match_assert(THIS_FILE, 3365, exists());
	match_assert(THIS_FILE, 3366, m_time_running);
	match_assert(THIS_FILE, 3367, !runs_simulation());

	match_assert(THIS_FILE, 3370, m_update_queue_next_update_number_to_dequeue<=m_update_queue_latest_update_number_received);
	match_assert(THIS_FILE, 3371, m_update_queue_length>0);
	match_assert(THIS_FILE, 3372, m_update_queue_head!=NULL);

	s_simulation_queued_update *update_node = m_update_queue_head;
	network_heap_verify_block(THIS_FILE, 3376, k_simulation_queue_block_type, update_node);
	match_assert(THIS_FILE, 3377, update_node->node_type==_update_queue_node_update);
	match_assert(THIS_FILE, 3378, update_node->update.update_number==m_update_queue_next_update_number_to_dequeue);

	*update = update_node->update;

	m_update_queue_head = update_node->next;
	if (m_update_queue_tail == update_node)
	{
		m_update_queue_tail = NULL;
	}

	network_heap_free_block(THIS_FILE, 3389, k_simulation_queue_block_type, update_node);
	m_update_queue_length--;
	m_update_queue_next_update_number_to_dequeue++;

	if (m_update_queue_length > 0)
	{
		match_assert(THIS_FILE, 3396, m_update_queue_head!=NULL);
		network_heap_verify_block(THIS_FILE, 3397, k_simulation_queue_block_type, m_update_queue_head);
		match_assert(THIS_FILE, 3398, m_update_queue_head->update.update_number==m_update_queue_next_update_number_to_dequeue);
		match_assert(THIS_FILE, 3400, m_update_queue_head->node_type!=_update_queue_node_update || m_update_queue_head->update.update_number==m_update_queue_next_update_number_to_dequeue);
	}
}

long c_simulation_world::update_queue_get_next_expected_update_number() const
{
	return m_update_queue_latest_update_number_received + 1;
}

bool c_simulation_world::simulation_queues_empty() const
{
	return m_bookkeeping_simulation_queue.queued_count() == 0 && m_game_simulation_queue.queued_count() == 0;
}

void c_simulation_world::dispose_update(struct simulation_update *update)
{
	match_assert(THIS_FILE, 653, update);
	update->bookkeeping_simulation_queue.dispose();
	update->game_simulation_queue.dispose();
}

void c_simulation_world::simulation_queue_enqueue(s_simulation_queue_element *element)
{
	match_assert(THIS_FILE, 4626, element);
	match_assert(THIS_FILE, 4627, element->type != _simulation_queue_element_type_none);
	match_assert(THIS_FILE, 4628, element->data_size > 0);
	if (runs_simulation())
	{
		if (element->type >= 7 && element->type <= 10)
		{
			m_bookkeeping_simulation_queue.enqueue(element);
		}
		else
		{
			m_game_simulation_queue.enqueue(element);
		}
	}
}

void c_simulation_world::simulation_queue_deallocate(s_simulation_queue_element *element)
{
	match_assert(THIS_FILE, 4605, element->type != _simulation_queue_element_type_none);
	match_assert(THIS_FILE, 4606, element->data_size > 0);
	if (runs_simulation())
	{
		if (element->type >= 7 && element->type <= 10)
		{
			m_bookkeeping_simulation_queue.deallocate(element);
		}
		else
		{
			m_game_simulation_queue.deallocate(element);
		}
	}
}

void c_simulation_world::build_update_queues(struct simulation_update *update)
{
	match_assert(THIS_FILE, 4650, update);
	if (m_bookkeeping_simulation_queue.queued_count() > 0)
	{
		match_assert(THIS_FILE, 4654, m_bookkeeping_simulation_queue.queued_size_in_bytes() > 0);
		update->bookkeeping_simulation_queue.transfer(&m_bookkeeping_simulation_queue);
	}
	else
	{
		match_assert(THIS_FILE, 4660, m_bookkeeping_simulation_queue.queued_size_in_bytes() == 0);
	}
	if (m_game_simulation_queue.queued_count() > 0)
	{
		update->flags.set(_simulation_update_game_simulation_queue_requires_application_bit, true);
	}
	if (update->flags.test(_simulation_update_simulation_in_progress_bit) || update->flags.test(_simulation_update_game_simulation_queue_requires_application_bit))
	{
		if (m_game_simulation_queue.queued_count() > 0)
		{
			match_assert(THIS_FILE, 4673, m_game_simulation_queue.queued_size_in_bytes() > 0);
			update->game_simulation_queue.transfer(&m_game_simulation_queue);
		}
		else
		{
			match_assert(THIS_FILE, 4679, !update->flags.test(_simulation_update_game_simulation_queue_requires_application_bit));
			match_assert(THIS_FILE, 4680, m_game_simulation_queue.queued_size_in_bytes() == 0);
		}
	}
}

void c_simulation_world::synchronous_authority_dispatch_update(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 1513, is_authority());
	match_assert(THIS_FILE, 1514, is_synchronous());

	s_simulation_world_view_iterator iterator;
	c_simulation_view *view;
	iterator_begin(&iterator, FLAG(_simulation_view_type_synchronous_to_remote_client));
	while (iterator_next(&iterator, &view))
	{
		view->dispatch_synchronous_update(update);
	}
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

void determinism_debug_manager_build_verification(s_determinism_verification *verification);
void determinism_debug_manager_finish_verification(s_determinism_verification *verification);

void c_simulation_world::build_update(bool in_progress, struct simulation_update *update)
{
	if (runs_simulation())
	{
		update->update_number = get_next_update_number();
		update->verify_game_time = get_time();
		random_seed_allow_use();
		update->verify_random_seed = get_random_seed();
		random_seed_disallow_use();
		determinism_debug_manager_build_verification(&update->determinism_verification);
		determinism_debug_manager_finish_verification(&update->determinism_verification);
		simulation_build_machine_update(&update->machine_update_valid, &update->machine_update);
		simulation_build_player_updates();

		c_flags_no_init<e_simulation_update_flag, word, 4> flags = update->flags;
		flags.set(_simulation_update_simulation_in_progress_bit, in_progress);
		update->flags = flags;
		if (update->flags.test(_simulation_update_simulation_in_progress_bit))
		{
			build_player_actions(update);
			is_distributed();
			if (is_authority() && m_gamestate_flushed)
			{
				update->flags.set(_simulation_update_flush_gamestate_bit, true);
				m_gamestate_flushed = false;
			}
		}

		update->bookkeeping_simulation_queue.initialize();
		update->game_simulation_queue.initialize();
		build_update_queues(update);

		c_profile_section_scoped profile(L"sim_encode_decode");
		byte temporary_data[0x20000];
		c_bitstream temporary_stream(temporary_data, sizeof(temporary_data));
		temporary_stream.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		simulation_update_encode(&temporary_stream, update);
		temporary_stream.finish_writing(NULL);
		update->bookkeeping_simulation_queue.dispose();
		update->game_simulation_queue.dispose();
		temporary_stream.begin_reading();
		bool decode_success = simulation_update_decode(&temporary_stream, update);
		match_assert(THIS_FILE, 632, !temporary_stream.error_occurred());
		temporary_stream.finish_reading();
		match_assert(THIS_FILE, 635, decode_success);
	}
	else
	{
		c_profile_section_scoped profile(L"retrieve_update");
		update_queue_retrieve_update(update);
	}
}

void c_simulation_world::distribute_update(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 685, update);
	match_assert(THIS_FILE, 686, is_authority());

	if (is_synchronous())
	{
		synchronous_authority_dispatch_update(update);
	}
	if (is_distributed())
	{
		match_assert(THIS_FILE, 696, update);
		distributed_authority_dispatch_player_actions(update->valid_player_mask, update->player_actions);
		distributed_authority_dispatch_actor_control(update->valid_actor_mask, update->actor_control);
	}
}

void c_simulation_world::build_player_actions(struct simulation_update *update)
{
	c_profile_section_scoped profile(L"build_player_actions");

	match_assert(THIS_FILE, 487, update);
	match_assert(THIS_FILE, 488, runs_simulation());

	update->valid_player_mask = 0;
	update->valid_actor_mask = 0;
	update->valid_player_prediction_mask.clear();

	long player_index;
	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (m_players[player_index].exists() && m_players[player_index].generate_action(&update->player_actions[player_index]))
		{
			match_assert(THIS_FILE, 503, player_action_valid(&update->player_actions[player_index]));
			SET_BIT(update->valid_player_mask, player_index, true);
		}
	}

	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		c_simulation_player *player = &m_players[player_index];
		if (player->exists() && player->is_predictive() && player->generate_prediction(&update->player_prediction[player_index]))
		{
			simulation_game_resolve_player_prediction(&update->player_prediction[player_index]);
			match_assert(THIS_FILE, 522, player_prediction_valid(&update->player_prediction[player_index]));
			update->valid_player_prediction_mask.set(player_index, true);
		}
	}

	long actor_index;
	for (actor_index = 0; actor_index < k_network_maximum_actors_per_simulation; actor_index++)
	{
		if (m_actors[actor_index].exists() && m_actors[actor_index].generate_control(&update->actor_unit_indices[actor_index], &update->actor_control[actor_index]))
		{
			match_assert(THIS_FILE, 536, unit_try_and_get(update->actor_unit_indices[actor_index])!=NULL);
			unit_control_verify(&update->actor_control[actor_index]);
			SET_BIT(update->valid_actor_mask, actor_index, true);
		}
	}
}

void c_simulation_world::distributed_authority_dispatch_player_actions(unsigned long player_valid_mask, player_action const *player_actions)
{
	match_assert(THIS_FILE, 1709, player_actions);
	match_assert(THIS_FILE, 1710, is_authority());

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
				s_machine_identifier view_machine_identifier;
				view->get_machine_identifier(&view_machine_identifier);
				if (memcmp(&view_machine_identifier, &player_machine_identifier, sizeof(s_machine_identifier)) != 0)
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

void simulation_game_claim_authority()
{
	if (game_is_distributed())
	{
		match_assert(THIS_FILE, 3846, game_is_server());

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
	}
}

void simulation_gamestate_entities_reset();

void c_simulation_world::reset_world()
{
	match_assert(THIS_FILE, 195, !is_authority());

	m_time_immediate_update = false;
	m_out_of_sync = false;
	m_world_clean = false;
	m_gamestate_flushed = false;

	if (is_distributed())
	{
		match_assert(THIS_FILE, 209, m_distributed_world);

		m_distributed_world->m_entity_manager.reset();
		m_distributed_world->m_event_manager.reset();
		m_distributed_world->m_entity_database.reset();
		m_distributed_world->m_event_handler.reset();
		simulation_gamestate_entities_reset();
		delete_all_actors();
	}

	if (runs_simulation())
	{
		m_game_simulation_queue.clear();
	}
	if (time_running())
	{
		time_stop();
	}
	if (!runs_simulation())
	{
		update_queue_reset();
	}
}

void simulation_queue_event_apply(s_simulation_queue_element const *element);
void simulation_queue_entity_creation_apply(s_simulation_queue_element const *element);
void simulation_queue_entity_update_apply(s_simulation_queue_element const *element);
void simulation_queue_entity_deletion_apply(s_simulation_queue_element const *element);
void simulation_queue_entity_promotion_apply(s_simulation_queue_element const *element);
void simulation_queue_game_global_event_apply(s_simulation_queue_element const *element);
void simulation_queue_game_global_bookkeeping_event_apply(s_simulation_queue_element const *element);
void simulation_queue_player_event_apply(s_simulation_queue_element const *element);
void simulation_queue_player_update_apply(s_simulation_queue_element const *element);
void simulation_queue_gamestates_delete_apply(s_simulation_queue_element const *element);

void c_simulation_world::apply_simulation_queue(c_simulation_queue const *simulation_queue)
{
	match_assert(THIS_FILE, 4420, simulation_queue);

	if (simulation_queue->queued_count() > 0)
	{
		s_simulation_queue_element const *element = simulation_queue->get_first();
		long count = 0;
		long size = 0;
		while (element)
		{
			switch (element->type)
			{
			case _simulation_queue_element_type_event:
				simulation_queue_event_apply(element);
				break;
			case _simulation_queue_element_type_entity_creation:
				simulation_queue_entity_creation_apply(element);
				break;
			case _simulation_queue_element_type_entity_update:
				simulation_queue_entity_update_apply(element);
				break;
			case _simulation_queue_element_type_entity_deletion:
				simulation_queue_entity_deletion_apply(element);
				break;
			case _simulation_queue_element_type_entity_promotion:
				simulation_queue_entity_promotion_apply(element);
				break;
			case _simulation_queue_element_type_game_global_event:
				simulation_queue_game_global_event_apply(element);
				break;
			case _simulation_queue_element_type_game_global_bookkeeping_event:
				simulation_queue_game_global_bookkeeping_event_apply(element);
				break;
			case _simulation_queue_element_type_player_event:
				simulation_queue_player_event_apply(element);
				break;
			case _simulation_queue_element_type_player_update:
				simulation_queue_player_update_apply(element);
				break;
			case _simulation_queue_element_type_gamestates_delete:
				simulation_queue_gamestates_delete_apply(element);
				break;
			case _simulation_queue_element_type_unknown11:
				match_assert(THIS_FILE, 4463, 0);
				break;
			default:
				match_assert(THIS_FILE, 4467, 0);
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:world: apply_simulation_queue() unknown/invalid element type %d", element->type));
				break;
			}
			count++;
			size += c_simulation_queue::get_element_size(element);
			element = simulation_queue->get_next(element);
		}

		if (count != simulation_queue->queued_count())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:world: simulation queue from simulation update count mismatch [%d != %d]", count, simulation_queue->queued_count()));
		}

		if (size != simulation_queue->queued_size_in_bytes())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:world: simulation queue from simulation update size mismatch [%d != %d]", size, simulation_queue->queued_size_in_bytes()));
		}
	}
}
