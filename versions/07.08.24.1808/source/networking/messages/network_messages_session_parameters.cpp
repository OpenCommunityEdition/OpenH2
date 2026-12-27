/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_session_parameters.h"
#include "networking/network_game_definitions.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\messages\\network_messages_session_parameters.cpp"

enum
{
	k_network_session_mode_bits = 5,
	k_language_bits = 4,
	k_network_session_privacy_mode_bits = 2,
	k_network_game_start_mode_bits = 2,
	k_network_session_peer_index_bits = 5,
	k_network_session_player_index_bits = 4,
	k_network_game_simulation_protocol_bits = 2,
	k_network_session_peer_user_index_bits = 2,
	k_network_session_controller_index_bits = 2,
	k_campaign_difficulty_bits = 3,
	k_network_session_countdown_timer_bits = 12,
	k_network_game_countdown_delayed_reason_bits = 2,
	k_network_session_voice_repeater_peer_index_bits = 5,
	k_network_session_text_chat_repeater_peer_index_bits = 5,
	k_network_games_described_bits = 2,
	k_network_vote_ballot_type_bits = 3,
	k_network_vote_decision_bits = 2,
	k_network_vote_count_bits = 4,
	k_transport_platform_bits = 1,
	k_network_session_class_bits = 2
};

/* ---------- macros */

/* ---------- types */

class c_network_message_parameters_update
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_parameters_request
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_countdown_timer
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_mode_acknowledge
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_vote_update
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- prototypes */

static void remote_join_data_encode(c_bitstream *packet, s_network_session_remote_session_join_data const *remote_join_data);
static bool remote_join_data_decode(c_bitstream *packet, s_network_session_remote_session_join_data *remote_join_data);

/* ---------- public code */

