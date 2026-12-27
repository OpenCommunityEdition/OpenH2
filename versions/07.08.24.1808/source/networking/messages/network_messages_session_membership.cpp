/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "input/controllers.h"
#include "memory/bitstream.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_session_membership.h"
#include "networking/network_game_definitions.h"
#include "networking/transport/transport.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\messages\\network_messages_session_membership.cpp"

enum
{
	k_network_session_peer_index_bits = 5,
	k_network_session_player_index_bits = 4,
	k_network_session_player_flags_bits = 1,
	k_network_session_peer_user_index_bits = 2,
	k_network_session_controller_index_bits = 2,
	k_network_session_peer_count_bits = 5,
	k_network_session_player_count_bits = 5,
	k_network_player_update_type_bits = 2,
	k_network_session_map_status_bits = 3,
	k_network_session_map_progress_bits = 7,
	k_network_nat_type_bits = 2,
	k_network_session_peer_connectivity_mask_bits = 17,
	k_network_session_peer_connectivity_latency_bits = 11,
	k_network_session_peer_connectivity_latency_maximum = 2000,
	k_network_session_xuid_count_bits = 5
};

/* ---------- macros */

#ifndef _countof
#define _countof(array) (sizeof(array) / sizeof(array[0]))
#endif

/* ---------- types */

class c_network_message_membership_update
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_virtual_couch_update
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_virtual_couch_request
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_peer_properties
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_delegate_leadership
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_boot_machine
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_player_add
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_player_refuse
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_player_remove
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_player_properties
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- public code */

