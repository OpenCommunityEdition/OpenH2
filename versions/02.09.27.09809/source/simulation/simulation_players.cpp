/* ---------- headers */

#include "cseries/cseries.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/controllers.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_encoding.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_world.h"
#include "units/unit_control.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\simulation\\simulation_players.cpp"

/* ---------- prototypes */

void simulation_player_collection_apply_update(s_player_collection *collection, simulation_player_update const *player_update);

static bool simulation_player_update_apply_left_game(simulation_player_update const *player_update);
static bool simulation_player_update_apply_swap(simulation_player_update const *player_update);
static bool simulation_player_update_apply_remove(simulation_player_update const *player_update);
static bool simulation_player_update_apply_added(simulation_player_update const *player_update);
static bool simulation_player_update_apply_configuration(simulation_player_update const *player_update);

/* ---------- globals */

/* ---------- public code */

void c_simulation_player::initialize(c_simulation_world *world, long player_index, long player_datum_index, long player_type, s_player_identifier const *player_identifier, s_machine_identifier const *player_machine_identifier)
{
	match_assert(THIS_FILE, 54, world);
	match_assert(THIS_FILE, 55, player_index>=0 && player_index<k_maximum_players);
	match_assert(THIS_FILE, 56, DATUM_INDEX_TO_ABSOLUTE_INDEX(player_datum_index)==player_index);
	match_assert(THIS_FILE, 57, player_type>=0 && player_type<k_simulation_player_type_count);
	match_assert(THIS_FILE, 58, player_identifier);
	match_assert(THIS_FILE, 59, player_machine_identifier);
	match_assert(THIS_FILE, 60, !exists());

	m_player_index = player_index;
	m_player_datum_index = player_datum_index;
	m_player_type = player_type;
	m_player_identifier = *player_identifier;
	m_player_machine_identifier = *player_machine_identifier;
	m_pending_deletion = false;
	m_world = world;
	m_active = !m_world->is_authority();
	m_current_action_time = NONE;
	player_action_clear(&m_current_action);
}

void c_simulation_player::set_active(bool active)
{
	match_assert(THIS_FILE, 86, exists());
	match_assert(THIS_FILE, 87, m_world && m_world->is_authority());
	match_assert(THIS_FILE, 88, active!=m_active);
	match_assert(THIS_FILE, 89, !m_pending_deletion);

#ifdef DEBUG
	if (active)
	{
		s_simulation_world_view_iterator iterator;
		c_simulation_view *view;

		m_world->iterator_begin(&iterator, k_simulation_view_mask_client);
		while (m_world->iterator_next(&iterator, &view))
		{
			match_assert(THIS_FILE, 102, view);

			if (view->client_in_game())
			{
				unsigned long player_mask = view->get_acknowledged_player_mask();
				match_assert(THIS_FILE, 107, TEST_BIT(player_mask, m_player_index));
			}
		}

		match_assert(THIS_FILE, 111, m_world->player_is_in_game(m_player_datum_index, &m_player_identifier));
	}
#endif

	m_active = active;
}

void c_simulation_player::set_pending_deletion(bool pending_deletion)
{
	match_assert(THIS_FILE, 124, exists());
	match_assert(THIS_FILE, 125, m_world && m_world->is_authority());
	match_assert(THIS_FILE, 126, !m_active);
	match_assert(THIS_FILE, 129, !(m_pending_deletion && !pending_deletion));

	m_pending_deletion = pending_deletion;
}

void c_simulation_player::destroy()
{
	match_assert(THIS_FILE, 139, exists());

	m_player_index = NONE;
	m_player_datum_index = NONE;
	m_player_type = NONE;
	m_world = NULL;
}

void c_simulation_player::handle_local_input(player_action const *action)
{
	match_assert(THIS_FILE, 153, action);
	match_assert(THIS_FILE, 154, exists());
	match_assert(THIS_FILE, 155, is_local());

	if (m_player_type == _simulation_player_type_local_predicted || m_player_type == _simulation_player_type_local_zombie)
	{
		c_replication_control_view *control_view = NULL;

		{
			c_simulation_view *view = m_world->get_authority_view();
			if (view != NULL)
			{
				control_view = view->get_control_view();
			}
		}

		m_current_action_time = game_time_get();
		m_current_action = *action;

		{
			s_player_motion player_motion;
			s_player_prediction player_prediction;
			bool motion_valid = build_motion_data(&m_current_action, true, &player_motion);
			bool prediction_valid = simulation_game_build_player_prediction(m_player_datum_index, &player_prediction);

			if (control_view != NULL)
			{
				long control_index = get_control_index();

				if (motion_valid)
				{
					control_view->send_motion(control_index, &player_motion);
				}

				if (m_player_type == _simulation_player_type_local_predicted && prediction_valid)
				{
					control_view->send_prediction(control_index, &player_prediction);
				}
			}
		}
	}
	else
	{
		byte temporary_storage[sizeof(player_action)];
		c_bitstream temporary_stream(temporary_storage, sizeof(temporary_storage));

		temporary_stream.begin_writing(1, 0, network_globals.enable_bitstream_structure_capture);
		player_action_encode(&temporary_stream, action);
		temporary_stream.finish_writing(NULL);

		temporary_stream.begin_reading();
		bool decode_success = player_action_decode(&temporary_stream, &m_current_action);
		match_assert(THIS_FILE, 232, !temporary_stream.error_occurred());
		temporary_stream.finish_reading();

		match_assert(THIS_FILE, 236, decode_success);

		m_current_action_time = game_time_get();
	}
}