void c_network_message_parameters_update::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_parameters_update const *message = (s_network_message_parameters_update const *)message_storage;

	match_assert(THIS_FILE, 66, message_storage_size==sizeof(struct s_network_message_parameters_update));

	packet->push_structure("parameters-update", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("update-number", message->update_number, SIZEOF_BITS(dword));

	if (message->incremental_update_number == NONE)
	{
		packet->write_bool("complete-update", true);
	}
	else
	{
		packet->write_bool("complete-update", false);
		packet->write_integer("incremental-update-number", message->incremental_update_number, SIZEOF_BITS(dword));
	}

	packet->write_bool("server-hosted", message->server_hosted);

	packet->write_bool("session-mode-valid", message->session_mode_valid);
	if (message->session_mode_valid)
	{
		packet->write_bool("session-mode-request-ack", message->session_mode_request_acknowledgement);
		packet->write_integer("session-mode-sequence", message->session_mode_sequence_number, SIZEOF_BITS(dword));
		packet->write_integer("session-mode", message->session_mode, k_network_session_mode_bits);
	}

	packet->write_bool("language-valid", message->language_valid);
	if (message->language_valid)
	{
		packet->write_integer("language", message->language, k_language_bits);
	}

	packet->write_bool("privacy-mode-valid", message->privacy_mode_valid);
	if (message->privacy_mode_valid)
	{
		packet->write_integer("privacy-mode", message->privacy_mode, k_network_session_privacy_mode_bits);
	}

	packet->write_bool("gateway-session-valid", message->gateway_session_valid);
	if (message->gateway_session_valid)
	{
		packet->write_bool("gateway-session-exists", message->gateway_session_exists);
		if (message->gateway_session_exists)
		{
			packet->write_raw_data("gateway-session-id", &message->gateway_session_id, SIZEOF_BITS(message->gateway_session_id));
		}
	}

	packet->write_bool("maximum-counts-valid", message->maximum_counts_valid);
	if (message->maximum_counts_valid)
	{
		packet->write_integer("maximum-peer-count", message->maximum_peer_count - 1, k_network_session_peer_index_bits);
		packet->write_integer("maximum-player-count", message->maximum_player_count - 1, k_network_session_player_index_bits);
	}

	packet->write_bool("start-mode-valid", message->start_mode_valid);
	if (message->start_mode_valid)
	{
		packet->write_integer("start-mode", message->start_mode, k_network_game_start_mode_bits);
	}

	packet->write_bool("end-game-valid", message->end_game_valid);
	if (message->end_game_valid)
	{
		packet->write_bool("end-game", message->end_game);
	}

	packet->write_bool("map-valid", message->map_valid);
	if (message->map_valid)
	{
		packet->write_integer("campaign-id", message->campaign_id, SIZEOF_BITS(dword));
		packet->write_string_wchar("scenario-path", message->scenario_path, k_network_message_scenario_path_length);
		packet->write_integer("map-count", message->map_count, k_network_games_described_bits);
		match_assert(THIS_FILE, 147, IN_RANGE(message->map_count, 0, k_network_maximum_games_described));
		for (long map_index = 0; map_index < message->map_count; map_index++)
		{
			packet->write_integer("map-id", message->map_ids[map_index], SIZEOF_BITS(dword));
			if (message->map_ids[map_index] == NONE)
			{
				packet->write_secure_map_id(&message->secure_map_ids[map_index]);
			}
		}
	}

	packet->write_bool("game-instance-valid", message->game_instance_valid);
	if (message->game_instance_valid)
	{
		packet->write_raw_data("game-instance", &message->game_instance, SIZEOF_BITS(message->game_instance));
	}

	packet->write_bool("random-seed-valid", message->random_seed_valid);
	if (message->random_seed_valid)
	{
		packet->write_integer("random-seed", message->random_seed, SIZEOF_BITS(dword));
	}

	packet->write_bool("simulation-protocol-valid", message->simulation_protocol_valid);
	if (message->simulation_protocol_valid)
	{
		packet->write_integer("simulation-protocol", message->simulation_protocol, k_network_game_simulation_protocol_bits);
	}

	packet->write_bool("variant-valid", message->variant_valid);
	if (message->variant_valid)
	{
		packet->write_integer("variant-count", message->variant_count, k_network_games_described_bits);
		match_assert(THIS_FILE, 184, IN_RANGE(message->variant_count, 0, k_network_maximum_games_described));
		for (long variant_index = 0; variant_index < message->variant_count; variant_index++)
		{
			game_variant_encode(packet, &message->variants[variant_index]);
		}
	}

	packet->write_bool("initial-participants-valid", message->initial_participants_valid);
	if (message->initial_participants_valid)
	{
		packet->write_bool("initial-participants-exist", message->initial_participants_exist);
		if (message->initial_participants_exist)
		{
			packet->write_integer("machine-valid-mask", message->initial_machines.machine_valid_mask, k_network_maximum_machines_per_session);
			for (long machine_index = 0; machine_index < k_network_maximum_machines_per_session; machine_index++)
			{
				if (TEST_BIT(message->initial_machines.machine_valid_mask, machine_index))
				{
					packet->write_raw_data("machine-identifier", &message->initial_machines.machine_identifiers[machine_index], SIZEOF_BITS(struct s_machine_identifier));
				}
			}

			match_assert(THIS_FILE, 213, !message->initial_machines.local_machine_exists);

			for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
			{
				packet->write_bool("player-valid", message->initial_players[player_index].valid);
				if (message->initial_players[player_index].valid)
				{
					packet->write_bool("player-left-game", message->initial_players[player_index].player_left_game);
					if (message->initial_players[player_index].player_left_game)
					{
						match_assert(THIS_FILE, 228, memcmp(&message->initial_players[player_index].machine_identifier, g_zero_buffer, sizeof(struct s_machine_identifier))==0);
						match_assert(THIS_FILE, 229, message->initial_players[player_index].user_index==NONE);
						match_assert(THIS_FILE, 230, message->initial_players[player_index].controller_index==k_no_controller);
					}
					else
					{
						packet->write_raw_data("player-machine-identifier", &message->initial_players[player_index].machine_identifier, SIZEOF_BITS(struct s_machine_identifier));
						packet->write_integer("player-user-index", message->initial_players[player_index].user_index, k_network_session_peer_user_index_bits);
						packet->write_integer("player-controller-index", message->initial_players[player_index].controller_index, k_network_session_controller_index_bits);
					}

					packet->write_raw_data("player-identifier", &message->initial_players[player_index].player_identifier, SIZEOF_BITS(struct s_player_identifier));
					player_configuration_encode(packet, &message->initial_players[player_index].configuration);

					long other_player_index;
					if (!message->initial_players[player_index].player_left_game)
					{
						long player_machine_index = NONE;
						for (long machine_index = 0; machine_index < k_network_maximum_machines_per_session; machine_index++)
						{
							if (TEST_BIT(message->initial_machines.machine_valid_mask, machine_index) &&
								memcmp(&message->initial_machines.machine_identifiers[machine_index], &message->initial_players[player_index].machine_identifier, sizeof(struct s_machine_identifier)) == 0)
							{
								match_assert(THIS_FILE, 258, player_machine_index==NONE);
								player_machine_index = machine_index;
							}
						}

						match_assert(THIS_FILE, 263, player_machine_index!=NONE);
					}

					for (other_player_index = 0; other_player_index < player_index; other_player_index++)
					{
						if (message->initial_players[other_player_index].valid)
						{
							match_assert(THIS_FILE, 272, memcmp(&message->initial_players[player_index].player_identifier, &message->initial_players[other_player_index].player_identifier, sizeof(struct s_player_identifier))!=0);

							if (!message->initial_players[player_index].player_left_game &&
								memcmp(&message->initial_players[player_index].machine_identifier, &message->initial_players[other_player_index].machine_identifier, sizeof(struct s_machine_identifier)) == 0)
							{
								match_assert(THIS_FILE, 278, !message->initial_players[other_player_index].player_left_game);
								match_assert(THIS_FILE, 279, message->initial_players[player_index].user_index!=message->initial_players[other_player_index].user_index);
								match_assert(THIS_FILE, 280, message->initial_players[player_index].controller_index!=message->initial_players[other_player_index].controller_index);
							}
						}
					}
				}
			}
		}
	}

	packet->write_bool("ui-state-valid", message->ui_state_valid);
	if (message->ui_state_valid)
	{
		packet->write_bool("game-setup-changing", message->ui_state.game_setup_changing);
	}

	packet->write_bool("campaign-difficulty-valid", message->campaign_difficulty_valid);
	if (message->campaign_difficulty_valid)
	{
		packet->write_integer("campaign-difficulty", message->campaign_difficulty + 1, k_campaign_difficulty_bits);
	}

	packet->write_bool("countdown-valid", message->countdown_valid);
	if (message->countdown_valid)
	{
		packet->write_bool("countdown-running", message->countdown_running);
		packet->write_integer("countdown-timer", message->countdown_timer, k_network_session_countdown_timer_bits);
		packet->write_integer("countdown-delayed-reason", message->countdown_delayed_reason, k_network_game_countdown_delayed_reason_bits);

		if (message->countdown_delayed_reason == _network_game_countdown_delayed_reason_player ||
			message->countdown_delayed_reason == _network_game_countdown_delayed_reason_precache)
		{
			packet->write_integer("countdown-delayed-timer", message->countdown_delayed_timer, k_network_session_countdown_timer_bits);
		}
		else
		{
			match_assert(THIS_FILE, 322, message->countdown_delayed_timer==NONE);
		}

		if (message->countdown_delayed_reason == _network_game_countdown_delayed_reason_player)
		{
			packet->write_raw_data("countdown-delayed-culprit", &message->countdown_delayed_culprit, SIZEOF_BITS(message->countdown_delayed_culprit));
		}
		else
		{
			match_assert(THIS_FILE, 331, memcmp(&message->countdown_delayed_culprit, g_zero_buffer, sizeof(message->countdown_delayed_culprit))==0);
		}
	}

	packet->write_bool("remote-join-data-valid", message->remote_join_data_valid);
	if (message->remote_join_data_valid)
	{
		packet->write_bool("remote-join-data-exists", message->remote_join_data_exists);
		if (message->remote_join_data_exists)
		{
			remote_join_data_encode(packet, &message->remote_join_data);
		}
	}

	packet->write_bool("voice-repeater-peer-index-valid", message->voice_repeater_peer_index_valid);
	if (message->voice_repeater_peer_index_valid)
	{
		packet->write_integer("voice-repeater-peer-index", message->voice_repeater_peer_index + 1, k_network_session_voice_repeater_peer_index_bits);
	}

	packet->write_bool("text-chat-repeater-peer-index-valid", message->text_chat_repeater_peer_index_valid);
	if (message->text_chat_repeater_peer_index_valid)
	{
		packet->write_integer("text-chat-repeater-peer-index", message->text_chat_repeater_peer_index + 1, k_network_session_text_chat_repeater_peer_index_bits);
	}

	packet->pop_structure("parameters-update", NONE);
}

