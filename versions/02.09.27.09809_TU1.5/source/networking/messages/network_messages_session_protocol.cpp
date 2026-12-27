/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/players.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_session_protocol.h"
#include "networking/network_time.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\messages\\network_messages_session_protocol.cpp"

/* ---------- macros */

#define INVALID_BITS(flags, bit_count) (((bit_count) < SIZEOF_BITS(flags)) && (((flags) >> (bit_count)) != 0))

/* ---------- types */

class c_network_message_join_request
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_join_abort
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_join_refuse
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_leave_session
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_leave_acknowledge
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_session_disband
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_session_boot
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_host_handoff
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_peer_handoff
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_host_transition
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_host_reestablish
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_host_decline
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_peer_reestablish
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_peer_establish
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_election
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_election_refuse
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_time_synchronize
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
	static bool compare(long message_storage_size, void const *message1_storage, void *message2_storage);
};

/* ---------- globals */

char const *k_join_refuse_reason_strings[k_network_join_refuse_reason_count] =
{
	"no-reason-given",
	"not-found",
	"privacy-mode",
	"not-joinable",
	"session-full",
	"address-invalid",
	"address-failed",
	"too-many-observers",
	"aborted",
	"abort-ignored",
	"wrong-payload-type",
	"no-reservation",
	"player-count-zero",
	"exceed-skill-level-spread",
	"clan-invalid",
	"clan-already-present"
};

char const *k_election_refuse_reason_strings[k_network_election_refuse_reason_count] =
{
	"no-reason-given",
	"no-session",
	"not-established",
	"leaving",
	"still-connected",
	"local-host",
	"alternate-host",
	"decision-corrupt",
	"waiting-for-update",
	"unknown-stranger",
	"give-up"
};

/* ---------- public code */

void c_network_message_join_request::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_join_request const *message = static_cast<s_network_message_join_request const *>(message_storage);

	match_assert(THIS_FILE, 96, message_storage_size==sizeof(struct s_network_message_join_request));
	match_assert(THIS_FILE, 97, message->protocol_version==k_network_protocol_version);
	match_assert(THIS_FILE, 98, message->join_request.joining_player_count>=0 && message->join_request.joining_player_count<=k_network_maximum_players_per_session);

	packet->push_structure("join-request", NONE, 0);
	packet->write_integer("protocol", message->protocol_version, SIZEOF_BITS(word));
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->write_raw_data("join-nonce", &message->join_request.join_nonce, SIZEOF_BITS(message->join_request.join_nonce));
	packet->write_raw_data("party-nonce", &message->join_request.party_nonce, SIZEOF_BITS(message->join_request.party_nonce));
	packet->write_secure_address("machine-address", &message->join_request.joining_machine_address);
	packet->write_integer("joining-player-count", message->join_request.joining_player_count, 5);
	for (long player_index = 0; player_index < message->join_request.joining_player_count; player_index++)
	{
		packet->write_raw_data("joining-player-id", &message->join_request.joining_player_ids[player_index], SIZEOF_BITS(s_player_identifier));
		packet->write_integer("joining-player-skill-level", message->join_request.joining_player_skill_levels[player_index] + 1, 8);
		packet->write_integer("joining-player-experience", message->join_request.joining_player_experiences[player_index] + 1, 31);
	}
	packet->write_bool("create-player-reservations", message->join_request.create_player_reservations);
	if (message->join_request.create_player_reservations)
	{
		packet->write_raw_data("player-reservation-timeout-msec", &message->join_request.player_reservation_timeout_msec, SIZEOF_BITS(unsigned long));
	}
	packet->write_integer("payload-type", message->join_request.payload.payload_type, 2);
	if (message->join_request.payload.payload_type == _network_session_type_group)
	{
		packet->write_integer("average-skill-level", message->join_request.payload.group_payload.average_skill_level, 7);
		packet->write_integer("maximum-skill-level", message->join_request.payload.group_payload.maximum_skill_level, 7);
		packet->write_integer("minimum-skill-level", message->join_request.payload.group_payload.minimum_skill_level, 7);
		packet->write_raw_data("downstream-bandwidth", &message->join_request.payload.group_payload.downstream_bandwidth, SIZEOF_BITS(unsigned long));
		packet->write_raw_data("upstream-bandwidth", &message->join_request.payload.group_payload.upstream_bandwidth, SIZEOF_BITS(unsigned long));
		packet->write_raw_data("median-ping", &message->join_request.payload.group_payload.median_ping, SIZEOF_BITS(unsigned long));
		packet->write_raw_data("search-time", &message->join_request.payload.group_payload.search_time, SIZEOF_BITS(unsigned long));
		bool is_valid = clan_identifier_is_valid(&message->join_request.payload.group_payload.clan_identifier);
		packet->write_bool("clan-identifier-valid", is_valid);
		if (is_valid)
		{
			packet->write_raw_data("clan-identifier", &message->join_request.payload.group_payload.clan_identifier, SIZEOF_BITS(s_clan_identifier));
		}
	}
	packet->pop_structure("join-request", NONE);
}

