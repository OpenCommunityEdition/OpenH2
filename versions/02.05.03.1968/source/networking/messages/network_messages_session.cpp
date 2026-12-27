/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_session.h"
#include "networking/session/network_session.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\messages\\network_messages_session.cpp"

enum
{
	k_network_session_type_bits = 1,
	k_network_join_refuse_reason_bits = 3,
	k_network_machine_index_bits = 4,
	k_network_player_index_bits = 4,
	k_network_machine_count_bits = 4,
	k_network_peer_count_bits = 5,
	k_network_player_count_bits = 5,
	k_network_user_count_bits = 3,
	k_network_test_identifier_bits = 16,
	k_network_raw_message_type_bits = 7,
	k_network_raw_message_size_bits = 10
};

/* ---------- types */

class c_network_message_join_request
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

class c_network_message_peer_add
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_peer_remove
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_session_update
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_test
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_raw_data
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- public code */

void c_network_message_join_request::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_join_request const *message = static_cast<s_network_message_join_request const *>(message_storage);

	match_assert(THIS_FILE, 54, message_storage_size==sizeof(struct s_network_message_join_request));
	match_assert(THIS_FILE, 55, message->protocol_version==k_network_protocol_version);
	match_assert(THIS_FILE, 56, message->session_type>=0 && message->session_type<k_network_session_type_count);
	match_assert(THIS_FILE, 57, message->joining_machine_count>0 && message->joining_machine_count<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 58, message->joining_user_count>=0 && message->joining_user_count<=k_network_maximum_players_per_session);

	packet->write_identifier("join-request");
	packet->write_integer("protocol", message->protocol_version, SIZEOF_BITS(word));
	packet->write_integer("session-type", message->session_type, k_network_session_type_bits);
	packet->write_raw_data("session-id", message->session_id.data, sizeof(message->session_id));
	packet->write_raw_data("join-nonce", message->join_nonce.data, sizeof(message->join_nonce));
	packet->write_integer("machine-count", message->joining_machine_count, k_network_machine_count_bits);
	packet->write_integer("user-count", message->joining_user_count, k_network_player_count_bits);

	long total_user_count = 0;

	for (long machine_index = 0; machine_index < message->joining_machine_count; machine_index++)
	{
		match_assert(THIS_FILE, 72, message->machine_user_counts[machine_index]>=0 && message->machine_user_counts[machine_index]<k_number_of_users);
		total_user_count += message->machine_user_counts[machine_index];

		packet->write_integer("machine-user-count", message->machine_user_counts[machine_index], k_network_user_count_bits);
		packet->write_raw_data("machine-address", message->machine_addresses[machine_index].data, sizeof(message->machine_addresses[machine_index]));
	}

	match_assert(THIS_FILE, 78, total_user_count==message->joining_user_count);
}

bool c_network_message_join_request::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_join_request *message = static_cast<s_network_message_join_request *>(message_storage);
	long total_user_count = 0;
	bool message_success = true;

	match_assert(THIS_FILE, 93, message_storage_size==sizeof(struct s_network_message_join_request));

	packet->read_identifier("join-request");
	message->protocol_version = (word)packet->read_integer("protocol", SIZEOF_BITS(word));
	message->session_type = (word)packet->read_integer("session-type", k_network_session_type_bits);
	packet->read_raw_data("session-id", message->session_id.data, sizeof(message->session_id));
	packet->read_raw_data("join-nonce", message->join_nonce.data, sizeof(message->join_nonce));
	message->joining_machine_count = packet->read_integer("machine-count", k_network_machine_count_bits);
	message->joining_user_count = packet->read_integer("user-count", k_network_player_count_bits);

	if (message->joining_machine_count > 0 && message->joining_machine_count < k_network_maximum_machines_per_session
		&& message->joining_user_count >= 0 && message->joining_user_count <= k_network_maximum_players_per_session)
	{
		for (long machine_index = 0; machine_index < message->joining_machine_count; machine_index++)
		{
			long machine_user_count = packet->read_integer("machine-user-count", k_network_user_count_bits);

			packet->read_raw_data("machine-address", message->machine_addresses[machine_index].data, sizeof(message->machine_addresses[machine_index]));

			message_success = message_success && machine_user_count >= 0 && machine_user_count < k_number_of_users;
			total_user_count += machine_user_count;
			message->machine_user_counts[machine_index] = (char)machine_user_count;
		}
	}
	else
	{
		message_success = false;
	}

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->session_type >= 0 && message->session_type < k_network_session_type_count;
	message_success = message_success && total_user_count == message->joining_user_count;

	return message_success;
}