bool c_network_message_parameters_update::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_parameters_update *message = (s_network_message_parameters_update *)message_storage;
	bool message_success = true;

	match_assert(THIS_FILE, 372, message_storage_size==sizeof(struct s_network_message_parameters_update));

	packet->push_structure("parameters-update", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->update_number = packet->read_integer("update-number", SIZEOF_BITS(dword));

	if (packet->read_bool("complete-update"))
	{
		message->incremental_update_number = NONE;
	}
	else
	{
		message->incremental_update_number = packet->read_integer("incremental-update-number", SIZEOF_BITS(dword));
	}

	message->server_hosted = packet->read_bool("server-hosted");

	message->session_mode_valid = packet->read_bool("session-mode-valid");
	if (message->session_mode_valid)
	{
		message->session_mode_request_acknowledgement = packet->read_bool("session-mode-request-ack");
		message->session_mode_sequence_number = packet->read_integer("session-mode-sequence", SIZEOF_BITS(dword));
		message->session_mode = (e_network_session_mode)packet->read_integer("session-mode", k_network_session_mode_bits);
	}

	message->language_valid = packet->read_bool("language-valid");
	if (message->language_valid)
	{
		message->language = (e_language)packet->read_integer("language", k_language_bits);
	}

	message->privacy_mode_valid = packet->read_bool("privacy-mode-valid");
	if (message->privacy_mode_valid)
	{
		message->privacy_mode = packet->read_integer("privacy-mode", k_network_session_privacy_mode_bits);
	}

	message->gateway_session_valid = packet->read_bool("gateway-session-valid");
	if (message->gateway_session_valid)
	{
		message->gateway_session_exists = packet->read_bool("gateway-session-exists");
		if (message->gateway_session_exists)
		{
			packet->read_raw_data("gateway-session-id", &message->gateway_session_id, SIZEOF_BITS(message->gateway_session_id));
		}
	}

	message->maximum_counts_valid = packet->read_bool("maximum-counts-valid");
	if (message->maximum_counts_valid)
	{
		message->maximum_peer_count = packet->read_integer("maximum-peer-count", k_network_session_peer_index_bits) + 1;
		message->maximum_player_count = packet->read_integer("maximum-player-count", k_network_session_player_index_bits) + 1;
	}

	message->start_mode_valid = packet->read_bool("start-mode-valid");
	if (message->start_mode_valid)
	{
		message->start_mode = (e_network_game_start_mode)packet->read_integer("start-mode", k_network_game_start_mode_bits);
	}

	message->end_game_valid = packet->read_bool("end-game-valid");
	if (message->end_game_valid)
	{
		message->end_game = packet->read_bool("end-game");
	}

	message->map_valid = packet->read_bool("map-valid");
	if (message->map_valid)
	{
		message->campaign_id = (e_campaign_id)packet->read_integer("campaign-id", SIZEOF_BITS(dword));
		packet->read_string_wchar("scenario-path", message->scenario_path, k_network_message_scenario_path_length);
		message->map_count = (char)packet->read_integer("map-count", k_network_games_described_bits);
		message_success = message_success && IN_RANGE(message->map_count, 0, k_network_maximum_games_described);
		message->map_count = PIN(message->map_count, 0, k_network_maximum_games_described);
		for (long map_index = 0; map_index < message->map_count; map_index++)
		{
			message->map_ids[map_index] = (e_map_id)packet->read_integer("map-id", SIZEOF_BITS(dword));
			if (message->map_ids[map_index] == NONE)
			{
				packet->read_secure_map_id(&message->secure_map_ids[map_index]);
			}
		}
	}

	message->game_instance_valid = packet->read_bool("game-instance-valid");
	if (message->game_instance_valid)
	{
		packet->read_raw_data("game-instance", &message->game_instance, SIZEOF_BITS(message->game_instance));
	}

	message->random_seed_valid = packet->read_bool("random-seed-valid");
	if (message->random_seed_valid)
	{
		message->random_seed = packet->read_integer("random-seed", SIZEOF_BITS(dword));
	}

	message->simulation_protocol_valid = packet->read_bool("simulation-protocol-valid");
	if (message->simulation_protocol_valid)
	{
		message->simulation_protocol = packet->read_integer("simulation-protocol", k_network_game_simulation_protocol_bits);
	}

	message->variant_valid = packet->read_bool("variant-valid");
	if (message->variant_valid)
	{
		message->variant_count = (char)packet->read_integer("variant-count", k_network_games_described_bits);
		message_success = message_success && IN_RANGE(message->variant_count, 0, k_network_maximum_games_described);
		message->variant_count = PIN(message->variant_count, 0, k_network_maximum_games_described);
		for (long variant_index = 0; variant_index < message->variant_count; variant_index++)
		{
			message_success = message_success && game_variant_decode(packet, &message->variants[variant_index]);
		}
	}

	message->initial_participants_valid = packet->read_bool("initial-participants-valid");
	if (message->initial_participants_valid)
	{
		message->initial_participants_exist = packet->read_bool("initial-participants-exist");
		if (message->initial_participants_exist)
		{
			message->initial_machines.machine_valid_mask = packet->read_integer("machine-valid-mask", k_network_maximum_machines_per_session);
			for (long machine_index = 0; machine_index < k_network_maximum_machines_per_session; machine_index++)
			{
				if (TEST_BIT(message->initial_machines.machine_valid_mask, machine_index))
				{
					packet->read_raw_data("machine-identifier", &message->initial_machines.machine_identifiers[machine_index], SIZEOF_BITS(struct s_machine_identifier));
					for (long other_machine_index = 0; other_machine_index < machine_index; other_machine_index++)
					{
						if (TEST_BIT(message->initial_machines.machine_valid_mask, other_machine_index) &&
							memcmp(&message->initial_machines.machine_identifiers[machine_index], &message->initial_machines.machine_identifiers[other_machine_index], sizeof(struct s_machine_identifier)) == 0)
						{
							message_success = false;
						}
					}
				}
			}

			for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
			{
				message->initial_players[player_index].valid = packet->read_bool("player-valid");
				if (message->initial_players[player_index].valid)
				{
					message->initial_players[player_index].player_left_game = packet->read_bool("player-left-game");
					if (message->initial_players[player_index].player_left_game)
					{
						message->initial_players[player_index].user_index = NONE;
						message->initial_players[player_index].controller_index = k_no_controller;
					}
					else
					{
						packet->read_raw_data("player-machine-identifier", &message->initial_players[player_index].machine_identifier, SIZEOF_BITS(struct s_machine_identifier));
						message->initial_players[player_index].user_index = (short)packet->read_integer("player-user-index", k_network_session_peer_user_index_bits);
						message->initial_players[player_index].controller_index = (e_controller_index)packet->read_integer("player-controller-index", k_network_session_controller_index_bits);
					}

					packet->read_raw_data("player-identifier", &message->initial_players[player_index].player_identifier, SIZEOF_BITS(struct s_player_identifier));
					bool success = player_configuration_decode(packet, &message->initial_players[player_index].configuration);
					message_success = message_success && success;

					if (message_success)
					{
						long other_player_index;
						if (!message->initial_players[player_index].player_left_game)
						{
							long player_machine_index = NONE;
							for (long machine_index = 0; machine_index < k_network_maximum_machines_per_session; machine_index++)
							{
								if (TEST_BIT(message->initial_machines.machine_valid_mask, machine_index) &&
									memcmp(&message->initial_machines.machine_identifiers[machine_index], &message->initial_players[player_index].machine_identifier, sizeof(struct s_machine_identifier)) == 0)
								{
									match_assert(THIS_FILE, 580, player_machine_index==NONE);
									player_machine_index = machine_index;
								}
							}

							message_success = message_success && player_machine_index != NONE;
						}

						for (other_player_index = 0; other_player_index < player_index; other_player_index++)
						{
							if (message->initial_players[other_player_index].valid)
							{
								message_success = message_success && memcmp(&message->initial_players[player_index].player_identifier, &message->initial_players[other_player_index].player_identifier, sizeof(struct s_player_identifier)) != 0;

								if (!message->initial_players[player_index].player_left_game &&
									memcmp(&message->initial_players[player_index].machine_identifier, &message->initial_players[other_player_index].machine_identifier, sizeof(struct s_machine_identifier)) == 0)
								{
									match_assert(THIS_FILE, 600, !message->initial_players[other_player_index].player_left_game);
									message_success = message_success && message->initial_players[player_index].user_index != message->initial_players[other_player_index].user_index;
									message_success = message_success && message->initial_players[player_index].controller_index != message->initial_players[other_player_index].controller_index;
								}
							}
						}
					}
				}
			}
		}
	}

	message->ui_state_valid = packet->read_bool("ui-state-valid");
	if (message->ui_state_valid)
	{
		message->ui_state.game_setup_changing = packet->read_bool("game-setup-changing");
	}

	message->campaign_difficulty_valid = packet->read_bool("campaign-difficulty-valid");
	if (message->campaign_difficulty_valid)
	{
		message->campaign_difficulty = (short)(packet->read_integer("campaign-difficulty", k_campaign_difficulty_bits) - 1);
		message_success = message_success && (message->campaign_difficulty == NONE || (message->campaign_difficulty >= 0 && message->campaign_difficulty < k_campaign_difficulty_levels_count));
	}

	message->countdown_valid = packet->read_bool("countdown-valid");
	if (message->countdown_valid)
	{
		message->countdown_running = packet->read_bool("countdown-running");
		message->countdown_timer = packet->read_integer("countdown-timer", k_network_session_countdown_timer_bits);
		message->countdown_delayed_reason = (e_network_game_countdown_delayed_reason)packet->read_integer("countdown-delayed-reason", k_network_game_countdown_delayed_reason_bits);

		if (message->countdown_delayed_reason == _network_game_countdown_delayed_reason_player ||
			message->countdown_delayed_reason == _network_game_countdown_delayed_reason_precache)
		{
			message->countdown_delayed_timer = packet->read_integer("countdown-delayed-timer", k_network_session_countdown_timer_bits);
		}
		else
		{
			message->countdown_delayed_timer = NONE;
		}

		if (message->countdown_delayed_reason == _network_game_countdown_delayed_reason_player)
		{
			packet->read_raw_data("countdown-delayed-culprit", &message->countdown_delayed_culprit, SIZEOF_BITS(message->countdown_delayed_culprit));
		}
	}

	message->remote_join_data_valid = packet->read_bool("remote-join-data-valid");
	if (message->remote_join_data_valid)
	{
		message->remote_join_data_exists = packet->read_bool("remote-join-data-exists");
		if (message->remote_join_data_exists)
		{
			bool success = remote_join_data_decode(packet, &message->remote_join_data);
			message_success = message_success && success;
		}
	}

	message->voice_repeater_peer_index_valid = packet->read_bool("voice-repeater-peer-index-valid");
	if (message->voice_repeater_peer_index_valid)
	{
		message->voice_repeater_peer_index = packet->read_integer("voice-repeater-peer-index", k_network_session_voice_repeater_peer_index_bits) - 1;
	}

	message->text_chat_repeater_peer_index_valid = packet->read_bool("text-chat-repeater-peer-index-valid");
	if (message->text_chat_repeater_peer_index_valid)
	{
		message->text_chat_repeater_peer_index = packet->read_integer("text-chat-repeater-peer-index", k_network_session_text_chat_repeater_peer_index_bits) - 1;
	}

	packet->pop_structure("parameters-update", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && (message->incremental_update_number == NONE || message->incremental_update_number < message->update_number);

	if (message->session_mode_valid)
	{
		message_success = message_success && (message->session_mode > _network_session_mode_none && message->session_mode < k_network_session_mode_count);
		message_success = message_success && message->session_mode_sequence_number >= 0;
	}

	if (message->language_valid)
	{
		message_success = message_success && (message->language >= 0 && message->language < k_language_count);
	}

	if (message->privacy_mode_valid)
	{
		message_success = message_success && (message->privacy_mode >= 0 && message->privacy_mode < k_network_game_privacy_count);
	}

	if (message->maximum_counts_valid)
	{
		message_success = message_success && (message->maximum_peer_count > 0 && message->maximum_peer_count <= k_network_maximum_machines_per_session);
		message_success = message_success && (message->maximum_player_count > 0 && message->maximum_player_count <= k_network_maximum_players_per_session);
	}

	if (message->start_mode_valid)
	{
		message_success = message_success && (message->start_mode >= 0 && message->start_mode < k_network_game_start_mode_count);
	}

	if (message->simulation_protocol_valid)
	{
		message_success = message_success && (message->simulation_protocol >= 0 && message->simulation_protocol < k_network_game_simulation_protocol_count);
	}

	if (message->countdown_valid)
	{
		message_success = message_success && message->countdown_timer >= 0;
		message_success = message_success && (message->countdown_delayed_reason >= 0 && message->countdown_delayed_reason < k_network_game_countdown_delayed_reason_count);

		if (message->countdown_delayed_reason == _network_game_countdown_delayed_reason_player ||
			message->countdown_delayed_reason == _network_game_countdown_delayed_reason_precache)
		{
			message_success = message_success && message->countdown_delayed_timer >= 0;
		}
		else
		{
			message_success = message_success && message->countdown_delayed_timer == NONE;
		}
	}

	if (message->voice_repeater_peer_index_valid)
	{
		message_success = message_success && (IN_RANGE(message->voice_repeater_peer_index, 0, k_network_maximum_machines_per_session - 1) || message->voice_repeater_peer_index == NONE);
	}

	if (message->text_chat_repeater_peer_index_valid)
	{
		message_success = message_success && (IN_RANGE(message->text_chat_repeater_peer_index, 0, k_network_maximum_machines_per_session - 1) || message->text_chat_repeater_peer_index == NONE);
	}

	return message_success;
}

void c_network_message_parameters_request::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_parameters_request const *message = (s_network_message_parameters_request const *)message_storage;

	match_assert(THIS_FILE, 744, message_storage_size==sizeof(struct s_network_message_parameters_request));

	packet->push_structure("parameters-request", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));

	packet->write_bool("session-mode-valid", message->session_mode_valid);
	if (message->session_mode_valid)
	{
		packet->write_integer("session-mode", message->session_mode, k_network_session_mode_bits);
	}

	packet->write_bool("language-valid", message->language_valid);
	if (message->language_valid)
	{
		packet->write_integer("language", message->language, k_language_bits);
	}

	packet->write_bool("privacy-mode-valid", message->privacy_mode_valid);
	if (message->privacy_mode_valid)
	{
		packet->write_integer("privacy-mode", message->privacy_mode, k_network_session_privacy_mode_bits);
	}

	packet->write_bool("start-mode-valid", message->start_mode_valid);
	if (message->start_mode_valid)
	{
		packet->write_integer("start-mode", message->start_mode, k_network_game_start_mode_bits);
	}

	packet->write_bool("end-game-valid", message->end_game_valid);
	if (message->end_game_valid)
	{
		packet->write_bool("end-game", message->end_game);
	}

	packet->write_bool("map-valid", message->map_valid);
	if (message->map_valid)
	{
		packet->write_integer("campaign-id", message->campaign_id, SIZEOF_BITS(dword));
		packet->write_string_wchar("scenario-path", message->scenario_path, k_network_message_scenario_path_length);
		packet->write_integer("map-count", message->map_count, k_network_games_described_bits);
		match_assert(THIS_FILE, 791, IN_RANGE(message->map_count, 0, k_network_maximum_games_described));
		for (long map_index = 0; map_index < message->map_count; map_index++)
		{
			packet->write_integer("map-id", message->map_ids[map_index], SIZEOF_BITS(dword));
			if (message->map_ids[map_index] == NONE && message->campaign_id == NONE)
			{
				packet->write_secure_map_id(&message->secure_map_ids[map_index]);
			}
		}
	}

	packet->write_bool("simulation-protocol-valid", message->simulation_protocol_valid);
	if (message->simulation_protocol_valid)
	{
		packet->write_integer("simulation-protocol", message->simulation_protocol, k_network_game_simulation_protocol_bits);
	}

	packet->write_bool("variant-valid", message->variant_valid);
	if (message->variant_valid)
	{
		packet->write_integer("variant-count", message->variant_count, k_network_games_described_bits);
		match_assert(THIS_FILE, 814, IN_RANGE(message->variant_count, 0, k_network_maximum_games_described));
		for (long variant_index = 0; variant_index < message->variant_count; variant_index++)
		{
			game_variant_encode(packet, &message->variants[variant_index]);
		}
	}

	packet->write_bool("ui-state-valid", message->ui_state_valid);
	if (message->ui_state_valid)
	{
		packet->write_bool("game-setup-changing", message->ui_state.game_setup_changing);
	}

	packet->write_bool("campaign-difficulty-valid", message->campaign_difficulty_valid);
	if (message->campaign_difficulty_valid)
	{
		packet->write_integer("campaign-difficulty", message->campaign_difficulty + 1, k_campaign_difficulty_bits);
	}

	packet->write_bool("remote-join-data-valid", message->remote_join_data_valid);
	if (message->remote_join_data_valid)
	{
		packet->write_bool("remote-join-data-exists", message->remote_join_data_exists);
		if (message->remote_join_data_exists)
		{
			remote_join_data_encode(packet, &message->remote_join_data);
		}
	}

	packet->pop_structure("parameters-request", NONE);
}