void c_network_message_membership_update::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_membership_update const *message = static_cast<s_network_message_membership_update const *>(message_storage);
	long peer_index;
	long player_index;

	match_assert(THIS_FILE, 49, message_storage_size==sizeof(struct s_network_message_membership_update));
	match_assert(THIS_FILE, 50, message->peer_update_count>=0 && message->peer_update_count<=2*k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 51, message->player_update_count>=0 && message->player_update_count<=2*k_network_maximum_players_per_session);

	packet->push_structure("membership-update", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("update-number", message->update_number, SIZEOF_BITS(unsigned long));
	if (message->incremental_update_number == NONE)
	{
		packet->write_bool("complete-update", true);
		packet->write_bool("server-xuid-valid", message->server_xuid_valid);
		if (message->server_xuid_valid)
		{
			packet->write_raw_data("server-xuid", &message->server_xuid, SIZEOF_BITS(message->server_xuid));
		}
	}
	else
	{
		packet->write_bool("complete-update", false);
		packet->write_integer("incremental-update-number", message->incremental_update_number, SIZEOF_BITS(unsigned long));
	}
	packet->write_integer("peer-count", message->peer_update_count, k_network_session_peer_count_bits);
	packet->write_integer("player-count", message->player_update_count, k_network_session_player_count_bits);

	for (peer_index = 0; peer_index < message->peer_update_count; peer_index++)
	{
		s_network_message_membership_update_peer const *peer = &message->peer_updates[peer_index];

		if (peer->old_peer_index == NONE)
		{
			packet->write_bool("old-peer-exists", false);
		}
		else
		{
			match_assert(THIS_FILE, 83, peer->old_peer_index>=0 && peer->old_peer_index<k_network_maximum_machines_per_session);
			packet->write_bool("old-peer-exists", true);
			packet->write_integer("old-peer-index", peer->old_peer_index, k_network_session_peer_index_bits);
		}

		if (peer->new_peer_index == NONE)
		{
			packet->write_bool("new-peer-exists", false);
		}
		else
		{
			match_assert(THIS_FILE, 94, peer->new_peer_index>=0 && peer->new_peer_index<k_network_maximum_machines_per_session);
			packet->write_bool("new-peer-exists", true);
			packet->write_integer("new-peer-index", peer->new_peer_index, k_network_session_peer_index_bits);
		}

		packet->write_secure_address("peer-address", &peer->peer_address);
		packet->write_bool("peer-properties-updated", peer->peer_properties_updated);
		if (peer->peer_properties_updated)
		{
			packet->write_bool("peer-in-session", peer->peer_in_session);
			packet->write_bool("peer-name-updated", peer->properties_update.peer_name_updated);
			if (peer->properties_update.peer_name_updated)
			{
				packet->write_string_wchar("peer-name", peer->properties_update.peer_name, NUMBEROF(peer->properties_update.peer_name));
				packet->write_string_wchar("peer-session-name", peer->properties_update.peer_session_name, NUMBEROF(peer->properties_update.peer_session_name));
			}

			packet->write_bool("peer-map-updated", peer->properties_update.peer_map_updated);
			if (peer->properties_update.peer_map_updated)
			{
				packet->write_integer("peer-map-status", peer->properties_update.peer_map_status, k_network_session_map_status_bits);
				packet->write_integer("peer-map-progress-percentage", peer->properties_update.peer_map_progress_percentage, k_network_session_map_progress_bits);
			}

			packet->write_bool("peer-connection-updated", peer->properties_update.peer_connection_updated);
			if (peer->properties_update.peer_connection_updated)
			{
				packet->write_raw_data("estimated-downstream-bandwidth-bps", &peer->properties_update.estimated_downstream_bandwidth_bps, SIZEOF_BITS(peer->properties_update.estimated_downstream_bandwidth_bps));
				packet->write_raw_data("estimated-upstream-bandwidth-bps", &peer->properties_update.estimated_upstream_bandwidth_bps, SIZEOF_BITS(peer->properties_update.estimated_upstream_bandwidth_bps));
				packet->write_integer("nat-type", peer->properties_update.nat_type, k_network_nat_type_bits);
				packet->write_integer("peer-connectivity-mask", peer->properties_update.connectivity.connectivity_mask, k_network_session_peer_connectivity_mask_bits);
				packet->write_integer("peer-latency-min", peer->properties_update.connectivity.latency_minimum_msec, k_network_session_peer_connectivity_latency_bits);
				packet->write_integer("peer-latency-est", peer->properties_update.connectivity.latency_estimate_msec, k_network_session_peer_connectivity_latency_bits);
				packet->write_integer("peer-latency-max", peer->properties_update.connectivity.latency_maximum_msec, k_network_session_peer_connectivity_latency_bits);
			}
		}
	}

	for (player_index = 0; player_index < message->player_update_count; player_index++)
	{
		s_network_message_membership_update_player const *player = &message->player_updates[player_index];

		match_assert(THIS_FILE, 139, player->player_index>=0 && player->player_index<k_network_maximum_players_per_session);
		match_assert(THIS_FILE, 140, player->player_update_type>=0 && player->player_update_type<k_network_player_update_type_count);

		packet->write_integer("player-index", player->player_index, k_network_session_player_index_bits);
		packet->write_integer("update-type", player->player_update_type, k_network_player_update_type_bits);
		if (player->player_update_type == _network_player_update_type_set)
		{
			packet->write_raw_data("identifier", &player->player_identifier, SIZEOF_BITS(player->player_identifier));
			packet->write_integer("peer-index", player->peer_index, k_network_session_peer_index_bits);
			packet->write_integer("peer-user-index", player->peer_user_index, k_network_session_peer_user_index_bits);
			packet->write_integer("player-flags", player->player_flags, k_network_session_player_flags_bits);
		}
		packet->write_bool("properties-valid", player->player_properties_updated);
		if (player->player_properties_updated)
		{
			packet->write_integer("controller-index", player->controller_index, k_network_session_controller_index_bits);
			player_configuration_encode(packet, &player->desired_player_data);
			player_configuration_encode(packet, &player->current_player_data);
			packet->write_integer("player-voice", player->player_voice_settings, SIZEOF_BITS(unsigned long));
			packet->write_integer("player-text-chat", player->player_text_chat, SIZEOF_BITS(unsigned long));
		}
	}

	packet->write_bool("leader-updated", message->leader_updated);
	if (message->leader_updated)
	{
		packet->write_integer("leader-peer_index", message->leader_peer_index, k_network_session_peer_index_bits);
	}
	packet->write_bool("virtual-couch-host-updated", message->virtual_couch_host_updated);
	if (message->virtual_couch_host_updated)
	{
		packet->write_integer("virtual-couch-host-peer-index", message->virtual_couch_host_peer_index, k_network_session_peer_index_bits);
	}
	packet->pop_structure("membership-update", NONE);
}