void c_network_message_join_refuse::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_join_refuse const *message = static_cast<s_network_message_join_refuse const *>(message_storage);

	match_assert(THIS_FILE, 145, message_storage_size==sizeof(struct s_network_message_join_refuse));

	packet->write_identifier("join-refuse");
	packet->write_integer("session-type", message->session_type, k_network_session_type_bits);
	packet->write_integer("reason", message->refuse_reason, k_network_join_refuse_reason_bits);
}

bool c_network_message_join_refuse::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_join_refuse *message = static_cast<s_network_message_join_refuse *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 162, message_storage_size==sizeof(struct s_network_message_join_refuse));

	packet->read_identifier("join-refuse");
	message->session_type = (word)packet->read_integer("session-type", k_network_session_type_bits);
	message->refuse_reason = (e_network_join_refuse_reason)packet->read_integer("reason", k_network_join_refuse_reason_bits);
	message_success = !packet->error_occurred();
	message_success = message_success && message->session_type >= 0 && message->session_type < k_network_session_type_count;

	return message_success;
}

void c_network_message_leave_session::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_leave_session const *message = static_cast<s_network_message_leave_session const *>(message_storage);

	match_assert(THIS_FILE, 182, message_storage_size==sizeof(struct s_network_message_leave_session));

	packet->write_identifier("leave-session");
	packet->write_integer("session-type", message->session_type, k_network_session_type_bits);
}

bool c_network_message_leave_session::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_leave_session *message = static_cast<s_network_message_leave_session *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 198, message_storage_size==sizeof(struct s_network_message_leave_session));

	packet->read_identifier("leave-session");
	message->session_type = (word)packet->read_integer("session-type", k_network_session_type_bits);
	message_success = !packet->error_occurred();
	message_success = message_success && message->session_type >= 0 && message->session_type < k_network_session_type_count;

	return message_success;
}

void c_network_message_leave_acknowledge::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_leave_acknowledge const *message = static_cast<s_network_message_leave_acknowledge const *>(message_storage);

	match_assert(THIS_FILE, 217, message_storage_size==sizeof(struct s_network_message_leave_acknowledge));

	packet->write_identifier("leave-acknowledge");
	packet->write_integer("session-type", message->session_type, k_network_session_type_bits);
}

bool c_network_message_leave_acknowledge::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_leave_acknowledge *message = static_cast<s_network_message_leave_acknowledge *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 233, message_storage_size==sizeof(struct s_network_message_leave_acknowledge));

	packet->read_identifier("leave-acknowledge");
	message->session_type = (word)packet->read_integer("session-type", k_network_session_type_bits);
	message_success = !packet->error_occurred();
	message_success = message_success && message->session_type >= 0 && message->session_type < k_network_session_type_count;

	return message_success;
}

void c_network_message_peer_add::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_peer_add const *message = static_cast<s_network_message_peer_add const *>(message_storage);

	match_assert(THIS_FILE, 252, message_storage_size==sizeof(struct s_network_message_peer_add));

	packet->write_identifier("peer-add");
	packet->write_integer("session-type", message->session_type, k_network_session_type_bits);
	packet->write_integer("peer-index", message->peer_index, k_network_machine_index_bits);
	packet->write_raw_data("peer-address", message->peer_address.data, sizeof(message->peer_address));
}

bool c_network_message_peer_add::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_peer_add *message = static_cast<s_network_message_peer_add *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 270, message_storage_size==sizeof(struct s_network_message_peer_add));

	packet->read_identifier("peer-add");
	message->session_type = (word)packet->read_integer("session-type", k_network_session_type_bits);
	message->peer_index = (short)packet->read_integer("peer-index", k_network_machine_index_bits);
	packet->read_raw_data("peer-address", message->peer_address.data, sizeof(message->peer_address));
	message_success = !packet->error_occurred();
	message_success = message_success && message->session_type >= 0 && message->session_type < k_network_session_type_count;
	message_success = message_success && message->peer_index >= 0 && message->peer_index < k_network_maximum_machines_per_session;

	return message_success;
}

void c_network_message_peer_remove::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_peer_remove const *message = static_cast<s_network_message_peer_remove const *>(message_storage);

	match_assert(THIS_FILE, 292, message_storage_size==sizeof(struct s_network_message_peer_remove));

	packet->write_identifier("peer-remove");
	packet->write_integer("session-type", message->session_type, k_network_session_type_bits);
	packet->write_integer("peer-index", message->peer_index, k_network_machine_index_bits);
	packet->write_raw_data("peer-address", message->peer_address.data, sizeof(message->peer_address));
}