bool c_network_message_parameters_request::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_parameters_request *message = (s_network_message_parameters_request *)message_storage;
	bool message_success = true;

	match_assert(THIS_FILE, 861, message_storage_size==sizeof(struct s_network_message_parameters_request));

	packet->push_structure("parameters-request", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));

	message->session_mode_valid = packet->read_bool("session-mode-valid");
	if (message->session_mode_valid)
	{
		message->session_mode = (e_network_session_mode)packet->read_integer("session-mode", k_network_session_mode_bits);
	}

	message->language_valid = packet->read_bool("language-valid");
	if (message->language_valid)
	{
		message->language = (e_language)packet->read_integer("language", k_language_bits);
	}

	message->privacy_mode_valid = packet->read_bool("privacy-mode-valid");
	if (message->privacy_mode_valid)
	{
		message->privacy_mode = packet->read_integer("privacy-mode", k_network_session_privacy_mode_bits);
	}

	message->start_mode_valid = packet->read_bool("start-mode-valid");
	if (message->start_mode_valid)
	{
		message->start_mode = (e_network_game_start_mode)packet->read_integer("start-mode", k_network_game_start_mode_bits);
	}

	message->end_game_valid = packet->read_bool("end-game-valid");
	if (message->end_game_valid)
	{
		message->end_game = packet->read_bool("end-game");
	}

	message->map_valid = packet->read_bool("map-valid");
	if (message->map_valid)
	{
		message->campaign_id = (e_campaign_id)packet->read_integer("campaign-id", SIZEOF_BITS(dword));
		packet->read_string_wchar("scenario-path", message->scenario_path, k_network_message_scenario_path_length);
		message->map_count = (char)packet->read_integer("map-count", k_network_games_described_bits);
		message_success = message_success && IN_RANGE(message->map_count, 0, k_network_maximum_games_described);
		message->map_count = PIN(message->map_count, 0, k_network_maximum_games_described);
		for (long map_index = 0; map_index < message->map_count; map_index++)
		{
			message->map_ids[map_index] = (e_map_id)packet->read_integer("map-id", SIZEOF_BITS(dword));
			if (message->map_ids[map_index] == NONE && message->campaign_id == NONE)
			{
				packet->read_secure_map_id(&message->secure_map_ids[map_index]);
			}
		}
	}

	message->simulation_protocol_valid = packet->read_bool("simulation-protocol-valid");
	if (message->simulation_protocol_valid)
	{
		message->simulation_protocol = packet->read_integer("simulation-protocol", k_network_game_simulation_protocol_bits);
	}

	message->variant_valid = packet->read_bool("variant-valid");
	if (message->variant_valid)
	{
		message->variant_count = (char)packet->read_integer("variant-count", k_network_games_described_bits);
		message_success = message_success && IN_RANGE(message->variant_count, 0, k_network_maximum_games_described);
		message->variant_count = PIN(message->variant_count, 0, k_network_maximum_games_described);
		for (long variant_index = 0; variant_index < message->variant_count; variant_index++)
		{
			message_success = message_success && game_variant_decode(packet, &message->variants[variant_index]);
		}
	}

	message->ui_state_valid = packet->read_bool("ui-state-valid");
	if (message->ui_state_valid)
	{
		message->ui_state.game_setup_changing = packet->read_bool("game-setup-changing");
	}

	message->campaign_difficulty_valid = packet->read_bool("campaign-difficulty-valid");
	if (message->campaign_difficulty_valid)
	{
		message->campaign_difficulty = (short)(packet->read_integer("campaign-difficulty", k_campaign_difficulty_bits) - 1);
		message_success = message_success && (message->campaign_difficulty == NONE || (message->campaign_difficulty >= 0 && message->campaign_difficulty < k_campaign_difficulty_levels_count));
	}

	message->remote_join_data_valid = packet->read_bool("remote-join-data-valid");
	if (message->remote_join_data_valid)
	{
		message->remote_join_data_exists = packet->read_bool("remote-join-data-exists");
		if (message->remote_join_data_exists)
		{
			bool success = remote_join_data_decode(packet, &message->remote_join_data);
			message_success = message_success && success;
		}
	}

	packet->pop_structure("parameters-request", NONE);

	message_success = message_success && !packet->error_occurred();

	if (message->session_mode_valid)
	{
		message_success = message_success && (message->session_mode > _network_session_mode_none && message->session_mode < k_network_session_mode_count);
	}

	if (message->language_valid)
	{
		message_success = message_success && (message->language >= 0 && message->language < k_language_count);
	}

	if (message->privacy_mode_valid)
	{
		message_success = message_success && (message->privacy_mode >= 0 && message->privacy_mode < k_network_game_privacy_count);
	}

	if (message->start_mode_valid)
	{
		message_success = message_success && (message->start_mode >= 0 && message->start_mode < k_network_game_start_mode_count);
	}

	if (message->simulation_protocol_valid)
	{
		message_success = message_success && (message->simulation_protocol >= 0 && message->simulation_protocol < k_network_game_simulation_protocol_count);
	}

	return message_success;
}