bool c_network_message_membership_update::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_membership_update *message = static_cast<s_network_message_membership_update *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 196, message_storage_size==sizeof(struct s_network_message_membership_update));

	packet->push_structure("membership-update", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->update_number = static_cast<long>(packet->read_integer("update-number", SIZEOF_BITS(unsigned long)));
	if (packet->read_bool("complete-update"))
	{
		message->incremental_update_number = NONE;
		message->server_xuid_valid = packet->read_bool("server-xuid-valid");
		if (message->server_xuid_valid)
		{
			packet->read_raw_data("server-xuid", &message->server_xuid, SIZEOF_BITS(message->server_xuid));
		}
	}
	else
	{
		message->incremental_update_number = static_cast<long>(packet->read_integer("incremental-update-number", SIZEOF_BITS(unsigned long)));
	}
	message->peer_update_count = static_cast<short>(packet->read_integer("peer-count", k_network_session_peer_count_bits));
	message->player_update_count = static_cast<short>(packet->read_integer("player-count", k_network_session_player_count_bits));

	if (message->peer_update_count >= 0 && message->peer_update_count <= 2 * k_network_maximum_machines_per_session
		&& message->player_update_count >= 0 && message->player_update_count <= 2 * k_network_maximum_players_per_session)
	{
		long peer_index;
		long player_index;

		for (peer_index = 0; peer_index < message->peer_update_count; peer_index++)
		{
			s_network_message_membership_update_peer *peer = &message->peer_updates[peer_index];

			if (packet->read_bool("old-peer-exists"))
			{
				peer->old_peer_index = static_cast<short>(packet->read_integer("old-peer-index", k_network_session_peer_index_bits));
				message_success = message_success && peer->old_peer_index >= 0 && peer->old_peer_index < k_network_maximum_machines_per_session;
			}
			else
			{
				peer->old_peer_index = NONE;
			}

			if (packet->read_bool("new-peer-exists"))
			{
				peer->new_peer_index = static_cast<short>(packet->read_integer("new-peer-index", k_network_session_peer_index_bits));
				message_success = message_success && peer->new_peer_index >= 0 && peer->new_peer_index < k_network_maximum_machines_per_session;
			}
			else
			{
				peer->new_peer_index = NONE;
			}

			message_success = message_success && (peer->old_peer_index != NONE || peer->new_peer_index != NONE);
			packet->read_secure_address("peer-address", &peer->peer_address);
			peer->peer_properties_updated = packet->read_bool("peer-properties-updated");
			if (peer->peer_properties_updated)
			{
				peer->peer_in_session = packet->read_bool("peer-in-session");
				peer->properties_update.peer_name_updated = packet->read_bool("peer-name-updated");
				if (peer->properties_update.peer_name_updated)
				{
					packet->read_string_wchar("peer-name", peer->properties_update.peer_name, NUMBEROF(peer->properties_update.peer_name));
					packet->read_string_wchar("peer-session-name", peer->properties_update.peer_session_name, NUMBEROF(peer->properties_update.peer_session_name));
				}

				peer->properties_update.peer_map_updated = packet->read_bool("peer-map-updated");
				if (peer->properties_update.peer_map_updated)
				{
					peer->properties_update.peer_map_status = static_cast<e_network_session_map_status>(packet->read_integer("peer-map-status", k_network_session_map_status_bits));
					peer->properties_update.peer_map_progress_percentage = static_cast<long>(packet->read_integer("peer-map-progress-percentage", k_network_session_map_progress_bits));
					message_success = message_success && peer->properties_update.peer_map_status >= 0 && peer->properties_update.peer_map_status < k_network_session_map_status_count;
					message_success = message_success && IN_RANGE_INCLUSIVE(peer->properties_update.peer_map_progress_percentage, 0, 100);
				}

				peer->properties_update.peer_connection_updated = packet->read_bool("peer-connection-updated");
				if (peer->properties_update.peer_connection_updated)
				{
					packet->read_raw_data("estimated-downstream-bandwidth-bps", &peer->properties_update.estimated_downstream_bandwidth_bps, SIZEOF_BITS(peer->properties_update.estimated_downstream_bandwidth_bps));
					packet->read_raw_data("estimated-upstream-bandwidth-bps", &peer->properties_update.estimated_upstream_bandwidth_bps, SIZEOF_BITS(peer->properties_update.estimated_upstream_bandwidth_bps));
					peer->properties_update.nat_type = static_cast<e_online_nat_type>(packet->read_integer("nat-type", k_network_nat_type_bits));
					peer->properties_update.connectivity.connectivity_mask = packet->read_integer("peer-connectivity-mask", k_network_session_peer_connectivity_mask_bits);
					peer->properties_update.connectivity.latency_minimum_msec = static_cast<long>(packet->read_integer("peer-latency-min", k_network_session_peer_connectivity_latency_bits));
					peer->properties_update.connectivity.latency_estimate_msec = static_cast<long>(packet->read_integer("peer-latency-est", k_network_session_peer_connectivity_latency_bits));
					peer->properties_update.connectivity.latency_maximum_msec = static_cast<long>(packet->read_integer("peer-latency-max", k_network_session_peer_connectivity_latency_bits));
					message_success = message_success && IN_RANGE_INCLUSIVE(peer->properties_update.connectivity.latency_minimum_msec, 0, k_network_session_peer_connectivity_latency_maximum);
					message_success = message_success && IN_RANGE_INCLUSIVE(peer->properties_update.connectivity.latency_estimate_msec, 0, k_network_session_peer_connectivity_latency_maximum);
					message_success = message_success && IN_RANGE_INCLUSIVE(peer->properties_update.connectivity.latency_maximum_msec, 0, k_network_session_peer_connectivity_latency_maximum);
				}
			}
		}

		for (player_index = 0; player_index < message->player_update_count; player_index++)
		{
			s_network_message_membership_update_player *player = &message->player_updates[player_index];

			player->player_index = static_cast<short>(packet->read_integer("player-index", k_network_session_player_index_bits));
			player->player_update_type = static_cast<short>(packet->read_integer("update-type", k_network_player_update_type_bits));
			message_success = message_success && player->player_index >= 0 && player->player_index < k_network_maximum_players_per_session;
			message_success = message_success && player->player_update_type >= 0 && player->player_update_type < k_network_player_update_type_count;
			if (player->player_update_type == _network_player_update_type_set)
			{
				packet->read_raw_data("identifier", &player->player_identifier, SIZEOF_BITS(player->player_identifier));
				player->peer_index = static_cast<short>(packet->read_integer("peer-index", k_network_session_peer_index_bits));
				player->peer_user_index = static_cast<short>(packet->read_integer("peer-user-index", k_network_session_peer_user_index_bits));
				player->player_flags = static_cast<word>(packet->read_integer("player-flags", k_network_session_player_flags_bits));
				message_success = message_success && player->peer_index >= 0 && player->peer_index < k_network_maximum_machines_per_session;
				message_success = message_success && player->peer_user_index >= 0 && player->peer_user_index < k_number_of_users;
			}
			player->player_properties_updated = packet->read_bool("properties-valid");
			if (player->player_properties_updated)
			{
				player->controller_index = static_cast<e_controller_index>(packet->read_integer("controller-index", k_network_session_controller_index_bits));
				message_success = message_success && player->controller_index >= 0 && player->controller_index < k_number_of_controllers;
				bool decode_success = player_configuration_decode(packet, &player->desired_player_data);
				message_success = message_success && decode_success;
				decode_success = player_configuration_decode(packet, &player->current_player_data);
				message_success = message_success && decode_success;
				player->player_voice_settings = packet->read_integer("player-voice", SIZEOF_BITS(unsigned long));
				player->player_text_chat = packet->read_integer("player-text-chat", SIZEOF_BITS(unsigned long));
			}
		}
	}
	else
	{
		message_success = false;
	}

	message->leader_updated = packet->read_bool("leader-updated");
	if (message->leader_updated)
	{
		message->leader_peer_index = static_cast<long>(packet->read_integer("leader-peer_index", k_network_session_peer_index_bits));
	}
	message->virtual_couch_host_updated = packet->read_bool("virtual-couch-host-updated");
	if (message->virtual_couch_host_updated)
	{
		message->virtual_couch_host_peer_index = static_cast<long>(packet->read_integer("virtual-couch-host-peer-index", k_network_session_peer_index_bits));
	}
	packet->pop_structure("membership-update", NONE);
	message_success = message_success && !packet->error_occurred();
	message_success = message_success && (message->incremental_update_number == NONE || message->incremental_update_number < message->update_number);

	return message_success;
}