bool c_network_message_join_request::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_join_request *message = static_cast<s_network_message_join_request *>(message_storage);
	long player_count = 0;
	bool message_success = true;

	match_assert(THIS_FILE, 156, message_storage_size==sizeof(struct s_network_message_join_request));

	packet->push_structure("join-request", NONE, 0);
	message->protocol_version = static_cast<word>(packet->read_integer("protocol", SIZEOF_BITS(word)));
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->read_raw_data("join-nonce", &message->join_request.join_nonce, SIZEOF_BITS(message->join_request.join_nonce));
	packet->read_raw_data("party-nonce", &message->join_request.party_nonce, SIZEOF_BITS(message->join_request.party_nonce));
	packet->read_secure_address("machine-address", &message->join_request.joining_machine_address);
	message->join_request.joining_player_count = packet->read_integer("joining-player-count", 5);
	for (long player_index = 0; player_index < message->join_request.joining_player_count; player_index++)
	{
		packet->read_raw_data("joining-player-id", &message->join_request.joining_player_ids[player_index], SIZEOF_BITS(s_player_identifier));
		message->join_request.joining_player_skill_levels[player_index] = packet->read_integer("joining-player-skill-level", 8) - 1;
		message->join_request.joining_player_experiences[player_index] = packet->read_integer("joining-player-experience", 31) - 1;
	}
	message->join_request.create_player_reservations = packet->read_bool("create-player-reservations");
	if (message->join_request.create_player_reservations)
	{
		packet->read_raw_data("player-reservation-timeout-msec", &message->join_request.player_reservation_timeout_msec, SIZEOF_BITS(unsigned long));
	}
	message->join_request.payload.payload_type = packet->read_integer("payload-type", 2);
	if (message->join_request.payload.payload_type == _network_session_type_group)
	{
		message->join_request.payload.group_payload.average_skill_level = packet->read_integer("average-skill-level", 7);
		message->join_request.payload.group_payload.maximum_skill_level = packet->read_integer("maximum-skill-level", 7);
		message->join_request.payload.group_payload.minimum_skill_level = packet->read_integer("minimum-skill-level", 7);
		packet->read_raw_data("downstream-bandwidth", &message->join_request.payload.group_payload.downstream_bandwidth, SIZEOF_BITS(unsigned long));
		packet->read_raw_data("upstream-bandwidth", &message->join_request.payload.group_payload.upstream_bandwidth, SIZEOF_BITS(unsigned long));
		packet->read_raw_data("median-ping", &message->join_request.payload.group_payload.median_ping, SIZEOF_BITS(unsigned long));
		packet->read_raw_data("search-time", &message->join_request.payload.group_payload.search_time, SIZEOF_BITS(unsigned long));
		if (packet->read_bool("clan-identifier-valid"))
		{
			packet->read_raw_data("clan-identifier", &message->join_request.payload.group_payload.clan_identifier, SIZEOF_BITS(s_clan_identifier));
		}
		else
		{
			clan_identifier_invalidate(&message->join_request.payload.group_payload.clan_identifier);
		}
	}
	packet->pop_structure("join-request", NONE);
	message_success = message_success && !packet->error_occurred();
	/* an original bug: player_count is always 0, so nothing is checked here: a message with more than 16 players is accepted
		and the loop above has written past the ends of the arrays */
	message_success = message_success && player_count <= message->join_request.joining_player_count;

	return message_success;
}