bool c_network_message_peer_remove::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_peer_remove *message = static_cast<s_network_message_peer_remove *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 310, message_storage_size==sizeof(struct s_network_message_peer_remove));

	packet->read_identifier("peer-remove");
	message->session_type = (word)packet->read_integer("session-type", k_network_session_type_bits);
	message->peer_index = (short)packet->read_integer("peer-index", k_network_machine_index_bits);
	packet->read_raw_data("peer-address", message->peer_address.data, sizeof(message->peer_address));
	message_success = !packet->error_occurred();
	message_success = message_success && message->session_type >= 0 && message->session_type < k_network_session_type_count;
	message_success = message_success && message->peer_index >= 0 && message->peer_index < k_network_maximum_machines_per_session;

	return message_success;
}

void c_network_message_session_update::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_session_update const *message = static_cast<s_network_message_session_update const *>(message_storage);
	long updated_peer_index;
	long updated_player_index;

	match_assert(THIS_FILE, 334, message_storage_size==sizeof(struct s_network_message_session_update));
	match_assert(THIS_FILE, 335, message->peer_update_count>=0 && message->peer_update_count<=k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 336, message->player_update_count>=0 && message->player_update_count<=k_network_maximum_players_per_session);

	packet->write_identifier("session-update");
	packet->write_integer("session-type", message->session_type, k_network_session_type_bits);
	packet->write_bool("complete-update", message->complete_update);
	packet->write_integer("update-number", message->update_number, SIZEOF_BITS(dword));
	packet->write_integer("peer-count", message->peer_update_count, k_network_peer_count_bits);
	packet->write_integer("player-count", message->player_update_count, k_network_player_count_bits);

	for (updated_peer_index = 0; updated_peer_index < message->peer_update_count; updated_peer_index++)
	{
		s_network_message_session_update_peer const *peer = &message->peer_updates[updated_peer_index];

		match_assert(THIS_FILE, 349, peer->peer_index>=0 && peer->peer_index<k_network_maximum_machines_per_session);

		packet->write_integer("peer-index", peer->peer_index, k_network_machine_index_bits);
		packet->write_raw_data("peer-address", peer->peer_address.data, sizeof(peer->peer_address));
		packet->write_string_wchar("peer-name", peer->peer_name, NUMBEROF(peer->peer_name));
	}

	for (updated_player_index = 0; updated_player_index < message->player_update_count; updated_player_index++)
	{
		s_network_message_session_update_player const *player = &message->player_updates[updated_player_index];

		match_assert(THIS_FILE, 359, player->player_index>=0 && player->player_index<k_network_maximum_players_per_session);

		packet->write_integer("player-index", player->player_index, k_network_player_index_bits);
	}
}

bool c_network_message_session_update::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_session_update *message = static_cast<s_network_message_session_update *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 377, message_storage_size==sizeof(struct s_network_message_session_update));

	packet->read_identifier("session-update");
	message->session_type = (word)packet->read_integer("session-type", k_network_session_type_bits);
	message->complete_update = packet->read_bool("complete-update");
	message->update_number = packet->read_integer("update-number", SIZEOF_BITS(dword));
	message->peer_update_count = (short)packet->read_integer("peer-count", k_network_peer_count_bits);
	message->player_update_count = (short)packet->read_integer("player-count", k_network_player_count_bits);

	if (message->peer_update_count >= 0 && message->peer_update_count <= k_network_maximum_machines_per_session
		&& message->player_update_count >= 0 && message->player_update_count <= k_network_maximum_players_per_session)
	{
		long updated_peer_index;
		long updated_player_index;

		for (updated_peer_index = 0; updated_peer_index < message->peer_update_count; updated_peer_index++)
		{
			s_network_message_session_update_peer *peer = &message->peer_updates[updated_peer_index];

			peer->peer_index = (short)packet->read_integer("peer-index", k_network_machine_index_bits);
			packet->read_raw_data("peer-address", peer->peer_address.data, sizeof(peer->peer_address));
			packet->read_string_wchar("peer-name", peer->peer_name, NUMBEROF(peer->peer_name));

			message_success = message_success && peer->peer_index >= 0 && peer->peer_index < k_network_maximum_machines_per_session;
		}

		for (updated_player_index = 0; updated_player_index < message->player_update_count; updated_player_index++)
		{
			s_network_message_session_update_player *player = &message->player_updates[updated_player_index];

			player->player_index = (short)packet->read_integer("player-index", k_network_player_index_bits);

			message_success = message_success && player->player_index >= 0 && player->player_index < k_network_maximum_players_per_session;
		}
	}
	else
	{
		message_success = false;
	}

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->session_type >= 0 && message->session_type < k_network_session_type_count;

	return message_success;
}

void c_network_message_test::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_test const *message = static_cast<s_network_message_test const *>(message_storage);

	match_assert(THIS_FILE, 436, message_storage_size==sizeof(struct s_network_message_test));

	packet->write_identifier("test");
	packet->write_bool("in-sequence", message->in_sequence);
	packet->write_integer("id", message->identifier, k_network_test_identifier_bits);
}