void c_network_message_virtual_couch_update::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_virtual_couch_update const *message = static_cast<s_network_message_virtual_couch_update const *>(message_storage);

	match_assert(THIS_FILE, 378, message_storage_size==sizeof(struct s_network_message_virtual_couch_update));
	match_assert(THIS_FILE, 379, message->xuid_count>=0 && message->xuid_count<=_countof(message->xuids));

	packet->push_structure("virtual-couch-update", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("update-number", message->update_number, SIZEOF_BITS(unsigned long));
	if (message->incremental_update_number == NONE)
	{
		packet->write_bool("complete-update", true);
	}
	else
	{
		packet->write_bool("complete-update", false);
		packet->write_integer("incremental-update-number", message->incremental_update_number, SIZEOF_BITS(unsigned long));
	}
	packet->write_bool("exists", message->exists);
	if (message->exists)
	{
		packet->write_bool("session-info-updated", message->session_info_updated);
		if (message->session_info_updated)
		{
			packet->write_raw_data("xsession-info", &message->xsession_info, SIZEOF_BITS(message->xsession_info));
		}
		packet->write_bool("xuids-updated", message->xuids_updated);
		if (message->xuids_updated)
		{
			packet->write_integer("xuid-count", message->xuid_count, k_network_session_xuid_count_bits);
			for (long xuid_index = 0; xuid_index < message->xuid_count; xuid_index++)
			{
				packet->write_raw_data("xuid", &message->xuids[xuid_index], SIZEOF_BITS(message->xuids[xuid_index]));
			}
		}
	}
	packet->pop_structure("virtual-couch-update", NONE);
}