void c_simulation_player::handle_remote_synchronous_input(player_action const *action)
{
	match_assert(THIS_FILE, 247, action);
	match_assert(THIS_FILE, 248, exists());

	if (m_player_type == _simulation_player_type_remote_synchronous)
	{
		m_current_action = *action;
		m_current_action_time = game_time_get();
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:players: handle-synchronous-input: player %d is not remote synchronous", m_player_index));
	}
}

bool c_simulation_player::generate_action(player_action *action)
{
	bool action_valid = false;

	match_assert(THIS_FILE, 269, action);
	match_assert(THIS_FILE, 270, exists());

	switch (m_player_type)
	{
	case _simulation_player_type_local_authoritative:
	case _simulation_player_type_local_predicted:
	case _simulation_player_type_local_zombie:
		break;

	case _simulation_player_type_remote_synchronous:
		break;

	case _simulation_player_type_remote_predicted:
	case _simulation_player_type_remote_replicated:
		{
			c_simulation_view *view;

			if (m_world->is_authority())
			{
				view = m_world->get_client_view_by_machine_identifier(&m_player_machine_identifier);
			}
			else
			{
				view = m_world->get_authority_view();
			}

			if (view != NULL)
			{
				c_replication_control_view *control_view = view->get_control_view();
				if (control_view != NULL)
				{
					long control_index = get_control_index();
					s_player_motion player_motion;

					if (control_view->retrieve_motion(control_index, &player_motion))
					{
						player_action simulated_action;

						simulation_game_reconstruct_simulated_action(&player_motion, &simulated_action);
						match_assert(THIS_FILE, 315, player_action_valid(&simulated_action));

						m_current_action = simulated_action;
						m_current_action_time = game_time_get();
					}
				}
			}
		}
		break;

	default:
		match_unreachable(THIS_FILE, 327);
	}

	if (m_player_type == _simulation_player_type_local_zombie)
	{
	}
	else
	{
		real action_persist_time = 2.0f;
#ifndef DEBUG
		action_persist_time = g_network_configuration.simulation.shared.action_persist_time;
#endif

		if (m_current_action_time != NONE &&
			game_ticks_to_seconds((real)(game_time_get() - m_current_action_time)) < action_persist_time &&
			player_action_valid(&m_current_action))
		{
			*action = m_current_action;
			action_valid = true;
		}
	}

	return action_valid;
}

bool c_simulation_player::generate_prediction(s_player_prediction *prediction)
{
	bool prediction_valid = false;

	match_assert(THIS_FILE, 364, prediction);
	match_assert(THIS_FILE, 365, exists());

	if (m_player_type == _simulation_player_type_remote_predicted)
	{
		match_assert(THIS_FILE, 371, m_world->is_authority());

		c_simulation_view *view = m_world->get_client_view_by_machine_identifier(&m_player_machine_identifier);
		if (view != NULL)
		{
			c_replication_control_view *control_view = view->get_control_view();
			if (control_view != NULL)
			{
				long control_index = get_control_index();
				if (control_view->retrieve_prediction(control_index, prediction))
				{
					prediction_valid = player_prediction_valid(prediction);
				}
			}
		}
	}

	return prediction_valid;
}

bool c_simulation_player::build_motion_data(player_action const *action, bool sending_to_authority, s_player_motion *motion) const
{
	player_datum *player = player_get(m_player_datum_index);
	bool motion_valid = false;

	simulation_game_build_motion_data_from_action(action, player->unit_index, motion);
	match_assert(THIS_FILE, 405, player_motion_valid(motion));

	if (sending_to_authority)
	{
		motion_valid = true;
	}
	else
	{
		motion_valid = player->unit_index != NONE;
	}

	return motion_valid;
}

void simulation_player_collection_clear(s_player_collection *collection)
{
	match_assert(THIS_FILE, 430, collection);

	csmemset(collection, 0, sizeof(s_player_collection));

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		s_player_collection_player *collection_player = &collection->players[player_index];

		collection_player->left_game = false;
		collection_player->left_game_time = NONE;
		collection_player->controller_index = k_no_controller;
		collection_player->user_index = NONE;
	}
}

