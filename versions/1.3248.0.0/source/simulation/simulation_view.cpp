#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/texture_cache.h"
#include "game/game.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "math/random_math.h"
#include "memory/data_compress.h"
#include "memory/ring_buffer.h"
#include "networking/delivery/network_channel.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_simulation_synchronous.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_event_manager_view.h"
#include "networking/replication/replication_scheduler.h"
#include "networking/session/network_observer.h"
#include "networking/transport/transport.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"

/* ---------- constants */

#undef memset

enum { k_distributed_game_results_message_type = 45 };

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_view.cpp"

enum
{
	k_synchronous_client_maximum_block_milliseconds = 2000,
	k_synchronous_catchup_maximum_gamestate_block_size = 1024
};

/* ---------- types */

enum e_synchronous_catchup_item_type
{
	_synchronous_catchup_item_join = 0,
	_synchronous_catchup_item_gamestate,
	_synchronous_catchup_item_update,
	k_synchronous_catchup_item_type_count
};

struct s_synchronous_catchup_item_header
{
	short item_type;
	short item_size;
	long item_value;
};

/* ---------- globals */

char const *g_simulation_view_reason_strings[k_simulation_view_reason_count] =
{
	"none",
	"disconnected",
	"out-of-sync",
	"failed-to-join",
	"blocking",
	"catchup-fail",
	"ended",
	"mode-error",
	"player-error",
	"replication-entity",
	"replication-event",
	"replication-game-results",
	"no-longer-authority"
};

/* ---------- public code */

char const *c_simulation_view::get_view_description() const
{
	char const *description = NULL;
	csnzprintf(m_view_description, NUMBEROF(m_view_description), "v%d/m%d/%s", m_world_view_index, m_remote_machine_index, m_remote_machine_name);
	description = m_view_description;
	return description;
}

void c_simulation_view::observer_channel_waiting_on_backlog(long message_type)
{
	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 459, m_observer!=NULL);
		m_observer->observer_channel_set_waiting_on_backlog(_network_observer_owner_simulation, m_observer_channel_index, message_type);
	}
}

bool c_simulation_view::get_bandwidth_events(long bandwidth_event_type_count, long *bandwidth_event_counters) const
{
	bool success = false;
	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 475, m_observer!=NULL);
		m_observer->observer_channel_get_bandwidth_events(_network_observer_owner_simulation, m_observer_channel_index, bandwidth_event_type_count, bandwidth_event_counters);
		success = true;
	}
	return success;
}

#ifdef DEBUG
void c_simulation_view::no_longer_authority()
{
	match_assert(THIS_FILE, 524, exists());

	NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: view %s is no longer the authority"));

	kill_view(_simulation_view_reason_no_longer_authority);
}
#endif

void c_simulation_view::failed_to_join()
{
	match_assert(THIS_FILE, 557, exists());
	match_assert(THIS_FILE, 558, is_client_view());
	match_assert(THIS_FILE, 559, m_world!=NULL);

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s failed to join remote authority, dying", get_view_description()));

	kill_view(_simulation_view_reason_failed_to_join);
}

unsigned long c_simulation_view::get_acknowledged_player_mask() const
{
	match_assert(THIS_FILE, 978, exists());
	match_assert(THIS_FILE, 979, is_client_view());
	match_assert(THIS_FILE, 980, established());

	return m_simulation_player_acknowledged_mask;
}

void c_simulation_view::force_unacknowledge_player(long player_index)
{
	match_assert(THIS_FILE, 989, exists());
	match_assert(THIS_FILE, 990, is_client_view());
	match_assert(THIS_FILE, 991, established());
	match_assert(THIS_FILE, 995, m_world);
	match_assert(THIS_FILE, 996, !TEST_BIT(m_world->get_player_active_mask(), player_index));
	match_assert(THIS_FILE, 998, player_index>=0 && player_index<k_maximum_players);

	SET_BIT(m_simulation_player_acknowledged_mask, player_index, false);
	m_world->verify_player_activation();
}

long c_simulation_view::synchronous_client_get_acknowledged_update_number()
{
	match_assert(THIS_FILE, 1628, exists());
	match_assert(THIS_FILE, 1629, m_view_type==_simulation_view_type_synchronous_to_remote_client);

	return m_synchronous_acknowledged_update_number;
}