bool c_network_message_virtual_couch_update::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_virtual_couch_update *message = static_cast<s_network_message_virtual_couch_update *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 426, message_storage_size==sizeof(struct s_network_message_virtual_couch_update));

	csmemset(message, 0, sizeof(*message));
	packet->push_structure("virtual-couch-update", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->update_number = static_cast<long>(packet->read_integer("update-number", SIZEOF_BITS(unsigned long)));
	if (packet->read_bool("complete-update"))
	{
		message->incremental_update_number = NONE;
	}
	else
	{
		message->incremental_update_number = static_cast<long>(packet->read_integer("incremental-update-number", SIZEOF_BITS(unsigned long)));
	}
	message->exists = packet->read_bool("exists");
	if (message->exists)
	{
		message->session_info_updated = packet->read_bool("session-info-updated");
		if (message->session_info_updated)
		{
			packet->read_raw_data("xsession-info", &message->xsession_info, SIZEOF_BITS(message->xsession_info));
		}
		message->xuids_updated = packet->read_bool("xuids-updated");
		if (message->xuids_updated)
		{
			message->xuid_count = static_cast<short>(packet->read_integer("xuid-count", k_network_session_xuid_count_bits));
			message_success = message_success && message->xuid_count >= 0 && message->xuid_count <= k_network_maximum_players_per_session;
			if (message_success)
			{
				for (long xuid_index = 0; xuid_index < message->xuid_count; xuid_index++)
				{
					packet->read_raw_data("xuid", &message->xuids[xuid_index], SIZEOF_BITS(message->xuids[xuid_index]));
				}
			}
		}
	}
	packet->pop_structure("virtual-couch-update", NONE);
	message_success = message_success && !packet->error_occurred();
	message_success = message_success && (message->incremental_update_number == NONE || message->incremental_update_number < message->update_number);

	return message_success;
}

void c_network_message_virtual_couch_request::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_virtual_couch_request const *message = static_cast<s_network_message_virtual_couch_request const *>(message_storage);

	match_assert(THIS_FILE, 483, message_storage_size==sizeof(struct s_network_message_virtual_couch_request));
	match_assert(THIS_FILE, 484, message->xuid_count>=0 && message->xuid_count<=_countof(message->xuids));
	match_assert(THIS_FILE, 485, message->exists||(!message->session_info_valid && !message->xuids_valid));

	packet->push_structure("virtual-couch-request", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_bool("exists", message->exists);
	if (message->exists)
	{
		packet->write_bool("session-info-valid", message->session_info_valid);
		if (message->session_info_valid)
		{
			packet->write_raw_data("xsession-info", &message->xsession_info, SIZEOF_BITS(message->xsession_info));
		}
		packet->write_bool("xuids-valid", message->xuids_valid);
		if (message->xuids_valid)
		{
			packet->write_integer("xuid-count", message->xuid_count, k_network_session_xuid_count_bits);
			for (long xuid_index = 0; xuid_index < message->xuid_count; xuid_index++)
			{
				packet->write_raw_data("xuid", &message->xuids[xuid_index], SIZEOF_BITS(message->xuids[xuid_index]));
			}
		}
	}
	packet->pop_structure("virtual-couch-request", NONE);
}

