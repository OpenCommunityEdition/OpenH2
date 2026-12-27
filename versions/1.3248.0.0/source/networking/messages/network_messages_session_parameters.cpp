#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages_session_parameters.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\messages\\network_messages_session_parameters.cpp"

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

/* ---------- types */

/* The registration table records the storage sizes of these two messages. */
struct s_network_message_parameters_update
{
	byte data[0x22D0];
};

struct s_network_message_parameters_request
{
	byte data[0x1110];
};

enum e_transport_platform
{
	_transport_platform_xbox = 0,
	_transport_platform_pc,
	k_transport_platform_count
};

enum e_network_session_class
{
	_network_session_class_offline = 0,
	_network_session_class_system_link,
	_network_session_class_xbox_live,
	k_network_session_class_count
};

struct s_transport_secure_key
{
	byte data[16];
};

struct s_network_session_remote_session_join_data
{
	e_transport_platform platform;
	s_transport_secure_identifier session_id;
	s_transport_secure_key session_key;
	s_transport_secure_address host_secure_address;
	e_network_session_class session_class;
};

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

/* ---------- public code */

void c_network_message_countdown_timer::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_countdown_timer const *message = (s_network_message_countdown_timer const *)message_storage;

	match_assert(THIS_FILE, 1207, message_storage_size==sizeof(struct s_network_message_countdown_timer));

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

	match_assert(THIS_FILE, 1237, message_storage_size==sizeof(struct s_network_message_countdown_timer));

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

	match_assert(THIS_FILE, 1271, message_storage_size==sizeof(struct s_network_message_mode_acknowledge));
	match_assert(THIS_FILE, 1272, message->session_mode>_network_session_mode_none && message->session_mode<k_network_session_mode_count);
	match_assert(THIS_FILE, 1273, message->session_mode_sequence_number>=0);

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

	match_assert(THIS_FILE, 1294, message_storage_size==sizeof(struct s_network_message_mode_acknowledge));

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

	match_assert(THIS_FILE, 1318, message_storage_size==sizeof(struct s_network_message_vote_update));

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

	match_assert(THIS_FILE, 1391, message_storage_size==sizeof(struct s_network_message_vote_update));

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
	match_assert(THIS_FILE, 1464, message_collection);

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

/* ---------- message fields */

void remote_join_data_encode(c_bitstream *packet, s_network_session_remote_session_join_data const *remote_join_data)
{
	match_assert(THIS_FILE, 1482, packet!=NULL);
	match_assert(THIS_FILE, 1483, remote_join_data!=NULL);

	packet->push_structure("remote-join-data", NONE, 0);
	packet->write_integer("platform", remote_join_data->platform, k_transport_platform_bits);
	packet->write_raw_data("session-id", &remote_join_data->session_id, SIZEOF_BITS(remote_join_data->session_id));
	packet->write_raw_data("session-key", &remote_join_data->session_key, SIZEOF_BITS(remote_join_data->session_key));
	packet->write_raw_data("host-secure-address", &remote_join_data->host_secure_address, SIZEOF_BITS(remote_join_data->host_secure_address));
	packet->write_integer("session-class", remote_join_data->session_class, k_network_session_class_bits);
	packet->pop_structure("remote-join-data", NONE);
}

bool remote_join_data_decode(c_bitstream *packet, s_network_session_remote_session_join_data *remote_join_data)
{
	bool message_success = true;

	match_assert(THIS_FILE, 1503, packet);
	match_assert(THIS_FILE, 1504, remote_join_data!=NULL);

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

struct s_campaign_weapon
{
	short damage_reporting_type;
	short rounds_inventory;
	short rounds_loaded;
	short battery;
};

#define BITSTREAM_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\bitstream.h"
#define VALID_INDEX(value, count) ((value) >= 0 && (value) < (unsigned long)(count))

void campaign_weapon_encode(c_bitstream *packet, s_campaign_weapon const *weapon)
{
	match_assert(THIS_FILE, 1525, packet);

	packet->push_structure("campaign-weapon", NONE, 0);
	short value = weapon->damage_reporting_type;
	match_vassert(BITSTREAM_H, 299, value == NONE || VALID_INDEX(value, 44), "value==NONE || VALID_INDEX(value, k_maximum_count)");
	packet->write_integer("damage-reporting-type", static_cast<short>(value + 1), 6);
	packet->write_integer("rounds-inventory", weapon->rounds_inventory, 11);
	packet->write_integer("rounds-loaded", weapon->rounds_loaded, 8);
	packet->write_integer("battery", weapon->battery, 7);
	packet->pop_structure("campaign-weapon", NONE);
}

void campaign_weapon_decode(c_bitstream *packet, s_campaign_weapon *weapon)
{
	match_assert(THIS_FILE, 1547, packet);

	packet->push_structure("campaign-weapon", NONE, 0);
	long value = packet->read_integer("damage-reporting-type", 6) - 1;
	match_vassert(BITSTREAM_H, 495, value == NONE || VALID_INDEX(value, 44), "value==NONE || VALID_INDEX(value, k_maximum_count)");
	weapon->damage_reporting_type = static_cast<short>(value);
	weapon->rounds_inventory = static_cast<short>(packet->read_integer("rounds-inventory", 11));
	weapon->rounds_loaded = static_cast<short>(packet->read_integer("rounds-loaded", 8));
	weapon->battery = static_cast<short>(packet->read_integer("battery", 7));
	packet->pop_structure("campaign-weapon", NONE);
}