bool c_simulation_view::distributed_join_initiate()
{
	match_assert(THIS_FILE, 2285, is_distributed());
	match_assert(THIS_FILE, 2286, m_distributed_view);

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s distributed-join initiated", get_view_description()));

	m_distributed_view->m_entity_view.start_replication();
	return true;
}

void c_simulation_view::distributed_join_terminate()
{
	match_assert(THIS_FILE, 2350, is_distributed());
	match_assert(THIS_FILE, 2351, m_distributed_view);

	if (m_distributed_view->m_entity_view.is_replicating())
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s distributed-join terminated", get_view_description()));

		m_distributed_view->m_entity_view.stop_replication();
	}
}

c_replication_control_view *c_simulation_view::get_control_view()
{
	match_assert(THIS_FILE, 2367, exists());
	match_assert(THIS_FILE, 2369, m_view_type==_simulation_view_type_distributed_to_remote_authority || m_view_type==_simulation_view_type_distributed_to_remote_client);
	match_assert(THIS_FILE, 2370, m_distributed_view);

	return &m_distributed_view->m_control_view;
}

void c_game_results_replicator::initialize(c_simulation_view *view)
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: game results replicator being initialized"));

	match_assert(THIS_FILE, 2399, view!=NULL);

	m_view = view;
	m_receiving_updates = false;
	m_sending_updates = false;
	m_fatal_error = false;
}

void c_game_results_replicator::destroy()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: game results replicator being destroyed"));

	match_assert(THIS_FILE, 2414, !m_sending_updates);
	match_assert(THIS_FILE, 2415, !m_receiving_updates);
}

void c_game_results_replicator::stop_sending_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: stopping the sending of game result updates"));

	match_assert(THIS_FILE, 2534, m_sending_updates);

	m_sending_updates = false;
}

void c_game_results_replicator::stop_receiving_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: stoping the reception of game result updates"));

	game_results_stop_updating();
	match_assert(THIS_FILE, 2565, m_receiving_updates);

	m_receiving_updates = false;
}

bool c_game_results_replicator::handle_update(long update_number, s_game_results_incremental_update const *incremental_update)
{
	bool success = false;

	if (m_receiving_updates)
	{
		if (update_number == 0 || update_number == m_update_number)
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: handle_update: view %s handling game result incremental update %d", m_view->get_view_description(), update_number));

			game_results_apply_incremental_update(&m_game_results_incremental, incremental_update);
			game_results_set_incremental(&m_game_results_incremental);
			m_update_number = update_number + 1;
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: handle_update: view [%s] can not handle game result incremental update, expected update [%d] but received [%d]", m_view->get_view_description(), m_update_number, update_number));

			m_fatal_error = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view:game-results:handle_update: view [%s] not receiving updates", m_view->get_view_description()));
	}

	return success;
}

char const *c_simulation_view::get_death_reason_string(long death_reason)
{
	char const *reason_string = "<unknown>";
	if (death_reason >= _simulation_view_reason_none && death_reason < k_simulation_view_reason_count)
	{
		reason_string = g_simulation_view_reason_strings[death_reason];
	}
	return reason_string;
}

char const *c_simulation_view::get_type_string(long view_type)
{
	char const *type_string = "<unknown>";
	switch (view_type)
	{
	case _simulation_view_type_none:
		type_string = "none";
		break;
	case _simulation_view_type_synchronous_to_remote_authority:
		type_string = "sync-to-server";
		break;
	case _simulation_view_type_synchronous_to_remote_client:
		type_string = "sync-to-client";
		break;
	case _simulation_view_type_distributed_to_remote_authority:
		type_string = "dist-to-server";
		break;
	case _simulation_view_type_distributed_to_remote_client:
		type_string = "dist-to-client";
		break;
	}
	return type_string;
}