bool c_network_message_virtual_couch_request::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_virtual_couch_request *message = static_cast<s_network_message_virtual_couch_request *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 522, message_storage_size==sizeof(struct s_network_message_virtual_couch_request));

	csmemset(message, 0, sizeof(*message));
	packet->push_structure("virtual-couch-request", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->exists = packet->read_bool("exists");
	if (message->exists)
	{
		message->session_info_valid = packet->read_bool("session-info-valid");
		if (message->session_info_valid)
		{
			packet->read_raw_data("xsession-info", &message->xsession_info, SIZEOF_BITS(message->xsession_info));
		}
		message->xuids_valid = packet->read_bool("xuids-valid");
		if (message->xuids_valid)
		{
			message->xuid_count = static_cast<short>(packet->read_integer("xuid-count", k_network_session_xuid_count_bits));
			message_success = message_success && message->xuid_count >= 0 && message->xuid_count <= k_network_maximum_players_per_session;
			if (message_success)
			{
				for (long xuid_index = 0; xuid_index < message->xuid_count; xuid_index++)
				{
					packet->read_raw_data("xuid", &message->xuids[xuid_index], SIZEOF_BITS(message->xuids[xuid_index]));
				}
			}
		}
	}
	packet->pop_structure("virtual-couch-request", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_peer_properties::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_peer_properties const *message = static_cast<s_network_message_peer_properties const *>(message_storage);

	match_assert(THIS_FILE, 568, message_storage_size==sizeof(struct s_network_message_peer_properties));

	packet->push_structure("peer-properties", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_string_wchar("peer-name", message->properties.peer_name, NUMBEROF(message->properties.peer_name));
	packet->write_string_wchar("peer-session-name", message->properties.peer_session_name, NUMBEROF(message->properties.peer_session_name));
	packet->write_integer("peer-map-status", message->properties.peer_map_status, k_network_session_map_status_bits);
	packet->write_integer("peer-map-progress-percentage", message->properties.peer_map_progress_percentage, k_network_session_map_progress_bits);
	packet->write_raw_data("estimated-downstream-bandwidth_bps", &message->properties.estimated_downstream_bandwidth_bps, SIZEOF_BITS(message->properties.estimated_downstream_bandwidth_bps));
	packet->write_raw_data("estimated-upstream-bandwidth_bps", &message->properties.estimated_upstream_bandwidth_bps, SIZEOF_BITS(message->properties.estimated_upstream_bandwidth_bps));
	packet->write_integer("nat-type", message->properties.nat_type, k_network_nat_type_bits);
	packet->write_integer("peer-connectivity-mask", message->properties.connectivity.connectivity_mask, k_network_session_peer_connectivity_mask_bits);
	packet->write_integer("peer-latency-min", message->properties.connectivity.latency_minimum_msec, k_network_session_peer_connectivity_latency_bits);
	packet->write_integer("peer-latency-est", message->properties.connectivity.latency_estimate_msec, k_network_session_peer_connectivity_latency_bits);
	packet->write_integer("peer-latency-max", message->properties.connectivity.latency_maximum_msec, k_network_session_peer_connectivity_latency_bits);
	packet->pop_structure("peer-properties", NONE);
}

bool c_network_message_peer_properties::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_peer_properties *message = static_cast<s_network_message_peer_properties *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 598, message_storage_size==sizeof(struct s_network_message_peer_properties));

	packet->push_structure("peer-properties", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->read_string_wchar("peer-name", message->properties.peer_name, NUMBEROF(message->properties.peer_name));
	packet->read_string_wchar("peer-session-name", message->properties.peer_session_name, NUMBEROF(message->properties.peer_session_name));
	message->properties.peer_map_status = static_cast<e_network_session_map_status>(packet->read_integer("peer-map-status", k_network_session_map_status_bits));
	message->properties.peer_map_progress_percentage = static_cast<long>(packet->read_integer("peer-map-progress-percentage", k_network_session_map_progress_bits));
	packet->read_raw_data("estimated-downstream-bandwidth_bps", &message->properties.estimated_downstream_bandwidth_bps, SIZEOF_BITS(message->properties.estimated_downstream_bandwidth_bps));
	packet->read_raw_data("estimated-upstream-bandwidth_bps", &message->properties.estimated_upstream_bandwidth_bps, SIZEOF_BITS(message->properties.estimated_upstream_bandwidth_bps));
	message->properties.nat_type = static_cast<e_online_nat_type>(packet->read_integer("nat-type", k_network_nat_type_bits));
	message->properties.connectivity.connectivity_mask = packet->read_integer("peer-connectivity-mask", k_network_session_peer_connectivity_mask_bits);
	message->properties.connectivity.latency_minimum_msec = static_cast<long>(packet->read_integer("peer-latency-min", k_network_session_peer_connectivity_latency_bits));
	message->properties.connectivity.latency_estimate_msec = static_cast<long>(packet->read_integer("peer-latency-est", k_network_session_peer_connectivity_latency_bits));
	message->properties.connectivity.latency_maximum_msec = static_cast<long>(packet->read_integer("peer-latency-max", k_network_session_peer_connectivity_latency_bits));
	packet->pop_structure("peer-properties", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->properties.peer_map_status >= 0 && message->properties.peer_map_status < k_network_session_map_status_count;
	message_success = message_success && IN_RANGE_INCLUSIVE(message->properties.peer_map_progress_percentage, 0, 100);

	return message_success;
}

void c_network_message_delegate_leadership::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_delegate_leadership const *message = static_cast<s_network_message_delegate_leadership const *>(message_storage);

	match_assert(THIS_FILE, 633, message_storage_size==sizeof(struct s_network_message_delegate_leadership));

	packet->push_structure("delegate-leadership", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_secure_address("desired-leader-address", &message->desired_leader_address);
	packet->pop_structure("delegate-leadership", NONE);
}

bool c_network_message_delegate_leadership::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_delegate_leadership *message = static_cast<s_network_message_delegate_leadership *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 653, message_storage_size==sizeof(struct s_network_message_delegate_leadership));

	packet->push_structure("delegate-leadership", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->read_secure_address("desired-leader-address", &message->desired_leader_address);
	packet->pop_structure("delegate-leadership", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_boot_machine::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_boot_machine const *message = static_cast<s_network_message_boot_machine const *>(message_storage);

	match_assert(THIS_FILE, 675, message_storage_size==sizeof(struct s_network_message_boot_machine));

	packet->push_structure("boot-machine", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_secure_address("boot-peer-address", &message->boot_peer_address);
	packet->pop_structure("boot-machine", NONE);
}

bool c_network_message_boot_machine::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_boot_machine *message = static_cast<s_network_message_boot_machine *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 694, message_storage_size==sizeof(struct s_network_message_boot_machine));

	packet->push_structure("boot-machine", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->read_secure_address("boot-peer-address", &message->boot_peer_address);
	packet->pop_structure("boot-machine", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void c_network_message_player_add::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_player_add const *message = static_cast<s_network_message_player_add const *>(message_storage);

	match_assert(THIS_FILE, 716, message_storage_size==sizeof(struct s_network_message_player_add));
	match_assert(THIS_FILE, 717, message->user_index>=0 && message->user_index<k_number_of_users);
	match_assert(THIS_FILE, 718, message->controller_index>=0 && message->controller_index<k_number_of_controllers);

	packet->push_structure("player-add", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("user-index", message->user_index, k_network_session_peer_user_index_bits);
	packet->write_raw_data("player-identifier", &message->player_identifier, SIZEOF_BITS(message->player_identifier));
	packet->write_integer("player-flags", message->player_flags, k_network_session_player_flags_bits);
	packet->write_integer("controller-index", message->controller_index, k_network_session_controller_index_bits);
	player_configuration_encode(packet, &message->player_data);
	packet->write_integer("player-voice", message->player_voice_settings, SIZEOF_BITS(unsigned long));
	packet->write_integer("player-text-chat", message->player_text_chat, SIZEOF_BITS(unsigned long));
	packet->pop_structure("player-add", NONE);
}

bool c_network_message_player_add::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_player_add *message = static_cast<s_network_message_player_add *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 745, message_storage_size==sizeof(struct s_network_message_player_add));

	packet->push_structure("player-add", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->user_index = static_cast<long>(packet->read_integer("user-index", k_network_session_peer_user_index_bits));
	packet->read_raw_data("player-identifier", &message->player_identifier, SIZEOF_BITS(message->player_identifier));
	message->player_flags = static_cast<word>(packet->read_integer("player-flags", k_network_session_player_flags_bits));
	message->controller_index = static_cast<e_controller_index>(packet->read_integer("controller-index", k_network_session_controller_index_bits));
	message_success = message_success && player_configuration_decode(packet, &message->player_data);
	message->player_voice_settings = packet->read_integer("player-voice", SIZEOF_BITS(unsigned long));
	message->player_text_chat = packet->read_integer("player-text-chat", SIZEOF_BITS(unsigned long));
	packet->pop_structure("player-add", NONE);
	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->user_index >= 0 && message->user_index < k_number_of_users;
	message_success = message_success && message->controller_index >= 0 && message->controller_index < k_number_of_controllers;

	return message_success;
}

void c_network_message_player_refuse::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_player_refuse const *message = static_cast<s_network_message_player_refuse const *>(message_storage);

	match_assert(THIS_FILE, 777, message_storage_size==sizeof(struct s_network_message_player_refuse));

	packet->push_structure("player-refuse", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("user-index", message->user_index, k_network_session_peer_user_index_bits);
	packet->write_raw_data("player-identifier", &message->player_identifier, SIZEOF_BITS(message->player_identifier));
	packet->pop_structure("player-refuse", NONE);
}

bool c_network_message_player_refuse::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_player_refuse *message = static_cast<s_network_message_player_refuse *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 797, message_storage_size==sizeof(struct s_network_message_player_refuse));

	packet->push_structure("player-refuse", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->user_index = static_cast<long>(packet->read_integer("user-index", k_network_session_peer_user_index_bits));
	packet->read_raw_data("player-identifier", &message->player_identifier, SIZEOF_BITS(message->player_identifier));
	packet->pop_structure("player-refuse", NONE);
	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->user_index >= 0 && message->user_index < k_number_of_users;

	return message_success;
}

void c_network_message_player_remove::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_player_remove const *message = static_cast<s_network_message_player_remove const *>(message_storage);

	match_assert(THIS_FILE, 821, message_storage_size==sizeof(struct s_network_message_player_remove));

	packet->push_structure("player-remove", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("user-index", message->user_index, k_network_session_peer_user_index_bits);
	packet->pop_structure("player-remove", NONE);
}

bool c_network_message_player_remove::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_player_remove *message = static_cast<s_network_message_player_remove *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 840, message_storage_size==sizeof(struct s_network_message_player_remove));

	packet->push_structure("player-remove", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->user_index = static_cast<long>(packet->read_integer("user-index", k_network_session_peer_user_index_bits));
	packet->pop_structure("player-remove", NONE);
	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->user_index >= 0 && message->user_index < k_number_of_users;

	return message_success;
}

void c_network_message_player_properties::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_player_properties const *message = static_cast<s_network_message_player_properties const *>(message_storage);

	match_assert(THIS_FILE, 863, message_storage_size==sizeof(struct s_network_message_player_properties));

	packet->push_structure("player-properties", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("user-index", message->user_index, k_network_session_peer_user_index_bits);
	packet->write_integer("controller-index", message->controller_index, k_network_session_controller_index_bits);
	player_configuration_encode(packet, &message->player_data);
	packet->write_integer("player-voice", message->player_voice_settings, SIZEOF_BITS(unsigned long));
	packet->write_integer("player-text-chat", message->player_text_chat, SIZEOF_BITS(unsigned long));
	packet->pop_structure("player-properties", NONE);
}

bool c_network_message_player_properties::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_player_properties *message = static_cast<s_network_message_player_properties *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 888, message_storage_size==sizeof(struct s_network_message_player_properties));

	packet->push_structure("player-properties", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->user_index = static_cast<long>(packet->read_integer("user-index", k_network_session_peer_user_index_bits));
	message->controller_index = static_cast<e_controller_index>(packet->read_integer("controller-index", k_network_session_controller_index_bits));
	message_success = message_success && player_configuration_decode(packet, &message->player_data);
	message->player_voice_settings = packet->read_integer("player-voice", SIZEOF_BITS(unsigned long));
	message->player_text_chat = packet->read_integer("player-text-chat", SIZEOF_BITS(unsigned long));
	packet->pop_structure("player-properties", NONE);
	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->user_index >= 0 && message->user_index < k_number_of_users;
	message_success = message_success && message->controller_index >= 0 && message->controller_index < k_number_of_controllers;

	return message_success;
}