bool c_network_message_test::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_test *message = static_cast<s_network_message_test *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 453, message_storage_size==sizeof(struct s_network_message_test));

	packet->read_identifier("test");
	message->in_sequence = packet->read_bool("in-sequence");
	message->identifier = packet->read_integer("id", k_network_test_identifier_bits);
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_raw_data::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_raw_data const *message = static_cast<s_network_message_raw_data const *>(message_storage);

	match_assert(THIS_FILE, 472, message_storage_size<=sizeof(struct s_network_message_raw_data));
	match_assert(THIS_FILE, 473, message_storage_size == (long) (message->header.raw_message_size + sizeof(s_network_message_raw_data_header)));

	packet->write_identifier("raw-data");
	packet->write_integer("type", message->header.raw_message_type, k_network_raw_message_type_bits);
	packet->write_integer("size", message->header.raw_message_size, k_network_raw_message_size_bits);
	packet->write_raw_data("data", message->data, message->header.raw_message_size);
}

bool c_network_message_raw_data::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_raw_data *message = static_cast<s_network_message_raw_data *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 492, message_storage_size<=sizeof(struct s_network_message_raw_data));

	packet->read_identifier("raw-data");
	message->header.raw_message_type = packet->read_integer("type", k_network_raw_message_type_bits);
	message->header.raw_message_size = packet->read_integer("size", k_network_raw_message_size_bits);

	if (message->header.raw_message_size + sizeof(s_network_message_raw_data_header) == message_storage_size
		&& message->header.raw_message_size <= sizeof(message->data))
	{
		packet->read_raw_data("data", message->data, message->header.raw_message_size);
	}
	else
	{
		message_success = false;
	}

	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void network_message_types_register_session(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 519, message_collection);

	message_collection->register_message_type(
		_network_message_join_request,
		"join-request",
		0,
		sizeof(s_network_message_join_request),
		c_network_message_join_request::encode,
		c_network_message_join_request::decode);
	message_collection->register_message_type(
		_network_message_join_refuse,
		"join-refuse",
		0,
		sizeof(s_network_message_join_refuse),
		c_network_message_join_refuse::encode,
		c_network_message_join_refuse::decode);
	message_collection->register_message_type(
		_network_message_leave_session,
		"leave-session",
		0,
		sizeof(s_network_message_leave_session),
		c_network_message_leave_session::encode,
		c_network_message_leave_session::decode);
	message_collection->register_message_type(
		_network_message_leave_acknowledge,
		"leave-acknowledge",
		0,
		sizeof(s_network_message_leave_acknowledge),
		c_network_message_leave_acknowledge::encode,
		c_network_message_leave_acknowledge::decode);
	message_collection->register_message_type(
		_network_message_peer_add,
		"peer-add",
		0,
		sizeof(s_network_message_peer_add),
		c_network_message_peer_add::encode,
		c_network_message_peer_add::decode);
	message_collection->register_message_type(
		_network_message_peer_remove,
		"peer-remove",
		0,
		sizeof(s_network_message_peer_remove),
		c_network_message_peer_remove::encode,
		c_network_message_peer_remove::decode);
	message_collection->register_message_type(
		_network_message_session_update,
		"session-update",
		0,
		sizeof(s_network_message_session_update),
		c_network_message_session_update::encode,
		c_network_message_session_update::decode);
	message_collection->register_message_type(
		_network_message_test,
		"test",
		0,
		sizeof(s_network_message_test),
		c_network_message_test::encode,
		c_network_message_test::decode);
	message_collection->register_message_type(
		_network_message_raw_data,
		"raw-data",
		FLAG(_network_message_type_variable_length_bit),
		sizeof(s_network_message_raw_data),
		c_network_message_raw_data::encode,
		c_network_message_raw_data::decode);
}

char const *network_message_join_refuse_get_reason_string(long join_refuse_reason)
{
	char const *reason_string = "<unknown>";

	switch (join_refuse_reason)
	{
	case _network_join_refuse_reason_none:
		reason_string = "no-reason-given";
		break;

	case _network_join_refuse_reason_session_not_found:
		reason_string = "not-found";
		break;

	case _network_join_refuse_reason_session_full:
		reason_string = "session-full";
		break;

	case _network_join_refuse_reason_address_decode_failed:
		reason_string = "address-failed";
		break;

	case _network_join_refuse_reason_already_present:
		reason_string = "already-present";
		break;

	case _network_join_refuse_reason_too_many_observers:
		reason_string = "too-many-observers";
		break;
	}

	return reason_string;
}