bool c_simulation_view::handle_player_acknowledge(unsigned long player_valid_mask, unsigned long player_in_game_mask, s_player_identifier const *player_identifiers)
{
	bool handled = false;

	match_assert(THIS_FILE, 1014, player_identifiers);
	match_assert(THIS_FILE, 1015, exists());
	match_assert(THIS_FILE, 1016, m_world!=NULL);
	match_assert(THIS_FILE, 1017, is_client_view());

	if (established())
	{
		long player_index;
		unsigned long previous_acknowledged_mask = m_simulation_player_acknowledged_mask;
		unsigned long acknowledged_mask = 0;
		for (player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (TEST_BIT(player_valid_mask, player_index) && TEST_BIT(player_in_game_mask, player_index) && m_world->player_is_in_game(player_index, &player_identifiers[player_index]))
			{
				SET_BIT(acknowledged_mask, player_index, true);
			}
		}

		if (client_in_game())
		{
			unsigned long player_active_mask = m_world->get_player_active_mask();
			if (TEST_MASK(player_active_mask, ~acknowledged_mask))
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: view [%s] player-acknowledge exists/ingame [0x%04X]/[0x%04X]: ack [0x%04X] -> [0x%04X] unacknowledges active players (host exists/ingame/active [0x%04X]/[0x%04X]/[0x%04X]), view must die", get_view_description(), player_valid_mask, player_in_game_mask, previous_acknowledged_mask, acknowledged_mask, m_world->get_player_exists_mask(), m_world->get_player_in_game_mask(), m_world->get_player_active_mask()));
				kill_view(_simulation_view_reason_player_activation_error);
			}
		}

		m_simulation_player_acknowledged_mask = acknowledged_mask;
		m_world->verify_player_activation();

		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s player-acknowledge exists/ingame 0x%04X/0x%04X: ack %s/0x%04X -> %s/0x%04X (host exists/ingame/active 0x%04X/0x%04X/0x%04X)",
			get_view_description(),
			player_valid_mask,
			player_in_game_mask,
			client_in_game() ? "ingame" : "joining",
			previous_acknowledged_mask,
			!established() ? "dying" : (m_world->view_has_acknowledged_active_players(this) ? "ready" : "pending"),
			acknowledged_mask,
			m_world->get_player_exists_mask(),
			m_world->get_player_in_game_mask(),
			m_world->get_player_active_mask()));

		handled = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:view: view %s ignoring player-acknowledge 0x%04X/0x%04X, not established (mode %d/%d remote %d/%d)", get_view_description(), player_valid_mask, player_in_game_mask, m_view_establishment_mode, m_view_establishment_identifier, m_remote_establishment_mode, m_remote_establishment_identifier));
	}

	return handled;
}

void c_simulation_view::get_statistics(s_simulation_view_statistics *statistics)
{
	memset(statistics, 0, sizeof(*statistics));
	if (is_distributed())
	{
		match_assert(THIS_FILE, 2384, m_distributed_view);
		m_distributed_view->m_entity_view.get_statistics(&statistics->entity);
		m_distributed_view->m_event_view.get_statistics(&statistics->event);
	}
}

void c_game_results_replicator::handle_view_establishment(bool simulation_established)
{
	match_assert(THIS_FILE, 2423, m_view);
	match_assert(THIS_FILE, 2424, m_view->is_distributed());

	if (simulation_established)
	{
		match_assert(THIS_FILE, 2429, !m_sending_updates);
		match_assert(THIS_FILE, 2430, !m_receiving_updates);

		if (m_view->is_client_view())
		{
			start_sending_updates();
		}
		else
		{
			start_receiving_updates();
		}
	}
	else
	{
		if (m_sending_updates)
		{
			stop_sending_updates();
		}

		if (m_receiving_updates)
		{
			stop_receiving_updates();
		}

		match_assert(THIS_FILE, 2455, !m_sending_updates);
		match_assert(THIS_FILE, 2456, !m_receiving_updates);
	}
}

void c_game_results_replicator::start_receiving_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: starting to receive game result updates"));

	match_assert(THIS_FILE, 2545, !m_receiving_updates);

	memset(&m_game_results_incremental, 0, sizeof(m_game_results_incremental));
	m_update_number = 0;
	game_results_start_updating();
	m_receiving_updates = true;
}

void c_game_results_replicator::start_sending_updates()
{
	NETWORK_EVENT(_network_event_level_status, ("networking:simulation:view: starting to send game result updates"));

	match_assert(THIS_FILE, 2515, !m_sending_updates);

	memset(&m_game_results_incremental, 0, sizeof(m_game_results_incremental));
	m_update_timestamp = NONE;
	m_update_number = 0;
	m_sending_updates = true;
}