void network_message_types_register_session_membership(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 914, message_collection);

	message_collection->register_message_type(
		_network_message_membership_update,
		"membership-update",
		0,
		sizeof(s_network_message_membership_update),
		sizeof(s_network_message_membership_update),
		c_network_message_membership_update::encode,
		c_network_message_membership_update::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_virtual_couch_update,
		"virtual-couch-update",
		0,
		sizeof(s_network_message_virtual_couch_update),
		sizeof(s_network_message_virtual_couch_update),
		c_network_message_virtual_couch_update::encode,
		c_network_message_virtual_couch_update::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_virtual_couch_request,
		"virtual-couch-request",
		0,
		sizeof(s_network_message_virtual_couch_request),
		sizeof(s_network_message_virtual_couch_request),
		c_network_message_virtual_couch_request::encode,
		c_network_message_virtual_couch_request::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_peer_properties,
		"peer-properties",
		0,
		sizeof(s_network_message_peer_properties),
		sizeof(s_network_message_peer_properties),
		c_network_message_peer_properties::encode,
		c_network_message_peer_properties::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_delegate_leadership,
		"delegate-leadership",
		0,
		sizeof(s_network_message_delegate_leadership),
		sizeof(s_network_message_delegate_leadership),
		c_network_message_delegate_leadership::encode,
		c_network_message_delegate_leadership::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_boot_machine,
		"boot-machine",
		0,
		sizeof(s_network_message_boot_machine),
		sizeof(s_network_message_boot_machine),
		c_network_message_boot_machine::encode,
		c_network_message_boot_machine::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_player_add,
		"player-add",
		0,
		sizeof(s_network_message_player_add),
		sizeof(s_network_message_player_add),
		c_network_message_player_add::encode,
		c_network_message_player_add::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_player_refuse,
		"player-refuse",
		0,
		sizeof(s_network_message_player_refuse),
		sizeof(s_network_message_player_refuse),
		c_network_message_player_refuse::encode,
		c_network_message_player_refuse::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_player_remove,
		"player-remove",
		0,
		sizeof(s_network_message_player_remove),
		sizeof(s_network_message_player_remove),
		c_network_message_player_remove::encode,
		c_network_message_player_remove::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_player_properties,
		"player-properties",
		0,
		sizeof(s_network_message_player_properties),
		sizeof(s_network_message_player_properties),
		c_network_message_player_properties::encode,
		c_network_message_player_properties::decode,
		NULL);
}