void simulation_player_collection_build(s_player_collection *collection)
{
	match_assert(THIS_FILE, 453, collection);
	match_assert(THIS_FILE, 454, collection->player_valid_mask==0);

	c_data_iterator<player_datum> iterator;
	iterator.begin(player_data);
	while (iterator.next())
	{
		long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.get_index());
		player_datum const *player = iterator.get_datum();
		s_player_collection_player *collection_player = &collection->players[player_absolute_index];

		match_assert(THIS_FILE, 463, player_absolute_index>=0 && player_absolute_index<k_maximum_players);
		match_assert(THIS_FILE, 464, !TEST_BIT(collection->player_valid_mask, player_absolute_index));

		SET_BIT(collection->player_valid_mask, player_absolute_index, true);
		collection_player->identifier = player->player_identifier;

		if (TEST_BIT(player->flags, _player_left_game_bit))
		{
			collection_player->left_game = true;
			collection_player->left_game_time = player->left_game_time;
			csmemset(&collection_player->machine_identifier, 0, sizeof(collection_player->machine_identifier));
			collection_player->controller_index = k_no_controller;
			collection_player->user_index = NONE;
		}
		else
		{
			collection_player->left_game = false;
			collection_player->left_game_time = NONE;
			collection_player->machine_identifier = player->machine_identifier;
			collection_player->controller_index = player->machine_controller_index;
			collection_player->user_index = player->machine_user_index;
			collection_player->configuration_data = player->desired_configuration;
		}
	}
}

void simulation_player_collection_verify(s_player_collection const *collection)
{
#ifdef DEBUG
	match_assert(THIS_FILE, 504, collection);

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		s_player_collection_player const *collection_player = &collection->players[player_index];

		if (TEST_BIT(collection->player_valid_mask, player_index))
		{
			match_assert(THIS_FILE, 516, memcmp(&collection_player->identifier, g_zero_buffer, sizeof(collection_player->identifier))!=0);

			if (collection_player->left_game)
			{
				match_assert(THIS_FILE, 521, collection_player->left_game_time>=0);
				match_assert(THIS_FILE, 524, memcmp(&collection_player->machine_identifier, g_zero_buffer, sizeof(collection_player->machine_identifier))==0);
				match_assert(THIS_FILE, 525, collection_player->user_index==NONE);
				match_assert(THIS_FILE, 526, collection_player->controller_index==k_no_controller);
			}
			else
			{
				match_assert(THIS_FILE, 531, collection_player->left_game_time==NONE);
				match_assert(THIS_FILE, 534, collection_player->user_index>=0 && collection_player->user_index<k_number_of_users);
				match_assert(THIS_FILE, 535, collection_player->controller_index>=0 && collection_player->controller_index<k_number_of_controllers);
			}

			for (long test_player_index = player_index + 1; test_player_index < k_maximum_players; test_player_index++)
			{
				if (TEST_BIT(collection->player_valid_mask, test_player_index))
				{
					s_player_collection_player const *test_player = &collection->players[test_player_index];

					match_assert(THIS_FILE, 545, memcmp(&collection_player->identifier, &test_player->identifier, sizeof(collection_player->identifier))!=0);

					if (!collection_player->left_game && !test_player->left_game &&
						memcmp(&collection_player->machine_identifier, &test_player->machine_identifier, sizeof(collection_player->machine_identifier)) == 0)
					{
						match_assert(THIS_FILE, 552, collection_player->user_index!=test_player->user_index);
						match_assert(THIS_FILE, 553, collection_player->controller_index!=test_player->controller_index);
					}
				}
			}
		}
		else
		{
			match_assert(THIS_FILE, 561, memcmp(&collection_player->identifier, g_zero_buffer, sizeof(collection_player->identifier))==0);
			match_assert(THIS_FILE, 563, !collection_player->left_game);
			match_assert(THIS_FILE, 564, collection_player->left_game_time==NONE);
			match_assert(THIS_FILE, 566, memcmp(&collection_player->machine_identifier, g_zero_buffer, sizeof(collection_player->machine_identifier))==0);
			match_assert(THIS_FILE, 567, collection_player->user_index==NONE);
			match_assert(THIS_FILE, 568, collection_player->controller_index==k_no_controller);
		}
	}
#endif
}

unsigned long simulation_player_collection_get_in_game_mask(s_player_collection const *collection)
{
	unsigned long in_game_mask = 0;

	match_assert(THIS_FILE, 582, collection);

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (TEST_BIT(collection->player_valid_mask, player_index))
		{
			SET_BIT(in_game_mask, player_index, !collection->players[player_index].left_game);
		}
	}

	return in_game_mask;
}