void c_simulation_view::attach_observer_channel(c_network_observer *observer, long observer_channel_index, s_transport_secure_address const *remote_address)
{
	match_assert(THIS_FILE, 257, exists());
	match_assert(THIS_FILE, 258, m_world!=NULL);
	match_assert(THIS_FILE, 259, m_observer==NULL);
	match_assert(THIS_FILE, 260, m_observer_channel_index==NONE);
	match_assert(THIS_FILE, 261, m_channel_index==NONE);
	match_assert(THIS_FILE, 262, m_channel_connection_identifier==NONE);
	match_assert(THIS_FILE, 264, observer);
	match_assert(THIS_FILE, 265, observer_channel_index!=NONE);
	match_assert(THIS_FILE, 266, remote_address);

	long found_observer_channel_index = observer->observer_channel_request(_network_observer_owner_simulation, remote_address);
	match_assert(THIS_FILE, 270, found_observer_channel_index==observer_channel_index);

	long channel_index = observer->observer_channel_get_network_channel(_network_observer_owner_simulation, observer_channel_index);
	match_assert(THIS_FILE, 274, channel_index!=NONE);

	c_network_channel *channel = network_channel_get(channel_index);
	match_assert(THIS_FILE, 278, channel->connected());
	match_assert(THIS_FILE, 279, channel->get_identifier()!=NONE);

	m_observer = observer;
	m_observer_channel_index = observer_channel_index;
	m_channel_index = channel_index;
	m_channel_connection_identifier = channel->get_identifier();
	m_view_death_reason = _simulation_view_reason_none;

	if (is_distributed())
	{
		c_replication_event_manager *event_manager = m_world->get_event_manager();
		c_replication_entity_manager *entity_manager = m_world->get_entity_manager();
		match_assert(THIS_FILE, 296, event_manager);
		match_assert(THIS_FILE, 297, entity_manager);
		match_assert(THIS_FILE, 298, m_distributed_view);

		m_distributed_view->m_replication_scheduler.initialize(m_world_view_index, get_view_description());
		m_distributed_view->m_telemetry_provider.initialize(this);
		m_distributed_view->m_replication_scheduler.register_telemetry_provider(&m_distributed_view->m_telemetry_provider);
		m_distributed_view->m_event_view.initialize(m_world_view_index, event_manager);
		m_distributed_view->m_replication_scheduler.register_client(_replication_scheduler_client_index_event_manager_view, &m_distributed_view->m_event_view);
		event_manager->register_view(m_world_view_index, &m_distributed_view->m_event_view);
		m_distributed_view->m_entity_view.initialize(m_world_view_index, entity_manager);
		m_distributed_view->m_replication_scheduler.register_client(_replication_scheduler_client_index_entity_manager_view, &m_distributed_view->m_entity_view);
		entity_manager->register_view(m_world_view_index, &m_distributed_view->m_entity_view);
		m_distributed_view->m_control_view.initialize(&m_distributed_view->m_telemetry_provider);
		m_distributed_view->m_replication_scheduler.register_client(_replication_scheduler_client_index_control_view, &m_distributed_view->m_control_view);
		m_distributed_view->m_game_results_replicator.initialize(this);
	}

	{
		unsigned long client_flags[4];
		long client_count = 0;
		c_network_channel_client *clients[4];
		if (is_distributed())
		{
			match_assert(THIS_FILE, 334, m_distributed_view);
			client_flags[client_count] = FLAG(_network_channel_client_simulation_client_bit) | FLAG(_network_channel_client_wants_retired_events_bit) | FLAG(_network_channel_client_can_lose_connection_bit);
			clients[client_count++] = &m_distributed_view->m_replication_scheduler;
		}

		m_channel_interface.initialize(m_world->is_authority(), this, simulation_notify_channel_closure, client_count, client_flags, clients);
	}
	channel->attach_simulation(&m_channel_interface);
	m_simulation_active = false;

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: attach_observer_channel: view %s connected, sending current mode(%d/%d)", get_view_description(), m_view_establishment_mode, m_view_establishment_identifier));

	set_view_establishment(m_view_establishment_mode, m_view_establishment_identifier);
}