void c_network_message_join_abort::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_join_abort const *message = static_cast<s_network_message_join_abort const *>(message_storage);

	match_assert(THIS_FILE, 218, message_storage_size==sizeof(struct s_network_message_join_abort));

	packet->push_structure("join-abort", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->write_raw_data("join-nonce", &message->join_nonce, SIZEOF_BITS(message->join_nonce));
	packet->pop_structure("join-abort", NONE);
}

bool c_network_message_join_abort::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_join_abort *message = static_cast<s_network_message_join_abort *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 237, message_storage_size==sizeof(struct s_network_message_join_abort));

	packet->push_structure("join-abort", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->read_raw_data("join-nonce", &message->join_nonce, SIZEOF_BITS(message->join_nonce));
	packet->pop_structure("join-abort", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_join_refuse::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_join_refuse const *message = static_cast<s_network_message_join_refuse const *>(message_storage);

	match_assert(THIS_FILE, 258, message_storage_size==sizeof(struct s_network_message_join_refuse));

	packet->push_structure("join-refuse", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->write_integer("reason", message->join_refuse_reason, 4);
	packet->pop_structure("join-refuse", NONE);
}

bool c_network_message_join_refuse::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_join_refuse *message = static_cast<s_network_message_join_refuse *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 276, message_storage_size==sizeof(struct s_network_message_join_refuse));

	packet->push_structure("join-refuse", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	message->join_refuse_reason = packet->read_integer("reason", 4);
	packet->pop_structure("join-refuse", NONE);
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_leave_session::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_leave_session const *message = static_cast<s_network_message_leave_session const *>(message_storage);

	match_assert(THIS_FILE, 296, message_storage_size==sizeof(struct s_network_message_leave_session));

	packet->push_structure("leave-session", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("leave-session", NONE);
}

bool c_network_message_leave_session::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_leave_session *message = static_cast<s_network_message_leave_session *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 313, message_storage_size==sizeof(struct s_network_message_leave_session));

	packet->push_structure("leave-session", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("leave-session", NONE);
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_leave_acknowledge::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_leave_acknowledge const *message = static_cast<s_network_message_leave_acknowledge const *>(message_storage);

	match_assert(THIS_FILE, 332, message_storage_size==sizeof(struct s_network_message_leave_acknowledge));

	packet->push_structure("leave-acknowledge", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("leave-acknowledge", NONE);
}

bool c_network_message_leave_acknowledge::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_leave_acknowledge *message = static_cast<s_network_message_leave_acknowledge *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 349, message_storage_size==sizeof(struct s_network_message_leave_acknowledge));

	packet->push_structure("leave-acknowledge", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("leave-acknowledge", NONE);
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_session_disband::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_session_disband const *message = static_cast<s_network_message_session_disband const *>(message_storage);

	match_assert(THIS_FILE, 368, message_storage_size==sizeof(struct s_network_message_session_disband));

	packet->push_structure("session-disband", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("session-disband", NONE);
}

bool c_network_message_session_disband::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_session_disband *message = static_cast<s_network_message_session_disband *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 385, message_storage_size==sizeof(struct s_network_message_session_disband));

	packet->push_structure("session-disband", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("session-disband", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_session_boot::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_session_boot const *message = static_cast<s_network_message_session_boot const *>(message_storage);

	match_assert(THIS_FILE, 404, message_storage_size==sizeof(struct s_network_message_session_boot));

	packet->push_structure("session-boot", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("session-boot", NONE);
}

bool c_network_message_session_boot::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_session_boot *message = static_cast<s_network_message_session_boot *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 421, message_storage_size==sizeof(struct s_network_message_session_boot));

	packet->push_structure("session-boot", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("session-boot", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_host_handoff::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_host_handoff const *message = static_cast<s_network_message_host_handoff const *>(message_storage);

	match_assert(THIS_FILE, 440, message_storage_size==sizeof(struct s_network_message_host_handoff));
	match_assert(THIS_FILE, 441, message->new_host_peer_index>=0 && message->new_host_peer_index<=k_network_maximum_machines_per_session);

	packet->push_structure("host-handoff", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->write_integer("host-peer-index", message->new_host_peer_index, 4);
	packet->write_secure_address("host-address", &message->new_host_address);
	packet->pop_structure("host-handoff", NONE);
}

bool c_network_message_host_handoff::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_host_handoff *message = static_cast<s_network_message_host_handoff *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 461, message_storage_size==sizeof(struct s_network_message_host_handoff));

	packet->push_structure("host-handoff", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	message->new_host_peer_index = static_cast<short>(packet->read_integer("host-peer-index", 4));
	packet->read_secure_address("host-address", &message->new_host_address);
	packet->pop_structure("host-handoff", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_peer_handoff::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_peer_handoff const *message = static_cast<s_network_message_peer_handoff const *>(message_storage);

	match_assert(THIS_FILE, 483, message_storage_size==sizeof(struct s_network_message_peer_handoff));
	match_assert(THIS_FILE, 484, message->new_host_peer_index>=0 && message->new_host_peer_index<=k_network_maximum_machines_per_session);

	packet->push_structure("peer-handoff", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->write_integer("peer-index", message->new_host_peer_index, 4);
	packet->write_secure_address("peer-address", &message->new_host_address);
	packet->pop_structure("peer-handoff", NONE);
}

bool c_network_message_peer_handoff::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_peer_handoff *message = static_cast<s_network_message_peer_handoff *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 504, message_storage_size==sizeof(struct s_network_message_peer_handoff));

	packet->push_structure("peer-handoff", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	message->new_host_peer_index = static_cast<short>(packet->read_integer("peer-index", 4));
	packet->read_secure_address("peer-address", &message->new_host_address);
	packet->pop_structure("peer-handoff", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_host_transition::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_host_transition const *message = static_cast<s_network_message_host_transition const *>(message_storage);

	match_assert(THIS_FILE, 526, message_storage_size==sizeof(struct s_network_message_host_transition));

	packet->push_structure("host-transition", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("host-transition", NONE);
}

bool c_network_message_host_transition::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_host_transition *message = static_cast<s_network_message_host_transition *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 543, message_storage_size==sizeof(struct s_network_message_host_transition));

	packet->push_structure("host-transition", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("host-transition", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_host_reestablish::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_host_reestablish const *message = static_cast<s_network_message_host_reestablish const *>(message_storage);

	match_assert(THIS_FILE, 562, message_storage_size==sizeof(struct s_network_message_host_reestablish));

	packet->push_structure("host-reestablish", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("host-reestablish", NONE);
}

bool c_network_message_host_reestablish::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_host_reestablish *message = static_cast<s_network_message_host_reestablish *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 579, message_storage_size==sizeof(struct s_network_message_host_reestablish));

	packet->push_structure("host-reestablish", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("host-reestablish", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_host_decline::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_host_decline const *message = static_cast<s_network_message_host_decline const *>(message_storage);

	match_assert(THIS_FILE, 598, message_storage_size==sizeof(struct s_network_message_host_decline));

	packet->push_structure("host-decline", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->write_bool("session-exists", message->session_exists);
	if (message->session_exists)
	{
		packet->write_bool("peer-exists", message->peer_exists);
		packet->write_bool("host-exists", message->host_exists);
		if (message->host_exists)
		{
			packet->write_secure_address("host-address", &message->host_secure_address);
		}
	}
	packet->pop_structure("host-decline", NONE);
}

bool c_network_message_host_decline::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_host_decline *message = static_cast<s_network_message_host_decline *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 625, message_storage_size==sizeof(struct s_network_message_host_decline));

	packet->push_structure("host-decline", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	message->session_exists = packet->read_bool("session-exists");
	if (message->session_exists)
	{
		message->peer_exists = packet->read_bool("peer-exists");
		message->host_exists = packet->read_bool("host-exists");
		if (message->host_exists)
		{
			packet->read_secure_address("host-address", &message->host_secure_address);
		}
	}
	packet->pop_structure("host-decline", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_peer_reestablish::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_peer_reestablish const *message = static_cast<s_network_message_peer_reestablish const *>(message_storage);

	match_assert(THIS_FILE, 654, message_storage_size==sizeof(struct s_network_message_peer_reestablish));

	packet->push_structure("peer-reestablish", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("peer-reestablish", NONE);
}

bool c_network_message_peer_reestablish::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_peer_reestablish *message = static_cast<s_network_message_peer_reestablish *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 671, message_storage_size==sizeof(struct s_network_message_peer_reestablish));

	packet->push_structure("peer-reestablish", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("peer-reestablish", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_peer_establish::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_peer_establish const *message = static_cast<s_network_message_peer_establish const *>(message_storage);

	match_assert(THIS_FILE, 690, message_storage_size==sizeof(struct s_network_message_peer_establish));

	packet->push_structure("peer-establish", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("peer-establish", NONE);
}

bool c_network_message_peer_establish::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_peer_establish *message = static_cast<s_network_message_peer_establish *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 707, message_storage_size==sizeof(struct s_network_message_peer_reestablish));

	packet->push_structure("peer-establish", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->pop_structure("peer-establish", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_election::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_election const *message = static_cast<s_network_message_election const *>(message_storage);
	long index;

	match_assert(THIS_FILE, 727, message_storage_size==sizeof(struct s_network_message_election));
	match_assert(THIS_FILE, 728, !INVALID_BITS(message->decision.connected_peer_mask, message->decision.peer_count));
	match_assert(THIS_FILE, 729, !INVALID_BITS(message->decision.agreeing_peer_mask, message->decision.peer_count));

	packet->push_structure("election", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->write_secure_address("previous-host-address", &message->decision.previous_host_address);
	packet->write_secure_address("host-address", &message->decision.host_address);
	packet->write_integer("host-update-number", message->decision.host_update_number, SIZEOF_BITS(unsigned long));
	packet->write_integer("host-peer", message->decision.host_peer, 4);
	packet->write_raw_data("host-upstream-bandwidth", &message->decision.host_upstream_bandwidth, SIZEOF_BITS(unsigned long));
	packet->write_integer("peer-count", message->decision.peer_count, 5);
	for (index = 0; index < message->decision.peer_count; index++)
	{
		packet->write_raw_data("peer-identifier", &message->decision.peer_identifiers[index], SIZEOF_BITS(s_transport_unique_identifier));
	}
	packet->write_integer("connected-peer-mask", message->decision.connected_peer_mask, k_network_maximum_machines_per_session);
	packet->write_integer("agreeing-peer-mask", message->decision.agreeing_peer_mask, k_network_maximum_machines_per_session);
	packet->pop_structure("election", NONE);
}

bool c_network_message_election::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_election *message = static_cast<s_network_message_election *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 769, message_storage_size==sizeof(struct s_network_message_election));

	packet->push_structure("election", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->read_secure_address("previous-host-address", &message->decision.previous_host_address);
	packet->read_secure_address("host-address", &message->decision.host_address);
	message->decision.host_update_number = packet->read_integer("host-update-number", SIZEOF_BITS(unsigned long));
	message->decision.host_peer = packet->read_integer("host-peer", 4);
	packet->read_raw_data("host-upstream-bandwidth", &message->decision.host_upstream_bandwidth, SIZEOF_BITS(unsigned long));
	message->decision.peer_count = packet->read_integer("peer-count", 5);
	if (message->decision.peer_count >= 0 && static_cast<unsigned long>(message->decision.peer_count) <= k_network_maximum_machines_per_session)
	{
		for (long index = 0; index < message->decision.peer_count; index++)
		{
			packet->read_raw_data("peer-identifier", &message->decision.peer_identifiers[index], SIZEOF_BITS(s_transport_unique_identifier));
		}
	}
	else
	{
		message_success = false;
	}
	message->decision.connected_peer_mask = packet->read_integer("connected-peer-mask", k_network_maximum_machines_per_session);
	message->decision.agreeing_peer_mask = packet->read_integer("agreeing-peer-mask", k_network_maximum_machines_per_session);
	packet->pop_structure("election", NONE);
	message_success = message_success && !packet->error_occurred();
	message_success = message_success && !INVALID_BITS(message->decision.connected_peer_mask, message->decision.peer_count);
	message_success = message_success && !INVALID_BITS(message->decision.agreeing_peer_mask, message->decision.peer_count);

	return message_success;
}

void c_network_message_election_refuse::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_election_refuse const *message = static_cast<s_network_message_election_refuse const *>(message_storage);

	match_assert(THIS_FILE, 818, message_storage_size==sizeof(struct s_network_message_election_refuse));
	match_assert(THIS_FILE, 819, message->refuse_reason>_network_election_refuse_reason_none && message->refuse_reason<k_network_election_refuse_reason_count);

	packet->push_structure("election-refuse", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->write_integer("refusal-reason", message->refuse_reason, 4);
	packet->write_bool("alternate-host-valid", message->alternate_host_valid);
	if (message->alternate_host_valid)
	{
		packet->write_secure_address("alternate-host-address", &message->alternate_host_address);
	}
	packet->pop_structure("election-refuse", NONE);
}

bool c_network_message_election_refuse::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_election_refuse *message = static_cast<s_network_message_election_refuse *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 844, message_storage_size==sizeof(struct s_network_message_election_refuse));

	packet->push_structure("election-refuse", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	message->refuse_reason = static_cast<e_network_election_refuse_reason>(packet->read_integer("refusal-reason", 4));
	message->alternate_host_valid = packet->read_bool("alternate-host-valid");
	if (message->alternate_host_valid)
	{
		packet->read_secure_address("alternate-host-address", &message->alternate_host_address);
	}
	packet->pop_structure("election-refuse", NONE);
	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->refuse_reason > _network_election_refuse_reason_none && message->refuse_reason < k_network_election_refuse_reason_count;

	return message_success;
}

void c_network_message_time_synchronize::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_time_synchronize const *message = static_cast<s_network_message_time_synchronize const *>(message_storage);

	match_assert(THIS_FILE, 871, message_storage_size==sizeof(struct s_network_message_time_synchronize));
	match_assert(THIS_FILE, 872, message->synchronization_stage>=0 && message->synchronization_stage<k_network_time_synchronize_stage_count);
	match_assert(THIS_FILE, 873, network_session_time_exists(&message->session_id));

	packet->push_structure("time-synchronize", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->write_integer("synchronization-stage", message->synchronization_stage, 1);
	switch (message->synchronization_stage)
	{
	case _network_time_synchronize_stage_initiate:
		{
			unsigned long client_send_timestamp = network_time_get_exact();

			match_assert(THIS_FILE, 888, message->client_timestamps[0]==NONE);
			match_assert(THIS_FILE, 889, message->client_timestamps[1]==NONE);
			match_assert(THIS_FILE, 890, message->authority_timestamps[0]==NONE);
			match_assert(THIS_FILE, 891, message->authority_timestamps[1]==NONE);

			packet->write_integer("client-timestamp-0", client_send_timestamp, SIZEOF_BITS(unsigned long));
		}
		break;

	case _network_time_synchronize_stage_reply:
		{
			unsigned long authority_send_timestamp = network_session_time_get_time(&message->session_id);

			match_assert(THIS_FILE, 901, message->client_timestamps[1]==NONE);
			match_assert(THIS_FILE, 902, message->authority_timestamps[1]==NONE);

			packet->write_integer("client-timestamp-0", message->client_timestamps[0], SIZEOF_BITS(unsigned long));
			packet->write_integer("authority-timestamp-0", message->authority_timestamps[0], SIZEOF_BITS(unsigned long));
			packet->write_integer("authority-timestamp-1", authority_send_timestamp, SIZEOF_BITS(unsigned long));
		}
		break;

	default:
		match_unreachable(THIS_FILE, 910);
		break;
	}
	packet->pop_structure("time-synchronize", NONE);
}

bool c_network_message_time_synchronize::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_time_synchronize *message = static_cast<s_network_message_time_synchronize *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 927, message_storage_size==sizeof(struct s_network_message_time_synchronize));

	packet->push_structure("time-synchronize", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	message->synchronization_stage = static_cast<word>(packet->read_integer("synchronization-stage", 1));
	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->synchronization_stage >= 0 && message->synchronization_stage < k_network_time_synchronize_stage_count;
	if (message_success)
	{
		switch (message->synchronization_stage)
		{
		case _network_time_synchronize_stage_initiate:
			message->client_timestamps[0] = packet->read_integer("client-timestamp-0", SIZEOF_BITS(unsigned long));
			message->client_timestamps[1] = NONE;
			message->authority_timestamps[0] = network_session_time_get_time(&message->session_id);
			message->authority_timestamps[1] = NONE;
			break;

		case _network_time_synchronize_stage_reply:
			message->client_timestamps[0] = packet->read_integer("client-timestamp-0", SIZEOF_BITS(unsigned long));
			message->client_timestamps[1] = network_time_get_exact();
			message->authority_timestamps[0] = packet->read_integer("authority-timestamp-0", SIZEOF_BITS(unsigned long));
			message->authority_timestamps[1] = packet->read_integer("authority-timestamp-1", SIZEOF_BITS(unsigned long));
			break;

		default:
			match_unreachable(THIS_FILE, 961);
			break;
		}
	}
	packet->pop_structure("time-synchronize", NONE);

	return message_success;
}

bool c_network_message_time_synchronize::compare(long message_storage_size, void const *message1_storage, void *message2_storage)
{
	s_network_message_time_synchronize *message2 = static_cast<s_network_message_time_synchronize *>(message2_storage);

	match_assert(THIS_FILE, 977, message_storage_size==sizeof(struct s_network_message_time_synchronize));

	csmemset(message2->client_timestamps, NONE, sizeof(message2->client_timestamps));
	csmemset(message2->authority_timestamps, NONE, sizeof(message2->authority_timestamps));

	return true;
}

void network_message_types_register_session_protocol(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 992, message_collection);

	message_collection->register_message_type(
		_network_message_join_request,
		"join-request",
		0,
		sizeof(struct s_network_message_join_request),
		sizeof(struct s_network_message_join_request),
		c_network_message_join_request::encode,
		c_network_message_join_request::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_join_abort,
		"join-abort",
		0,
		sizeof(struct s_network_message_join_abort),
		sizeof(struct s_network_message_join_abort),
		c_network_message_join_abort::encode,
		c_network_message_join_abort::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_join_refuse,
		"join-refuse",
		0,
		sizeof(struct s_network_message_join_refuse),
		sizeof(struct s_network_message_join_refuse),
		c_network_message_join_refuse::encode,
		c_network_message_join_refuse::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_leave_session,
		"leave-session",
		0,
		sizeof(struct s_network_message_leave_session),
		sizeof(struct s_network_message_leave_session),
		c_network_message_leave_session::encode,
		c_network_message_leave_session::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_leave_acknowledge,
		"leave-acknowledge",
		0,
		sizeof(struct s_network_message_leave_acknowledge),
		sizeof(struct s_network_message_leave_acknowledge),
		c_network_message_leave_acknowledge::encode,
		c_network_message_leave_acknowledge::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_session_disband,
		"session-disband",
		0,
		sizeof(struct s_network_message_session_disband),
		sizeof(struct s_network_message_session_disband),
		c_network_message_session_disband::encode,
		c_network_message_session_disband::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_session_boot,
		"session-boot",
		0,
		sizeof(struct s_network_message_session_boot),
		sizeof(struct s_network_message_session_boot),
		c_network_message_session_boot::encode,
		c_network_message_session_boot::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_host_handoff,
		"host-handoff",
		0,
		sizeof(struct s_network_message_host_handoff),
		sizeof(struct s_network_message_host_handoff),
		c_network_message_host_handoff::encode,
		c_network_message_host_handoff::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_peer_handoff,
		"peer-handoff",
		0,
		sizeof(struct s_network_message_peer_handoff),
		sizeof(struct s_network_message_peer_handoff),
		c_network_message_peer_handoff::encode,
		c_network_message_peer_handoff::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_host_transition,
		"host-transition",
		0,
		sizeof(struct s_network_message_host_transition),
		sizeof(struct s_network_message_host_transition),
		c_network_message_host_transition::encode,
		c_network_message_host_transition::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_host_reestablish,
		"host-reestablish",
		0,
		sizeof(struct s_network_message_host_reestablish),
		sizeof(struct s_network_message_host_reestablish),
		c_network_message_host_reestablish::encode,
		c_network_message_host_reestablish::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_host_decline,
		"host-decline",
		0,
		sizeof(struct s_network_message_host_decline),
		sizeof(struct s_network_message_host_decline),
		c_network_message_host_decline::encode,
		c_network_message_host_decline::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_peer_reestablish,
		"peer-reestablish",
		0,
		sizeof(struct s_network_message_peer_reestablish),
		sizeof(struct s_network_message_peer_reestablish),
		c_network_message_peer_reestablish::encode,
		c_network_message_peer_reestablish::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_peer_establish,
		"peer-establish",
		0,
		sizeof(struct s_network_message_peer_establish),
		sizeof(struct s_network_message_peer_establish),
		c_network_message_peer_establish::encode,
		c_network_message_peer_establish::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_election,
		"election",
		0,
		sizeof(struct s_network_message_election),
		sizeof(struct s_network_message_election),
		c_network_message_election::encode,
		c_network_message_election::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_election_refuse,
		"election-refuse",
		0,
		sizeof(struct s_network_message_election_refuse),
		sizeof(struct s_network_message_election_refuse),
		c_network_message_election_refuse::encode,
		c_network_message_election_refuse::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_time_synchronize,
		"time-synchronize",
		0,
		sizeof(struct s_network_message_time_synchronize),
		sizeof(struct s_network_message_time_synchronize),
		c_network_message_time_synchronize::encode,
		c_network_message_time_synchronize::decode,
		c_network_message_time_synchronize::compare);
}

char const *network_message_join_refuse_get_reason_string(long join_refuse_reason)
{
	char const *reason_string = "<unknown>";
	if (join_refuse_reason >= 0 && join_refuse_reason < k_network_join_refuse_reason_count)
	{
		reason_string = k_join_refuse_reason_strings[join_refuse_reason];
	}

	return reason_string;
}

char const *network_message_election_refuse_get_reason_string(long election_refuse_reason)
{
	char const *reason_string = "<unknown>";
	if (election_refuse_reason >= 0 && election_refuse_reason < k_network_election_refuse_reason_count)
	{
		reason_string = k_election_refuse_reason_strings[election_refuse_reason];
	}

	return reason_string;
}