void simulation_player_collection_apply_update(s_player_collection *collection, simulation_player_update const *player_update)
{
	s_player_collection_player *collection_player = &collection->players[player_update->player_index];

	match_assert(THIS_FILE, 600, collection);
	match_assert(THIS_FILE, 601, player_update);
	match_assert(THIS_FILE, 602, player_update->player_index>=0 && player_update->player_index<k_maximum_players);

	NETWORK_EVENT(_network_event_level_verbose, ("simulation:players: player-collection test-applying type %d to player %d at time %d", player_update->update_type, player_update->player_index, game_time_get()));

	simulation_player_collection_verify(collection);

	switch (player_update->update_type)
	{
	case _simulation_player_update_type_left_game:
		{
			match_assert(THIS_FILE, 614, TEST_BIT(collection->player_valid_mask, player_update->player_index));
			match_assert(THIS_FILE, 615, !collection_player->left_game);
			match_assert(THIS_FILE, 616, collection_player->left_game_time==NONE);
			match_assert(THIS_FILE, 617, memcmp(&player_update->player_identifier, &collection_player->identifier, sizeof(player_update->player_identifier))==0);

			collection_player->left_game = true;
			collection_player->left_game_time = game_time_get();
			csmemset(&collection_player->machine_identifier, 0, sizeof(collection_player->machine_identifier));
			collection_player->user_index = NONE;
			collection_player->controller_index = k_no_controller;
		}
		break;

	case _simulation_player_update_type_swap:
		{
			s_player_collection_player *swap_player = &collection->players[player_update->swap_player_index];

			match_assert(THIS_FILE, 640, player_update->swap_player_index>=0 && player_update->swap_player_index<k_maximum_players);

			bool player1_valid = TEST_BIT(collection->player_valid_mask, player_update->player_index);
			bool player2_valid = TEST_BIT(collection->player_valid_mask, player_update->swap_player_index);
			bool player1_left_game = collection_player->left_game;
			bool player2_left_game = swap_player->left_game;
			long player1_left_game_time = collection_player->left_game_time;
			long player2_left_game_time = swap_player->left_game_time;

			match_assert(THIS_FILE, 649, player1_valid || player2_valid);
			match_assert(THIS_FILE, 650, player2_valid==player2_left_game);
			match_assert(THIS_FILE, 653, memcmp(&player_update->player_identifier, &collection_player->identifier, sizeof(player_update->player_identifier))==0);

			if (player1_valid)
			{
				match_assert(THIS_FILE, 656, player1_left_game);
			}
			else
			{
				match_assert(THIS_FILE, 660, memcmp(&player_update->player_identifier, g_zero_buffer, sizeof(player_update->player_identifier))==0);
			}

			match_assert(THIS_FILE, 664, memcmp(&player_update->swap_player_identifier, &swap_player->identifier, sizeof(player_update->swap_player_identifier))==0);

			if (player2_valid)
			{
				match_assert(THIS_FILE, 667, player2_left_game);
			}
			else
			{
				match_assert(THIS_FILE, 671, memcmp(&player_update->swap_player_identifier, g_zero_buffer, sizeof(player_update->swap_player_identifier))==0);
			}

			SET_BIT(collection->player_valid_mask, player_update->player_index, player2_valid);
			collection_player->identifier = player_update->swap_player_identifier;
			collection_player->left_game = player2_left_game;
			collection_player->left_game_time = player2_left_game_time;

			SET_BIT(collection->player_valid_mask, player_update->swap_player_index, player1_valid);
			swap_player->identifier = player_update->player_identifier;
			swap_player->left_game = player1_left_game;
			swap_player->left_game_time = player1_left_game_time;
		}
		break;

	case _simulation_player_update_type_remove:
		{
			match_assert(THIS_FILE, 689, TEST_BIT(collection->player_valid_mask, player_update->player_index));
			match_assert(THIS_FILE, 690, collection_player->left_game);
			match_assert(THIS_FILE, 691, collection_player->left_game_time>=0);
			match_assert(THIS_FILE, 692, memcmp(&player_update->player_identifier, &collection_player->identifier, sizeof(player_update->player_identifier))==0);

			SET_BIT(collection->player_valid_mask, player_update->player_index, false);
			csmemset(&collection_player->identifier, 0, sizeof(collection_player->identifier));
			collection_player->left_game = false;
			collection_player->left_game_time = NONE;
		}
		break;

	case _simulation_player_update_type_added:
		{
			if (TEST_BIT(collection->player_valid_mask, player_update->player_index))
			{
				match_assert(THIS_FILE, 705, collection_player->left_game);
				match_assert(THIS_FILE, 706, collection_player->left_game_time>=0);
				match_assert(THIS_FILE, 707, memcmp(&player_update->player_identifier, &collection_player->identifier, sizeof(player_update->player_identifier))==0);
				match_assert(THIS_FILE, 710, !player_update->player_left_game);

				collection_player->left_game = false;
				collection_player->left_game_time = NONE;
			}
			else
			{
				match_assert(THIS_FILE, 719, !collection_player->left_game);
				match_assert(THIS_FILE, 720, collection_player->left_game_time==NONE);
				match_assert(THIS_FILE, 721, memcmp(&collection_player->identifier, g_zero_buffer, sizeof(collection_player->identifier))==0);
				match_assert(THIS_FILE, 722, memcmp(&player_update->player_identifier, g_zero_buffer, sizeof(player_update->player_identifier))!=0);

				SET_BIT(collection->player_valid_mask, player_update->player_index, true);
				collection_player->identifier = player_update->player_identifier;

				if (player_update->player_left_game)
				{
					collection_player->left_game = true;
					collection_player->left_game_time = game_time_get();
				}
			}

			collection_player->machine_identifier = player_update->machine_identifier;
			collection_player->user_index = player_update->user_index;
			collection_player->controller_index = player_update->controller_index;
			collection_player->configuration_data = player_update->player_data;
		}
		break;

	case _simulation_player_update_type_configuration:
		{
			match_assert(THIS_FILE, 745, TEST_BIT(collection->player_valid_mask, player_update->player_index));
			match_assert(THIS_FILE, 746, !collection_player->left_game);
			match_assert(THIS_FILE, 747, collection_player->left_game_time==NONE);
			match_assert(THIS_FILE, 748, memcmp(&player_update->player_identifier, &collection_player->identifier, sizeof(player_update->player_identifier))==0);

			collection_player->configuration_data = player_update->player_data;
		}
		break;

	default:
		match_unreachable(THIS_FILE, 755);
	}

	simulation_player_collection_verify(collection);
}