void c_simulation_view::update()
{
	match_assert(THIS_FILE, 571, exists());
	match_assert(THIS_FILE, 572, m_world!=NULL);

	if (!is_dead(NULL) && is_distributed())
	{
		match_assert(THIS_FILE, 577, m_distributed_view);
		if (m_distributed_view->m_entity_view.has_fatal_error())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: fatal entity replication error raised, dying"));
			kill_view(_simulation_view_reason_replication_entity_error);
		}
		else if (m_distributed_view->m_event_view.has_fatal_error())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: fatal event replication error raised, dying"));
			kill_view(_simulation_view_reason_replication_event_error);
		}
		else if (m_distributed_view->m_game_results_replicator.has_fatal_error())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: fatal game results replication error raised, dying"));
			kill_view(_simulation_view_reason_replication_game_results_error);
		}
	}

	if (!is_dead(NULL) && is_distributed())
	{
		match_assert(THIS_FILE, 600, m_distributed_view);
		m_distributed_view->m_game_results_replicator.update();
	}
}

void c_simulation_view::notify_closed()
{
	match_assert(THIS_FILE, 930, exists());
	match_assert(THIS_FILE, 931, m_channel_index!=NONE);
	match_assert(THIS_FILE, 932, m_channel_connection_identifier!=NONE);

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s channel closed at update/time [#%d]/[#%d]", get_view_description(), m_world->get_next_update_number(), m_world->get_time()));

	kill_view(_simulation_view_reason_channel_disconnect);
	detach_observer_channel();
}

bool c_simulation_view::handle_distributed_game_results(long establishment_identifier, long update_number, s_game_results_incremental_update const *incremental_update)
{
	bool success = false;

	match_assert(THIS_FILE, 1251, exists());
	match_assert(THIS_FILE, 1252, m_view_type==_simulation_view_type_distributed_to_remote_authority);
	match_assert(THIS_FILE, 1253, m_distributed_view);

	if (establishment_identifier == m_view_establishment_identifier)
	{
		success = m_distributed_view->m_game_results_replicator.handle_update(update_number, incremental_update);
	}
	else if (establishment_identifier < m_view_establishment_identifier)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: ignoring incremental game results (message establishment identifier %d < current %d)", establishment_identifier, m_view_establishment_identifier));
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:view: failing to handle incremental game results (message establishment identifier [%d] > current [%d])", establishment_identifier, m_view_establishment_identifier));
	}

	return success;
}

bool c_simulation_view::distributed_join_in_progress() const
{
	bool in_progress = false;

	match_assert(THIS_FILE, 2300, m_world!=NULL);
	match_assert(THIS_FILE, 2301, is_distributed());
	match_assert(THIS_FILE, 2302, m_distributed_view);

	if (m_distributed_view->m_entity_view.is_replicating())
	{
		c_simulation_entity_database *entity_database = m_world->get_entity_database();
		long entity_index = NONE;
		do
		{
			entity_index = m_distributed_view->m_entity_view.pending_creations_iterate(entity_index);
			if (entity_index != NONE && entity_database->entity_is_required_to_join(entity_index))
			{
				s_simulation_entity *entity = entity_database->entity_get(entity_index);

				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s join in progress, entity 0x%8X [TYPE: %d %s] is required to join", get_view_description(), entity_index, entity->entity_type, entity_database->get_entity_type_name(entity->entity_type)));

				in_progress = true;
				break;
			}
		}
		while (entity_index != NONE);
	}

	NETWORK_EVENT(_network_event_level_verbose, ("networking:simulation:view: view %s join in-progress %s", get_view_description(), in_progress ? "true" : "false"));

	return in_progress;
}