void c_network_message_countdown_timer::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_countdown_timer const *message = (s_network_message_countdown_timer const *)message_storage;

	match_assert(THIS_FILE, 1004, message_storage_size==sizeof(struct s_network_message_countdown_timer));

	packet->push_structure("countdown-timer", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_bool("countdown-running", message->countdown_running);
	packet->write_integer("countdown-timer", message->countdown_timer, k_network_session_countdown_timer_bits);
	packet->write_integer("delayed-reason", message->delayed_reason, k_network_game_countdown_delayed_reason_bits);
	if (message->delayed_reason == _network_game_countdown_delayed_reason_player)
	{
		packet->write_raw_data("responsible-identifier", &message->responsible_identifier, SIZEOF_BITS(message->responsible_identifier));
	}
	packet->pop_structure("countdown-timer", NONE);
}

bool c_network_message_countdown_timer::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_countdown_timer *message = (s_network_message_countdown_timer *)message_storage;
	bool message_success = true;

	match_assert(THIS_FILE, 1034, message_storage_size==sizeof(struct s_network_message_countdown_timer));

	packet->push_structure("countdown-timer", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->countdown_running = packet->read_bool("countdown-running");
	message->countdown_timer = packet->read_integer("countdown-timer", k_network_session_countdown_timer_bits);
	message->delayed_reason = (e_network_game_countdown_delayed_reason)packet->read_integer("delayed-reason", k_network_game_countdown_delayed_reason_bits);
	if (message->delayed_reason == _network_game_countdown_delayed_reason_player)
	{
		packet->read_raw_data("responsible-identifier", &message->responsible_identifier, SIZEOF_BITS(message->responsible_identifier));
	}
	packet->pop_structure("countdown-timer", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->countdown_timer >= 0;
	message_success = message_success && (message->delayed_reason >= 0 && message->delayed_reason < k_network_game_countdown_delayed_reason_count);

	return message_success;
}

void c_network_message_mode_acknowledge::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_mode_acknowledge const *message = (s_network_message_mode_acknowledge const *)message_storage;

	match_assert(THIS_FILE, 1068, message_storage_size==sizeof(struct s_network_message_mode_acknowledge));
	match_assert(THIS_FILE, 1069, message->session_mode>_network_session_mode_none && message->session_mode<k_network_session_mode_count);
	match_assert(THIS_FILE, 1070, message->session_mode_sequence_number>=0);

	packet->push_structure("mode-acknowledge", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("session-mode", message->session_mode, k_network_session_mode_bits);
	packet->write_integer("session-mode-sequence", message->session_mode_sequence_number, SIZEOF_BITS(dword));
	packet->pop_structure("mode-acknowledge", NONE);
}

bool c_network_message_mode_acknowledge::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_mode_acknowledge *message = (s_network_message_mode_acknowledge *)message_storage;
	bool message_success = true;

	match_assert(THIS_FILE, 1091, message_storage_size==sizeof(struct s_network_message_mode_acknowledge));

	packet->push_structure("mode-acknowledge", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->session_mode = (e_network_session_mode)packet->read_integer("session-mode", k_network_session_mode_bits);
	message->session_mode_sequence_number = packet->read_integer("session-mode-sequence", SIZEOF_BITS(dword));
	packet->pop_structure("mode-acknowledge", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && (message->session_mode > _network_session_mode_none && message->session_mode < k_network_session_mode_count);
	message_success = message_success && message->session_mode_sequence_number >= 0;

	return message_success;
}

void c_network_message_vote_update::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_vote_update const *message = (s_network_message_vote_update const *)message_storage;

	match_assert(THIS_FILE, 1115, message_storage_size==sizeof(struct s_network_message_vote_update));

	packet->push_structure("vote-update", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("update-number", message->update_number, SIZEOF_BITS(dword));

	if (message->incremental_update_number == NONE)
	{
		packet->write_bool("complete-update", true);
	}
	else
	{
		packet->write_bool("complete-update", false);
		packet->write_integer("incremental-update-number", message->incremental_update_number, SIZEOF_BITS(dword));
	}

	packet->write_bool("ballot-type-valid", message->ballot_type_valid);
	if (message->ballot_type_valid)
	{
		packet->write_integer("ballot-type", message->ballot_type, k_network_vote_ballot_type_bits);
	}

	packet->write_bool("kicked-player-valid", message->kicked_player_valid);
	if (message->kicked_player_valid)
	{
		packet->write_raw_data("kicked-player-identifier", &message->kicked_player_identifier, SIZEOF_BITS(message->kicked_player_identifier));
	}

	packet->write_bool("match-valid", message->match_valid);
	if (message->match_valid)
	{
		packet->write_string_wchar("match-variant", message->match_variant, k_network_vote_match_name_length);
		packet->write_string_wchar("match-map", message->match_map, k_network_vote_match_name_length);
	}

	packet->write_bool("decision-valid", message->decision_valid);
	if (message->decision_valid)
	{
		packet->write_integer("decision", message->decision, k_network_vote_decision_bits);
	}

	packet->write_bool("sponsor-valid", message->sponsor_valid);
	if (message->sponsor_valid)
	{
		packet->write_raw_data("sponsor-identifier", &message->sponsor_identifier, SIZEOF_BITS(message->sponsor_identifier));
	}

	packet->write_bool("vote-totals-valid", message->vote_totals_valid);
	if (message->vote_totals_valid)
	{
		packet->write_integer("votes-for", message->votes_for, k_network_vote_count_bits);
		packet->write_integer("votes-against", message->votes_against, k_network_vote_count_bits);
		packet->write_integer("votes-pending", message->votes_pending, k_network_vote_count_bits);
	}

	packet->write_bool("time-remaining-valid", message->time_remaining_valid);
	if (message->time_remaining_valid)
	{
		packet->write_integer("time-remaining", message->time_remaining, SIZEOF_BITS(dword));
	}

	packet->pop_structure("vote-update", NONE);
}

bool c_network_message_vote_update::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_vote_update *message = (s_network_message_vote_update *)message_storage;
	bool message_success = true;

	match_assert(THIS_FILE, 1188, message_storage_size==sizeof(struct s_network_message_vote_update));

	csmemset(message, 0, sizeof(*message));
	packet->push_structure("vote-update", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->update_number = packet->read_integer("update-number", SIZEOF_BITS(dword));

	if (packet->read_bool("complete-update"))
	{
		message->incremental_update_number = NONE;
	}
	else
	{
		message->incremental_update_number = packet->read_integer("incremental-update-number", SIZEOF_BITS(dword));
	}

	message->ballot_type_valid = packet->read_bool("ballot-type-valid");
	if (message->ballot_type_valid)
	{
		message->ballot_type = (e_ballot_type)packet->read_integer("ballot-type", k_network_vote_ballot_type_bits);
	}

	message->kicked_player_valid = packet->read_bool("kicked-player-valid");
	if (message->kicked_player_valid)
	{
		packet->read_raw_data("kicked-player-identifier", &message->kicked_player_identifier, SIZEOF_BITS(message->kicked_player_identifier));
	}

	message->match_valid = packet->read_bool("match-valid");
	if (message->match_valid)
	{
		packet->read_string_wchar("match-variant", message->match_variant, k_network_vote_match_name_length);
		packet->read_string_wchar("match-map", message->match_map, k_network_vote_match_name_length);
	}

	message->decision_valid = packet->read_bool("decision-valid");
	if (message->decision_valid)
	{
		message->decision = packet->read_integer("decision", k_network_vote_decision_bits);
	}

	message->sponsor_valid = packet->read_bool("sponsor-valid");
	if (message->sponsor_valid)
	{
		packet->read_raw_data("sponsor-identifier", &message->sponsor_identifier, SIZEOF_BITS(message->sponsor_identifier));
	}

	message->vote_totals_valid = packet->read_bool("vote-totals-valid");
	if (message->vote_totals_valid)
	{
		message->votes_for = (short)packet->read_integer("votes-for", k_network_vote_count_bits);
		message->votes_against = (short)packet->read_integer("votes-against", k_network_vote_count_bits);
		message->votes_pending = (short)packet->read_integer("votes-pending", k_network_vote_count_bits);
	}

	message->time_remaining_valid = packet->read_bool("time-remaining-valid");
	if (message->time_remaining_valid)
	{
		message->time_remaining = packet->read_integer("time-remaining", SIZEOF_BITS(dword));
	}

	packet->pop_structure("vote-update", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && (message->incremental_update_number == NONE || message->incremental_update_number < message->update_number);

	return message_success;
}

void network_message_types_register_session_parameters(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 1261, message_collection);

	message_collection->register_message_type(
		_network_message_parameters_update,
		"parameters-update",
		0,
		sizeof(struct s_network_message_parameters_update),
		sizeof(struct s_network_message_parameters_update),
		c_network_message_parameters_update::encode,
		c_network_message_parameters_update::decode,
		NULL);

	message_collection->register_message_type(
		_network_message_parameters_request,
		"parameters-request",
		0,
		sizeof(struct s_network_message_parameters_request),
		sizeof(struct s_network_message_parameters_request),
		c_network_message_parameters_request::encode,
		c_network_message_parameters_request::decode,
		NULL);

	message_collection->register_message_type(
		_network_message_countdown_timer,
		"countdown-timer",
		0,
		sizeof(struct s_network_message_countdown_timer),
		sizeof(struct s_network_message_countdown_timer),
		c_network_message_countdown_timer::encode,
		c_network_message_countdown_timer::decode,
		NULL);

	message_collection->register_message_type(
		_network_message_mode_acknowledge,
		"mode-acknowledge",
		0,
		sizeof(struct s_network_message_mode_acknowledge),
		sizeof(struct s_network_message_mode_acknowledge),
		c_network_message_mode_acknowledge::encode,
		c_network_message_mode_acknowledge::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_vote_update,
		"vote-update",
		0,
		sizeof(struct s_network_message_vote_update),
		sizeof(struct s_network_message_vote_update),
		c_network_message_vote_update::encode,
		c_network_message_vote_update::decode,
		NULL);
}

/* ---------- private code */

static void remote_join_data_encode(c_bitstream *packet, s_network_session_remote_session_join_data const *remote_join_data)
{
	match_assert(THIS_FILE, 1279, packet!=NULL);
	match_assert(THIS_FILE, 1280, remote_join_data!=NULL);

	packet->push_structure("remote-join-data", NONE, 0);
	packet->write_integer("platform", remote_join_data->platform, k_transport_platform_bits);
	packet->write_raw_data("session-id", &remote_join_data->session_id, SIZEOF_BITS(remote_join_data->session_id));
	packet->write_raw_data("session-key", &remote_join_data->session_key, SIZEOF_BITS(remote_join_data->session_key));
	packet->write_raw_data("host-secure-address", &remote_join_data->host_secure_address, SIZEOF_BITS(remote_join_data->host_secure_address));
	packet->write_integer("session-class", remote_join_data->session_class, k_network_session_class_bits);
	packet->pop_structure("remote-join-data", NONE);
}

static bool remote_join_data_decode(c_bitstream *packet, s_network_session_remote_session_join_data *remote_join_data)
{
	bool message_success = true;

	match_assert(THIS_FILE, 1300, packet);
	match_assert(THIS_FILE, 1301, remote_join_data!=NULL);

	packet->push_structure("remote-join-data", NONE, 0);
	remote_join_data->platform = (e_transport_platform)packet->read_integer("platform", k_transport_platform_bits);
	packet->read_raw_data("session-id", &remote_join_data->session_id, SIZEOF_BITS(remote_join_data->session_id));
	packet->read_raw_data("session-key", &remote_join_data->session_key, SIZEOF_BITS(remote_join_data->session_key));
	packet->read_raw_data("host-secure-address", &remote_join_data->host_secure_address, SIZEOF_BITS(remote_join_data->host_secure_address));
	remote_join_data->session_class = (e_network_session_class)packet->read_integer("session-class", k_network_session_class_bits);
	packet->pop_structure("remote-join-data", NONE);

	message_success = message_success && (remote_join_data->platform >= 0 && remote_join_data->platform < k_transport_platform_count);
	message_success = message_success && (remote_join_data->session_class >= 0 && remote_join_data->session_class < k_network_session_class_count);

	return message_success;
}