void simulation_player_update_generate_left_game(simulation_player_update *player_update, s_player_collection *players, long player_index, s_player_identifier const *player_identifier)
{
	match_assert(THIS_FILE, 773, player_update);
	match_assert(THIS_FILE, 774, players);
	match_assert(THIS_FILE, 775, player_index>=0 && player_index<k_maximum_players);
	match_assert(THIS_FILE, 776, player_identifier);

	player_update->update_type = _simulation_player_update_type_left_game;
	player_update->player_index = player_index;
	player_update->player_identifier = *player_identifier;

	simulation_player_collection_apply_update(players, player_update);
}

void simulation_player_update_generate_swap(simulation_player_update *player_update, s_player_collection *players, long player_index, long swap_player_index)
{
	match_assert(THIS_FILE, 796, player_update);
	match_assert(THIS_FILE, 797, players);
	match_assert(THIS_FILE, 798, player_index>=0 && player_index<k_maximum_players);
	match_assert(THIS_FILE, 799, swap_player_index>=0 && swap_player_index<k_maximum_players);

	player_update->update_type = _simulation_player_update_type_swap;
	player_update->player_index = player_index;

	if (TEST_BIT(players->player_valid_mask, player_index))
	{
		s_player_collection_player const *collection_player = &players->players[player_index];

		match_assert(THIS_FILE, 812, collection_player->left_game);

		player_update->player_identifier = collection_player->identifier;
	}
	else
	{
		csmemset(&player_update->player_identifier, 0, sizeof(player_update->player_identifier));
	}

	player_update->swap_player_index = swap_player_index;

	if (TEST_BIT(players->player_valid_mask, swap_player_index))
	{
		s_player_collection_player const *swap_player = &players->players[swap_player_index];

		match_assert(THIS_FILE, 827, swap_player->left_game);

		player_update->swap_player_identifier = swap_player->identifier;
	}
	else
	{
		csmemset(&player_update->swap_player_identifier, 0, sizeof(player_update->swap_player_identifier));
	}

	simulation_player_collection_apply_update(players, player_update);
}

void simulation_player_update_generate_remove(simulation_player_update *player_update, s_player_collection *players, long player_index)
{
	s_player_collection_player const *collection_player = &players->players[player_index];

	match_assert(THIS_FILE, 849, player_update);
	match_assert(THIS_FILE, 850, players);
	match_assert(THIS_FILE, 851, player_index>=0 && player_index<k_maximum_players);

	player_update->update_type = _simulation_player_update_type_remove;

	match_assert(THIS_FILE, 856, TEST_BIT(players->player_valid_mask, player_index));
	match_assert(THIS_FILE, 857, collection_player->left_game);

	player_update->player_index = player_index;
	player_update->player_identifier = collection_player->identifier;

	simulation_player_collection_apply_update(players, player_update);
}