void c_game_results_replicator::update()
{
	if (m_view->is_distributed() && m_view->established())
	{
		if (m_view->is_client_view())
		{
			match_assert(THIS_FILE, 2472, m_sending_updates);
			match_assert(THIS_FILE, 2473, !game_results_get_game_updating());
		}
		else
		{
			match_assert(THIS_FILE, 2478, m_receiving_updates);
			match_assert(THIS_FILE, 2479, !game_results_get_game_recording());
			match_assert(THIS_FILE, 2480, game_results_get_game_updating());
		}

		if (m_sending_updates && game_results_get_game_recording())
		{
			if (m_update_timestamp == NONE ||
				(!m_game_results_incremental.finalized && game_results_get_game_finalized()) ||
				network_time_since(m_update_timestamp) > g_network_configuration.simulation.view.game_results_update_interval_msec)
			{
				if (!m_view->observer_channel_backlogged())
				{
					send_game_results_update();
				}
				else
				{
					m_view->observer_channel_waiting_on_backlog(k_distributed_game_results_message_type);
				}
			}
		}
	}
}

bool c_simulation_view::observer_channel_backlogged() const
{
	bool backlogged = false;
	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 438, m_observer!=NULL);
		backlogged = m_observer->observer_channel_backlogged(_network_observer_owner_simulation, m_observer_channel_index, k_distributed_game_results_message_type);
	}
	else
	{
		match_assert(THIS_FILE, 444, is_dead(NULL));
		backlogged = true;
	}
	return backlogged;
}

bool c_simulation_view::client_join_is_finished() const
{
	bool join_finished = false;

	match_assert(THIS_FILE, 951, exists());
	match_assert(THIS_FILE, 952, is_client_view());
	match_assert(THIS_FILE, 953, m_view_establishment_mode==_simulation_view_establishment_mode_joining);

	if (!is_distributed() || !distributed_join_in_progress())
	{
		join_finished = true;
	}

	return join_finished;
}

void c_simulation_view::detach_observer_channel()
{
	match_assert(THIS_FILE, 363, exists());
	match_assert(THIS_FILE, 364, m_world!=NULL);
	match_assert(THIS_FILE, 366, m_observer);
	match_assert(THIS_FILE, 367, m_observer_channel_index!=NONE);
	match_assert(THIS_FILE, 368, m_channel_index!=NONE);
	match_assert(THIS_FILE, 369, m_channel_connection_identifier!=NONE);

	if (get_view_establishment_mode() != _simulation_view_establishment_mode_none)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s detaching from channel, setting mode to none(%d/%d)", get_view_description(), _simulation_view_establishment_mode_none, NONE));
		set_view_establishment(_simulation_view_establishment_mode_none, NONE);
	}

	match_assert(THIS_FILE, 381, !established());

	c_network_channel *channel = network_channel_get(m_channel_index);
	channel->detach_simulation(&m_channel_interface);
	m_channel_interface.dispose();

	if (is_distributed())
	{
		c_replication_event_manager *event_manager = m_world->get_event_manager();
		c_replication_entity_manager *entity_manager = m_world->get_entity_manager();
		match_assert(THIS_FILE, 397, event_manager);
		match_assert(THIS_FILE, 398, entity_manager);
		match_assert(THIS_FILE, 399, m_distributed_view);

		m_distributed_view->m_replication_scheduler.deregister_client(_replication_scheduler_client_index_entity_manager_view);
		m_distributed_view->m_replication_scheduler.deregister_client(_replication_scheduler_client_index_event_manager_view);
		m_distributed_view->m_replication_scheduler.deregister_telemetry_provider();
		entity_manager->deregister_view(m_world_view_index);
		event_manager->deregister_view(m_world_view_index);
		m_distributed_view->m_control_view.destroy();
		m_distributed_view->m_event_view.destroy();
		m_distributed_view->m_entity_view.destroy();
		m_distributed_view->m_replication_scheduler.destroy();
		m_distributed_view->m_game_results_replicator.destroy();
	}

	m_observer->observer_channel_release(_network_observer_owner_simulation, m_observer_channel_index);
	m_channel_connection_identifier = NONE;
	m_channel_index = NONE;
	m_observer_channel_index = NONE;
	m_observer = NULL;
}

void c_simulation_view::send_message(long message_type, long message_size, void const *message_payload, bool out_of_band) const
{
	if (m_world->is_out_of_sync())
		return;

	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 500, m_observer!=NULL);
		m_observer->observer_channel_send_message(_network_observer_owner_simulation, m_observer_channel_index, out_of_band, message_type, message_size, message_payload);
	}
	else
	{
		match_assert(THIS_FILE, 513, is_dead(NULL));
	}
}