void simulation_player_update_generate_add(simulation_player_update *player_update, s_player_collection *players, long player_index, s_player_identifier const *player_identifier, s_machine_identifier const *machine_identifier, long machine_user_index, e_controller_index machine_controller_index, s_player_configuration const *player_data)
{
	match_assert(THIS_FILE, 878, player_update);
	match_assert(THIS_FILE, 879, players);
	match_assert(THIS_FILE, 880, player_index>=0 && player_index<k_maximum_players);
	match_assert(THIS_FILE, 881, player_identifier);
	match_assert(THIS_FILE, 882, machine_identifier);
	match_assert(THIS_FILE, 883, machine_user_index>=0 && machine_user_index<k_number_of_users);
	match_assert(THIS_FILE, 884, machine_controller_index>=0 && machine_controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 885, player_data);

	if (TEST_BIT(players->player_valid_mask, player_index))
	{
		s_player_collection_player const *collection_player = &players->players[player_index];

		match_assert(THIS_FILE, 892, collection_player->left_game);
		match_assert(THIS_FILE, 893, memcmp(&collection_player->identifier, player_identifier, sizeof(collection_player->identifier))==0);
	}

	player_update->update_type = _simulation_player_update_type_added;
	player_update->player_index = player_index;
	player_update->player_identifier = *player_identifier;
	player_update->player_left_game = false;
	player_update->machine_identifier = *machine_identifier;
	player_update->user_index = machine_user_index;
	player_update->controller_index = machine_controller_index;
	player_update->player_data = *player_data;

	simulation_player_collection_apply_update(players, player_update);
}

void simulation_player_update_generate_configuration(simulation_player_update *player_update, s_player_collection *players, long player_index, s_player_identifier const *player_identifier, s_player_configuration const *player_data)
{
	s_player_collection_player const *collection_player = &players->players[player_index];

	match_assert(THIS_FILE, 925, player_update);
	match_assert(THIS_FILE, 926, players);
	match_assert(THIS_FILE, 927, player_index>=0 && player_index<k_maximum_players);
	match_assert(THIS_FILE, 928, player_identifier);
	match_assert(THIS_FILE, 929, player_data);

	player_update->update_type = _simulation_player_update_type_configuration;

	match_assert(THIS_FILE, 934, TEST_BIT(players->player_valid_mask, player_index));
	match_assert(THIS_FILE, 935, !collection_player->left_game);
	match_assert(THIS_FILE, 936, memcmp(&collection_player->identifier, player_identifier, sizeof(collection_player->identifier))==0);

	player_update->player_index = player_index;
	player_update->player_identifier = *player_identifier;
	csmemcpy(&player_update->player_data, player_data, sizeof(player_update->player_data));

	simulation_player_collection_apply_update(players, player_update);
}

bool simulation_players_apply_update(simulation_player_update const *player_update)
{
	bool update_success = false;

	match_assert(THIS_FILE, 955, player_update);

	NETWORK_EVENT(_network_event_level_verbose, ("simulation:players: for-real applying type %d to player %d at time %d", player_update->update_type, player_update->player_index, game_time_get()));

	switch (player_update->update_type)
	{
	case _simulation_player_update_type_left_game:
		update_success = simulation_player_update_apply_left_game(player_update);
		break;

	case _simulation_player_update_type_swap:
		update_success = simulation_player_update_apply_swap(player_update);
		break;

	case _simulation_player_update_type_remove:
		update_success = simulation_player_update_apply_remove(player_update);
		break;

	case _simulation_player_update_type_added:
		update_success = simulation_player_update_apply_added(player_update);
		break;

	case _simulation_player_update_type_configuration:
		update_success = simulation_player_update_apply_configuration(player_update);
		break;
	}

	return update_success;
}

/* ---------- private code */

static bool simulation_player_update_apply_left_game(simulation_player_update const *player_update)
{
	player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, player_update->player_index);
	bool success = false;

	match_assert(THIS_FILE, 993, player_update);
	match_assert(THIS_FILE, 994, player_update->update_type==_simulation_player_update_type_left_game);

	if (player != NULL)
	{
		if (memcmp(&player->player_identifier, &player_update->player_identifier, sizeof(s_player_identifier)) == 0)
		{
			if (!TEST_BIT(player->flags, _player_left_game_bit))
			{
				long player_datum_index = datum_absolute_index_to_index(player_data, player_update->player_index);
				player_left_game(player_datum_index);

				NETWORK_EVENT(_network_event_level_message, ("simulation:players: apply-left-game: player [#%d] left game", player_update->player_index));

				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-left-game: player [#%d] has already left game", player_update->player_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-left-game: identifier mismatch on player [#%d]", player_update->player_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-left-game: unknown player [#%d]", player_update->player_index));
	}

	return success;
}

static bool simulation_player_update_apply_swap(simulation_player_update const *player_update)
{
	player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, player_update->player_index);
	player_datum const *swap_player = (player_datum const *)datum_try_and_get_absolute(player_data, player_update->swap_player_index);
	bool success = false;

	match_assert(THIS_FILE, 1036, player_update);
	match_assert(THIS_FILE, 1037, player_update->update_type==_simulation_player_update_type_swap);

	if (player != NULL || swap_player != NULL)
	{
		if ((player == NULL || TEST_BIT(player->flags, _player_left_game_bit)) &&
			(swap_player == NULL || TEST_BIT(swap_player->flags, _player_left_game_bit)))
		{
			s_player_identifier player_identifier;
			s_player_identifier swap_player_identifier;

			if (player != NULL)
			{
				player_identifier = player->player_identifier;
			}
			else
			{
				csmemset(&player_identifier, 0, sizeof(player_identifier));
			}

			if (swap_player != NULL)
			{
				swap_player_identifier = swap_player->player_identifier;
			}
			else
			{
				csmemset(&swap_player_identifier, 0, sizeof(swap_player_identifier));
			}

			if (memcmp(&player_identifier, &player_update->player_identifier, sizeof(player_identifier)) == 0 &&
				memcmp(&swap_player_identifier, &player_update->swap_player_identifier, sizeof(swap_player_identifier)) == 0)
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:players: apply-swap: swapped players [#%d] and [#%d]", player_update->player_index, player_update->swap_player_index));

				player_swap(player_update->player_index, player_update->swap_player_index);
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-swap: identifier mismatch swapping players [#%d] and [#%d]", player_update->player_index, player_update->swap_player_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-swap: player still in game swapping players [#%d] and [#%d]", player_update->player_index, player_update->swap_player_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-swap: neither player exists swapping players [#%d] and [#%d]", player_update->player_index, player_update->swap_player_index));
	}

	return success;
}

static bool simulation_player_update_apply_remove(simulation_player_update const *player_update)
{
	player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, player_update->player_index);
	bool success = false;

	match_assert(THIS_FILE, 1103, player_update);
	match_assert(THIS_FILE, 1104, player_update->update_type==_simulation_player_update_type_remove);

	if (player != NULL)
	{
		if (memcmp(&player->player_identifier, &player_update->player_identifier, sizeof(s_player_identifier)) == 0)
		{
			if (TEST_BIT(player->flags, _player_left_game_bit))
			{
				long player_datum_index = datum_absolute_index_to_index(player_data, player_update->player_index);
				player_delete(player_datum_index);

				NETWORK_EVENT(_network_event_level_message, ("simulation:players: apply-remove: player [#%d] removed", player_update->player_index));

				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-remove: removing player [#%d] who is still in game", player_update->player_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-remove: identifier mismatch removing player [#%d]", player_update->player_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-remove: simulation asked us to remove unknown player [#%d]", player_update->player_index));
	}

	return success;
}

static bool simulation_player_update_apply_added(simulation_player_update const *player_update)
{
	player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, player_update->player_index);
	bool success = false;
	bool player_update_valid = false;
	long player_update_machine_index = NONE;

	match_assert(THIS_FILE, 1147, player_update);
	match_assert(THIS_FILE, 1148, player_update->update_type==_simulation_player_update_type_added);

	if (player_update->player_left_game)
	{
		player_update_valid = true;
	}
	else if (player_update->user_index >= 0 && player_update->user_index < k_number_of_users &&
		player_update->controller_index >= 0 && player_update->controller_index < k_number_of_controllers)
	{
		player_update_valid = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-added: invalid player [#%d] (in-game, user/controller [#%d]/[#%d])", player_update->player_index, player_update->user_index, player_update->controller_index));
	}

	if (player_update_valid && !player_update->player_left_game)
	{
		unsigned long machine_valid_mask;
		s_machine_identifier machine_identifiers[k_maximum_machines];

		players_get_machines(&machine_valid_mask, machine_identifiers);

		for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
		{
			if (TEST_BIT(machine_valid_mask, machine_index) &&
				memcmp(&player_update->machine_identifier, &machine_identifiers[machine_index], sizeof(s_machine_identifier)) == 0)
			{
				player_update_machine_index = machine_index;
				break;
			}
		}

		if (player_update_machine_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-added: player [#%d] has unknown machine identifier (valid_machines [0x%04X])", player_update->player_index, machine_valid_mask));

			player_update_valid = false;
		}
	}

	if (player_update_valid)
	{
		c_data_iterator<player_datum> player_iterator;
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum const *test_player = player_iterator.get_datum();

			if (player_iterator.get_absolute_index() != player_update->player_index &&
				memcmp(&test_player->player_identifier, &player_update->player_identifier, sizeof(s_player_identifier)) == 0)
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-added: player identifier collision [#%d] with [#%d] (machine/user/controller [#%d]/[#%d]/[#%d] [#%d]/[#%d]/[#%d])",
					player_update->player_index, player_iterator.get_absolute_index(),
					player_update_machine_index, player_update->user_index, player_update->controller_index,
					test_player->machine_index, test_player->user_index, test_player->controller_index));

				player_update_valid = false;
				break;
			}
		}
	}

	if (player_update_valid && !player_update->player_left_game)
	{
		match_assert(THIS_FILE, 1228, player_update_machine_index!=NONE);

		c_data_iterator<player_datum> player_iterator;
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum const *test_player = player_iterator.get_datum();

			if (test_player->machine_index == player_update_machine_index && player_iterator.get_absolute_index() != player_update->player_index)
			{
				match_assert(THIS_FILE, 1240, !TEST_BIT(test_player->flags, _player_left_game_bit));
				match_assert(THIS_FILE, 1241, memcmp(&test_player->machine_identifier, &player_update->machine_identifier, sizeof(test_player->machine_identifier))==0);

				if (test_player->user_index == player_update->user_index || test_player->controller_index == player_update->controller_index)
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-added: player control collision [#%d] with [#%d] (machine/user/controller [#%d]/[#%d]/[#%d] [#%d]/[#%d]/[#%d])",
						player_update->player_index, player_iterator.get_absolute_index(),
						player_update_machine_index, player_update->user_index, player_update->controller_index,
						test_player->machine_index, test_player->user_index, test_player->controller_index));

					player_update_valid = false;
					break;
				}
			}
		}
	}

	if (player_update_valid)
	{
		game_options const *game_options = game_options_get();
		game_player_options player_options;
		long player_index;

		csmemset(&player_options, 0, sizeof(player_options));
		player_options.valid = true;
		player_options.player_left_game = player_update->player_left_game;

		if (!player_options.player_left_game)
		{
			player_options.machine_identifier = player_update->machine_identifier;
			player_options.user_index = (short)player_update->user_index;
			player_options.controller_index = player_update->controller_index;
		}
		else
		{
			player_options.user_index = NONE;
			player_options.controller_index = k_no_controller;
		}

		csmemcpy(&player_options.player_identifier, &player_update->player_identifier, sizeof(player_options.player_identifier));
		csmemcpy(&player_options.configuration, &player_update->player_data, sizeof(player_options.configuration));

		if (player_options.configuration.team_index == _game_team_none)
		{
		}
		else if (game_options->game_variant.game_engine_flags.test(_game_engine_teams_enabled_bit))
		{
			player_options.configuration.team_index = PIN(player_options.configuration.team_index, _multiplayer_team_red, _multiplayer_team_grey);
		}
		else
		{
			player_options.configuration.team_index = (char)player_update->player_index;
		}

		NETWORK_EVENT(_network_event_level_message, ("simulation:players: apply-added: player [#%d] added, remapped team_index %d -> %d", player_update->player_index, player_update->player_data.team_index, player_options.configuration.team_index));

		if (player == NULL)
		{
			player_index = player_new(player_update->player_index, &player_options);
			if (player_index != NONE)
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:players: apply-added: player [#%d] created", player_update->player_index));

				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-added: player_new failed to create player [#%d]", player_update->player_index));
			}
		}
		else
		{
			if (memcmp(&player->player_identifier, &player_options.player_identifier, sizeof(s_player_identifier)) == 0)
			{
				if (TEST_BIT(player->flags, _player_left_game_bit))
				{
					long player_datum_index = datum_absolute_index_to_index(player_data, player_update->player_index);
					player_rejoined_game(player_datum_index, &player_options);

					NETWORK_EVENT(_network_event_level_message, ("simulation:players: apply-added: player [#%d] rejoined game", player_update->player_index));

					success = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-added: tried to rejoin player [#%d] but they never left", player_update->player_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-added: tried to add player [#%d] over a different identifier", player_update->player_index));
			}
		}
	}

	return success;
}

static bool simulation_player_update_apply_configuration(simulation_player_update const *player_update)
{
	player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, player_update->player_index);
	bool success = false;

	match_assert(THIS_FILE, 1352, player_update);
	match_assert(THIS_FILE, 1353, player_update->update_type==_simulation_player_update_type_configuration);

	if (player != NULL)
	{
		if (memcmp(&player->player_identifier, &player_update->player_identifier, sizeof(s_player_identifier)) == 0)
		{
			long player_index = datum_absolute_index_to_index(player_data, player_update->player_index);
			player_set_configuration(player_index, &player_update->player_data);

			NETWORK_EVENT(_network_event_level_message, ("simulation:players: apply-configuration: player [#%d] configuration updated", player_update->player_index));

			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-configuration: identifier mismatch updating player [#%d]", player_update->player_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:players: apply-configuration: simulation asked us to update unknown player [#%d]", player_update->player_index));
	}

	return success;
}
