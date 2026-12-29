/*
NETWORK_SESSION.CPP
*/

/* ---------- headers */

#include <math.h>
#include <new>

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "game/game_engine_util.h"
#include "game/game_options.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "main/main.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "networking/logic/logic_matchmaking_composition.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_logic.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_session_protocol.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_statistics.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_helpers.h"
#include "networking/session/network_session_manager.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters.h"
#include "networking/session/network_session_parameters_matchmaking.h"
#include "networking/session/network_session_parameters_session.h"
#include "networking/session/network_session_parameters_ui.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\session\\network_session.cpp"

enum
{
	k_network_matchmaking_composition_squad_count_bits = 5,
	k_network_matchmaking_composition_player_count_bits = 5,
	k_network_matchmaking_composition_squad_index_bits = 5,
	k_network_matchmaking_composition_player_skill_level_bits = 7,
	k_network_matchmaking_composition_player_experience_bits = 30
};

/* ---------- macros */

#define INVALID_BITS(flags, count) ((count) < SIZEOF_BITS(flags) && ((flags) >> (count)) != 0)

/* ---------- types */

class c_network_election_decision_manipulator : public s_network_election_decision
{
public:
	static c_network_election_decision_manipulator *create(s_network_election_decision *decision);
	static c_network_election_decision_manipulator const *create(s_network_election_decision const *decision);
	bool is_agreeing_peer(s_transport_secure_address const *secure_address) const;
	bool is_connected_peer(s_transport_secure_address const *secure_address) const;
	long find_peer(s_transport_secure_address const *secure_address) const;
	long find_or_add_peer(s_transport_secure_address const *secure_address);
	long add_peer(s_transport_secure_address const *secure_address);
	long get_host_upstream_bandwidth() const;
	bool get_host_banned() const;
	long add_connected_peer(s_transport_secure_address const *secure_address);
	long add_agreeing_peer(s_transport_secure_address const *secure_address);
	void remove_connected_peer(s_transport_secure_address const *secure_address);
	void remove_agreeing_peer(s_transport_secure_address const *secure_address);
	long get_connected_peer_count() const;
	long get_agreeing_peer_count() const;

private:
	static void *operator new(size_t size, s_network_election_decision *decision);
};

/* ---------- prototypes */

static bool compare_peers_as_hosts(long peer_index_a, long peer_index_b, long peer_count, s_network_session_peer const *peers);

/* ---------- globals */

static char const *k_network_session_type_strings[k_network_session_type_count] =
{
	"none",
	"squad",
	"group",
};

static char const *k_network_session_state_strings[k_network_session_state_count] =
{
	"none",
	"peer-joining",
	"peer-join-abort",
	"peer-established",
	"peer-leaving",
	"host-established",
	"host-disband",
	"host-handoff",
	"host-reestablish",
	"election",
	"dead",
};

static char const *k_network_session_class_strings[k_network_session_class_count] =
{
	"offline",
	"system-link",
	"xbox-live",
};

static char const *k_network_session_mode_strings[k_network_session_mode_count] =
{
	"none",
	"idle",
	"setup",
	"ready",
	"in-game",
	"post-game",
	"matchmaking-start",
	"matchmaking-searching",
	"matchmaking-joining",
	"matchmaking-waiting",
	"matchmaking-creating",
	"matchmaking-gathering",
	"matchmaking-ready",
	"matchmaking-slave",
	"matchmaking-disbanding",
	"migration-start",
	"migration-joining",
	"migration-waiting",
	"migration-disbanding",
};

static char const *k_network_session_death_reason_strings[k_network_session_death_reason_count] =
{
	"none",
	"booted",
};

static char const *k_network_session_status_strings[k_network_session_type_count] =
{
	"network_id0",
	"network_id1",
	"network_id2",
};

/* ---------- code */

bool c_network_session::initialize_session(
	long session_index,
	e_network_session_type session_type,
	long managed_session_index,
	c_network_message_gateway *message_gateway,
	c_network_observer *observer,
	c_network_session_manager *session_manager)
{
	bool success = true;

	match_assert(THIS_FILE, 133, m_session_type==_network_session_type_none);
	match_assert(THIS_FILE, 134, m_local_state==NONE);
	match_assert(THIS_FILE, 137, session_type>=0 && session_type<k_network_session_type_count);

	m_session_type = session_type;
	m_session_index = session_index;
	m_managed_session_index = managed_session_index;

	match_assert(THIS_FILE, 145, message_gateway);
	match_assert(THIS_FILE, 146, session_manager);
	match_assert(THIS_FILE, 147, observer);

	m_message_gateway = message_gateway;
	m_observer = observer;
	m_session_manager = session_manager;

	m_session_manager->register_session(this);
	observer->register_owner(this->observer_owner(), this);

	m_session_class = NONE;
	m_session_host_peer_index = NONE;
	m_session_membership_invalid = false;

	csmemset(&m_session_membership, 0, sizeof(m_session_membership));
	csmemset(&m_session_transmitted_membership, 0, sizeof(m_session_transmitted_membership));
	m_session_membership.update_number = NONE;
	m_session_transmitted_membership.update_number = NONE;

	csmemset(&m_session_parameters, 0, sizeof(m_session_parameters));
	csmemset(&m_session_transmitted_parameters, 0, sizeof(m_session_transmitted_parameters));
	m_session_parameters.update_number = NONE;
	m_session_transmitted_parameters.update_number = NONE;

	m_local_state = _network_session_state_none;
	m_local_peer_index = NONE;
	m_local_membership_update_number = 0;
	csmemset(m_local_peer_state, 0, sizeof(m_local_peer_state));
	csmemset(m_local_user_player_add, 0, sizeof(m_local_user_player_add));
	m_local_connection_identifier = 0;
	m_local_last_time_synchronize_success_timestamp = NONE;
	m_local_last_time_synchronize_sent_timestamp = NONE;
	csmemset(m_player_reservations, 0, sizeof(m_player_reservations));
	m_request_handler = NULL;
	m_time_exists = false;

	return success;
}

void c_network_session::destroy_session()
{
	if (m_session_manager != NULL)
	{
		m_session_manager->deregister_session(this);
	}

	if (m_local_state != NONE)
	{
		disconnect();
		match_assert(THIS_FILE, 210, m_local_state==_network_session_state_none);
	}

	m_local_state = NONE;
	m_session_class = NONE;
	m_session_type = _network_session_type_none;
	m_message_gateway = NULL;
	m_observer = NULL;
}

s_transport_secure_identifier const *c_network_session::get_session_id() const
{
	s_transport_secure_identifier const *session_id = NULL;

	if (!disconnected() && m_secure_key_active)
	{
		session_id = &m_session_id;
	}

	return session_id;
}

bool c_network_session::get_secure_key(
	s_transport_secure_identifier *session_id,
	s_transport_secure_key *session_key,
	long *key_slot,
	long *key_platform) const
{
	bool key_active = false;

	if (!disconnected() && m_secure_key_active)
	{
		if (session_id != NULL)
		{
			*session_id = m_session_id;
		}
		if (session_key != NULL)
		{
			*session_key = m_session_key;
		}
		if (key_slot != NULL)
		{
			*key_slot = m_managed_session_index;
		}
		if (key_platform != NULL)
		{
			*key_platform = m_secure_key_platform;
		}
		key_active = true;
	}

	return key_active;
}

s_network_session_membership const *c_network_session::get_session_membership(
	long *local_peer_index,
	long *host_peer_index) const
{
	match_assert(THIS_FILE, 1147, established());
	match_assert(THIS_FILE, 1148, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 1149, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 1150, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);

	if (local_peer_index != NULL)
	{
		*local_peer_index = m_local_peer_index;
	}
	if (host_peer_index != NULL)
	{
		*host_peer_index = m_session_host_peer_index;
	}

	return &m_session_membership;
}

s_network_session_membership const *c_network_session::get_session_membership_unsafe(
	long *local_peer_index,
	long *host_peer_index) const
{
	s_network_session_membership const *result = NULL;
	long local_index = NONE;
	long host_index = NONE;

	if (!disconnected() && m_session_membership.update_number != NONE)
	{
		match_assert(THIS_FILE, 1172, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 1173, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);

		local_index = m_local_peer_index;
		host_index = m_session_host_peer_index;
		result = &m_session_membership;
	}

	if (local_peer_index != NULL)
	{
		*local_peer_index = local_index;
	}
	if (host_peer_index != NULL)
	{
		*host_peer_index = host_index;
	}

	return result;
}

long c_network_session::get_session_membership_update_number() const
{
	match_assert(THIS_FILE, 1190, established());
	match_assert(THIS_FILE, 1191, m_session_membership.update_number!=NONE);

	return m_session_membership.update_number;
}

long c_network_session::get_local_session_membership_update_number() const
{
	return m_local_membership_update_number;
}

bool c_network_session::address_is_remote_peer(
	transport_address const *incoming_address) const
{
	bool is_remote_peer = false;
	long peer_index = get_peer_from_incoming_address(incoming_address);

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		is_remote_peer = true;
	}

	return is_remote_peer;
}

long c_network_session::get_peer_observer_channel(
	long peer_index) const
{
	long observer_channel_index = NONE;

	match_assert(THIS_FILE, 1227, established());

	if (peer_index >= 0 && peer_index < m_session_membership.peer_count)
	{
		s_local_session_peer const *local_peer_state = get_local_peer(peer_index);
		match_assert(THIS_FILE, 1233, local_peer_state->peer_valid);
		if (local_peer_state->is_remote_peer)
		{
			observer_channel_index = local_peer_state->observer_channel_index;
		}
	}

	return observer_channel_index;
}

long c_network_session::get_session_parameters_update_number() const
{
	return m_session_parameters.update_number;
}

e_network_game_start_mode c_network_session::get_start_mode() const
{
	e_network_game_start_mode start_mode = _network_game_start_mode_none;

	if (established())
	{
		start_mode = m_session_parameters.start_mode;
	}

	return start_mode;
}

bool c_network_session::get_end_game() const
{
	bool end_game = false;

	if (established())
	{
		end_game = m_session_parameters.end_game;
	}

	return end_game;
}

e_network_game_hopper c_network_session::get_hopper() const
{
	e_network_game_hopper hopper = _network_game_hopper_none;

	if (established())
	{
		hopper = m_session_parameters.hopper;
	}

	return hopper;
}

c_network_matchmaking_state const *c_network_session::get_matchmaking_state() const
{
	c_network_matchmaking_state const *matchmaking_state = NULL;

	if (established())
	{
		matchmaking_state = &m_session_parameters.matchmaking_state;
	}

	return matchmaking_state;
}

bool c_network_session::get_matchmaking_abort_requested() const
{
	bool abort_requested = false;

	if (established())
	{
		abort_requested = m_session_parameters.matchmaking_abort_requested;
	}

	return abort_requested;
}

e_life_cycle_matchmaking_result c_network_session::get_matchmaking_result() const
{
	e_life_cycle_matchmaking_result matchmaking_result = _life_cycle_matchmaking_result_none;

	if (established())
	{
		matchmaking_result = m_session_parameters.matchmaking_result;
	}

	return matchmaking_result;
}

c_network_matchmaking_composition const *c_network_session::get_matchmaking_composition() const
{
	c_network_matchmaking_composition const *matchmaking_composition = NULL;

	if (established() && m_session_parameters.matchmaking_composition_exists)
	{
		matchmaking_composition = &m_session_parameters.matchmaking_composition;
	}

	return matchmaking_composition;
}

long c_network_session::get_voice_repeater_peer_index() const
{
	long voice_repeater_peer_index = NONE;

	if (established())
	{
		voice_repeater_peer_index = m_session_parameters.voice_repeater_peer_index;
	}

	return voice_repeater_peer_index;
}

bool c_network_session::get_round_id(
	s_online_arbitration_round_id *round_id) const
{
	bool result = false;

	if (established() && m_session_parameters.round_id_exists)
	{
		if (round_id != NULL)
		{
			*round_id = m_session_parameters.round_id;
		}
		result = true;
	}

	return result;
}

bool c_network_session::get_map(
	e_campaign_id *campaign_id,
	e_map_id *map_id,
	char const **scenario_path) const
{
	bool result = false;

	match_assert(THIS_FILE, 2008, campaign_id);
	match_assert(THIS_FILE, 2009, map_id);
	match_assert(THIS_FILE, 2010, scenario_path);

	if (established() &&
		m_session_parameters.map_id != _map_id_none &&
		m_session_parameters.scenario_path[0] != '\0')
	{
		*campaign_id = m_session_parameters.campaign_id;
		*map_id = m_session_parameters.map_id;
		*scenario_path = m_session_parameters.scenario_path;
		result = true;
	}

	return result;
}

unsigned __int64 c_network_session::get_game_instance() const
{
	unsigned __int64 game_instance = 0xFFFFFFFFFFFFFFFFULL;

	if (established())
	{
		game_instance = m_session_parameters.game_instance;
	}

	return game_instance;
}

dword c_network_session::get_random_seed() const
{
	dword random_seed = 0xFFFFFFFF;

	if (established())
	{
		random_seed = m_session_parameters.random_seed;
	}

	return random_seed;
}

long c_network_session::get_simulation_protocol() const
{
	long simulation_protocol = NONE;

	if (established())
	{
		simulation_protocol = m_session_parameters.simulation_protocol;
	}

	return simulation_protocol;
}

s_game_variant const *c_network_session::get_game_variant() const
{
	s_game_variant const *game_variant = NULL;

	if (established())
	{
		game_variant = &m_session_parameters.game_variant;
	}

	return game_variant;
}

wchar_t const *c_network_session::get_playlist_name() const
{
	wchar_t const *playlist_name = NULL;

	if (established())
	{
		playlist_name = m_session_parameters.playlist_name;
	}

	return playlist_name;
}

bool c_network_session::get_initial_participants(
	game_machine_options const **out_machines,
	game_player_options const **out_players) const
{
	game_machine_options const *machines = NULL;
	game_player_options const *players = NULL;
	bool result = false;

	if (established() && m_session_parameters.initial_participants_exist)
	{
		machines = &m_session_parameters.initial_machines;
		players = m_session_parameters.initial_players;
		result = true;
	}

	match_assert(THIS_FILE, 2116, out_machines);
	match_assert(THIS_FILE, 2117, out_players);

	*out_machines = machines;
	*out_players = players;

	return result;
}

s_network_ui_state const *c_network_session::get_ui_state() const
{
	s_network_ui_state const *ui_state = NULL;

	if (established())
	{
		ui_state = &m_session_parameters.ui_state;
	}

	return ui_state;
}

short c_network_session::get_campaign_difficulty() const
{
	short campaign_difficulty = NONE;

	if (established())
	{
		campaign_difficulty = m_session_parameters.campaign_difficulty;
	}

	return campaign_difficulty;
}

long c_network_session::get_countdown_timer() const
{
	long countdown_timer = NONE;

	if (established() && m_session_parameters.countdown_timer_active)
	{
		countdown_timer = m_session_parameters.countdown_timer_msec;
	}

	return countdown_timer;
}

e_network_game_countdown_delayed_reason c_network_session::get_countdown_delayed_reason() const
{
	e_network_game_countdown_delayed_reason delayed_reason = _network_game_countdown_delayed_reason_none;

	if (established() && m_session_parameters.countdown_timer_active)
	{
		delayed_reason = m_session_parameters.countdown_delayed_reason;
	}

	return delayed_reason;
}

s_player_identifier const *c_network_session::get_countdown_delayed_culprit() const
{
	s_player_identifier const *delayed_culprit = NULL;

	if (established() && m_session_parameters.countdown_timer_active)
	{
		if (m_session_parameters.countdown_delayed_reason == _network_game_countdown_delayed_reason_player)
		{
			delayed_culprit = &m_session_parameters.countdown_delayed_culprit;
		}
		else
		{
			match_assert(THIS_FILE, 2202, memcmp(&m_session_parameters.countdown_delayed_culprit, g_zero_buffer, sizeof(m_session_parameters.countdown_delayed_culprit))==0);
		}
	}

	return delayed_culprit;
}

e_language c_network_session::get_language() const
{
	e_language language = get_current_language();

	if (established())
	{
		language = m_session_parameters.language;
	}

	return language;
}

long c_network_session::get_privacy_mode() const
{
	long privacy_mode = _network_game_privacy_open;

	if (established())
	{
		privacy_mode = m_session_parameters.privacy_mode;
	}

	return privacy_mode;
}

long c_network_session::get_maximum_peer_count() const
{
	long maximum_peer_count = k_network_maximum_machines_per_session;

	if (established())
	{
		maximum_peer_count = m_session_parameters.maximum_peer_count;
	}

	return maximum_peer_count;
}

long c_network_session::get_maximum_player_count() const
{
	long maximum_player_count = k_network_maximum_players_per_session;

	if (established())
	{
		maximum_player_count = m_session_parameters.maximum_player_count;
	}

	return maximum_player_count;
}

s_transport_secure_identifier const *c_network_session::get_gateway_session() const
{
	s_transport_secure_identifier const *gateway_session_id = NULL;

	if (established() && m_session_parameters.gateway_session_exists)
	{
		gateway_session_id = &m_session_parameters.gateway_session_id;
	}

	return gateway_session_id;
}

bool c_network_session::get_remote_session_join_data(
	s_network_session_remote_session_join_data *remote_join_data)
{
	bool result = false;

	if (established() && m_session_parameters.remote_session_join_data_exists)
	{
		*remote_join_data = m_session_parameters.remote_session_join_data;
		result = true;
	}

	return result;
}

bool c_network_session::remote_session_join_data_valid(
	s_network_session_remote_session_join_data const *remote_join_data) const
{
	bool result = true;

	if (!disconnected() && remote_join_data != NULL)
	{
		if (csmemcmp(&remote_join_data->session_id, &m_session_id, sizeof(m_session_id)) == 0)
		{
			result = false;
		}
	}

	return result;
}

void c_network_session::apply_peer_properties_update(
	s_network_session_peer_properties *properties,
	s_network_message_membership_update_peer_properties const *update_data) const
{
	match_assert(THIS_FILE, 4237, properties);
	match_assert(THIS_FILE, 4238, update_data);

	if (update_data->peer_name_updated)
	{
		ustrnzcpy(properties->peer_name, update_data->peer_name, NUMBEROF(properties->peer_name));
		ustrnzcpy(properties->peer_session_name, update_data->peer_session_name, NUMBEROF(properties->peer_session_name));
	}

	if (update_data->peer_map_updated)
	{
		properties->peer_map_status = update_data->peer_map_status;
		properties->peer_map_progress_percentage = update_data->peer_map_progress_percentage;
	}

	if (update_data->peer_connection_updated)
	{
		properties->estimated_downstream_bandwidth_bps = update_data->estimated_downstream_bandwidth_bps;
		properties->estimated_upstream_bandwidth_bps = network_session_peer_pack_upstream_bandwidth(
			update_data->peer_estimated_upstream_bandwidth_bps, update_data->peer_host_banned);
		properties->nat_type = update_data->nat_type;
		csmemcpy(&properties->connectivity, &update_data->connectivity, sizeof(properties->connectivity));
	}

	if (update_data->peer_hoppers_updated)
	{
		csmemcpy(properties->peer_hopper_status, update_data->peer_hopper_status, sizeof(properties->peer_hopper_status));
	}

	if (update_data->peer_arbitration_updated)
	{
		properties->peer_arbitration_status = update_data->peer_arbitration_status;
	}
}

inline bool c_network_matchmaking_state::valid() const
{
	bool result = true;

	result = result && (m_state >= 0 && m_state < k_network_matchmaking_state_count);
	result = result && (m_searching_current_iteration == 0 || (m_state == _network_matchmaking_state_searching && m_searching_current_iteration >= 0 && m_searching_current_iteration <= k_maximum_network_matchmaking_searching_iterations));
	result = result && (m_searching_maximum_iteration == 0 || (m_state == _network_matchmaking_state_searching && m_searching_maximum_iteration >= 0 && m_searching_maximum_iteration <= k_maximum_network_matchmaking_searching_iterations));
	result = result && (m_searching_games_found == 0 || (m_state == _network_matchmaking_state_searching && m_searching_games_found >= 0 && m_searching_games_found <= k_maximum_network_matchmaking_searching_games_found));
	result = result && (m_searching_players_in_games_found == 0 || (m_state == _network_matchmaking_state_searching && m_searching_players_in_games_found >= 0 && m_searching_players_in_games_found <= k_maximum_network_matchmaking_searching_players_in_games_found));
	result = result && (m_gathering_give_up_time_seconds == 0 || (m_state == _network_matchmaking_state_gathering_waiting_for_players && m_gathering_give_up_time_seconds >= 0 && m_gathering_give_up_time_seconds <= k_maximum_network_matchmaking_gathering_give_up_time_seconds));
	result = result && (m_gathering_start_time_seconds == 0 || (m_state == _network_matchmaking_state_gathering_waiting_to_start && m_gathering_start_time_seconds >= 0 && m_gathering_start_time_seconds <= k_maximum_network_matchmaking_gathering_start_time_seconds));

	return result;
}

inline c_network_election_decision_manipulator *c_network_election_decision_manipulator::create(
	s_network_election_decision *decision)
{
	return new(decision) c_network_election_decision_manipulator;
}

inline void *c_network_election_decision_manipulator::operator new(
	size_t s,
	s_network_election_decision *decision)
{
	match_assert("..\\..\\source\\networking\\session\\network_session.h", 600, sizeof(c_network_election_decision_manipulator)==s);
	return decision;
}

inline c_network_election_decision_manipulator const *c_network_election_decision_manipulator::create(
	s_network_election_decision const *decision)
{
	return new((s_network_election_decision *)decision) c_network_election_decision_manipulator;
}

char const *c_network_session::get_type_string(long session_type)
{
	char const *type_string = "<unknown>";

	if (session_type >= 0 && session_type < k_network_session_type_count)
	{
		type_string = k_network_session_type_strings[session_type];
	}

	return type_string;
}

char const *c_network_session::get_class_string(long session_class)
{
	char const *class_string = "<unknown>";

	if (session_class >= 0 && session_class < k_network_session_class_count)
	{
		class_string = k_network_session_class_strings[session_class];
	}

	return class_string;
}

char const *c_network_session::get_state_string() const
{
	long current_state = current_local_state();
	match_assert(THIS_FILE, 7620, current_state>=0 && current_state<k_network_session_state_count);
	return k_network_session_state_strings[current_state];
}

char const *c_network_session::get_mode_string() const
{
	long current_mode = session_mode();
	match_assert(THIS_FILE, 7629, current_mode>=0 && current_mode<k_network_session_mode_count);
	return k_network_session_mode_strings[current_mode];
}

char const *c_network_session::get_death_reason_string() const
{
	e_network_session_death_reason death_reason = this->death_reason();
	match_assert(THIS_FILE, 7638, death_reason>=0&&death_reason<k_network_session_death_reason_count);
	return k_network_session_death_reason_strings[death_reason];
}

s_network_session_peer const *c_network_session::get_peer(long peer_index) const
{
	match_assert(THIS_FILE, 7834, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 7835, peer_index>=0 && peer_index<m_session_membership.peer_count);
	return &m_session_membership.peers[peer_index];
}

s_network_session_peer *c_network_session::get_peer(long peer_index)
{
	match_assert(THIS_FILE, 7844, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 7845, peer_index>=0 && peer_index<m_session_membership.peer_count);
	return &m_session_membership.peers[peer_index];
}

c_network_session::s_local_session_peer const *c_network_session::get_local_peer(long peer_index) const
{
	s_local_session_peer const *local_peer = &m_local_peer_state[peer_index];
	match_assert(THIS_FILE, 7856, peer_index>=0 && peer_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 7857, local_peer->peer_valid);
	return local_peer;
}

c_network_session::s_local_session_peer *c_network_session::get_local_peer(long peer_index)
{
	s_local_session_peer *local_peer = &m_local_peer_state[peer_index];
	match_assert(THIS_FILE, 7868, peer_index>=0 && peer_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 7869, local_peer->peer_valid);
	return local_peer;
}

s_network_session_player const *c_network_session::get_player(long player_index) const
{
	match_assert(THIS_FILE, 8025, !disconnected());
	match_assert(THIS_FILE, 8026, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 8027, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 8028, TEST_BIT(m_session_membership.player_valid_flags, player_index));
	return &m_session_membership.players[player_index];
}

s_network_session_player *c_network_session::get_player(long player_index)
{
	match_assert(THIS_FILE, 8037, !disconnected());
	match_assert(THIS_FILE, 8038, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 8039, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 8040, TEST_BIT(m_session_membership.player_valid_flags, player_index));
	return &m_session_membership.players[player_index];
}

void c_network_session::create_local_peer(
	long peer_index,
	bool remote_peer,
	long observer_channel_index)
{
	s_local_session_peer *local_peer = &m_local_peer_state[peer_index];

	match_assert(THIS_FILE, 8129, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 8130, remote_peer==(observer_channel_index!=NONE));
	match_assert(THIS_FILE, 8132, !local_peer->peer_valid);

	csmemset(local_peer, 0, sizeof(*local_peer));
	local_peer->peer_valid = true;
	local_peer->is_remote_peer = remote_peer;
	local_peer->observer_channel_index = observer_channel_index;
	local_peer->membership_update_number = NONE;
	local_peer->parameters_update_number = NONE;
	local_peer->peer_needs_reestablishment = false;

	if (remote_peer && m_local_pending_mode_transition)
	{
		local_peer->mode_transition_pending = true;
	}

	local_peer->last_message_timestamp = network_time_get();
}

long c_network_matchmaking_composition::find_player(
	s_player_identifier const *player_identifier) const
{
	long result = NONE;

	match_assert(THIS_FILE, 12215, valid());

	for (long player_index = 0; player_index < m_player_count && result == NONE; player_index++)
	{
		if (csmemcmp(&m_player_identifiers[player_index], player_identifier, sizeof(*player_identifier)) == 0)
		{
			result = player_index;
		}
	}

	return result;
}

s_transport_secure_nonce const *c_network_matchmaking_composition::get_player_squad_nonce(
	s_player_identifier const *player_identifier) const
{
	s_transport_secure_nonce const *squad_nonce = NULL;

	match_assert(THIS_FILE, 12252, player_identifier);

	long player_index = find_player(player_identifier);
	if (player_index != NONE)
	{
		long squad_index = m_player_squad_indices[player_index];
		if (squad_index != NONE && squad_index >= 0 && squad_index < m_squad_count)
		{
			squad_nonce = &m_squad_nonces[squad_index];
		}
	}

	return squad_nonce;
}

long c_network_matchmaking_composition::get_squad_maximum_skill_level(
	long squad_index) const
{
	match_assert(THIS_FILE, 12231, squad_index>=0&&squad_index<m_squad_count);

	long maximum_skill = NONE;
	for (long player_index = 0; player_index < m_player_count; player_index++)
	{
		if (m_player_squad_indices[player_index] == squad_index)
		{
			maximum_skill = MAX(maximum_skill, m_player_skill_levels[player_index]);
		}
	}

	return maximum_skill;
}

long c_network_matchmaking_composition::get_player_adjusted_skill_level(
	long player_index,
	e_network_game_hopper hopper) const
{
	match_assert(THIS_FILE, 12275, player_index>=0&&player_index<m_player_count);

	long player_skill = m_player_skill_levels[player_index];
	long result = player_skill;

	if (player_skill != NONE)
	{
		c_hopper_configuration const *hopper_config = multiplayer_game_hoppers_get_hopper_configuration(hopper);
		/* an original bug: 0 is a hopper like the others, but in it the skill level is never adjusted to that of the squad */
		if (hopper != 0)
		{
			long squad_max_skill = get_squad_maximum_skill_level(m_player_squad_indices[player_index]);
			if (squad_max_skill != NONE)
			{
				result = MAX(player_skill, hopper_config->get_minimum_match_skill_level(squad_max_skill));
			}
		}
	}

	return result;
}

long c_network_matchmaking_composition::find_clan(
	s_clan_identifier const *clan_identifier) const
{
	long result = NONE;

	match_assert(THIS_FILE, 12303, valid());

	for (long squad_index = 0; squad_index < m_squad_count && result == NONE; squad_index++)
	{
		if (csmemcmp(&m_squad_clan_identifiers[squad_index], clan_identifier, sizeof(*clan_identifier)) == 0)
		{
			result = squad_index;
		}
	}

	return result;
}

long c_network_matchmaking_composition::find_squad(
	s_transport_secure_nonce const *squad_nonce) const
{
	long result = NONE;

	match_assert(THIS_FILE, 12321, valid());

	for (long squad_index = 0; squad_index < m_squad_count && result == NONE; squad_index++)
	{
		if (csmemcmp(&m_squad_nonces[squad_index], squad_nonce, sizeof(*squad_nonce)) == 0)
		{
			result = squad_index;
		}
	}

	return result;
}

bool c_network_matchmaking_composition::valid() const
{
	bool result = true;

	result = result && (m_squad_count >= 0 && m_squad_count <= k_maximum_network_matchmaking_composition_squads);
	result = result && (m_player_count >= 0 && m_player_count <= k_maximum_network_matchmaking_composition_players);

	for (long player_index = 0; player_index < m_player_count && result; player_index++)
	{
		result = result && (m_player_squad_indices[player_index] >= 0 && m_player_squad_indices[player_index] < m_squad_count);
		result = result && (m_player_skill_levels[player_index] == NONE || (m_player_skill_levels[player_index] >= 0 && m_player_skill_levels[player_index] <= k_maximum_player_skill_level));
		result = result && (m_player_experiences[player_index] == NONE || (m_player_experiences[player_index] >= 0 && m_player_experiences[player_index] <= k_maximum_player_experience));
	}

	return result;
}

bool c_network_matchmaking_composition::remove_squad(
	s_transport_secure_nonce const *squad_nonce)
{
	bool result = false;
	long removed_squad_index = find_squad(squad_nonce);

	if (removed_squad_index != NONE)
	{
		c_network_matchmaking_composition original_matchmaking_composition = *this;
		csmemset(this, 0, sizeof(*this));

		m_squad_count = 0;
		for (long original_squad_index = 0; original_squad_index < original_matchmaking_composition.m_squad_count; original_squad_index++)
		{
			if (original_squad_index != removed_squad_index)
			{
				m_squad_nonces[m_squad_count] = original_matchmaking_composition.m_squad_nonces[original_squad_index];
				m_squad_timestamps[m_squad_count] = original_matchmaking_composition.m_squad_timestamps[original_squad_index];
				m_squad_count++;
			}
		}

		match_assert(THIS_FILE, 12374, m_squad_count==original_matchmaking_composition.m_squad_count-1);

		m_player_count = 0;
		for (long original_player_index = 0; original_player_index < original_matchmaking_composition.m_player_count; original_player_index++)
		{
			if (original_matchmaking_composition.m_player_squad_indices[original_player_index] != removed_squad_index)
			{
				long original_squad_index = original_matchmaking_composition.m_player_squad_indices[original_player_index];
				long new_squad_index = original_squad_index > removed_squad_index ? original_squad_index - 1 : original_squad_index;

				match_assert(THIS_FILE, 12384, memcmp(&m_squad_nonces[new_squad_index], &original_matchmaking_composition.m_squad_nonces[original_squad_index], sizeof(original_matchmaking_composition.m_squad_nonces[original_squad_index]))==0);

				m_player_identifiers[m_player_count] = original_matchmaking_composition.m_player_identifiers[original_player_index];
				m_player_skill_levels[m_player_count] = original_matchmaking_composition.m_player_skill_levels[original_player_index];
				m_player_experiences[m_player_count] = original_matchmaking_composition.m_player_experiences[original_player_index];
				m_player_squad_indices[m_player_count] = new_squad_index;
				m_player_count++;
			}
		}

		result = true;
		match_assert(THIS_FILE, 12395, valid());
	}

	return result;
}

bool c_network_matchmaking_composition::find_players(
	long player_count,
	s_player_identifier const *player_identifiers) const
{
	bool result = false;

	for (long player_index = 0; player_index < player_count && !result; player_index++)
	{
		if (find_player(&player_identifiers[player_index]) != NONE)
		{
			result = true;
		}
	}

	return result;
}

bool c_network_matchmaking_composition::add_squad(
	s_transport_secure_nonce const *squad_nonce,
	s_clan_identifier const *squad_clan_identifier,
	long player_count,
	s_player_identifier const *player_identifiers,
	long const *player_skill_levels,
	long const *player_experiences)
{
	bool result = false;

	match_assert(THIS_FILE, 12430, valid());

	if (m_player_count + player_count <= k_maximum_network_matchmaking_composition_players &&
		m_squad_count < k_maximum_network_matchmaking_composition_squads &&
		find_squad(squad_nonce) == NONE &&
		!find_players(player_count, player_identifiers))
	{
		for (long player_index = 0; player_index < player_count; player_index++)
		{
			m_player_identifiers[m_player_count] = player_identifiers[player_index];
			m_player_skill_levels[m_player_count] = player_skill_levels[player_index];
			m_player_experiences[m_player_count] = player_experiences[player_index];
			m_player_squad_indices[m_player_count] = m_squad_count;
			m_player_count++;
		}

		m_squad_nonces[m_squad_count] = *squad_nonce;
		m_squad_clan_identifiers[m_squad_count] = *squad_clan_identifier;
		m_squad_timestamps[m_squad_count] = network_time_get();
		m_squad_count++;

		result = true;
		match_assert(THIS_FILE, 12453, valid());
	}

	return result;
}

void c_network_matchmaking_composition::spew() const
{
	NETWORK_EVENT(_network_event_level_message, ("matchmaking:composition: squad count=%d, player count=%d", m_squad_count, m_player_count));

	for (long squad_index = 0; squad_index < m_squad_count; squad_index++)
	{
		NETWORK_EVENT(_network_event_level_message, ("matchmaking:composition: squad[%d] nonce=%s", squad_index, transport_secure_nonce_get_string(&m_squad_nonces[squad_index])));
	}

	for (long player_index = 0; player_index < m_player_count; player_index++)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"matchmaking:composition: player[%d] skill=%d, experience=%d, squad=%d, identifier=%s",
			player_index,
			m_player_skill_levels[player_index],
			m_player_experiences[player_index],
			m_player_squad_indices[player_index],
			player_identifier_get_string(&m_player_identifiers[player_index])));
	}
}

void c_network_matchmaking_composition::encode(
	c_bitstream *packet) const
{
	match_assert(THIS_FILE, 12487, valid());

	packet->write_integer("squad-count", m_squad_count, k_network_matchmaking_composition_squad_count_bits);
	for (long squad_index = 0; squad_index < m_squad_count; squad_index++)
	{
		packet->write_raw_data("squad-nonce", &m_squad_nonces[squad_index], SIZEOF_BITS(m_squad_nonces[squad_index]));
		bool clan_id_valid = clan_identifier_is_valid(&m_squad_clan_identifiers[squad_index]);
		packet->write_bool("squad-clan-identifier-valid", clan_id_valid);
		if (clan_id_valid)
		{
			packet->write_raw_data("squad-clan-identifier", &m_squad_clan_identifiers[squad_index], SIZEOF_BITS(m_squad_clan_identifiers[squad_index]));
		}
		packet->write_raw_data("squad-timestamp", &m_squad_timestamps[squad_index], SIZEOF_BITS(m_squad_timestamps[squad_index]));
	}

	packet->write_integer("player-count", m_player_count, k_network_matchmaking_composition_player_count_bits);
	for (long player_index = 0; player_index < m_player_count; player_index++)
	{
		packet->write_raw_data("player-identifier", &m_player_identifiers[player_index], SIZEOF_BITS(m_player_identifiers[player_index]));
		packet->write_integer("player-squad-index", m_player_squad_indices[player_index], k_network_matchmaking_composition_squad_index_bits);
		packet->write_bool("player-skill-level-valid", m_player_skill_levels[player_index] != NONE);
		if (m_player_skill_levels[player_index] != NONE)
		{
			packet->write_integer("player-skill-level", m_player_skill_levels[player_index], k_network_matchmaking_composition_player_skill_level_bits);
		}
		packet->write_bool("player-experience-valid", m_player_experiences[player_index] != NONE);
		if (m_player_experiences[player_index] != NONE)
		{
			packet->write_integer("player-experience", m_player_experiences[player_index], k_network_matchmaking_composition_player_experience_bits);
		}
	}
}

bool c_network_matchmaking_composition::decode(
	c_bitstream *packet)
{
#ifdef OPENH2_NATIVE
	/* port: publish only a complete, valid composition. */
	c_network_matchmaking_composition composition = {};
	if (!composition.decode_fields(packet) || packet->error_occurred())
		return false;
	*this = composition;
	return true;
}

bool c_network_matchmaking_composition::decode_fields(c_bitstream *packet)
{
#endif
	bool result = true;

	m_squad_count = packet->read_integer("squad-count", k_network_matchmaking_composition_squad_count_bits);
#ifdef OPENH2_NATIVE
	/* port: check the count before reading the squad records. */
	if (packet->error_occurred() || m_squad_count < 0 || m_squad_count > k_maximum_network_matchmaking_composition_squads)
		return false;
#endif
	for (long squad_index = 0; squad_index < m_squad_count; squad_index++)
	{
		packet->read_raw_data("squad-nonce", &m_squad_nonces[squad_index], SIZEOF_BITS(m_squad_nonces[squad_index]));
		if (packet->read_bool("squad-clan-identifier-valid"))
		{
			packet->read_raw_data("squad-clan-identifier", &m_squad_clan_identifiers[squad_index], SIZEOF_BITS(m_squad_clan_identifiers[squad_index]));
		}
		else
		{
			clan_identifier_invalidate(&m_squad_clan_identifiers[squad_index]);
		}
		packet->read_raw_data("squad-timestamp", &m_squad_timestamps[squad_index], SIZEOF_BITS(m_squad_timestamps[squad_index]));
	}

	m_player_count = packet->read_integer("player-count", k_network_matchmaking_composition_player_count_bits);
#ifdef OPENH2_NATIVE
	/* port: check the count before reading the player records. */
	if (packet->error_occurred() || m_player_count < 0 || m_player_count > k_maximum_network_matchmaking_composition_players)
		return false;
#endif
	for (long player_index = 0; player_index < m_player_count; player_index++)
	{
		packet->read_raw_data("player-identifier", &m_player_identifiers[player_index], SIZEOF_BITS(m_player_identifiers[player_index]));
		m_player_squad_indices[player_index] = packet->read_integer("player-squad-index", k_network_matchmaking_composition_squad_index_bits);
		if (packet->read_bool("player-skill-level-valid"))
		{
			m_player_skill_levels[player_index] = packet->read_integer("player-skill-level", k_network_matchmaking_composition_player_skill_level_bits);
		}
		else
		{
			m_player_skill_levels[player_index] = NONE;
		}
		if (packet->read_bool("player-experience-valid"))
		{
			m_player_experiences[player_index] = packet->read_integer("player-experience", k_network_matchmaking_composition_player_experience_bits);
		}
		else
		{
			m_player_experiences[player_index] = NONE;
		}
	}

	result = result && valid();
	return result;
}

bool c_network_election_decision_manipulator::is_agreeing_peer(
	s_transport_secure_address const *secure_address) const
{
	bool peer_is_agreeing = false;
	long peer_index = find_peer(secure_address);

	if (peer_index != NONE)
	{
		peer_is_agreeing = TEST_BIT(agreeing_peer_mask, peer_index);
	}

	return peer_is_agreeing;
}

bool c_network_election_decision_manipulator::is_connected_peer(
	s_transport_secure_address const *secure_address) const
{
	bool connected = false;
	long peer_index = find_peer(secure_address);

	if (peer_index != NONE)
	{
		connected = TEST_BIT(connected_peer_mask, peer_index);
	}

	return connected;
}

long c_network_election_decision_manipulator::find_peer(
	s_transport_secure_address const *secure_address) const
{
	long peer_index = NONE;
	s_transport_unique_identifier peer_identifier;

	transport_secure_address_extract_identifier(secure_address, &peer_identifier);

	for (long index = 0; index < peer_count; index++)
	{
		if (csmemcmp(&peer_identifier, &peer_identifiers[index], sizeof(peer_identifier)) == 0)
		{
			peer_index = index;
		}
	}

	return peer_index;
}

long c_network_election_decision_manipulator::find_or_add_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = find_peer(secure_address);

	if (peer_index == NONE)
	{
		peer_index = add_peer(secure_address);
	}

	return peer_index;
}

long c_network_election_decision_manipulator::add_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = NONE;

	match_assert(THIS_FILE, 12637, find_peer(secure_address)==NONE);

	if ((dword)peer_count < k_network_maximum_machines_per_session)
	{
		peer_index = peer_count++;
		transport_secure_address_extract_identifier(secure_address, &peer_identifiers[peer_index]);
	}

	return peer_index;
}

long c_network_election_decision_manipulator::get_host_upstream_bandwidth() const
{
	return network_session_peer_unpack_upstream_bandwidth(host_upstream_bandwidth);
}

bool c_network_election_decision_manipulator::get_host_banned() const
{
	return network_session_peer_get_host_banned(host_upstream_bandwidth);
}

long c_network_election_decision_manipulator::add_connected_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = find_or_add_peer(secure_address);

	if (peer_index != NONE)
	{
		SET_BIT(connected_peer_mask, peer_index, true);
	}

	return peer_index;
}

long c_network_election_decision_manipulator::add_agreeing_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = find_or_add_peer(secure_address);

	if (peer_index != NONE)
	{
		SET_BIT(agreeing_peer_mask, peer_index, true);
	}

	return peer_index;
}

void c_network_election_decision_manipulator::remove_connected_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = find_peer(secure_address);

	match_assert(THIS_FILE, 12678, is_connected_peer(secure_address));

	if (peer_index != NONE)
	{
		SET_BIT(connected_peer_mask, peer_index, false);
	}
}

void c_network_election_decision_manipulator::remove_agreeing_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = find_peer(secure_address);

	match_assert(THIS_FILE, 12690, is_agreeing_peer(secure_address));

	if (peer_index != NONE)
	{
		SET_BIT(agreeing_peer_mask, peer_index, false);
	}
}

long c_network_election_decision_manipulator::get_connected_peer_count() const
{
	match_assert(THIS_FILE, 12700, !INVALID_BITS(agreeing_peer_mask, peer_count));
	return count_bits(connected_peer_mask);
}

long c_network_election_decision_manipulator::get_agreeing_peer_count() const
{
	match_assert(THIS_FILE, 12706, !INVALID_BITS(agreeing_peer_mask, peer_count));
	return count_bits(agreeing_peer_mask);
}

void c_network_session::disconnect()
{
	if (!disconnected())
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: [%s] disconnecting %s session (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_type_string(m_session_type),
			get_state_string()));

		initiate_leave_protocol(true);

		if (m_request_handler != NULL)
		{
			m_request_handler->disconnect_notification();
		}

		for (long peer_index = 0; peer_index < k_network_maximum_machines_per_session; peer_index++)
		{
			if (m_local_peer_state[peer_index].peer_valid)
			{
				disconnect_local_peer(peer_index);
			}
		}

		m_local_peer_index = NONE;
		reset_connection_state();
		time_release();
		m_local_pending_mode_transition = false;
		session_key_discard();
		csmemset(&m_session_id, 0, sizeof(m_session_id));
		m_session_host_peer_index = NONE;
		m_session_membership_invalid = false;
		csmemset(&m_session_membership, 0, sizeof(m_session_membership));
		m_session_membership.update_number = NONE;
		csmemset(&m_session_parameters, 0, sizeof(m_session_parameters));
		m_session_parameters.update_number = NONE;
		csmemset(m_player_reservations, 0, sizeof(m_player_reservations));
		m_local_state = _network_session_state_none;
	}

	match_assert(THIS_FILE, 1099, disconnected());
}

bool c_network_session::session_mode_transition_pending(
	long *new_mode,
	dword *timestamp) const
{
	bool result = false;

	match_assert(THIS_FILE, 725, established() && is_host());
	verify_local_state();

	if (m_local_pending_mode_transition)
	{
		if (new_mode != NULL)
		{
			*new_mode = m_local_pending_mode_transition_mode;
		}
		if (timestamp != NULL)
		{
			*timestamp = m_local_pending_mode_transition_timestamp;
		}
		result = true;
	}

	return result;
}

void c_network_session::session_mode_transition_handle_removed_peers()
{
	if (established() && is_host() && m_local_pending_mode_transition)
	{
		bool still_pending = false;
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			if (local_peer->mode_transition_pending)
			{
				still_pending = true;
				break;
			}
		}

		if (!still_pending)
		{
			session_mode_transition_complete();
		}

		verify_local_state();
	}
}

bool c_network_session::observing_channel(long observer_channel_index) const
{
	long peer_index = get_peer_from_observer_channel(observer_channel_index);
	return peer_index != NONE;
}

bool c_network_session::observer_owns_channel(long channel_index) const
{
	long result = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
	return result != NONE;
}

bool c_network_session::membership_is_locked() const
{
	bool locked = false;

	match_assert(THIS_FILE, 1803, is_host());

	locked = (
		m_local_state == _network_session_state_host_handoff ||
		m_local_state == _network_session_state_host_disband ||
		m_local_state == _network_session_state_host_reestablish);

	match_assert(THIS_FILE, 1812, established() || locked);

	return locked;
}

bool c_network_session::session_is_full(long joining_peer_count, long joining_player_count) const
{
	bool session_full = false;

	if (established())
	{
		match_assert(THIS_FILE, 1827, m_session_membership.update_number!=NONE);
		match_assert(THIS_FILE, 1828, m_session_parameters.maximum_peer_count>0 && m_session_parameters.maximum_peer_count<=k_network_maximum_machines_per_session);
		match_assert(THIS_FILE, 1829, m_session_parameters.maximum_player_count>0 && m_session_parameters.maximum_player_count<=k_network_maximum_players_per_session);

		session_full = session_full || (m_session_membership.peer_count + joining_peer_count > m_session_parameters.maximum_peer_count);
		session_full = session_full || (m_session_membership.player_count + joining_player_count > m_session_parameters.maximum_player_count);
	}

	return session_full;
}

bool c_network_session::player_space_is_available(
	long player_count,
	bool create_player_reservations,
	s_player_identifier const *player_ids) const
{
	long reserved_for_these_players = 0;

	match_assert(THIS_FILE, 1845, player_ids!=NULL);

	if (!create_player_reservations)
	{
		for (long player_index = 0; player_index < player_count; player_index++)
		{
			if (find_reservation(&player_ids[player_index], NULL))
			{
				reserved_for_these_players++;
			}
		}
	}

	return player_count <= get_player_space_available() + reserved_for_these_players;
}

bool c_network_session::join_allowed_by_privacy() const
{
	bool allowed_by_privacy = false;

	match_assert(THIS_FILE, 3699, established() && is_host());

	switch (m_session_parameters.privacy_mode)
	{
	case _network_game_privacy_open:
	case _network_game_privacy_invitation_only:
		allowed_by_privacy = true;
		break;
	case _network_game_privacy_closed:
		allowed_by_privacy = false;
		break;
	default:
		match_unreachable(THIS_FILE, 3716);
		break;
	}

	return allowed_by_privacy;
}

bool c_network_session::waiting_for_host_connection(
	transport_address const *incoming_address) const
{
	bool waiting_for_connection = false;

	if (current_local_state() == _network_session_state_peer_joining)
	{
		match_assert(THIS_FILE, 3993, transport_address_valid(&m_local_state_data.peer_joining.join_usable_address));
		waiting_for_connection = transport_address_equivalent(incoming_address, &m_local_state_data.peer_joining.join_usable_address, false);
	}

	return waiting_for_connection;
}

bool c_network_session::waiting_for_initial_update() const
{
	return m_session_membership.update_number == NONE || m_session_parameters.update_number == NONE;
}

bool c_network_session::join_abort_in_progress(
	transport_address const *incoming_address) const
{
	bool join_abort = false;

	if (current_local_state() == _network_session_state_peer_join_abort)
	{
		match_assert(THIS_FILE, 4033, transport_address_valid(&m_local_state_data.peer_join_abort.join_usable_address));
		join_abort = transport_address_equivalent(incoming_address, &m_local_state_data.peer_join_abort.join_usable_address, false);
	}

	return join_abort;
}

bool c_network_session::desire_channel_heartbeat(long observer_index) const
{
	bool desire_heartbeat = false;

	if (established())
	{
		long peer_index = get_peer_from_observer_channel(observer_index);
		if (peer_index == m_session_host_peer_index)
		{
			desire_heartbeat = true;
		}
		else if (m_local_peer_index == m_session_host_peer_index && peer_index != NONE)
		{
			desire_heartbeat = true;
		}
	}

	return desire_heartbeat;
}

bool c_network_session::channel_is_load_bearing(long observer_index) const
{
	return desire_channel_heartbeat(observer_index);
}

bool c_network_session::attempt_channel_reconnection(long observer_index, bool ever_connected) const
{
	long peer_index = get_peer_from_observer_channel(observer_index);
	bool attempt_reconnection = false;

	if (peer_index != NONE)
	{
		s_network_session_peer const *peer = NULL;
		if (established())
		{
			peer = get_peer(peer_index);
		}

		if (is_host() && !ever_connected && (peer == NULL || peer->player_count == 0))
		{
			attempt_reconnection = false;
		}
		else if (leaving_session() && !is_host())
		{
			attempt_reconnection = false;
		}
		else
		{
			attempt_reconnection = true;
		}
	}

	return attempt_reconnection;
}

void c_network_session::notify_channel_died(long observer_index)
{
}

long c_network_session::get_peer_index(long observer_index)
{
	return get_peer_from_observer_channel(observer_index);
}

long c_network_session::find_channel(long channel_index)
{
	return m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
}

bool c_network_session::channel_is_authoritative(long channel_index)
{
	bool channel_authoritative = false;

	if ((established() || peer_joining()) && !is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index == m_session_host_peer_index)
		{
			channel_authoritative = true;
		}
	}

	return channel_authoritative;
}

char const *c_network_session::get_peer_description(long peer_index) const
{
	long const k_peer_description_count = 2;
	static char descriptions[k_peer_description_count][35];
	static long description_index = 0;

	char *peer_description = descriptions[description_index];
	description_index = (description_index + 1) % k_peer_description_count;

	if (established() &&
		peer_index >= 0 &&
		peer_index < m_session_membership.peer_count &&
		m_session_membership.peers[peer_index].properties.peer_name[0] != 0)
	{
		csnzprintf(
			peer_description,
			sizeof(descriptions[0]),
			"#%02d:%S:%s",
			peer_index,
			m_session_membership.peers[peer_index].properties.peer_name,
			transport_secure_address_get_mac_string(&m_session_membership.peers[peer_index].secure_address));
	}
	else
	{
		csnzprintf(peer_description, sizeof(descriptions[0]), "#%02d", peer_index);
	}

	return peer_description;
}

long c_network_session::get_peer_from_observer_channel(long observer_channel_index) const
{
	long result = NONE;

	if (observer_channel_index != NONE)
	{
		for (long peer_index = 0; peer_index < k_network_maximum_machines_per_session; peer_index++)
		{
			if (m_local_peer_state[peer_index].peer_valid &&
				m_local_peer_state[peer_index].observer_channel_index == observer_channel_index)
			{
				result = peer_index;
				break;
			}
		}
	}

	return result;
}

long c_network_session::get_peer_from_incoming_address(transport_address const *incoming_address) const
{
	long result = NONE;

	match_assert(THIS_FILE, 7905, incoming_address);

	if (!disconnected() && m_secure_key_active)
	{
		s_transport_secure_address secure_address;
		if (transport_secure_address_retrieve(incoming_address, m_secure_key_platform, NULL, NULL, NULL, &secure_address))
		{
			result = get_peer_from_secure_address(&secure_address);
		}
	}

	return result;
}

long c_network_session::get_peer_from_unique_identifier(
	s_transport_unique_identifier const *unique_identifier) const
{
	long result = NONE;

	match_assert(THIS_FILE, 7936, unique_identifier);

	if (!disconnected() && m_session_membership.update_number != NONE)
	{
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_transport_unique_identifier peer_identifier;
			transport_secure_address_extract_identifier(&m_session_membership.peers[peer_index].secure_address, &peer_identifier);
			if (csmemcmp(&peer_identifier, unique_identifier, sizeof(peer_identifier)) == 0)
			{
				result = peer_index;
				break;
			}
		}
	}

	return result;
}

long c_network_session::get_peer_from_secure_address(
	s_transport_secure_address const *secure_address) const
{
	long result = NONE;

	match_assert(THIS_FILE, 7968, secure_address);

	if (!disconnected() && m_session_membership.update_number != NONE)
	{
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			if (transport_secure_address_compare(secure_address, &m_session_membership.peers[peer_index].secure_address))
			{
				result = peer_index;
				break;
			}
		}
	}

	return result;
}

bool c_network_session::host_exists_at_incoming_address(
	transport_address const *incoming_address) const
{
	bool result = false;

	match_assert(THIS_FILE, 7998, incoming_address);

	if (waiting_for_host_connection(incoming_address))
	{
		result = true;
	}
	else if (established() || peer_joining())
	{
		long peer_index = get_peer_from_incoming_address(incoming_address);
		if (peer_index != NONE && peer_index != m_local_peer_index && peer_index == m_session_host_peer_index)
		{
			result = true;
		}
	}

	return result;
}

bool c_network_session::player_is_member(s_player_identifier const *player_identifier) const
{
	return get_player_from_identifier(player_identifier) != NONE;
}

bool c_network_session::peer_is_member(s_transport_secure_address const *secure_address) const
{
	return get_peer_from_secure_address(secure_address) != NONE;
}

bool c_network_session::get_local_host_banned() const
{
	bool host_banned = false;
	if (is_host() && established())
	{
		host_banned = m_session_membership.peers[m_local_peer_index].properties.get_host_banned();
	}
	return host_banned;
}

dword c_network_session::get_fully_connected_peer_mask() const
{
	match_assert(THIS_FILE, 10772, is_host() && established());

	dword peer_mask = FLAG(m_local_peer_index);
	for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		if (m_session_membership.peers[peer_index].properties.connectivity.connectivity_mask == MASK(m_session_membership.peer_count))
		{
			peer_mask |= FLAG(peer_index);
		}
	}

	return peer_mask;
}

long c_network_session::find_peer_by_machine_identifier(s_machine_identifier const *machine_identifier) const
{
	return get_peer_from_unique_identifier((s_transport_unique_identifier const *)machine_identifier);
}

bool c_network_session::all_players_are_present(c_network_session const *other_session)
{
	bool all_are_present = false;

	if (established() && other_session->established())
	{
		long local_peer_index;
		s_network_session_membership const *other_membership = other_session->get_session_membership(&local_peer_index, NULL);

		all_are_present = true;
		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(other_membership->player_valid_flags, player_index))
			{
				if (!player_is_member(&other_membership->players[player_index].player_identifier))
				{
					all_are_present = false;
					break;
				}
			}
		}
	}

	return all_are_present;
}

long c_network_session::get_player_from_identifier(
	s_player_identifier const *player_identifier) const
{
	long result = NONE;

	match_assert(THIS_FILE, 8098, player_identifier);

	if (!disconnected() && m_session_membership.update_number != NONE)
	{
		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(m_session_membership.player_valid_flags, player_index) &&
				csmemcmp(player_identifier, &m_session_membership.players[player_index].player_identifier, sizeof(*player_identifier)) == 0)
			{
				result = player_index;
				break;
			}
		}
	}

	return result;
}

bool c_network_session::session_key_create(long secure_key_platform, long session_class)
{
	s_transport_secure_identifier secure_identifier;
	s_transport_secure_key secure_key;
	bool use_live = (session_class == _network_session_class_xbox_live);
	bool success = false;

	session_key_discard();

	if (transport_secure_key_create(m_managed_session_index, secure_key_platform, use_live))
	{
		if (transport_secure_key_get(m_managed_session_index, &secure_identifier, &secure_key))
		{
			session_key_store(secure_key_platform, &secure_identifier, &secure_key);
			success = true;
		}
	}

	return success;
}

bool c_network_session::session_key_register(
	long secure_key_platform,
	long session_class,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *session_key)
{
	bool use_live = (session_class == _network_session_class_xbox_live);
	bool success = false;

	session_key_discard();

	if (transport_secure_key_register(m_managed_session_index, secure_key_platform, use_live, false, session_id, session_key))
	{
		session_key_store(secure_key_platform, session_id, session_key);
		success = true;
	}

	return success;
}

void c_network_session::session_key_store(
	long secure_key_platform,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *session_key)
{
	match_assert(THIS_FILE, 8264, !m_secure_key_active);

	m_secure_key_active = true;
	m_session_id = *session_id;
	m_session_key = *session_key;
	m_secure_key_platform = secure_key_platform;

	m_observer->set_owner_secure_key(
		observer_owner(),
		m_managed_session_index,
		m_secure_key_platform,
		&m_session_id,
		&m_session_key);
	transport_qos_listener_initiate(&m_session_id);

	match_assert(THIS_FILE, 8280, m_session_type>=0 && m_session_type<k_network_session_type_count);
	main_status(
		k_network_session_status_strings[m_session_type],
		"%02X %02X %02X %02X %02X %02X %02X %02X",
		m_session_id.data[0],
		m_session_id.data[1],
		m_session_id.data[2],
		m_session_id.data[3],
		m_session_id.data[4],
		m_session_id.data[5],
		m_session_id.data[6],
		m_session_id.data[7]);
}

void c_network_session::session_key_discard()
{
	if (m_secure_key_active)
	{
		match_assert(THIS_FILE, 8298, m_session_type>=0 && m_session_type<k_network_session_type_count);
		main_status(k_network_session_status_strings[m_session_type], NULL);

		transport_qos_listener_terminate(&m_session_id);
		transport_secure_key_discard(m_managed_session_index);
		m_observer->set_owner_secure_key(observer_owner(), NONE, NONE, NULL, NULL);

		csmemset(&m_session_id, 0, sizeof(m_session_id));
		csmemset(&m_session_key, 0, sizeof(m_session_key));
		m_secure_key_platform = NONE;
		m_secure_key_active = false;
	}
}

void c_network_session::change_local_state_internal(
	long new_state,
	long state_data_size,
	void const *state_data)
{
	match_assert(THIS_FILE, 9700, new_state>=0 && new_state<k_network_session_state_count);
	match_assert(THIS_FILE, 9701, state_data_size<=sizeof(m_local_state_data));

	csmemset(&m_local_state_data, 0, sizeof(m_local_state_data));
	if (state_data != NULL)
	{
		csmemcpy(&m_local_state_data, state_data, state_data_size);
	}
	m_local_state = new_state;
}

void c_network_session::change_local_state_peer_established()
{
	s_local_state_data_peer_established state_data;
	csmemset(&state_data, 0, sizeof(state_data));
	state_data.established_timestamp = network_time_get();
	reset_connection_state();
	change_local_state_internal(_network_session_state_peer_established, sizeof(state_data), &state_data);
	check_to_send_time_synchronization();
}

void c_network_session::change_local_state_peer_leaving()
{
	s_local_state_data_peer_leaving state_data;

	csmemset(&state_data, 0, sizeof(state_data));
	state_data.leave_initiated_timestamp = network_time_get();
	state_data.last_leave_attempt_timestamp = NONE;
	change_local_state_internal(_network_session_state_peer_leaving, sizeof(state_data), &state_data);
	check_to_send_peer_leave_request();
}

void c_network_session::change_local_state_dead(
	e_network_session_death_reason death_reason)
{
	s_local_state_data_dead state_data;
	csmemset(&state_data, 0, sizeof(state_data));
	state_data.death_reason = death_reason;
	change_local_state_internal(_network_session_state_dead, sizeof(state_data), &state_data);
}

e_network_session_death_reason c_network_session::death_reason() const
{
	e_network_session_death_reason result = _network_session_death_reason_none;

	if (m_local_state == _network_session_state_dead)
	{
		result = m_local_state_data.dead.death_reason;
	}

	return result;
}

void c_network_session::reset_connection_state()
{
	m_local_connection_identifier++;
	csmemset(m_local_user_player_add, 0, sizeof(m_local_user_player_add));
	m_local_last_time_synchronize_success_timestamp = NONE;
	m_local_last_time_synchronize_sent_timestamp = NONE;
}

void c_network_session::send_message_to_peer(
	long transmission_type,
	long peer_index,
	long message_type,
	long message_size,
	void const *message_data) const
{
	s_local_session_peer const *local_peer = get_local_peer(peer_index);

	if (local_peer->is_remote_peer)
	{
		match_assert(THIS_FILE, 11761, local_peer->observer_channel_index!=NONE);

		if (transmission_type == _session_message_reliable || (transmission_type == _session_message_fastest && m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index)))
		{
			m_observer->observer_channel_send_message(
				observer_owner(),
				local_peer->observer_channel_index,
				false,
				message_type,
				message_size,
				message_data);
		}

		if (transmission_type == _session_message_out_of_band || transmission_type == _session_message_fastest)
		{
			m_observer->observer_channel_send_message(
				observer_owner(),
				local_peer->observer_channel_index,
				true,
				message_type,
				message_size,
				message_data);
		}
	}
}

void c_network_session::send_message_to_all_peers(
	long transmission_type,
	long message_type,
	long message_size,
	void const *message_data) const
{
	for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		send_message_to_peer(transmission_type, peer_index, message_type, message_size, message_data);
	}
}

long c_network_session::get_player_space_reserved() const
{
	s_network_session_player_reservation const *reservation = m_player_reservations;
	s_network_session_player_reservation const *reservation_end = reservation + NUMBEROF(m_player_reservations);
	long space_reserved = 0;

	match_assert(THIS_FILE, 11873, is_host());

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid && !reservation->reservation_filled)
		{
			space_reserved++;
		}

		reservation++;
	}

	match_assert(THIS_FILE, 11887, space_reserved <= k_network_maximum_players_per_session);

	return space_reserved;
}

bool c_network_session::find_reservation(
	s_player_identifier const *player_id,
	s_network_session_player_reservation const **out_reservation) const
{
	s_network_session_player_reservation const *reservation = m_player_reservations;
	s_network_session_player_reservation const *reservation_end = reservation + NUMBEROF(m_player_reservations);
	bool found_reservation = false;

	match_assert(THIS_FILE, 11960, is_host());
	match_assert(THIS_FILE, 11961, player_id);

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid &&
			csmemcmp(player_id, &reservation->player_identifier, sizeof(*player_id)) == 0)
		{
			found_reservation = true;
			break;
		}

		reservation++;
	}

	if (found_reservation && out_reservation != NULL)
	{
		*out_reservation = reservation;
	}

	return found_reservation;
}

bool c_network_session::find_reservation(
	s_player_identifier const *player_id,
	s_network_session_player_reservation **out_reservation)
{
	return ((c_network_session const *)this)->find_reservation(
		player_id,
		(s_network_session_player_reservation const **)out_reservation);
}

void c_network_session::time_set(long time_offset)
{
	m_time_exists = true;
	m_time_offset = time_offset;
}

void c_network_session::time_release()
{
	m_time_exists = false;
}

dword c_network_session::time_get() const
{
	match_assert(THIS_FILE, 12066, m_time_exists);
	return network_time_get_exact() + m_time_offset;
}

void c_network_session::register_request_handler(
	c_network_session_request_handler *request_handler)
{
	match_assert(THIS_FILE, 12072, m_request_handler==NULL);
	m_request_handler = request_handler;
}

void c_network_session::deregister_request_handler(
	c_network_session_request_handler *request_handler)
{
	match_assert(THIS_FILE, 12078, request_handler==m_request_handler);
	m_request_handler = NULL;
}

bool c_network_session::peer_request_matchmaking_abort()
{
	bool result = false;

	if (established())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:membership: [%s] applying matchmaking-abort locally",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.matchmaking_abort_requested = true;
			m_session_parameters.update_number++;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:membership: [%s] sending matchmaking-abort request",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.matchmaking_abort_valid = true;
			request.matchmaking_abort = true;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
		}
		result = true;
	}

	return result;
}

bool c_network_session::leader_request_mode_transition(long session_mode)
{
	bool result = false;

	match_assert(THIS_FILE, 2305, session_mode>_network_session_mode_none && session_mode<k_network_session_mode_count);

	if (established())
	{
		if (is_leader())
		{
			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:parameters: [%s] local host applying mode transition",
					transport_secure_identifier_to_string(&m_session_id)));

				session_mode_transition(session_mode);
				result = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:parameters: [%s] sending parameters-request to transition modes",
					transport_secure_identifier_to_string(&m_session_id)));

				s_network_message_parameters_request request;
				csmemset(&request, 0, sizeof(request));
				request.session_id = m_session_id;
				request.session_mode_valid = true;
				request.session_mode = session_mode;
				send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
				result = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:mode: [%s] mode transition request denied (not leader)",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:mode: [%s] mode transition request denied (session not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_start_mode(e_network_game_start_mode start_mode)
{
	bool result = false;

	match_assert(THIS_FILE, 2360, start_mode>=0&&start_mode<k_network_game_start_mode_count);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying start mode change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.start_mode = start_mode;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change map",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.start_mode_valid = true;
			request.start_mode = start_mode;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] start mode change request denied (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			established() ? "not leader" : "not established"));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_end_game()
{
	bool result = false;

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying end game flag set",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.end_game = true;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to end game",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.end_game_valid = true;
			request.end_game = true;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] end game request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_hopper(e_network_game_hopper hopper)
{
	bool result = false;

	match_assert(THIS_FILE, 2459, hopper==_network_game_hopper_none||(hopper>=0&&hopper<k_network_game_hopper_count));

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying hopper change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.hopper = hopper;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change hopper",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.hopper_valid = true;
			request.hopper = hopper;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] hopper change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_clear_matchmaking_result()
{
	bool result = false;

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying matchmaking result clear",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.matchmaking_result = _life_cycle_matchmaking_result_none;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to clear matchmaking result",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.matchmaking_result_valid = true;
			request.matchmaking_result = _life_cycle_matchmaking_result_none;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] matchmaking result clear request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_matchmaking_composition(
	c_network_matchmaking_composition const *matchmaking_composition)
{
	bool result = false;

	if (established() && is_leader())
	{
		if (matchmaking_composition == NULL || matchmaking_composition->valid())
		{
			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:parameters: [%s] local host applying matchmaking composition change",
					transport_secure_identifier_to_string(&m_session_id)));

				if (matchmaking_composition == NULL)
				{
					m_session_parameters.matchmaking_composition_exists = false;
					csmemset(&m_session_parameters.matchmaking_composition, 0, sizeof(m_session_parameters.matchmaking_composition));
				}
				else
				{
					m_session_parameters.matchmaking_composition_exists = true;
					m_session_parameters.matchmaking_composition = *matchmaking_composition;
				}
				m_session_parameters.update_number++;
				result = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:parameters: [%s] sending parameters-request to change matchmaking composition",
					transport_secure_identifier_to_string(&m_session_id)));

				s_network_message_parameters_request request;
				csmemset(&request, 0, sizeof(request));
				request.session_id = m_session_id;
				request.matchmaking_composition_valid = true;
				if (matchmaking_composition != NULL)
				{
					request.matchmaking_composition_exists = true;
					request.matchmaking_composition = *matchmaking_composition;
				}
				send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
				result = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:parameters: [%s] leader requested matchmaking composition change denied (invalid matchmaking composition)",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] matchmaking composition change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_map(
	e_campaign_id campaign_id,
	e_map_id map_id,
	char const *scenario_path)
{
	bool result = false;

	match_assert(THIS_FILE, 2631, scenario_path!=NULL);
	match_assert(THIS_FILE, 2632, scenario_path[0]!='\0');
	match_assert(THIS_FILE, 2633, map_id!=_map_id_none);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying map change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.campaign_id = campaign_id;
			m_session_parameters.map_id = map_id;
			csstrnzcpy(m_session_parameters.scenario_path, scenario_path, sizeof(m_session_parameters.scenario_path));
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change map",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.map_valid = true;
			request.campaign_id = campaign_id;
			request.map_id = map_id;
			csstrnzcpy(request.scenario_path, scenario_path, sizeof(request.scenario_path));
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] map change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_simulation_protocol(long simulation_protocol)
{
	bool result = false;

	match_assert(THIS_FILE, 2687, simulation_protocol>=0 && simulation_protocol<k_network_game_simulation_protocol_count);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying simulation protocol change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.simulation_protocol = simulation_protocol;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change simulation protocol",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.simulation_protocol_valid = true;
			request.simulation_protocol = simulation_protocol;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] simulation procotol change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_variant(s_game_variant const *game_variant)
{
	bool result = false;

	s_game_variant variant;
	if (game_variant != NULL && game_variant->game_engine_index != _game_engine_type_none)
	{
		match_assert(THIS_FILE, 2740, game_engine_variant_is_valid(game_variant));
		variant = *game_variant;
	}
	else
	{
		csmemset(&variant, 0, sizeof(variant));
	}

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying variant change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.game_variant = variant;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change variant",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.variant_valid = true;
			request.variant = variant;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] variant change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_playlist_name(wchar_t const *playlist_name)
{
	bool result = false;

	match_assert(THIS_FILE, 2796, playlist_name!=NULL);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying playlist name change",
				transport_secure_identifier_to_string(&m_session_id)));

			ustrnzcpy(m_session_parameters.playlist_name, playlist_name, NUMBEROF(m_session_parameters.playlist_name));
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change playlist name",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.playlist_name_valid = true;
			ustrnzcpy(request.playlist_name, playlist_name, NUMBEROF(request.playlist_name));
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] variant change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_ui_state(s_network_ui_state const *ui_state)
{
	bool result = false;

	match_assert(THIS_FILE, 2846, ui_state!=NULL);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying ui state change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.ui_state = *ui_state;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change playlist name",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.ui_state_valid = true;
			request.ui_state = *ui_state;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] variant change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_campaign_difficulty(short campaign_difficulty)
{
	bool result = false;

	match_assert(THIS_FILE, 2896, campaign_difficulty==NONE || (campaign_difficulty>=0 && campaign_difficulty<k_campaign_difficulty_levels_count));

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying campaign difficulty change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.campaign_difficulty = campaign_difficulty;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change campaign difficulty",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.campaign_difficulty_valid = true;
			request.campaign_difficulty = campaign_difficulty;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] campaign difficulty change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_language(e_language language)
{
	bool result = false;

	match_assert(THIS_FILE, 2946, language>=0 && language<k_language_count);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying language change [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_language_display_name(language)));

			m_session_parameters.language = language;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] parameters-request to change language [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_language_display_name(language)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.language_valid = true;
			request.language = language;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] language change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_privacy_mode(long privacy_mode)
{
	bool result = false;

	match_assert(THIS_FILE, 2999, privacy_mode>=0 && privacy_mode<k_network_game_privacy_count);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying privacy mode change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.privacy_mode = privacy_mode;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] parameters-request to change privacy mode",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.privacy_mode_valid = true;
			request.privacy_mode = privacy_mode;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] privacy mode change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_stop_countdown_timer()
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host stopping coutdown timer",
			transport_secure_identifier_to_string(&m_session_id)));

		apply_countdown_timer(m_session_membership.leader_peer_index, false, 0, _network_game_countdown_delayed_reason_none, NULL);
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] round id change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_countdown_timer(
	bool countdown_running,
	long countdown_timer,
	e_network_game_countdown_delayed_reason delayed_reason,
	s_player_identifier const *responsible_player)
{
	bool result = false;

	match_assert(THIS_FILE, 3075, countdown_timer>=0);

	if (established())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying countdown timer request (running=%d, timer=%d, delay=%d)",
				transport_secure_identifier_to_string(&m_session_id),
				countdown_running,
				countdown_timer,
				delayed_reason));

			apply_countdown_timer(m_local_peer_index, countdown_running, countdown_timer, delayed_reason, responsible_player);
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending countdown-timer request (running=%d, timer=%d, delay=%d)",
				transport_secure_identifier_to_string(&m_session_id),
				countdown_running,
				countdown_timer,
				delayed_reason));

			s_network_message_countdown_timer message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.countdown_running = countdown_running;
			message.countdown_timer = countdown_timer;
			message.delayed_reason = delayed_reason;
			if (delayed_reason == _network_game_countdown_delayed_reason_player)
			{
				match_assert(THIS_FILE, 3105, responsible_player!=NULL);
				match_assert(THIS_FILE, 3106, memcmp(responsible_player, g_zero_buffer, sizeof(*responsible_player))!=0);
				message.responsible_identifier = *responsible_player;
			}
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_countdown_timer, sizeof(message), &message);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] countdown timer change request denied (not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_remote_join_data(
	s_network_session_remote_session_join_data const *remote_join_data)
{
	bool result = false;

	if (established())
	{
		if (remote_join_data == NULL || remote_session_join_data_valid(remote_join_data))
		{
			if (is_leader())
			{
				if (is_host())
				{
					NETWORK_EVENT(_network_event_level_status, (
						"session:parameters: [%s] local host applying remote join data change",
						transport_secure_identifier_to_string(&m_session_id)));

					if (remote_join_data == NULL)
					{
						m_session_parameters.remote_session_join_data_exists = false;
						csmemset(&m_session_parameters.remote_session_join_data, 0, sizeof(m_session_parameters.remote_session_join_data));
					}
					else
					{
						m_session_parameters.remote_session_join_data_exists = true;
						m_session_parameters.remote_session_join_data = *remote_join_data;
					}
					m_session_parameters.update_number++;
					result = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_status, (
						"session:parameters: [%s] sending parameters-request to change remote join data",
						transport_secure_identifier_to_string(&m_session_id)));

					s_network_message_parameters_request request;
					csmemset(&request, 0, sizeof(request));
					request.session_id = m_session_id;
					request.remote_join_data_valid = true;
					if (remote_join_data != NULL)
					{
						request.remote_join_data_exists = true;
						request.remote_join_data = *remote_join_data;
					}
					send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
					result = true;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:parameters: [%s] remote join data change denied (not leader)",
					transport_secure_identifier_to_string(&m_session_id)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:parameters: [%s] remote join data change denied (invalid join session [%s])",
				transport_secure_identifier_to_string(&m_session_id),
				transport_secure_identifier_to_string(&remote_join_data->session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] remote join data change denied (not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_round_id(s_online_arbitration_round_id const *round_id)
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying round id change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.round_id_exists = (round_id != NULL);
		if (m_session_parameters.round_id_exists)
		{
			m_session_parameters.round_id = *round_id;
		}
		else
		{
			csmemset(&m_session_parameters.round_id, 0, sizeof(m_session_parameters.round_id));
		}
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] round id change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_clear_matchmaking_abort()
{
	bool result = false;

	if (established() && is_host())
	{
		if (m_session_parameters.matchmaking_abort_requested)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying matchmaking result change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.matchmaking_abort_requested = false;
			m_session_parameters.update_number++;
		}
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] matchmaking result change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_matchmaking_result(e_life_cycle_matchmaking_result matchmaking_result)
{
	bool result = false;

	if (established() && is_host())
	{
		if (m_session_parameters.matchmaking_result != matchmaking_result)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying matchmaking result change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.matchmaking_result = matchmaking_result;
			m_session_parameters.update_number++;
		}
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] matchmaking result change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_matchmaking_state(
	c_network_matchmaking_state const *matchmaking_state)
{
	bool result = false;

	match_assert(THIS_FILE, 3324, matchmaking_state!=NULL);
	match_assert(THIS_FILE, 3325, matchmaking_state->valid());

	if (established() && is_host())
	{
		if (csmemcmp(matchmaking_state, &m_session_parameters.matchmaking_state, sizeof(*matchmaking_state)) != 0)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying matchmaking state change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.matchmaking_state = *matchmaking_state;
			m_session_parameters.update_number++;
		}
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] matchmaking state change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_matchmaking_composition(
	c_network_matchmaking_composition const *matchmaking_composition)
{
	bool result = false;

	if (established() && is_host())
	{
		if (matchmaking_composition == NULL || matchmaking_composition->valid())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying matchmaking composition change",
				transport_secure_identifier_to_string(&m_session_id)));

			if (matchmaking_composition == NULL)
			{
				m_session_parameters.matchmaking_composition_exists = false;
				csmemset(&m_session_parameters.matchmaking_composition, 0, sizeof(m_session_parameters.matchmaking_composition));
			}
			else
			{
				m_session_parameters.matchmaking_composition_exists = true;
				m_session_parameters.matchmaking_composition = *matchmaking_composition;
			}
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:parameters: [%s] matchmaking composition change denied (invalid matchmaking composition)",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] matchmaking composition change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_remote_join_data(
	s_network_session_remote_session_join_data const *remote_join_data)
{
	bool result = false;

	if (established() && is_host())
	{
		if (remote_join_data == NULL || remote_session_join_data_valid(remote_join_data))
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying remote join data change",
				transport_secure_identifier_to_string(&m_session_id)));

			if (remote_join_data == NULL)
			{
				m_session_parameters.remote_session_join_data_exists = false;
				csmemset(&m_session_parameters.remote_session_join_data, 0, sizeof(m_session_parameters.remote_session_join_data));
			}
			else
			{
				m_session_parameters.remote_session_join_data_exists = true;
				m_session_parameters.remote_session_join_data = *remote_join_data;
			}
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:parameters: [%s] remote join data change denied (invalid join session [%s])",
				transport_secure_identifier_to_string(&m_session_id),
				transport_secure_identifier_to_string(&remote_join_data->session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] remote join data change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_maximum_player_count(long maximum_player_count)
{
	bool result = false;

	match_assert(THIS_FILE, 3447, maximum_player_count>=0&&maximum_player_count<=k_network_maximum_players_per_session);

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying maximum player count change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.maximum_player_count = maximum_player_count;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] maximum-player count change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_maximum_peer_count(long maximum_peer_count)
{
	bool result = false;

	match_assert(THIS_FILE, 3476, maximum_peer_count>=0&&maximum_peer_count<=k_network_maximum_machines_per_session);

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying maximum peer count change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.maximum_peer_count = maximum_peer_count;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] maximum-peer count change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_game_instance(unsigned __int64 game_instance)
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying game instance change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.game_instance = game_instance;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] game instance change request denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_clear_end_game()
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host clearing the end game flag",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.end_game = false;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] clearing of end game flag denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_random_seed(dword random_seed)
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying random seed change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.random_seed = random_seed;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] random seed change request denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_initial_participants(
	game_machine_options const *machines,
	game_player_options const *players)
{
	bool result = false;

	match_assert(THIS_FILE, 3588, (machines==NULL) == (players==NULL));

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying initial participants change",
			transport_secure_identifier_to_string(&m_session_id)));

		if (machines != NULL)
		{
			m_session_parameters.initial_participants_exist = true;
			csmemcpy(&m_session_parameters.initial_machines, machines, sizeof(m_session_parameters.initial_machines));
			csmemcpy(m_session_parameters.initial_players, players, sizeof(m_session_parameters.initial_players));
		}
		else
		{
			m_session_parameters.initial_participants_exist = false;
			csmemset(&m_session_parameters.initial_machines, 0, sizeof(m_session_parameters.initial_machines));
			csmemset(m_session_parameters.initial_players, 0, sizeof(m_session_parameters.initial_players));
		}
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] initial participants change request denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_gateway_session(
	s_transport_secure_identifier const *gateway_session_id)
{
	bool result = false;

	if (established())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying gateway session change",
				transport_secure_identifier_to_string(&m_session_id)));

			if (gateway_session_id == NULL)
			{
				m_session_parameters.gateway_session_exists = false;
			}
			else
			{
				m_session_parameters.gateway_session_exists = true;
				csmemcpy(&m_session_parameters.gateway_session_id, gateway_session_id, sizeof(m_session_parameters.gateway_session_id));
			}
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:parameters: [%s] gateway session change request denied (not the host)",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] gateway session change request denied (not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_voice_repeater_index(long voice_repeater_peer_index)
{
	bool result = false;

	match_assert(THIS_FILE, 3672, IN_RANGE(voice_repeater_peer_index, 0, k_network_maximum_players_per_session-1) || (voice_repeater_peer_index == NONE));

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying voice repeater change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.voice_repeater_peer_index = voice_repeater_peer_index;
		m_session_parameters.update_number++;
	}

	return result;
}

bool c_network_session::peer_request_properties_update(
	s_network_session_peer_properties const *peer_properties)
{
	bool success = false;

	match_assert(THIS_FILE, 1311, peer_properties->peer_map_status>=0 && peer_properties->peer_map_status<k_network_session_map_status_count);
	match_assert(THIS_FILE, 1312, peer_properties->peer_arbitration_status>=0&&peer_properties->peer_arbitration_status<k_arbitration_status_count);
	for (long hopper_index = 0; hopper_index < NUMBEROF(peer_properties->peer_hopper_status); hopper_index++)
	{
		match_assert(THIS_FILE, 1317, peer_properties->peer_hopper_status[hopper_index]>=0 && peer_properties->peer_hopper_status[hopper_index]<k_hopper_status_count);
	}

	if (established())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:membership: [%s] applying peer-properties locally",
				transport_secure_identifier_to_string(&m_session_id)));

			match_assert(THIS_FILE, 1329, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
			m_session_membership.peers[m_local_peer_index].peer_in_session = true;
			m_session_membership.peers[m_local_peer_index].properties = *peer_properties;
			m_session_membership.update_number++;
			m_local_membership_update_number++;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:membership: [%s] sending peer-properties request",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_peer_properties message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.properties = *peer_properties;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_peer_properties, sizeof(message), &message);
		}
		success = true;
	}

	return success;
}

bool c_network_session::peer_request_player_add(
	long user_index,
	s_player_identifier const *player_identifier,
	e_controller_index controller_index,
	s_player_configuration const *desired_player_data,
	dword player_voice_settings)
{
	bool result = false;

	match_assert(THIS_FILE, 1371, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 1372, player_identifier);
	match_assert(THIS_FILE, 1373, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 1374, desired_player_data);

	if (established())
	{
		if (is_host())
		{
			long player_index = find_or_add_player(m_local_peer_index, user_index, player_identifier);
			if (player_index != NONE)
			{
				s_network_session_player *player = get_player(player_index);
				player->controller_index = controller_index;
				csmemcpy(&player->desired_player_data, desired_player_data, sizeof(player->desired_player_data));
				player->player_voice_settings = player_voice_settings;
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] local host added user [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					user_index));
				result = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] local host unable to add user [#%d] to session",
					transport_secure_identifier_to_string(&m_session_id),
					user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:membership: [%s] sending player-add request for user [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				user_index));

			s_network_message_player_add message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.user_index = user_index;
			csmemcpy(&message.player_identifier, player_identifier, sizeof(message.player_identifier));
			message.controller_index = controller_index;
			csmemcpy(&message.player_data, desired_player_data, sizeof(message.player_data));
			message.player_voice_settings = player_voice_settings;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_player_add, sizeof(message), &message);
			result = true;
		}
	}

	return result;
}

bool c_network_session::peer_request_player_add_status(
	long user_index,
	s_player_identifier const *player_identifier)
{
	bool result = true;

	match_assert(THIS_FILE, 1433, user_index>=0 && user_index<k_number_of_users);

	if (m_local_user_player_add[user_index].player_add_refused &&
		csmemcmp(player_identifier, &m_local_user_player_add[user_index].player_identifier, sizeof(*player_identifier)) == 0)
	{
		result = false;
	}

	return result;
}

bool c_network_session::peer_request_player_desired_properties_update(
	long user_index,
	e_controller_index controller_index,
	s_player_configuration const *desired_player_data,
	dword player_voice_settings)
{
	bool success = false;

	match_assert(THIS_FILE, 1455, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 1456, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 1457, desired_player_data);

	if (established())
	{
		if (is_host())
		{
			match_assert(THIS_FILE, 1465, m_local_peer_index>=0 && m_local_peer_index<k_network_maximum_machines_per_session);
			long player_index = m_session_membership.peers[m_local_peer_index].user_player_indices[user_index];
			if (player_index != NONE)
			{
				s_network_session_player *player = get_player(player_index);
				NETWORK_EVENT(_network_event_level_status, (
					"session:membership: [%s] local host applying player-properties for user [#%d] player [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					user_index,
					player_index));

				match_assert(THIS_FILE, 1476, player->peer_index==m_local_peer_index);
				match_assert(THIS_FILE, 1477, player->peer_user_index==user_index);
				player->controller_index = controller_index;
				csmemcpy(&player->desired_player_data, desired_player_data, sizeof(player->desired_player_data));
				player->player_voice_settings = player_voice_settings;
				m_session_membership.update_number++;
				m_local_membership_update_number++;
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] local host requested player-properties user [#%d] does not exist",
					transport_secure_identifier_to_string(&m_session_id),
					user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:membership: [%s] sending player-properties request for user [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				user_index));

			s_network_message_player_properties message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.user_index = user_index;
			message.controller_index = controller_index;
			message.player_voice_settings = player_voice_settings;
			csmemcpy(&message.player_data, desired_player_data, sizeof(message.player_data));
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_player_properties, sizeof(message), &message);
			success = true;
		}
	}

	return success;
}

bool c_network_session::peer_request_player_remove(long user_index)
{
	bool success = false;

	match_assert(THIS_FILE, 1528, user_index>=0 && user_index<k_number_of_users);

	if (established())
	{
		if (is_host())
		{
			match_assert(THIS_FILE, 1536, m_local_peer_index>=0 && m_local_peer_index<k_network_maximum_machines_per_session);
			long player_index = m_session_membership.peers[m_local_peer_index].user_player_indices[user_index];
			if (player_index != NONE)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] local host applying player-remove to user [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					user_index));

				session_membership_remove_player_authoritative(player_index);
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] local host requested player-remove user [#%d] does not exist",
					transport_secure_identifier_to_string(&m_session_id),
					user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:membership: [%s] sending player-remove request for user [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				user_index));

			s_network_message_player_remove message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.user_index = user_index;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_player_remove, sizeof(message), &message);
			success = true;
		}
	}

	return success;
}

bool c_network_session::leader_request_delegate_leadership(
	s_transport_secure_address const *leader_address)
{
	bool success = false;

	match_assert(THIS_FILE, 1580, leader_address);

	if (established() && is_leader())
	{
		long new_leader_peer_index = get_peer_from_secure_address(leader_address);
		if (new_leader_peer_index != NONE && new_leader_peer_index != m_session_membership.leader_peer_index)
		{
			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:membership: [%s] applying leadership locally ([#%d] -> [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					m_session_membership.leader_peer_index,
					new_leader_peer_index));

				match_assert(THIS_FILE, 1596, new_leader_peer_index>=0 && new_leader_peer_index<m_session_membership.peer_count);
				m_session_membership.leader_peer_index = new_leader_peer_index;
				m_session_membership.update_number++;
				m_local_membership_update_number++;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:membership: [%s] sending leadership request ([#%d] -> [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					m_session_membership.leader_peer_index,
					new_leader_peer_index));

				s_network_message_delegate_leadership message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				message.desired_leader_address = *leader_address;
				send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_delegate_leadership, sizeof(message), &message);
			}
			success = true;
		}
	}

	return success;
}

bool c_network_session::leader_request_boot_machine(
	s_transport_secure_address const *boot_peer_address)
{
	bool success = false;

	match_assert(THIS_FILE, 1633, boot_peer_address);

	if (established() && is_leader())
	{
		long boot_peer_index = get_peer_from_secure_address(boot_peer_address);
		if (boot_peer_index != NONE && boot_peer_index != m_local_peer_index)
		{
			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] leader request booting machine [#%d] locally",
					transport_secure_identifier_to_string(&m_session_id),
					boot_peer_index));

				session_membership_boot_peer(boot_peer_index, true);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] leader sending boot-machine [#%d] request",
					transport_secure_identifier_to_string(&m_session_id),
					boot_peer_index));

				s_network_message_boot_machine message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				message.boot_peer_address = *boot_peer_address;
				send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_boot_machine, sizeof(message), &message);
			}
			success = true;
		}
	}

	return success;
}

bool c_network_session::host_boot_machine(long peer_index, bool notify)
{
	bool success = false;

	if (is_host())
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:membership: [%s] booting machine [#%d] locally",
			transport_secure_identifier_to_string(&m_session_id),
			peer_index));

		if (m_local_peer_index == peer_index)
		{
			change_local_state_dead(_network_session_death_reason_booted);
		}
		else
		{
			session_membership_boot_peer(peer_index, notify);
		}
		success = true;
	}

	return success;
}

bool c_network_session::host_assume_leadership()
{
	bool success = false;

	if (established())
	{
		if (is_host())
		{
			if (m_session_membership.leader_peer_index != m_local_peer_index)
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:membership: [%s] assuming leadership ([#%d] -> [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					m_session_membership.leader_peer_index,
					m_local_peer_index));

				match_assert(THIS_FILE, 1717, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
				m_session_membership.leader_peer_index = m_local_peer_index;
				m_session_membership.update_number++;
				m_local_membership_update_number++;
			}
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session: membership: [%s] failed assuming leadership, not host of session",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session: membership: [%s] failed assuming leadership, session not established",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return success;
}

bool c_network_session::host_delegate_host(long peer_index, bool randomize_selection)
{
	bool success = false;

	if (host_established())
	{
		match_assert(THIS_FILE, 1752, is_host());
		change_local_state_host_handoff(false, peer_index, randomize_selection);
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session: membership: [%s] failed delegating host, session not host-established",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return success;
}

bool c_network_session::host_set_player_current_properties(
	long player_index,
	s_player_configuration const *current_player_data)
{
	bool success = false;

	match_assert(THIS_FILE, 1772, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 1773, current_player_data);

	if (established() && is_host() && !membership_is_locked())
	{
		s_network_session_player *player = get_player(player_index);
		NETWORK_EVENT(_network_event_level_status, (
			"session:membership: [%s] local host updating current player properties for player [#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			player_index));

		csmemcpy(&player->current_player_data, current_player_data, sizeof(player->current_player_data));
		m_session_membership.update_number++;
		m_local_membership_update_number++;
		success = true;
	}

	return success;
}

bool c_network_session::handle_leave_request(transport_address const *incoming_address)
{
	long peer_index = get_peer_from_incoming_address(incoming_address);
	bool left_successfully = false;

	match_assert(THIS_FILE, 4179, is_host());

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:membership: [%s] leave-request received from peer [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		left_successfully = handle_leave_internal(peer_index);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] leave-request received from an incorrect peer [%s] (invalid or local)",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));
	}

	return left_successfully;
}

void c_network_session::handle_leave_acknowledgement(transport_address const *incoming_address)
{
	if (current_local_state() == _network_session_state_peer_leaving)
	{
		long peer_index = get_peer_from_incoming_address(incoming_address);
		if (peer_index == m_session_host_peer_index)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:membership: [%s] leave-acknowledgement received, leave is now complete",
				transport_secure_identifier_to_string(&m_session_id)));

			disconnect();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:membership: [%s] leave-acknowledgement received from invalid source '%s' (peer [%s] != host [%s])",
				transport_secure_identifier_to_string(&m_session_id),
				transport_address_get_string(incoming_address),
				get_peer_description(peer_index),
				get_peer_description(m_session_host_peer_index)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] leave-acknowledgement received but not trying to leave (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}
}

bool c_network_session::handle_session_disband(
	transport_address const *incoming_address,
	s_network_message_session_disband const *message)
{
	bool handled_message = false;

	if (host_exists_at_incoming_address(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] session-disband received from host",
			transport_secure_identifier_to_string(&m_session_id)));

		if (waiting_for_host_connection(incoming_address))
		{
			host_connection_refused(incoming_address);
		}
		else
		{
			handle_disconnection();
		}
		handled_message = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] session-disband received from a source '%s' other than the host",
			transport_secure_identifier_to_string(&m_session_id),
			transport_address_get_string(incoming_address)));
	}

	return handled_message;
}

bool c_network_session::handle_session_boot(
	transport_address const *incoming_address,
	s_network_message_session_boot const *message)
{
	bool handled_message = false;

	if (host_exists_at_incoming_address(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: %s session-boot received from host",
			transport_secure_identifier_to_string(&m_session_id)));

		if (waiting_for_host_connection(incoming_address))
		{
			host_connection_refused(incoming_address);
		}
		else
		{
			change_local_state_dead(_network_session_death_reason_booted);
		}
		handled_message = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:protocol: [%s] session-boot received from a source other than the host (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			transport_address_get_string(incoming_address)));
	}

	return handled_message;
}

bool c_network_session::handle_peer_properties(
	long channel_index,
	s_network_message_peer_properties const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			s_network_session_peer *peer = &m_session_membership.peers[peer_index];
			bool membership_changed = false;
			if (!peer->peer_in_session)
			{
				peer->peer_in_session = true;
				membership_changed = true;
			}
			if (csmemcmp(&peer->properties, &message->properties, sizeof(message->properties)) != 0)
			{
				peer->properties = message->properties;
				membership_changed = true;
			}

			if (membership_changed)
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:membership: [%s] peer-properties accepted for peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));

				m_session_membership.update_number++;
				m_local_membership_update_number++;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] peer-properties discarded as irrelevant (from peer [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] peer-properties received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] peer-properties received but not host, can't update properties (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_delegate_leadership(
	long channel_index,
	s_network_message_delegate_leadership const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		long desired_leader_peer_index = get_peer_from_secure_address(&message->desired_leader_address);
		if (peer_index == m_session_membership.leader_peer_index && peer_index != m_local_peer_index)
		{
			if (desired_leader_peer_index != NONE)
			{
				if (m_session_membership.leader_peer_index != desired_leader_peer_index)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:membership: [%s] delegate-leadership accepted from peer [#%d] -> peer [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						desired_leader_peer_index));

					match_assert(THIS_FILE, 7033, desired_leader_peer_index>=0 && desired_leader_peer_index<m_session_membership.peer_count);
					m_session_membership.leader_peer_index = desired_leader_peer_index;
					m_session_membership.update_number++;
					m_local_membership_update_number++;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:membership: [%s] delegate-leadership discarded as irrelevant from peer [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index));
				}
				handled_message = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] delegate-leadership received specifying invalid peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					desired_leader_peer_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] delegate-leadership received from invalid peer [#%d] (leader [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.leader_peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:membership: [%s] delegate-leadership received but not host, can't update properties (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_boot_machine(
	long channel_index,
	s_network_message_boot_machine const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		long desired_boot_peer_index = get_peer_from_secure_address(&message->boot_peer_address);
		if (peer_index == m_session_membership.leader_peer_index && peer_index != m_local_peer_index)
		{
			if (desired_boot_peer_index != NONE && desired_boot_peer_index != peer_index)
			{
				if (desired_boot_peer_index == m_local_peer_index)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:membership: [%s] boot-machine request received booting host peer [#%d] (from [#%d])",
						transport_secure_identifier_to_string(&m_session_id),
						desired_boot_peer_index,
						peer_index));

					change_local_state_dead(_network_session_death_reason_booted);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:membership: [%s] boot-machine request received booting non-host peer [#%d] (from [#%d])",
						transport_secure_identifier_to_string(&m_session_id),
						desired_boot_peer_index,
						peer_index));

					session_membership_boot_peer(desired_boot_peer_index, true);
				}
				handled_message = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] boot-machine request received specifying invalid peer [#%d] (from [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					desired_boot_peer_index,
					peer_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] boot-machine request received from invalid peer [#%d] (leader [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.leader_peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:membership: [%s] boot-machine request received but not host, can't update properties (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_player_add(
	long channel_index,
	s_network_message_player_add const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			long player_index = find_or_add_player(peer_index, message->user_index, &message->player_identifier);
			if (player_index != NONE)
			{
				s_network_session_player *player = get_player(player_index);
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] player-add accepted for peer/user/player [#%d]/[#%d]/[#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index,
					message->user_index,
					player_index));

				player->controller_index = message->controller_index;
				csmemcpy(&player->desired_player_data, &message->player_data, sizeof(player->desired_player_data));
				player->player_voice_settings = message->player_voice_settings;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] player-add couldn't add player for peer/user [#%d]/[#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index,
					message->user_index));

				s_network_message_player_refuse refuse_message;
				csmemset(&refuse_message, 0, sizeof(refuse_message));
				refuse_message.session_id = m_session_id;
				refuse_message.user_index = message->user_index;
				refuse_message.player_identifier = message->player_identifier;
				send_message_to_peer(_session_message_reliable, peer_index, _network_message_player_refuse, sizeof(refuse_message), &refuse_message);
			}
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] player-add received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] player-add received but host, can't add players",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return handled_message;
}

bool c_network_session::handle_player_refuse(
	long channel_index,
	s_network_message_player_refuse const *message)
{
	bool handled_message = false;

	if (established() && channel_is_authoritative(channel_index))
	{
		if (message->user_index >= 0 && message->user_index < k_number_of_users)
		{
			match_assert(THIS_FILE, 7206, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
			if (m_session_membership.peers[m_local_peer_index].user_player_indices[message->user_index] == NONE)
			{
				m_local_user_player_add[message->user_index].player_add_refused = true;
				m_local_user_player_add[message->user_index].player_identifier = message->player_identifier;

				NETWORK_EVENT(_network_event_level_warning, (
					"session:membership: [%s] player-refuse received from host (local user [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:membership: [%s] player-refuse received from host for user [#%d] already associated with player [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index,
					m_session_membership.peers[m_local_peer_index].user_player_indices[message->user_index]));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] player-refuse received for invalid user index [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				message->user_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] player-refuse received over incoming channel but not authoritative",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return handled_message;
}

bool c_network_session::handle_player_remove(
	long channel_index,
	s_network_message_player_remove const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			if (message->user_index >= 0 && message->user_index < k_number_of_users)
			{
				long player_index = m_session_membership.peers[peer_index].user_player_indices[message->user_index];
				if (player_index != NONE)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:membership: [%s] player-remove accepted for peer/user/player [#%d]/[#%d]/[#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						message->user_index,
						player_index));

					session_membership_remove_player_authoritative(player_index);
					handled_message = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:membership: [%s] player-remove received but no player associated with peer/user [#%d]/[#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						message->user_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] player-remove received for invalid user_index [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] player-remove received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] player-remove received but not host, can't remove players",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return handled_message;
}

bool c_network_session::handle_player_properties(
	long channel_index,
	s_network_message_player_properties const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			if (message->user_index >= 0 && message->user_index < k_number_of_users)
			{
				long player_index = m_session_membership.peers[peer_index].user_player_indices[message->user_index];
				if (player_index != NONE)
				{
					s_network_session_player *player = get_player(player_index);
					bool updated = false;
					if (player->controller_index != message->controller_index)
					{
						player->controller_index = message->controller_index;
						updated = true;
					}
					if (csmemcmp(&player->desired_player_data, &message->player_data, sizeof(message->player_data)) != 0)
					{
						csmemcpy(&player->desired_player_data, &message->player_data, sizeof(message->player_data));
						updated = true;
					}
					if (player->player_voice_settings != message->player_voice_settings)
					{
						player->player_voice_settings = message->player_voice_settings;
						updated = true;
					}
					if (updated)
					{
						m_session_membership.update_number++;
						m_local_membership_update_number++;
					}
					NETWORK_EVENT(_network_event_level_status, (
						"session:membership: [%s] player-properties accepted for peer/user/player [#%d]/[#%d]/[#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						message->user_index,
						player_index));
					handled_message = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:membership: [%s] player-properties received but no player associated with peer/user [#%d]/[#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						message->user_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] player-properties received for invalid user_index [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] player-properties received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] player-properties received but not host, can't update players",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return handled_message;
}

void c_network_session::update_reservations()
{
	s_network_session_player_reservation *reservation = m_player_reservations;
	s_network_session_player_reservation *reservation_end = reservation + NUMBEROF(m_player_reservations);

	match_assert(THIS_FILE, 11805, is_host());

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid &&
			reservation->reservation_timeout_msec != k_network_session_player_reservation_timeout_never &&
			network_time_since(reservation->reservation_timestamp) > reservation->reservation_timeout_msec)
		{
			reservation->reservation_valid = false;

			NETWORK_EVENT(_network_event_level_status, (
				"session:reservations: [%s] player reservation removed for player %s due to timeout",
				transport_secure_identifier_to_string(&m_session_id),
				player_identifier_get_string(&reservation->player_identifier)));
		}

		reservation++;
	}
}

long c_network_session::get_player_space_available() const
{
	long space_available = m_session_parameters.maximum_player_count - (get_player_space_reserved() + m_session_membership.player_count);

	match_assert(THIS_FILE, 11831, is_host());
	match_assert(THIS_FILE, 11832, space_available>=0);
	match_assert(THIS_FILE, 11833, m_session_membership.player_count <= m_session_parameters.maximum_player_count);
	match_assert(THIS_FILE, 11834, m_session_parameters.maximum_player_count <= k_network_maximum_players_per_session);

	return space_available;
}

s_network_session_player_reservation const *c_network_session::iterate_player_reservations(
	s_network_session_player_reservation const *previous_reservation) const
{
	s_network_session_player_reservation const *reservation = m_player_reservations;
	s_network_session_player_reservation const *reservation_end = reservation + NUMBEROF(m_player_reservations);

	if (previous_reservation != NULL)
	{
		reservation = previous_reservation + 1;
	}

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid)
		{
			break;
		}
		reservation++;
	}

	if (reservation == reservation_end)
	{
		reservation = NULL;
	}

	return reservation;
}

bool c_network_session::add_player_reservations(
	long player_count,
	long reservation_timeout_msec,
	s_player_identifier const *player_ids,
	long const *player_skill_levels,
	s_transport_secure_nonce const *party_nonce)
{
	bool result = true;

	for (long player_index = 0; player_index < player_count && result; player_index++)
	{
		result = add_player_reservation(reservation_timeout_msec, &player_ids[player_index], player_skill_levels[player_index], party_nonce);
	}

	return result;
}

bool c_network_session::add_player_reservation(
	long reservation_timeout_msec,
	s_player_identifier const *player_id,
	long player_skill_level,
	s_transport_secure_nonce const *party_nonce)
{
	s_network_session_player_reservation *reservation = m_player_reservations;
	s_network_session_player_reservation *reservation_end = reservation + NUMBEROF(m_player_reservations);
	bool result = false;

	match_assert(THIS_FILE, 11918, player_id!=NULL);
	match_assert(THIS_FILE, 11919, party_nonce!=NULL);
	match_assert(THIS_FILE, 11921, reservation_timeout_msec==k_network_session_player_reservation_timeout_never|| reservation_timeout_msec>0);
	match_assert(THIS_FILE, 11923, is_host());
	match_assert(THIS_FILE, 11924, get_player_space_available()>0);

	while (reservation < reservation_end)
	{
		if (!reservation->reservation_valid)
		{
			csmemcpy(&reservation->player_identifier, player_id, sizeof(*player_id));
			reservation->reservation_timestamp = network_time_get();
			reservation->reservation_timeout_msec = reservation_timeout_msec;
			reservation->party_nonce = *party_nonce;
			reservation->player_skill_level = player_skill_level;
			reservation->reservation_valid = true;
			reservation->reservation_filled = player_is_member(&reservation->player_identifier);
			result = true;

			NETWORK_EVENT(_network_event_level_status, (
				"session:reservations: [%s] player reservation added for player %s",
				transport_secure_identifier_to_string(&m_session_id),
				player_identifier_get_string(&reservation->player_identifier)));

			break;
		}

		reservation++;
	}

	return result;
}

long c_network_session::remove_player_reservations(
	s_transport_secure_nonce const *party_nonce)
{
	s_network_session_player_reservation *reservation = m_player_reservations;
	s_network_session_player_reservation *reservation_end = reservation + NUMBEROF(m_player_reservations);
	long reservations_removed = 0;

	match_assert(THIS_FILE, 11997, is_host());
	match_assert(THIS_FILE, 11998, party_nonce);

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid &&
			csmemcmp(party_nonce, &reservation->party_nonce, sizeof(*party_nonce)) == 0)
		{
			reservation->reservation_valid = false;
			reservations_removed++;

			NETWORK_EVENT(_network_event_level_status, (
				"session:reservations: [%s] player reservation removed for player %s",
				transport_secure_identifier_to_string(&m_session_id),
				player_identifier_get_string(&reservation->player_identifier)));
		}

		reservation++;
	}

	return reservations_removed;
}

void c_network_session::remove_player_reservation(
	s_player_identifier const *player_id)
{
	s_network_session_player_reservation *reservation = NULL;

	match_assert(THIS_FILE, 12026, is_host());
	match_assert(THIS_FILE, 12027, player_id);

	bool reservation_found = find_reservation(player_id, &reservation);
	match_assert(THIS_FILE, 12030, reservation_found);

	if (reservation_found)
	{
		match_assert(THIS_FILE, 12034, reservation!=NULL);
		match_assert(THIS_FILE, 12035, reservation->reservation_valid);

		reservation->reservation_valid = false;

		NETWORK_EVENT(_network_event_level_status, (
			"session:reservations: [%s] player reservation removed for player %s",
			transport_secure_identifier_to_string(&m_session_id),
			player_identifier_get_string(&reservation->player_identifier)));
	}
}

long c_network_session::can_accept_join_request(
	s_network_session_join_request const *join_request) const
{
	long refuse_reason = _network_join_refuse_reason_none;

	if (!is_host())
	{
		refuse_reason = _network_join_refuse_reason_session_not_joinable;
	}
	if (refuse_reason == _network_join_refuse_reason_none && !join_allowed_by_privacy())
	{
		refuse_reason = _network_join_refuse_reason_session_privacy;
	}
	if (refuse_reason == _network_join_refuse_reason_none && membership_is_locked())
	{
		refuse_reason = _network_join_refuse_reason_session_not_joinable;
	}
	if (refuse_reason == _network_join_refuse_reason_none && !peer_is_member(&join_request->joining_machine_address))
	{
		if (session_is_full(1, join_request->joining_player_count) ||
			!player_space_is_available(join_request->joining_player_count, join_request->create_player_reservations, join_request->joining_player_ids))
		{
			refuse_reason = _network_join_refuse_reason_session_full;
		}
	}

	return refuse_reason;
}

bool c_network_session::handle_join_request(
	transport_address const *incoming_address,
	s_network_message_join_request const *message)
{
	long refuse_reason = _network_join_refuse_reason_none;

	match_assert(THIS_FILE, 12128, is_host());

	s_network_session_join_request join_request;
	csmemset(&join_request, 0, sizeof(join_request));
	join_request = message->join_request;

	if (refuse_reason == _network_join_refuse_reason_none)
	{
		refuse_reason = can_accept_join_request(&join_request);
	}

	if (refuse_reason == _network_join_refuse_reason_none && m_request_handler != NULL)
	{
		m_request_handler->handle_join_request(incoming_address, &join_request);
	}
	else
	{
		acknowledge_join_request(incoming_address, &join_request, refuse_reason);
	}

	return true;
}

bool c_network_session::acknowledge_join_request(
	transport_address const *incoming_address,
	s_network_session_join_request const *join_request,
	long refuse_reason)
{
	bool result = false;

	if (refuse_reason == _network_join_refuse_reason_none)
	{
		match_assert(THIS_FILE, 12164, is_host());
		match_assert(THIS_FILE, 12165, can_accept_join_request(join_request)==_network_join_refuse_reason_none);

		if (join_accept(
			&join_request->join_nonce,
			&join_request->joining_machine_address,
			join_request->joining_player_count,
			join_request->joining_player_ids,
			join_request->joining_player_skill_levels,
			join_request->create_player_reservations,
			join_request->player_reservation_timeout_msec,
			&join_request->party_nonce,
			&refuse_reason))
		{
			result = true;
		}
		else
		{
			match_assert(THIS_FILE, 12183, refuse_reason!=_network_join_refuse_reason_none);
		}
	}

	if (!result)
	{
		match_assert(THIS_FILE, 12192, refuse_reason!=_network_join_refuse_reason_none);

		NETWORK_EVENT(_network_event_level_message, (
			"messages:join-request: [%s] join failed, sending refusal (%s) to '%s'",
			transport_secure_identifier_to_string(&m_session_id),
			network_message_join_refuse_get_reason_string(refuse_reason),
			transport_secure_address_get_string(&join_request->joining_machine_address)));

		s_network_message_join_refuse refuse_message;
		csmemset(&refuse_message, 0, sizeof(refuse_message));
		refuse_message.session_id = m_session_id;
		refuse_message.join_refuse_reason = refuse_reason;
		m_message_gateway->send_message_directed(incoming_address, _network_message_join_refuse, sizeof(refuse_message), &refuse_message);
	}

	return result;
}

void c_network_session::session_mode_transition_complete()
{
	match_assert(THIS_FILE, 822, established() && is_host());

	if (m_local_pending_mode_transition)
	{
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *test_local_peer = get_local_peer(peer_index);
			match_assert(THIS_FILE, 835, !test_local_peer->mode_transition_pending);
		}

		NETWORK_EVENT(_network_event_level_message, (
			"session:mode: [%s] mode transition complete to [#%d](%d)",
			transport_secure_identifier_to_string(&m_session_id),
			m_session_parameters.session_mode_sequence_number,
			m_session_parameters.session_mode));

		m_local_pending_mode_transition = false;
	}
}

void c_network_session::host_connection_refused(transport_address const *incoming_address)
{
	if (waiting_for_host_connection(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:join: [%s] host connection refused, aborting join",
			transport_secure_identifier_to_string(&m_session_id)));

		match_assert(THIS_FILE, 4010, current_local_state()==_network_session_state_peer_joining);
		disconnect();
	}
}

void c_network_session::join_abort_successful(transport_address const *incoming_address)
{
	if (current_local_state() == _network_session_state_peer_join_abort)
	{
		match_assert(THIS_FILE, 4046, transport_address_valid(&m_local_state_data.peer_join_abort.join_usable_address));

		if (transport_address_equivalent(incoming_address, &m_local_state_data.peer_join_abort.join_usable_address, false))
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:join: [%s] join-abort-refusal received, join is now aborted",
				transport_secure_identifier_to_string(&m_session_id)));

			disconnect();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:join: [%s] join-abort-refusal received from an incorrect source (%s)",
				transport_secure_identifier_to_string(&m_session_id),
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:join: [%s] join-abort-refusal received but not trying to abort a join",
			transport_secure_identifier_to_string(&m_session_id)));
	}
}

void c_network_session::disconnect_local_peer(long peer_index)
{
	s_local_session_peer *local_peer = get_local_peer(peer_index);

	bool mode_transition_complete = false;
	if (established() && is_host() && local_peer->is_remote_peer && local_peer->mode_transition_pending)
	{
		long other_peer_index;
		bool other_peer_pending = false;

		match_assert(THIS_FILE, 8171, m_local_pending_mode_transition);

		for (other_peer_index = 0; other_peer_index < k_network_maximum_machines_per_session; other_peer_index++)
		{
			s_local_session_peer const *other_peer = &m_local_peer_state[other_peer_index];
			if (other_peer_index != peer_index && other_peer->peer_valid &&
				other_peer->is_remote_peer && other_peer->mode_transition_pending)
			{
				other_peer_pending = true;
				break;
			}
		}

		if (!other_peer_pending)
		{
			mode_transition_complete = true;
		}
	}

	if (local_peer->observer_channel_index != NONE)
	{
		m_observer->observer_channel_release(observer_owner(), local_peer->observer_channel_index);
		local_peer->observer_channel_index = NONE;
	}

	csmemset(local_peer, 0, sizeof(*local_peer));
	local_peer->observer_channel_index = NONE;
}

void c_network_session::session_membership_boot_peer(long peer_index, bool notify)
{
	match_assert(THIS_FILE, 8369, established() && is_host());

	if (!membership_is_locked())
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] booting peer [#%d] (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			peer_index,
			notify ? "NOTIFY" : "SILENT"));

		if (notify)
		{
			s_network_message_session_boot message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			send_message_to_peer(_session_message_fastest, peer_index, _network_message_session_boot, sizeof(message), &message);
		}
		session_membership_remove_peer_internal(peer_index);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] unable to boot peer [#%d] membership is locked",
			transport_secure_identifier_to_string(&m_session_id),
			peer_index));
	}
}

void c_network_session::session_membership_disband_peer(long peer_index)
{
	match_assert(THIS_FILE, 8404, established() && is_host());
	match_assert(THIS_FILE, 8405, m_local_peer_index!=peer_index);

	NETWORK_EVENT(_network_event_level_message, (
		"session:protocol: [%s] disbanding peer [%s]",
		transport_secure_identifier_to_string(&m_session_id),
		get_peer_description(peer_index)));

	s_network_message_session_disband message;
	csmemset(&message, 0, sizeof(message));
	message.session_id = m_session_id;
	send_message_to_peer(_session_message_fastest, peer_index, _network_message_session_disband, sizeof(message), &message);
	session_membership_remove_peer_internal(peer_index);
}

void c_network_session::session_membership_add_player_authoritative(
	long player_index,
	long peer_index,
	long user_index,
	s_player_identifier const *player_identifier)
{
	match_assert(THIS_FILE, 8639, established() && is_host());
	session_membership_add_player_internal(player_index, peer_index, user_index, player_identifier);
	m_session_membership.update_number++;
	m_local_membership_update_number++;
}

void c_network_session::session_membership_remove_player_authoritative(long player_index)
{
	match_assert(THIS_FILE, 8714, established() && is_host());
	session_membership_remove_player_internal(player_index);
	m_session_membership.update_number++;
	m_local_membership_update_number++;
}

void c_network_session::reset_local_host_state(bool clear_parameters)
{
	csmemset(&m_session_transmitted_membership, 0, sizeof(m_session_transmitted_membership));
	m_session_transmitted_membership.update_number = NONE;
	csmemset(&m_session_transmitted_parameters, 0, sizeof(m_session_transmitted_parameters));
	m_session_transmitted_parameters.update_number = NONE;
	csmemset(m_player_reservations, 0, sizeof(m_player_reservations));
	m_local_pending_mode_transition = false;
	m_session_host_transition_peer_index = NONE;

	for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		m_local_peer_state[peer_index].mode_transition_pending = false;
		m_local_peer_state[peer_index].membership_update_number = NONE;
		m_local_peer_state[peer_index].parameters_update_number = NONE;
		m_local_peer_state[peer_index].peer_needs_reestablishment = false;
	}

	if (clear_parameters)
	{
		m_session_parameters.maximum_peer_count = k_network_maximum_machines_per_session;
		m_session_parameters.maximum_player_count = k_network_maximum_players_per_session;

		if (network_globals.maximum_peer_count != 0)
		{
			m_session_parameters.maximum_peer_count = PIN(network_globals.maximum_peer_count, 1, k_network_maximum_machines_per_session);
		}

		if (network_globals.maximum_player_count != 0)
		{
			m_session_parameters.maximum_player_count = PIN(network_globals.maximum_player_count, 1, k_network_maximum_players_per_session);
		}

		m_session_parameters.update_number++;
	}
}

void c_network_session::membership_updated() const
{
	for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_network_session_peer const *peer = get_peer(peer_index);
		s_local_session_peer const *local_peer = get_local_peer(peer_index);
		if (peer->properties.peer_name[0] && local_peer->observer_channel_index != NONE)
		{
			char peer_name[256];
			wchar_string_to_ascii_string(peer->properties.peer_name, peer_name, sizeof(peer_name));
			m_observer->observer_channel_set_remote_host_name(observer_owner(), local_peer->observer_channel_index, peer_name);
		}
	}
}

void c_network_session::change_local_state_peer_join_abort()
{
	match_assert(THIS_FILE, 9773, m_local_state==_network_session_state_peer_joining);

	s_local_state_data_peer_join_abort state_data;
	csmemset(&state_data, 0, sizeof(state_data));
	state_data.join_remote_address = m_local_state_data.peer_joining.join_remote_address;
	state_data.join_usable_address = m_local_state_data.peer_joining.join_usable_address;
	state_data.joining_local_address = m_local_state_data.peer_joining.join_request.joining_machine_address;
	state_data.join_nonce = m_local_state_data.peer_joining.join_request.join_nonce;
	state_data.join_initiated_timestamp = m_local_state_data.peer_joining.join_initiated_timestamp;
	state_data.join_abort_initiated_timestamp = network_time_get();

	reset_connection_state();
	csmemset(&m_session_parameters, 0, sizeof(m_session_parameters));
	m_session_parameters.update_number = NONE;
	csmemset(&m_session_membership, 0, sizeof(m_session_membership));
	m_session_membership.update_number = NONE;
	m_session_host_peer_index = NONE;

	for (long peer_index = 0; peer_index < k_network_maximum_machines_per_session; peer_index++)
	{
		if (m_local_peer_state[peer_index].peer_valid)
		{
			disconnect_local_peer(peer_index);
		}
	}

	m_local_peer_index = NONE;

	change_local_state_internal(_network_session_state_peer_join_abort, sizeof(state_data), &state_data);
	check_to_send_peer_join_abort();
}

void c_network_session::change_local_state_host_established()
{
	if (!is_host())
	{
		bool mode_transition_pending = false;

		match_assert(THIS_FILE, 9875, !waiting_for_initial_update());

		reset_local_host_state(true);
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			m_local_peer_state[peer_index].mode_transition_pending = m_local_peer_state[peer_index].is_remote_peer;
			if (m_local_peer_state[peer_index].mode_transition_pending)
			{
				mode_transition_pending = true;
			}
		}

		if (mode_transition_pending)
		{
			m_local_pending_mode_transition = true;
			m_local_pending_mode_transition_mode = m_session_parameters.session_mode;
			m_local_pending_mode_transition_timestamp = network_time_get();
		}

		m_session_host_peer_index = m_local_peer_index;
	}

	change_local_state_internal(_network_session_state_host_established, 0, NULL);
}

void c_network_session::change_local_state_host_disband()
{
	match_assert(THIS_FILE, 9910, is_host() && established());

	s_network_message_session_disband message;
	csmemset(&message, 0, sizeof(message));
	message.session_id = m_session_id;
	send_message_to_all_peers(_session_message_fastest, _network_message_session_disband, sizeof(message), &message);
	change_local_state_internal(_network_session_state_host_disband, 0, NULL);
}

void c_network_session::idle_peer_established()
{
	match_assert(THIS_FILE, 10116, m_local_state==_network_session_state_peer_established);
}

void c_network_session::idle_peer_joining()
{
	bool initiate_leave = false;

	match_assert(THIS_FILE, 10130, m_local_state==_network_session_state_peer_joining);

	bool secure_connection_established = m_observer->observer_channel_secure_connection_established(observer_owner(), m_local_state_data.peer_joining.observer_channel_index);
	if (!secure_connection_established)
	{
		long elapsed = network_time_since(m_local_state_data.peer_joining.join_initiated_timestamp);
		if (elapsed > g_network_configuration.session.join_secure_connection_timeout_msec)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:join: [%s] peer join timed out waiting for secure connection to become established (%d > %d msec), aborting join",
				transport_secure_identifier_to_string(&m_session_id),
				elapsed,
				g_network_configuration.session.join_secure_connection_timeout_msec));
			initiate_leave = true;
		}
	}
	else
	{
		if (m_local_state_data.peer_joining.join_secure_connection_timestamp == 0)
		{
			m_local_state_data.peer_joining.join_secure_connection_timestamp = network_time_get();
		}

		if (m_session_membership.update_number != NONE && m_session_parameters.update_number != NONE)
		{
			long initial_update_time = network_time_since(m_local_state_data.peer_joining.join_secure_connection_timestamp);
			long secure_connection_time = network_time_since(m_local_state_data.peer_joining.join_initiated_timestamp) - initial_update_time;

			NETWORK_EVENT(_network_event_level_message, (
				"session:join: [%s] peer join successful, secure connection in %dmsec, initial updates in %dmsec",
				transport_secure_identifier_to_string(&m_session_id),
				secure_connection_time,
				initial_update_time));

			change_local_state_peer_established();

			s_network_message_peer_establish message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			send_message_to_peer(_session_message_reliable, m_session_membership.leader_peer_index, _network_message_peer_establish, sizeof(message), &message);
		}
		else
		{
			match_assert(THIS_FILE, 10183, m_local_state_data.peer_joining.join_secure_connection_timestamp!=0);
			long elapsed = network_time_since(m_local_state_data.peer_joining.join_secure_connection_timestamp);
			if (elapsed > g_network_configuration.session.join_initial_update_timeout_msec)
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:join: [%s] peer join timed out waiting for initial updates (%d > %d msec), aborting join",
					transport_secure_identifier_to_string(&m_session_id),
					elapsed,
					g_network_configuration.session.join_initial_update_timeout_msec));
				initiate_leave = true;
			}
		}
	}

	if (initiate_leave)
	{
		initiate_leave_protocol(false);
	}
	else if (m_local_state == _network_session_state_peer_joining)
	{
		check_to_send_peer_join_request();
	}
}

void c_network_session::idle_peer_join_abort()
{
	match_assert(THIS_FILE, 10215, m_local_state==_network_session_state_peer_join_abort);

	long wait_msec = network_time_since(m_local_state_data.peer_join_abort.join_abort_initiated_timestamp);
	if (wait_msec > g_network_configuration.session.join_abort_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:join: [%s] peer join-abort timed out (%d > %d msec), disconnecting",
			transport_secure_identifier_to_string(&m_session_id),
			wait_msec,
			g_network_configuration.session.join_abort_timeout_msec));

		disconnect();
	}
	else
	{
		check_to_send_peer_join_abort();
	}
}

void c_network_session::idle_peer_leaving()
{
	match_assert(THIS_FILE, 10240, m_local_state==_network_session_state_peer_leaving);

	long wait_msec = network_time_since(m_local_state_data.peer_leaving.leave_initiated_timestamp);
	if (wait_msec > g_network_configuration.session.leave_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:handoff: [%s] peer-leave timed out (%d > %d msec), disconnecting",
			transport_secure_identifier_to_string(&m_session_id),
			wait_msec,
			g_network_configuration.session.leave_timeout_msec));

		disconnect();
	}
	else
	{
		check_to_send_peer_leave_request();
	}
}

void c_network_session::idle_host_disband()
{
	match_assert(THIS_FILE, 10263, m_local_state==_network_session_state_host_disband);
	disconnect();
}

void c_network_session::idle_observer_state()
{
	if (!disconnected())
	{
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			if (local_peer->is_remote_peer)
			{
				match_assert(THIS_FILE, 11086, local_peer->observer_channel_index!=NONE);

				bool attempt_connection;
				if (is_host())
				{
					attempt_connection = true;
				}
				else if (leaving_session())
				{
					attempt_connection = false;
				}
				else if (m_session_membership.update_number == NONE)
				{
					attempt_connection = false;
				}
				else if (!established() && !peer_joining())
				{
					attempt_connection = true;
				}
				else
				{
					s_network_session_peer const *peer = &m_session_membership.peers[peer_index];
					attempt_connection = peer->peer_in_session;
				}

				if (attempt_connection && !m_observer->observer_channel_dead(observer_owner(), local_peer->observer_channel_index))
				{
					m_observer->observer_channel_initiate_connection(observer_owner(), local_peer->observer_channel_index);
				}
			}
		}
	}
}

void c_network_session::check_to_send_peer_join_request()
{
	match_assert(THIS_FILE, 11141, m_local_state==_network_session_state_peer_joining);

	if (m_observer->observer_channel_secure_connection_established(observer_owner(), m_local_state_data.peer_joining.observer_channel_index))
	{
		if (network_time_since(m_local_state_data.peer_joining.last_join_attempt_timestamp) > g_network_configuration.session.join_request_interval_msec)
		{
			s_network_message_join_request message;
			csmemset(&message, 0, sizeof(message));
			message.protocol_version = k_network_protocol_version;
			message.session_id = m_session_id;
			message.join_request = m_local_state_data.peer_joining.join_request;
			m_message_gateway->send_message_directed(
				&m_local_state_data.peer_joining.join_usable_address,
				_network_message_join_request,
				sizeof(message),
				&message);
			m_local_state_data.peer_joining.join_attempt_count++;
			m_local_state_data.peer_joining.last_join_attempt_timestamp = network_time_get();

			NETWORK_EVENT(_network_event_level_status, (
				"session:join: [%s] sent join request",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
}

void c_network_session::check_to_send_peer_join_abort()
{
	match_assert(THIS_FILE, 11172, m_local_state==_network_session_state_peer_join_abort);

	if (network_time_since(m_local_state_data.peer_join_abort.last_join_abort_timestamp) > g_network_configuration.session.join_abort_interval_msec)
	{
		match_assert(THIS_FILE, 11178, transport_address_valid(&m_local_state_data.peer_join_abort.join_usable_address));

		s_network_message_join_abort message;
		csmemset(&message, 0, sizeof(message));
		message.session_id = m_session_id;
		message.join_nonce = m_local_state_data.peer_join_abort.join_nonce;
		m_message_gateway->send_message_directed(
			&m_local_state_data.peer_join_abort.join_usable_address,
			_network_message_join_abort,
			sizeof(message),
			&message);
		m_local_state_data.peer_join_abort.last_join_abort_timestamp = network_time_get();

		NETWORK_EVENT(_network_event_level_status, (
			"session:join: [%s] sent join abort",
			transport_secure_identifier_to_string(&m_session_id)));
	}
}

void c_network_session::check_to_send_peer_leave_request()
{
	match_assert(THIS_FILE, 11200, m_local_state==_network_session_state_peer_leaving);

	if (m_local_state_data.peer_leaving.last_leave_attempt_timestamp == NONE ||
		network_time_since(m_local_state_data.peer_leaving.last_leave_attempt_timestamp) > g_network_configuration.session.leave_request_interval_msec)
	{
		s_network_message_leave_session message;
		csmemset(&message, 0, sizeof(message));
		message.session_id = m_session_id;
		send_message_to_peer(_session_message_fastest, m_session_host_peer_index, _network_message_leave_session, sizeof(message), &message);

		NETWORK_EVENT(_network_event_level_status, (
			"session:leave: [%s] sent leave request",
			transport_secure_identifier_to_string(&m_session_id)));

		m_local_state_data.peer_leaving.last_leave_attempt_timestamp = network_time_get();
	}
}

void c_network_session::check_to_send_time_synchronization()
{
	match_assert(THIS_FILE, 11515, established() && !is_host());

	s_local_session_peer *local_host_peer = get_local_peer(m_session_host_peer_index);
	match_assert(THIS_FILE, 11519, local_host_peer->is_remote_peer);

	if (m_observer->observer_channel_connected(observer_owner(), local_host_peer->observer_channel_index))
	{
		bool send_synchronization = true;
		if (leaving_session())
		{
			send_synchronization = false;
		}
		else if (m_local_last_time_synchronize_success_timestamp != NONE &&
			network_time_since(m_local_last_time_synchronize_success_timestamp) <= g_network_configuration.session.time_synchronization_interval_msec)
		{
			send_synchronization = false;
		}
		else if (m_local_last_time_synchronize_sent_timestamp != NONE &&
			network_time_since(m_local_last_time_synchronize_sent_timestamp) <= g_network_configuration.session.time_synchronization_retry_msec)
		{
			send_synchronization = false;
		}

		if (send_synchronization)
		{
			s_network_message_time_synchronize message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.synchronization_stage = _network_time_synchronize_stage_initiate;
			csmemset(message.client_timestamps, NONE, sizeof(message.client_timestamps));
			csmemset(message.authority_timestamps, NONE, sizeof(message.authority_timestamps));
			m_observer->observer_channel_send_message(
				observer_owner(),
				local_host_peer->observer_channel_index,
				true,
				_network_message_time_synchronize,
				sizeof(message),
				&message);
			m_local_last_time_synchronize_sent_timestamp = network_time_get();
		}
	}
}

void c_network_session::idle()
{
	if (!disconnected() && !dead())
	{
		verify_membership();
		verify_local_state();
		match_assert(THIS_FILE, 549, m_time_exists);

		switch (m_local_state)
		{
		case _network_session_state_peer_established:
			idle_peer_established();
			break;
		case _network_session_state_peer_joining:
			idle_peer_joining();
			break;
		case _network_session_state_peer_join_abort:
			idle_peer_join_abort();
			break;
		case _network_session_state_peer_leaving:
			idle_peer_leaving();
			break;
		case _network_session_state_host_established:
			break;
		case _network_session_state_host_disband:
			idle_host_disband();
			break;
		case _network_session_state_host_handoff:
			idle_host_handoff();
			break;
		case _network_session_state_host_reestablish:
			idle_host_reestablish();
			break;
		case _network_session_state_election:
			idle_election();
			break;
		default:
			break;
		}

		if (is_host())
		{
			update_reservations();
			if (membership_is_locked())
			{
				/* the dead peers have to wait until the membership is unlocked */
			}
			else
			{
				for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
				{
					s_local_session_peer *local_peer = get_local_peer(peer_index);
					if (local_peer->is_remote_peer && m_observer->observer_channel_dead(observer_owner(), local_peer->observer_channel_index))
					{
						NETWORK_EVENT(_network_event_level_message, (
							"session:protocol: [%s] peer [%s]/%s channel died, disbanding",
							transport_secure_identifier_to_string(&m_session_id),
							get_peer_description(peer_index),
							m_observer->get_name(local_peer->observer_channel_index)));

						session_membership_disband_peer(peer_index);
					}
				}
			}
		}
		else if (established())
		{
			s_local_session_peer *local_host_peer = get_local_peer(m_session_host_peer_index);
			match_assert(THIS_FILE, 624, local_host_peer->is_remote_peer);
			match_assert(THIS_FILE, 625, m_session_host_peer_index!=m_local_peer_index);

			if (m_observer->observer_channel_dead(observer_owner(), local_host_peer->observer_channel_index))
			{
				handle_disconnection();
			}

			if (established())
			{
				check_to_send_time_synchronization();
			}
		}

		idle_observer_state();

		if (is_host())
		{
			check_to_send_membership_update();
			check_to_send_parameters_update();
		}

		verify_membership();
		verify_local_state();
	}
}

void c_network_session::session_mode_transition(long session_mode)
{
	match_assert(THIS_FILE, 664, established() && is_host());
	match_assert(THIS_FILE, 665, session_mode>_network_session_mode_none && session_mode<k_network_session_mode_count);

	if (m_session_parameters.session_mode != session_mode)
	{
		long peer_index;
		bool has_remote_peers = false;

		NETWORK_EVENT(_network_event_level_message, (
			"session:mode: [%s] initiating mode transition [#%d](%d) -> [#%d](%d)",
			transport_secure_identifier_to_string(&m_session_id),
			m_session_parameters.session_mode_sequence_number,
			m_session_parameters.session_mode,
			m_session_parameters.session_mode_sequence_number + 1,
			session_mode));

		for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			if (local_peer->is_remote_peer)
			{
				local_peer->mode_transition_pending = true;
				has_remote_peers = true;
			}
			else
			{
				match_assert(THIS_FILE, 689, !local_peer->mode_transition_pending);
			}
		}

		match_assert(THIS_FILE, 692, has_remote_peers == (m_session_membership.peer_count>1));

		m_local_pending_mode_transition = true;
		m_local_pending_mode_transition_mode = m_session_parameters.session_mode;
		m_local_pending_mode_transition_timestamp = network_time_get();

		m_session_parameters.session_mode = session_mode;
		m_session_parameters.session_mode_sequence_number++;
		m_session_parameters.session_mode_timestamp = network_time_get();
		m_session_parameters.update_number++;

		if (!has_remote_peers)
		{
			session_mode_transition_complete();
		}
	}
}

void c_network_session::initiate_leave_protocol(bool disconnect_immediately)
{
	if (!disconnected() && !leaving_session() && !m_session_membership_invalid)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:leave:  [%s] leaving session type=%s",
			transport_secure_identifier_to_string(&m_session_id),
			get_type_string(m_session_type)));

		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:handoff: [%s] leaving session %s (state %s)",
				transport_secure_identifier_to_string(&m_session_id),
				disconnect_immediately ? "immediately" : "gracefully",
				get_state_string()));
		}

		switch (m_local_state)
		{
		case _network_session_state_peer_established:
			change_local_state_peer_leaving();
			break;
		case _network_session_state_peer_joining:
			change_local_state_peer_join_abort();
			break;
		case _network_session_state_host_established:
		case _network_session_state_host_handoff:
			if (disconnect_immediately)
			{
				change_local_state_host_disband();
			}
			else if (m_local_state == _network_session_state_host_handoff)
			{
				match_assert(THIS_FILE, 977, !m_local_state_data.host_handoff.host_leaving);
				m_local_state_data.host_handoff.host_leaving = true;
			}
			else
			{
				change_local_state_host_handoff(true, NONE, false);
			}
			break;
		case _network_session_state_host_reestablish:
			match_assert(THIS_FILE, 990, !m_local_state_data.host_reestablish.reestablish_host_leaving);
			m_local_state_data.host_reestablish.reestablish_host_leaving = true;
			break;
		case _network_session_state_election:
			if (disconnect_immediately)
			{
				s_network_message_election_refuse message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				message.refuse_reason = _network_election_refuse_reason_give_up;
				send_message_to_all_peers(_session_message_fastest, _network_message_election_refuse, sizeof(message), &message);
			}
			else
			{
				disconnect();
			}
			break;
		case _network_session_state_dead:
			if (disconnect_immediately)
			{
				/* disconnect called us */
			}
			else
			{
				disconnect();
			}
			break;
		default:
			match_unreachable(THIS_FILE, 1031);
			break;
		}
	}
}

bool c_network_session::join_abort(
	transport_address const *incoming_address,
	s_transport_secure_nonce const *join_nonce)
{
	bool handled = false;

	match_assert(THIS_FILE, 3959, incoming_address);
	match_assert(THIS_FILE, 3960, established());
	match_assert(THIS_FILE, 3961, is_host());

	long peer_index = get_peer_from_incoming_address(incoming_address);
	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] join-abort received from peer [%s] already in our session",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		handled = handle_leave_internal(peer_index);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] join-abort received from [%s] that is not a peer in our session",
			transport_secure_identifier_to_string(&m_session_id),
			transport_address_get_string(incoming_address)));

		handled = true;
	}

	return handled;
}

bool c_network_session::force_disconnect_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = get_peer_from_secure_address(secure_address);
	bool peer_left = false;

	match_assert(THIS_FILE, 4078, is_host());

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		if (!membership_is_locked())
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:membership: [%s] force_disconnect_peer: disconnecting peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));

			session_membership_disband_peer(peer_index);
			peer_left = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:membership: [%s] force_disconnect_peer: session membership is locked (state %s), ignoring disconnect of peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_state_string(),
				get_peer_description(peer_index)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:membership: [%s] force_disconnect_peer: peer [%s] is invalid (does not exist, or local peer)",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));
	}

	return peer_left;
}

bool c_network_session::handle_leave_internal(long peer_index)
{
	bool left_successfully = false;

	match_assert(THIS_FILE, 4114, is_host());
	match_assert(THIS_FILE, 4115, established());
	match_assert(THIS_FILE, 4117, peer_index!=NONE);
	match_assert(THIS_FILE, 4118, peer_index!=m_local_peer_index);

	if (!membership_is_locked())
	{
		s_transport_secure_nonce party_nonce = m_session_membership.peers[peer_index].party_nonce;

		NETWORK_EVENT(_network_event_level_message, (
			"session:membership: %s leave-request accepted for peer [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		s_local_session_peer *local_peer = get_local_peer(peer_index);
		match_assert(THIS_FILE, 4131, local_peer->is_remote_peer);

		s_network_message_leave_acknowledge message;
		csmemset(&message, 0, sizeof(message));
		message.session_id = m_session_id;
		m_observer->observer_channel_send_message(
			observer_owner(),
			local_peer->observer_channel_index,
			true,
			_network_message_leave_acknowledge,
			sizeof(message),
			&message);

		session_membership_remove_peer_internal(peer_index);

		if (m_request_handler != NULL)
		{
			m_request_handler->peer_leave_notification(&party_nonce);
		}

		left_successfully = true;
	}
	else
	{
		if (m_local_state == _network_session_state_host_handoff)
		{
			handoff_remove_peer_from_consideration(peer_index);
		}
		else if (m_local_state == _network_session_state_host_reestablish)
		{
			reestablish_remove_peer_from_reestablishment(peer_index);
		}

		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] leave-request from peer [%s] denied, session membership is locked (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index),
			get_state_string()));
	}

	return left_successfully;
}

bool c_network_session::handle_countdown_timer(
	long channel_index,
	s_network_message_countdown_timer const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] countdown-timer handled from peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));

			apply_countdown_timer(
				peer_index,
				message->countdown_running,
				message->countdown_timer,
				message->delayed_reason,
				message->delayed_reason == _network_game_countdown_delayed_reason_player ? &message->responsible_identifier : NULL);
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:parameters: [%s] countdown-timer request received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] countdown-timer request received but not host, can't set countdown timer (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_host_decline(
	long channel_index,
	s_network_message_host_decline const *message)
{
	long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
	long peer_index = get_peer_from_observer_channel(observer_channel_index);
	bool handled_message = false;

	if (established() && !is_host())
	{
		if (peer_index == m_session_host_peer_index)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:protocol: [%s] received host-decline (state %s) from our host [%s], we are disconnected",
				transport_secure_identifier_to_string(&m_session_id),
				get_state_string(),
				get_peer_description(peer_index)));

			handle_disconnection();
			handled_message = true;
		}
	}
	else if (peer_joining())
	{
		if (peer_index == m_session_host_peer_index)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:protocol: [%s] received host-decline (state %s) from host [%s] while joining, aborting join",
				transport_secure_identifier_to_string(&m_session_id),
				get_state_string(),
				get_peer_description(peer_index)));

			initiate_leave_protocol(false);
			handled_message = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] not established as peer (%s), ignoring host-decline received from peer [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string(),
			get_peer_description(peer_index)));
		handled_message = true;
	}

	if (!handled_message)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] ignoring host-decline received from non-authoritative peer [%s] (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index),
			get_state_string()));
		handled_message = true;
	}

	return handled_message;
}

void c_network_session::handle_disconnection()
{
	NETWORK_EVENT(_network_event_level_message, ("lifecycle: HOST-DISCONNECTED %s", get_type_string(m_session_type)));

	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] disconnected from session host",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	if (leaving_session())
	{
		disconnect();
	}
	else if (established() && !is_host() && m_session_membership.update_number != NONE && m_session_membership.peer_count > 1)
	{
		s_local_session_peer *local_host_peer = get_local_peer(m_session_host_peer_index);
		match_assert(THIS_FILE, 11588, local_host_peer->is_remote_peer);
		match_assert(THIS_FILE, 11589, m_session_host_peer_index!=m_local_peer_index);

		m_observer->observer_channel_reset(observer_owner(), local_host_peer->observer_channel_index);

		NETWORK_EVENT(_network_event_level_message, (
			"session:election: [%s] initiating host election (membership [#%d] peer [%s] of %d)",
			transport_secure_identifier_to_string(&m_session_id),
			m_session_membership.update_number,
			get_peer_description(m_local_peer_index),
			m_session_membership.peer_count));

		change_local_state_election();
	}
	else
	{
		disconnect();
	}
}

long c_network_session::election_generate_initial_decision(
	s_network_election_decision *decision) const
{
	match_assert(THIS_FILE, 11633, decision);
	match_assert(THIS_FILE, 11635, m_session_membership.update_number!=NONE && m_session_membership.peer_count>1);
	match_assert(THIS_FILE, 11636, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 11637, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 11638, m_local_peer_index!=m_session_host_peer_index);

	csmemset(decision, 0, sizeof(*decision));
	decision->previous_host_address = m_session_membership.peers[m_session_host_peer_index].secure_address;
	decision->host_address = m_session_membership.peers[m_local_peer_index].secure_address;
	decision->host_update_number = m_session_membership.update_number;
	decision->host_peer = m_local_peer_index;
	decision->host_upstream_bandwidth = m_session_membership.peers[m_local_peer_index].properties.estimated_upstream_bandwidth_bps;
	transport_secure_address_extract_identifier(&m_session_membership.peers[m_local_peer_index].secure_address, &decision->peer_identifiers[0]);
	decision->peer_count = 1;
	decision->connected_peer_mask = 1;
	decision->agreeing_peer_mask = 1;

	return m_local_peer_index;
}

bool c_network_session::election_update_decision_connectivity(
	s_network_election_decision *decision,
	s_transport_secure_address const *peer1_address,
	s_transport_secure_address const *peer2_address) const
{
	s_transport_secure_address const *other_peer_address = NULL;
	bool decision_updated = false;

	match_assert(THIS_FILE, 11673, decision);
	match_assert(THIS_FILE, 11674, peer1_address);
	match_assert(THIS_FILE, 11675, peer2_address);

	if (transport_secure_address_compare(&decision->host_address, peer1_address))
	{
		other_peer_address = peer2_address;
	}
	else if (transport_secure_address_compare(&decision->host_address, peer2_address))
	{
		other_peer_address = peer1_address;
	}

	if (other_peer_address)
	{
		c_network_election_decision_manipulator *election_decision = c_network_election_decision_manipulator::create(decision);
		bool was_connected = election_decision->is_connected_peer(other_peer_address);
		if (!was_connected && election_decision->add_connected_peer(other_peer_address) != NONE)
		{
			decision_updated = true;
		}
	}

	return decision_updated;
}

bool c_network_session::election_update_decision_agreement(
	s_network_election_decision *decision,
	s_transport_secure_address const *peer_address,
	bool agreeing) const
{
	bool decision_updated = false;
	bool was_agreeing = false;

	match_assert(THIS_FILE, 11717, decision);
	match_assert(THIS_FILE, 11718, peer_address);

	c_network_election_decision_manipulator *election_decision = c_network_election_decision_manipulator::create(decision);
	was_agreeing = election_decision->is_agreeing_peer(peer_address);

	if (agreeing && !was_agreeing)
	{
		election_decision->add_agreeing_peer(peer_address);
		match_assert(THIS_FILE, 11727, election_decision->is_agreeing_peer(peer_address));
		NETWORK_EVENT(_network_event_level_message, (
			"session:election: [%s] update_decision_agreement: added agreement about peer [#%d] (count now %d of %d)",
			transport_secure_identifier_to_string(&m_session_id),
			decision->host_peer,
			election_decision->get_agreeing_peer_count(),
			m_session_membership.peer_count));
		decision_updated = true;
	}
	else if (!agreeing && was_agreeing)
	{
		election_decision->remove_agreeing_peer(peer_address);
		match_assert(THIS_FILE, 11738, !election_decision->is_agreeing_peer(peer_address));
		NETWORK_EVENT(_network_event_level_message, (
			"session:election: [%s] update_decision_agreement: removed agreement about peer [#%d] (count now %d of %d)",
			transport_secure_identifier_to_string(&m_session_id),
			decision->host_peer,
			election_decision->get_agreeing_peer_count(),
			m_session_membership.peer_count));
		decision_updated = true;
	}

	return decision_updated;
}

bool c_network_session::handle_mode_acknowledge(
	long channel_index,
	s_network_message_mode_acknowledge const *message)
{
	long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
	long peer_index = get_peer_from_observer_channel(observer_channel_index);
	bool result = false;

	match_assert(THIS_FILE, 858, message);
	match_assert(THIS_FILE, 859, established() && is_host());

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		if (m_local_pending_mode_transition)
		{
			if (message->session_mode_sequence_number == m_session_parameters.session_mode_sequence_number &&
				message->session_mode == m_session_parameters.session_mode)
			{
				s_local_session_peer *local_peer = get_local_peer(peer_index);
				match_assert(THIS_FILE, 872, local_peer->is_remote_peer);

				if (local_peer->mode_transition_pending)
				{
					long other_peer_index;
					bool other_peers_pending = false;

					NETWORK_EVENT(_network_event_level_message, (
						"session:mode: [%s] received mode-acknowledge from peer [%s] for current mode transition [#%d](%d)",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						m_session_parameters.session_mode_sequence_number,
						m_session_parameters.session_mode));

					local_peer->mode_transition_pending = false;
					result = true;

					for (other_peer_index = 0; other_peer_index < m_session_membership.peer_count; other_peer_index++)
					{
						s_local_session_peer *other_local_peer = get_local_peer(other_peer_index);
						if (other_local_peer->is_remote_peer && other_local_peer->mode_transition_pending)
						{
							match_assert(THIS_FILE, 894, other_peer_index!=peer_index);
							match_assert(THIS_FILE, 895, other_peer_index!=m_local_peer_index);
							other_peers_pending = true;
							break;
						}
					}

					if (!other_peers_pending)
					{
						session_mode_transition_complete();
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:mode: [%s] duplicate mode-acknowledge received from peer [%s] for current mode transition [#%d](%d)",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						m_session_parameters.session_mode_sequence_number,
						m_session_parameters.session_mode));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:mode: [%s] mismatched mode-acknowledge received peer [%s] mode [#%d](%d) != current transition to [#%d](%d)",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index),
					message->session_mode_sequence_number,
					message->session_mode,
					m_session_parameters.session_mode_sequence_number,
					m_session_parameters.session_mode));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:mode: [%s] mode-acknowledge received from peer [%s] mode [#%d](%d), but current mode [#%d](%d) is not transitioning",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index),
				message->session_mode_sequence_number,
				message->session_mode,
				m_session_parameters.session_mode_sequence_number,
				m_session_parameters.session_mode));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:mode: [%s] mode-acknowledge received from invalid peer [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));
	}

	return result;
}

bool c_network_session::handle_host_handoff(
	s_network_message_host_handoff const *message)
{
	bool handled_message = false;

	match_assert(THIS_FILE, 5974, (established() || peer_joining()) && !is_host());

	if (established())
	{
		if (message->new_host_peer_index >= 0 && message->new_host_peer_index < m_session_membership.peer_count)
		{
			if (transport_secure_address_compare(
					&message->new_host_address,
					&m_session_membership.peers[message->new_host_peer_index].secure_address))
			{
				if (message->new_host_peer_index != m_session_host_peer_index)
				{
					bool accept_request = true;
					if (message->new_host_peer_index == m_local_peer_index && leaving_session())
					{
						NETWORK_EVENT(_network_event_level_message, (
							"session:protocol: [%s] host-handoff received while we are trying to leave, not accepting handoff",
							transport_secure_identifier_to_string(&m_session_id)));
						accept_request = false;
					}
					if (accept_request)
					{
						NETWORK_EVENT(_network_event_level_message, (
							"session:protocol: [%s] host-handoff received to new-host peer [%s]",
							transport_secure_identifier_to_string(&m_session_id),
							get_peer_description(message->new_host_peer_index)));

						m_session_host_transition_peer_index = message->new_host_peer_index;

						s_network_message_peer_handoff reply_message;
						csmemset(&reply_message, 0, sizeof(reply_message));
						reply_message.session_id = m_session_id;
						reply_message.new_host_peer_index = message->new_host_peer_index;
						csmemcpy(&reply_message.new_host_address, &message->new_host_address, sizeof(reply_message.new_host_address));
						send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_peer_handoff, sizeof(reply_message), &reply_message);
					}
					handled_message = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:protocol: [%s] host-handoff ignoring new-host peer [%s] same as current host",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(message->new_host_peer_index)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:protocol: [%s] host-handoff new-host peer [%s] address mismatch",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(message->new_host_peer_index)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:protocol: [%s] host-handoff new-host peer [#%d] outside range [0,%d-1]",
				transport_secure_identifier_to_string(&m_session_id),
				message->new_host_peer_index,
				m_session_membership.peer_count));
		}
	}
	else
	{
		match_assert(THIS_FILE, 6046, peer_joining());
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] host-handoff received when peer-joining, not accepting handoff and aborting join",
			transport_secure_identifier_to_string(&m_session_id),
			get_mode_string()));
		initiate_leave_protocol(false);
	}

	return handled_message;
}

void c_network_session::session_membership_add_peer(
	long peer_index,
	s_transport_secure_address const *secure_address,
	bool remote_peer,
	long observer_channel_index,
	s_transport_secure_nonce const *party_nonce)
{
	s_network_session_peer *peer = &m_session_membership.peers[peer_index];

	match_assert(THIS_FILE, 8332, peer_index==m_session_membership.peer_count);
	match_assert(THIS_FILE, 8333, m_session_membership.peer_count<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 8334, secure_address);
	match_assert(THIS_FILE, 8335, !established() || !is_host() || !membership_is_locked());

	m_session_membership.peer_count++;
	csmemset(peer, 0, sizeof(*peer));
	ustrnzcpy(peer->properties.peer_name, L"", NUMBEROF(peer->properties.peer_name));
	ustrnzcpy(peer->properties.peer_session_name, L"", NUMBEROF(peer->properties.peer_session_name));
	peer->properties.peer_map_status = _network_session_map_status_none;
	peer->properties.peer_map_progress_percentage = 0;
	csmemset(peer->user_player_indices, NONE, sizeof(peer->user_player_indices));
	peer->properties.estimated_downstream_bandwidth_bps = 0;
	peer->properties.estimated_upstream_bandwidth_bps = 0;
	peer->properties.nat_type = _online_nat_type_none;
	for (long hopper_index = 0; hopper_index < NUMBEROF(peer->properties.peer_hopper_status); hopper_index++)
	{
		peer->properties.peer_hopper_status[hopper_index] = _hopper_status_none;
	}
	peer->properties.peer_arbitration_status = _arbitration_status_none;
	peer->secure_address = *secure_address;
	if (party_nonce != NULL)
	{
		peer->party_nonce = *party_nonce;
	}
	create_local_peer(peer_index, remote_peer, observer_channel_index);
}

void c_network_session::session_membership_add_player_internal(
	long player_index,
	long peer_index,
	long user_index,
	s_player_identifier const *player_identifier)
{
	match_assert(THIS_FILE, 8660, established() || peer_joining());
	match_assert(THIS_FILE, 8661, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 8662, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 8663, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 8664, player_identifier);
	match_assert(THIS_FILE, 8667, !TEST_BIT(m_session_membership.player_valid_flags, player_index));
	match_assert(THIS_FILE, 8668, get_player_from_identifier(player_identifier)==NONE);

	s_network_session_player *player = &m_session_membership.players[player_index];
	player->player_identifier = *player_identifier;
	player->peer_index = peer_index;
	player->peer_user_index = user_index;
	player->controller_index = k_no_controller;
	csmemset(&player->desired_player_data, 0, sizeof(player->desired_player_data));
	csmemset(&player->current_player_data, 0, sizeof(player->current_player_data));

	m_session_membership.peers[peer_index].user_player_indices[user_index] = player_index;
	m_session_membership.peers[peer_index].player_count++;

	match_assert(THIS_FILE, 8687, m_session_membership.peers[peer_index].player_count<=k_number_of_users);

	SET_BIT(m_session_membership.player_valid_flags, player_index, true);
	m_session_membership.player_count++;

	if (is_host())
	{
		s_network_session_player_reservation *player_reservation = NULL;
		bool reservation_found = find_reservation(&player->player_identifier, &player_reservation);
		if (reservation_found)
		{
			match_assert(THIS_FILE, 8701, player_reservation!=NULL);
			match_assert(THIS_FILE, 8702, !player_reservation->reservation_filled);
			player_reservation->reservation_filled = true;
		}
	}
}

void c_network_session::session_membership_remove_player_internal(long player_index)
{
	s_network_session_player *player = get_player(player_index);

	match_assert(THIS_FILE, 8732, established() || peer_joining());

	if (is_host())
	{
		s_network_session_player_reservation *player_reservation = NULL;
		bool reservation_found = find_reservation(&player->player_identifier, &player_reservation);
		if (reservation_found)
		{
			match_assert(THIS_FILE, 8742, player_reservation!=NULL);
			match_assert(THIS_FILE, 8743, player_reservation->reservation_filled);
			player_reservation->reservation_filled = false;
		}
	}

	match_assert(THIS_FILE, 8749, player->peer_index>=0 && player->peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 8750, player->peer_user_index>=0 && player->peer_user_index<k_number_of_users);
	match_assert(THIS_FILE, 8751, m_session_membership.peers[player->peer_index].user_player_indices[player->peer_user_index]==player_index);
	match_assert(THIS_FILE, 8752, m_session_membership.peers[player->peer_index].player_count>0);

	m_session_membership.peers[player->peer_index].user_player_indices[player->peer_user_index] = NONE;
	m_session_membership.peers[player->peer_index].player_count--;

	match_assert(THIS_FILE, 8757, m_session_membership.player_count>0);

	SET_BIT(m_session_membership.player_valid_flags, player_index, false);
	m_session_membership.player_count--;
}

void c_network_session::change_local_state_peer_joining(
	long observer_channel_index,
	s_transport_secure_address const *join_address,
	transport_address const *join_usable_address,
	s_network_session_join_request const *join_request)
{
	match_assert(THIS_FILE, 9726, join_request);
	match_assert(THIS_FILE, 9727, join_address);
	match_assert(THIS_FILE, 9728, join_usable_address);

	s_local_state_data_peer_joining state_data;
	csmemset(&state_data, 0, sizeof(state_data));
	state_data.observer_channel_index = observer_channel_index;
	state_data.join_remote_address = *join_address;
	state_data.join_usable_address = *join_usable_address;
	state_data.join_initiated_timestamp = network_time_get();
	state_data.join_secure_connection_timestamp = 0;
	state_data.join_request = *join_request;
	transport_secure_nonce_generate(&state_data.join_request.join_nonce);

	reset_connection_state();
	m_session_host_peer_index = 0;
	session_membership_add_peer(0, join_address, true, observer_channel_index, NULL);
	session_membership_add_peer(1, &join_request->joining_machine_address, false, NONE, NULL);
	m_local_peer_index = 1;

	change_local_state_internal(_network_session_state_peer_joining, sizeof(state_data), &state_data);
	check_to_send_peer_join_request();
}

void c_network_session::build_peer_properties_update(
	s_network_session_peer_properties const *properties,
	s_network_session_peer_properties const *previous_properties,
	s_network_message_membership_update_peer_properties *update_data) const
{
	match_assert(THIS_FILE, 8770, properties);
	match_assert(THIS_FILE, 8771, update_data);

	if (previous_properties == NULL ||
		ustrncmp(properties->peer_name, previous_properties->peer_name, NUMBEROF(properties->peer_name)) != 0 ||
		ustrncmp(properties->peer_session_name, previous_properties->peer_session_name, NUMBEROF(properties->peer_session_name)) != 0)
	{
		update_data->peer_name_updated = true;
		ustrnzcpy(update_data->peer_name, properties->peer_name, NUMBEROF(update_data->peer_name));
		ustrnzcpy(update_data->peer_session_name, properties->peer_session_name, NUMBEROF(update_data->peer_session_name));

		NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: peer properties names changed"));
	}

	if (previous_properties == NULL ||
		properties->peer_map_status != previous_properties->peer_map_status ||
		properties->peer_map_progress_percentage != previous_properties->peer_map_progress_percentage)
	{
		update_data->peer_map_updated = true;
		update_data->peer_map_status = properties->peer_map_status;
		update_data->peer_map_progress_percentage = properties->peer_map_progress_percentage;

		NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: peer properties map changed"));
	}

	if (previous_properties == NULL ||
		properties->estimated_downstream_bandwidth_bps != previous_properties->estimated_downstream_bandwidth_bps ||
		properties->estimated_upstream_bandwidth_bps != previous_properties->estimated_upstream_bandwidth_bps ||
		properties->nat_type != previous_properties->nat_type ||
		csmemcmp(&properties->connectivity, &previous_properties->connectivity, sizeof(properties->connectivity)) != 0)
	{
		update_data->peer_connection_updated = true;
		update_data->estimated_downstream_bandwidth_bps = properties->estimated_downstream_bandwidth_bps;
		update_data->peer_estimated_upstream_bandwidth_bps = properties->get_estimated_upstream_bandwidth_bps();
		update_data->peer_host_banned = properties->get_host_banned();
		update_data->nat_type = properties->nat_type;
		csmemcpy(&update_data->connectivity, &properties->connectivity, sizeof(update_data->connectivity));

		NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: peer properties connectivity changed"));
	}

	if (previous_properties == NULL ||
		csmemcmp(properties->peer_hopper_status, previous_properties->peer_hopper_status, sizeof(properties->peer_hopper_status)) != 0)
	{
		update_data->peer_hoppers_updated = true;
		csmemcpy(update_data->peer_hopper_status, properties->peer_hopper_status, sizeof(update_data->peer_hopper_status));

		NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: peer properties hopper status changed"));
	}

	if (previous_properties == NULL ||
		properties->peer_arbitration_status != previous_properties->peer_arbitration_status)
	{
		update_data->peer_arbitration_updated = true;
		update_data->peer_arbitration_status = properties->peer_arbitration_status;

		NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: peer properties arbitration status changed"));
	}
}

#ifdef DEBUG
void c_network_session::verify_membership() const
{
	if ((established() || peer_joining()) && m_session_membership.update_number != NONE)
	{
		long peer_index;
		long player_index;
		long player_count = 0;

		match_assert(THIS_FILE, 9426, m_session_membership.update_number>=0);
		match_assert(THIS_FILE, 9427, m_session_membership.peer_count>0 && m_session_membership.peer_count<=k_network_maximum_machines_per_session);
		match_assert(THIS_FILE, 9428, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 9429, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 9430, m_session_membership.leader_peer_index>=0 && m_session_membership.leader_peer_index<m_session_membership.peer_count);

		for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_network_session_peer const *peer = get_peer(peer_index);
			long peer_player_count = 0;
			long user_index;

			{
				s_transport_unique_identifier test_unique_identifier;
				transport_secure_address_extract_identifier(&peer->secure_address, &test_unique_identifier);
				match_assert(THIS_FILE, 9445, get_peer_from_unique_identifier(&test_unique_identifier)==peer_index);
			}

			match_assert(THIS_FILE, 9450, peer->player_count>=0 && peer->player_count<=k_number_of_users);

			for (user_index = 0; user_index < k_number_of_users; user_index++)
			{
				if (peer->user_player_indices[user_index] != NONE)
				{
					s_network_session_player const *player = get_player(peer->user_player_indices[user_index]);
					match_assert(THIS_FILE, 9457, player->peer_index==peer_index);
					match_assert(THIS_FILE, 9458, player->peer_user_index==user_index);
					peer_player_count++;
				}
			}
			match_assert(THIS_FILE, 9463, peer_player_count==peer->player_count);
		}

		for (player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(m_session_membership.player_valid_flags, player_index))
			{
				s_network_session_player const *player = get_player(player_index);
				match_assert(THIS_FILE, 9473, get_player_from_identifier(&player->player_identifier)==player_index);
				s_network_session_peer const *peer = get_peer(player->peer_index);
				match_assert(THIS_FILE, 9479, player->peer_user_index>=0 && player->peer_user_index<k_number_of_users);
				match_assert(THIS_FILE, 9480, peer->user_player_indices[player->peer_user_index]==player_index);
				match_assert(THIS_FILE, 9481, peer->player_count>0);
				if (player->controller_index != k_no_controller)
				{
					match_assert(THIS_FILE, 9487, player->controller_index>=0 && player->controller_index<k_number_of_controllers);
				}
				player_count++;
			}
		}
		match_assert(THIS_FILE, 9494, player_count==m_session_membership.player_count);
	}
}
#endif

#ifdef DEBUG
void c_network_session::verify_local_state() const
{
	if (established() || peer_joining())
	{
		long observer_channel_index = NONE;
		dword peer_tracked_by_observer_flags = 0;

		while ((observer_channel_index = m_observer->observer_channel_iterate(observer_owner(), observer_channel_index)) != NONE)
		{
			bool found = false;
			for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				match_assert(THIS_FILE, 9517, m_local_peer_state[peer_index].peer_valid);
				if (m_local_peer_state[peer_index].observer_channel_index == observer_channel_index)
				{
					match_assert(THIS_FILE, 9520, !found);
					match_assert(THIS_FILE, 9521, !TEST_BIT(peer_tracked_by_observer_flags, peer_index));
					SET_BIT(peer_tracked_by_observer_flags, peer_index, true);
					found = true;
				}
			}
			match_assert(THIS_FILE, 9528, found);
		}

		{
			long peer_index;
			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				match_assert(THIS_FILE, 9538, m_local_peer_state[peer_index].peer_valid);
				if (m_local_peer_state[peer_index].is_remote_peer)
				{
					match_assert(THIS_FILE, 9541, m_local_peer_state[peer_index].observer_channel_index!=NONE);
					match_assert(THIS_FILE, 9542, TEST_BIT(peer_tracked_by_observer_flags, peer_index));
				}
			}
			for (peer_index = m_session_membership.peer_count; peer_index < k_network_maximum_machines_per_session; peer_index++)
			{
				match_assert(THIS_FILE, 9548, !m_local_peer_state[peer_index].peer_valid);
			}
		}

		{
			for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				s_local_session_peer const *local_peer = get_local_peer(peer_index);
				if (local_peer->is_remote_peer)
				{
					if (m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index))
					{
						match_assert(THIS_FILE, 9567, local_peer->membership_update_number==NONE || local_peer->membership_update_number<=m_session_transmitted_membership.update_number);
						match_assert(THIS_FILE, 9570, local_peer->parameters_update_number==NONE || local_peer->parameters_update_number<=m_session_transmitted_parameters.update_number);
					}
					else
					{
						match_assert(THIS_FILE, 9574, local_peer->membership_update_number==NONE);
						match_assert(THIS_FILE, 9575, local_peer->parameters_update_number==NONE);
					}
				}
			}
		}

		{
			bool peer_transition_pending = false;
			for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				s_local_session_peer const *local_peer = get_local_peer(peer_index);
				if (local_peer->is_remote_peer && local_peer->mode_transition_pending)
				{
					peer_transition_pending = true;
				}
			}

			match_assert(THIS_FILE, 9599, m_local_pending_mode_transition==peer_transition_pending);
		}
	}
}
#endif

bool c_network_session::handle_host_transition(
	s_network_message_host_transition const *message)
{
	bool handled_message = false;

	match_assert(THIS_FILE, 6129, established() && !is_host());

	if (m_session_host_transition_peer_index == m_local_peer_index)
	{
		match_assert(THIS_FILE, 6135, m_session_membership.update_number!=NONE);

		NETWORK_EVENT(_network_event_level_message, ("lifecycle: HOST-TRANSITION %s", get_type_string(m_session_type)));

		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:protocol: [%s] host-transition accepted to local peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(m_local_peer_index)));
		}

		change_local_state_host_reestablish(m_session_parameters.session_mode == _network_session_mode_in_game);
		handled_message = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] unauthorized host-transition received (current transition peer [%s]!=[%s])",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(m_session_host_transition_peer_index),
			get_peer_description(m_local_peer_index)));
	}

	return handled_message;
}

bool c_network_session::handle_peer_reestablish(
	long channel_index,
	s_network_message_peer_reestablish const *message)
{
	bool handled_message = false;

	if (m_local_state == _network_session_state_host_reestablish)
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);

		if (peer_index != NONE && peer_index != m_local_peer_index && peer_index != m_session_host_peer_index)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:protocol: [%s] peer-reestablish received from peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));

			SET_BIT(m_local_state_data.host_reestablish.reestablish_acknowledged_peer_mask, peer_index, true);
			m_local_peer_state[peer_index].peer_needs_reestablishment = false;
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:protocol: [%s] peer-reestablish received from invalid peer [#%d] (range [0,%d-1] us [#%d] host [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.peer_count,
				m_local_peer_index,
				m_session_host_peer_index));
		}
	}
	else if (is_host())
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] peer-reestablish received but not in host-reestablish state (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] peer-reestablish received but we are not host (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_peer_establish(
	long channel_index,
	s_network_message_peer_establish const *message)
{
	bool handled_message = false;

	match_assert(THIS_FILE, 6438, message);
	match_assert(THIS_FILE, 6439, !disconnected());
	match_assert(THIS_FILE, 6440, memcmp(message, &m_session_id, sizeof(m_session_id))==0);

	long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
	long peer_index = get_peer_from_observer_channel(observer_channel_index);

	if (is_host())
	{
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			match_assert(THIS_FILE, 6453, peer_index!=m_session_host_peer_index);
			NETWORK_EVENT(_network_event_level_message, (
				"session:protocol: [%s] peer-establish received from peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));
			m_local_peer_state[peer_index].peer_needs_reestablishment = false;
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:protocol: [%s] peer-establish received as host from invalid peer [#%d] (range [0,%d-1] us [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.peer_count,
				m_local_peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] peer-establish received but not host (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	if (!handled_message && !is_host())
	{
		s_network_message_host_decline decline_message;
		csmemset(&decline_message, 0, sizeof(decline_message));
		decline_message.session_id = m_session_id;
		decline_message.session_exists = true;
		decline_message.peer_exists = peer_index != NONE;
		if (established())
		{
			match_assert(THIS_FILE, 6485, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
			match_assert(THIS_FILE, 6486, m_session_host_peer_index!=m_local_peer_index);
			decline_message.host_exists = true;
			decline_message.host_secure_address = m_session_membership.peers[m_session_host_peer_index].secure_address;
		}
		m_observer->observer_channel_send_message(
			observer_owner(),
			observer_channel_index,
			false,
			_network_message_host_decline,
			sizeof(decline_message),
			&decline_message);
		handled_message = true;
	}

	return handled_message;
}

bool c_network_session::handle_election_refuse(
	transport_address const *incoming_address,
	s_network_message_election_refuse const *message)
{
	bool handled_message = false;

	if (m_local_state == _network_session_state_election)
	{
		long peer_index = get_peer_from_incoming_address(incoming_address);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			match_assert(THIS_FILE, 6908, peer_index>=0 && peer_index<m_session_membership.peer_count);

			if (TEST_BIT(m_local_state_data.election.participating_peer_mask, peer_index))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:election: [%s] election-refuse (%s) removing election participation of peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					network_message_election_refuse_get_reason_string(message->refuse_reason),
					peer_index));
				SET_BIT(m_local_state_data.election.participating_peer_mask, peer_index, false);
			}

			if (!TEST_BIT(m_local_state_data.election.refusing_peer_mask, peer_index))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:election: [%s] election-refuse (%s) adding election refusal of peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					network_message_election_refuse_get_reason_string(message->refuse_reason),
					peer_index));
				SET_BIT(m_local_state_data.election.refusing_peer_mask, peer_index, true);
			}

			if (election_update_decision_agreement(
				&m_local_state_data.election.current_decision,
				&m_session_membership.peers[peer_index].secure_address,
				false))
			{
				m_local_state_data.election.last_election_change_timestamp = network_time_get();
				NETWORK_EVENT(_network_event_level_message, (
					"session:election: [%s] election-refuse removing agreement from peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}

			handled_message = true;
		}
	}

	return handled_message;
}

void c_network_session::session_membership_remove_peer_internal(long peer_index)
{
	long peers_to_move = m_session_membership.peer_count - 1 - peer_index;

	{
		char name[256];
		wchar_string_to_ascii_string(m_session_membership.peers[peer_index].properties.peer_name, name, sizeof(name));
		NETWORK_EVENT(_network_event_level_message, (
			"session:membership: [%s] removing peer [#%d] name [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			peer_index,
			name));
	}

	match_assert(THIS_FILE, 8439, m_session_membership.peer_count>1);
	match_assert(THIS_FILE, 8440, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 8441, peer_index!=m_local_peer_index);
	match_assert(THIS_FILE, 8442, peer_index!=m_session_host_peer_index);
	match_assert(THIS_FILE, 8443, !established() || !is_host() || !membership_is_locked());

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		long player_index = m_session_membership.peers[peer_index].user_player_indices[user_index];
		if (player_index != NONE)
		{
			session_membership_remove_player_authoritative(player_index);
			match_assert(THIS_FILE, 8456, !TEST_BIT(m_session_membership.player_valid_flags, player_index));
		}
	}
	match_assert(THIS_FILE, 8461, m_session_membership.peers[peer_index].player_count==0);

	for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
	{
		if (TEST_BIT(m_session_membership.player_valid_flags, player_index))
		{
			s_network_session_player *player = &m_session_membership.players[player_index];
			match_assert(THIS_FILE, 8474, player->peer_index>=0 && player->peer_index<m_session_membership.peer_count);
			match_assert(THIS_FILE, 8475, player->peer_index!=peer_index);
			if (player->peer_index > peer_index)
			{
				player->peer_index--;
			}
		}
	}

	if (m_session_membership.leader_peer_index == peer_index)
	{
		m_session_membership.leader_peer_index = 0;
	}

	disconnect_local_peer(peer_index);

	if (peers_to_move > 0)
	{
		memmove_guarded(
			&m_session_membership.peers[peer_index],
			&m_session_membership.peers[peer_index + 1],
			peers_to_move * sizeof(s_network_session_peer),
			m_session_membership.peers,
			sizeof(m_session_membership.peers));
		memmove_guarded(
			&m_local_peer_state[peer_index],
			&m_local_peer_state[peer_index + 1],
			peers_to_move * sizeof(s_local_session_peer),
			m_local_peer_state,
			sizeof(m_local_peer_state));

		if (m_session_host_peer_index > peer_index)
		{
			m_session_host_peer_index--;
		}
		if (m_local_peer_index > peer_index)
		{
			m_local_peer_index--;
		}
		if (m_session_membership.leader_peer_index > peer_index)
		{
			m_session_membership.leader_peer_index--;
		}
	}

	csmemset(&m_session_membership.peers[m_session_membership.peer_count - 1], 0, sizeof(s_network_session_peer));
	csmemset(&m_local_peer_state[m_session_membership.peer_count - 1], 0, sizeof(s_local_session_peer));

	m_session_membership.peer_count--;
	m_session_membership.update_number++;
	m_local_membership_update_number++;
	session_mode_transition_handle_removed_peers();
	verify_membership();
	verify_local_state();
}

long c_network_session::find_or_add_player(
	long peer_index,
	long user_index,
	s_player_identifier const *player_identifier)
{
	long player_index = NONE;

	match_assert(THIS_FILE, 8538, established() && is_host());
	match_assert(THIS_FILE, 8539, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 8540, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 8541, player_identifier);

	player_index = m_session_membership.peers[peer_index].user_player_indices[user_index];
	if (player_index != NONE)
	{
		s_network_session_player *player = get_player(player_index);
		if (csmemcmp(&player->player_identifier, player_identifier, sizeof(*player_identifier)) != 0)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:membership: [%s] find_or_add_player: peer [#%d] user [#%d] already has player [#%d] with different identifier, removing",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				user_index,
				player_index));
			session_membership_remove_player_authoritative(player_index);
			player_index = NONE;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:membership: [%s] find_or_add_player: peer [#%d] user [#%d] already has correct player [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				user_index,
				player_index));
		}
	}

	if (player_index == NONE)
	{
		long duplicate_player_index = get_player_from_identifier(player_identifier);
		if (duplicate_player_index == NONE)
		{
			bool can_add_player = m_request_handler == NULL ? true : m_request_handler->can_add_player(player_identifier);
			if (can_add_player)
			{
				s_network_session_player_reservation *reservation = NULL;
				bool reservation_found = false;
				reservation_found = find_reservation(player_identifier, &reservation);
				if (reservation_found || get_player_space_available() > 0)
				{
					match_assert(THIS_FILE, 8584, m_session_membership.player_count<m_session_parameters.maximum_player_count);
					long test_player_index;
					for (test_player_index = 0; test_player_index < k_network_maximum_players_per_session; test_player_index++)
					{
						if (!TEST_BIT(m_session_membership.player_valid_flags, test_player_index))
						{
							player_index = test_player_index;
							break;
						}
					}
					match_assert(THIS_FILE, 8596, test_player_index<k_network_maximum_players_per_session);
					match_assert(THIS_FILE, 8599, player_index!=NONE);
					session_membership_add_player_authoritative(player_index, peer_index, user_index, player_identifier);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:membership: [%s] find_or_add_player: session is full (%d players, %d reservations, %d max)",
						transport_secure_identifier_to_string(&m_session_id),
						m_session_membership.player_count,
						get_player_space_reserved(),
						m_session_parameters.maximum_player_count));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:membership: [%s] find_or_add_player: request handler denied player add [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					player_identifier_get_string(player_identifier)));
			}
		}
		else
		{
			s_network_session_player *duplicate_player = get_player(duplicate_player_index);
			match_assert(THIS_FILE, 8623, duplicate_player_index>=0 && duplicate_player_index<k_network_maximum_players_per_session);
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] find_or_add_player: peer [#%d] user [#%d] identifier collision with player [#%d] (peer [#%d] user [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				user_index,
				duplicate_player_index,
				duplicate_player->peer_index,
				duplicate_player->peer_user_index));
		}
	}

	return player_index;
}

void c_network_session::handoff_remove_peer_from_consideration(long peer_index)
{
	s_local_state_data_host_handoff *state_data = &m_local_state_data.host_handoff;

	match_assert(THIS_FILE, 10276, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 10277, peer_index!=m_local_peer_index);
	match_assert(THIS_FILE, 10279, m_local_state==_network_session_state_host_handoff);

	NETWORK_EVENT(_network_event_level_message, (
		"session:handoff: [%s] removing peer [%s] from consideration",
		transport_secure_identifier_to_string(&m_session_id),
		get_peer_description(peer_index)));

	SET_BIT(state_data->handoff_eligable_peer_mask, peer_index, false);

	if (state_data->handoff_peer_index == peer_index)
	{
		match_assert(THIS_FILE, 10291, state_data->handoff_initiated);
		state_data->handoff_transition_sent = false;
		state_data->handoff_initiated = false;
		state_data->handoff_peer_index = NONE;
		state_data->handoff_selection_timestamp = network_time_get();
	}
}

void c_network_session::reestablish_remove_peer_from_reestablishment(long peer_index)
{
	s_local_state_data_host_reestablish *state_data = &m_local_state_data.host_reestablish;

	match_assert(THIS_FILE, 10796, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 10797, peer_index!=m_local_peer_index);
	match_assert(THIS_FILE, 10799, m_local_state==_network_session_state_host_reestablish);

	if (!TEST_BIT(state_data->reestablish_leaving_peer_mask, peer_index))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:reestablish: [%s] removing peer [%s] from reestablish set",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		SET_BIT(state_data->reestablish_leaving_peer_mask, peer_index, true);
	}
}

void c_network_session::change_local_state_election()
{
	match_assert(THIS_FILE, 10083, established() && !is_host() && !leaving_session());
	match_assert(THIS_FILE, 10084, m_session_membership.update_number!=NONE && m_session_membership.peer_count>1);
	match_assert(THIS_FILE, 10086, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 10087, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 10088, m_local_peer_index!=m_session_host_peer_index);

	s_local_state_data_election state_data;
	csmemset(&state_data, 0, sizeof(state_data));
	state_data.initiate_timestamp = network_time_get();
	state_data.current_decision_peer_index = election_generate_initial_decision(&state_data.current_decision);
	state_data.last_election_change_timestamp = network_time_get();
	state_data.participating_peer_mask = FLAG(m_local_peer_index);
	state_data.refusing_peer_mask = FLAG(m_session_host_peer_index);

	reset_connection_state();
	change_local_state_internal(_network_session_state_election, sizeof(state_data), &state_data);
}

bool c_network_session::apply_countdown_timer(
	long peer_index,
	bool countdown_running,
	long countdown_timer,
	e_network_game_countdown_delayed_reason delayed_reason,
	s_player_identifier const *responsible_player)
{
	bool delay_active = false;
	bool changed = false;

	match_assert(THIS_FILE, 5697, established() && is_host());
	match_assert(THIS_FILE, 5698, countdown_timer>=0);

	if (peer_index != m_session_membership.leader_peer_index)
	{
		countdown_running = m_session_parameters.countdown_timer_active;
	}

	if (m_session_parameters.countdown_delayed_reason != _network_game_countdown_delayed_reason_none &&
		m_session_parameters.countdown_delayed_timer > countdown_timer)
	{
		m_session_parameters.countdown_delayed_reason = _network_game_countdown_delayed_reason_none;
		m_session_parameters.countdown_delayed_timer = NONE;
		csmemset(&m_session_parameters.countdown_delayed_culprit, 0, sizeof(m_session_parameters.countdown_delayed_culprit));

		NETWORK_EVENT(_network_event_level_status, ("session:timer: clearing delay reason"));

		m_session_parameters.update_number++;
		changed = true;
	}

	if (delayed_reason != _network_game_countdown_delayed_reason_none &&
		countdown_running &&
		m_session_parameters.countdown_timer_active)
	{
		delay_active = true;
	}

	if (m_session_parameters.countdown_timer_active != countdown_running ||
		m_session_parameters.countdown_timer_msec != countdown_timer ||
		m_session_parameters.countdown_delayed_reason != delayed_reason)
	{
		m_session_parameters.countdown_timer_active = countdown_running;
		m_session_parameters.countdown_timer_msec = countdown_timer;

		NETWORK_EVENT(_network_event_level_status, (
			"session:timer: countdown timer set (running=%d, timer=%d)",
			countdown_running,
			countdown_timer));

		if (delay_active)
		{
			m_session_parameters.countdown_delayed_reason = delayed_reason;
			m_session_parameters.countdown_delayed_timer = countdown_timer;

			NETWORK_EVENT(_network_event_level_status, (
				"session:timer: countdown timer delay set (reason=%d, delayed timer=%d)",
				delayed_reason,
				countdown_timer));

			if (delayed_reason == _network_game_countdown_delayed_reason_player)
			{
				match_assert(THIS_FILE, 5756, responsible_player);
				m_session_parameters.countdown_delayed_culprit = *responsible_player;
			}
			else
			{
				csmemset(&m_session_parameters.countdown_delayed_culprit, 0, sizeof(m_session_parameters.countdown_delayed_culprit));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, ("session:timer: countdown timer delay cleared"));

			m_session_parameters.countdown_delayed_reason = _network_game_countdown_delayed_reason_none;
			m_session_parameters.countdown_delayed_timer = NONE;
			csmemset(&m_session_parameters.countdown_delayed_culprit, 0, sizeof(m_session_parameters.countdown_delayed_culprit));
		}

		m_session_parameters.update_number++;
		changed = true;
	}

	return changed;
}

bool c_network_session::handle_time_synchronize(
	transport_address const *incoming_address,
	s_network_message_time_synchronize const *message)
{
	bool handled_message = false;

	match_assert(THIS_FILE, 5788, message);

	if (established() || peer_joining())
	{
		if (is_host())
		{
			long peer_index = get_peer_from_incoming_address(incoming_address);
			if (peer_index != NONE && peer_index != m_local_peer_index)
			{
				if (message->synchronization_stage == _network_time_synchronize_stage_initiate)
				{
					if (!leaving_session())
					{
						s_network_message_time_synchronize reply_message;
						csmemcpy(&reply_message, message, sizeof(reply_message));
						reply_message.synchronization_stage = _network_time_synchronize_stage_reply;
						m_message_gateway->send_message_directed(incoming_address, _network_message_time_synchronize, sizeof(reply_message), &reply_message);

						NETWORK_EVENT(_network_event_level_verbose, (
							"session:time: [%s] replying to time request from peer [%s]",
							transport_secure_identifier_to_string(&m_session_id),
							get_peer_description(peer_index)));

						handled_message = true;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_verbose, (
							"session:time: [%s] ignoring time request from peer [%s] (currently leaving session)",
							transport_secure_identifier_to_string(&m_session_id),
							get_peer_description(peer_index)));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:time: [%s] time authority received synchronization stage %d (expected 0)",
						transport_secure_identifier_to_string(&m_session_id),
						message->synchronization_stage));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:time: [%s] time authority received synchronization from invalid peer index [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}
		}
		else if (host_exists_at_incoming_address(incoming_address))
		{
			if (message->synchronization_stage == _network_time_synchronize_stage_reply)
			{
				long time_deltas[2];
				time_deltas[0] = network_time_difference_msec(message->client_timestamps[0], message->authority_timestamps[0]);
				time_deltas[1] = network_time_difference_msec(message->client_timestamps[1], message->authority_timestamps[1]);
				long time_offset = (time_deltas[0] + time_deltas[1]) / 2;
				long epsilon_msec = abs(time_deltas[0] - time_offset);

				NETWORK_EVENT(_network_event_level_verbose, (
					"session:time: [%s] synchronized offset %dmsec (epsilon %dmsec)",
					transport_secure_identifier_to_string(&m_session_id),
					time_offset,
					epsilon_msec));

				time_set(time_offset);
				m_local_last_time_synchronize_success_timestamp = network_time_get();
				handled_message = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:time: [%s] time client received synchronization stage %d (expected 1)",
					transport_secure_identifier_to_string(&m_session_id),
					message->synchronization_stage));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:time: [%s] client received from someone other than authority",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:time: [%s] not established, can't synchronize time",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return handled_message;
}

bool c_network_session::handle_peer_handoff(
	long channel_index,
	s_network_message_peer_handoff const *message)
{
	bool handled_message = false;

	if (m_local_state == _network_session_state_host_handoff && m_local_state_data.host_handoff.handoff_initiated)
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index && peer_index != m_session_host_peer_index)
		{
			if (message->new_host_peer_index >= 0 &&
				message->new_host_peer_index < m_session_membership.peer_count &&
				message->new_host_peer_index == m_local_state_data.host_handoff.handoff_peer_index)
			{
				if (transport_secure_address_compare(
						&message->new_host_address,
						&m_session_membership.peers[message->new_host_peer_index].secure_address))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:protocol: [%s] peer-handoff peer [%s] reply received",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index)));

					SET_BIT(m_local_state_data.host_handoff.handoff_initiate_acknowledged_peer_mask, peer_index, true);
					handled_message = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:protocol: [%s] peer-handoff peer [%s] reply-peer [%s] address mismatch",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						get_peer_description(message->new_host_peer_index)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:protocol: [%s] peer-handoff peer [%s] invalid reply-peer [#%d] (range [0,%d-1] expected [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index),
					message->new_host_peer_index,
					m_session_membership.peer_count,
					m_local_state_data.host_handoff.handoff_peer_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:protocol: [%s] peer-handoff invalid peer [#%d] (range [0,%d-1] us [%s] host [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.peer_count,
				get_peer_description(m_local_peer_index),
				m_session_host_peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] peer-handoff received but not in host-handoff state (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

void c_network_session::notify_channel_connection(long observer_index, unsigned long connection_identifier, bool connected)
{
	long peer_index = get_peer_from_observer_channel(observer_index);
	if (peer_index != NONE)
	{
		match_assert(THIS_FILE, 7462, peer_index>=0 && peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 7463, peer_index!=m_local_peer_index);

		if (connected)
		{
			if (m_session_membership.peers[peer_index].properties.peer_name[0] != 0)
			{
				char name[0x100];
				wchar_string_to_ascii_string(m_session_membership.peers[peer_index].properties.peer_name, name, sizeof(name));
				m_observer->observer_channel_set_remote_host_name(observer_owner(), observer_index, name);
			}

			if (established() && peer_index == m_session_host_peer_index)
			{
				s_network_message_peer_establish message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				send_message_to_peer(_session_message_reliable, peer_index, _network_message_peer_establish, sizeof(message), &message);
			}
		}
		else
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			match_assert(THIS_FILE, 7504, local_peer->peer_valid && local_peer->is_remote_peer);

			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:channel: [%s] channel disconnected to non-host peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));

				local_peer->membership_update_number = NONE;
				local_peer->parameters_update_number = NONE;
				local_peer->peer_needs_reestablishment = true;
			}
			else if (peer_index == m_session_host_peer_index)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:channel: [%s] channel disconnected to host peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));

				reset_connection_state();
			}

			switch (m_local_state)
			{
			case _network_session_state_host_reestablish:
				SET_BIT(m_local_state_data.host_reestablish.reestablish_sent_peer_mask, peer_index, false);
				SET_BIT(m_local_state_data.host_reestablish.reestablish_acknowledged_peer_mask, peer_index, false);
				break;
			}
		}
	}
}

void c_network_session::change_local_state_host_handoff(
	bool host_leaving,
	long new_host_peer_index,
	bool randomize_selection)
{
	match_assert(THIS_FILE, 9935, is_host() && established());

	if (m_session_membership.peer_count > 1)
	{
		s_local_state_data_host_handoff state_data;
		csmemset(&state_data, 0, sizeof(state_data));
		state_data.host_leaving = host_leaving;
		state_data.handoff_peer_index = NONE;
		state_data.handoff_selection_timestamp = network_time_get();
		state_data.handoff_randomize_selection = randomize_selection;

		if (new_host_peer_index == NONE)
		{
			state_data.handoff_eligable_peer_mask = MASK(m_session_membership.peer_count);
			SET_BIT(state_data.handoff_eligable_peer_mask, m_local_peer_index, false);
		}
		else
		{
			match_assert(THIS_FILE, 9955, new_host_peer_index>=0 && new_host_peer_index<m_session_membership.peer_count);
			match_assert(THIS_FILE, 9956, new_host_peer_index!=m_local_peer_index);
			state_data.handoff_eligable_peer_mask = FLAG(new_host_peer_index);
		}

		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] host-handoff (%s/%d/%s) started, eligible peers 0x%04X",
			transport_secure_identifier_to_string(&m_session_id),
			host_leaving ? "leaving" : "remain",
			new_host_peer_index,
			randomize_selection ? "random" : "sequential",
			state_data.handoff_eligable_peer_mask));

		change_local_state_internal(_network_session_state_host_handoff, sizeof(state_data), &state_data);
	}
	else if (host_leaving)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] host-handoff (leaving), nobody else in session, leaving immediately",
			transport_secure_identifier_to_string(&m_session_id)));

		initiate_leave_protocol(true);
	}
}

void c_network_session::change_local_state_host_reestablish(bool handoff_upon_establishment)
{
	if (m_session_membership.peer_count > 1)
	{
		bool becoming_host = !is_host();
		long original_host_peer_index = m_session_host_peer_index;

		match_assert(THIS_FILE, 9990, original_host_peer_index>=0&&original_host_peer_index<m_session_membership.peer_count);

		if (becoming_host)
		{
			match_assert(THIS_FILE, 9996, !waiting_for_initial_update());
			reset_local_host_state(true);
			m_session_host_peer_index = m_local_peer_index;
		}

		s_local_state_data_host_reestablish state_data;
		csmemset(&state_data, 0, sizeof(state_data));
		state_data.reestablish_host_leaving = false;
		state_data.reestablish_timestamp = network_time_get();
		state_data.reestablish_sent_peer_mask = FLAG(m_local_peer_index);
		state_data.reestablish_acknowledged_peer_mask = FLAG(m_local_peer_index);
		state_data.reestablish_handoff_upon_establishment = handoff_upon_establishment;
		state_data.resestablish_original_host_peer_index = original_host_peer_index;

		change_local_state_internal(_network_session_state_host_reestablish, sizeof(state_data), &state_data);

		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			if (local_peer->is_remote_peer &&
				m_observer->observer_channel_dead(observer_owner(), local_peer->observer_channel_index))
			{
				m_observer->observer_channel_initiate_connection(observer_owner(), local_peer->observer_channel_index);
			}
		}

		check_to_send_host_reestablish();
	}
	else
	{
		change_local_state_host_established();
	}
}

void c_network_session::idle_host_reestablish()
{
	s_local_state_data_host_reestablish *state_data = &m_local_state_data.host_reestablish;
	bool reestablishment_complete = false;

	match_assert(THIS_FILE, 10820, m_local_state==_network_session_state_host_reestablish);
	match_assert(THIS_FILE, 10823, is_host() && established());

	check_to_send_host_reestablish();

	if ((state_data->reestablish_acknowledged_peer_mask | state_data->reestablish_leaving_peer_mask) == MASK(m_session_membership.peer_count))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] host-reestablish complete after %dmsec, %d peers all replied (ack/leave 0x%04X/0x%04X)",
			transport_secure_identifier_to_string(&m_session_id),
			network_time_since(state_data->reestablish_timestamp),
			m_session_membership.peer_count,
			state_data->reestablish_acknowledged_peer_mask,
			state_data->reestablish_leaving_peer_mask));

		reestablishment_complete = true;
	}
	else if (network_time_since(state_data->reestablish_timestamp) >= g_network_configuration.session.host_transition_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] host-reestablish giving up (%d>%dmsec), had %d peers, reply ack/leave 0x%04X/0x%04X",
			transport_secure_identifier_to_string(&m_session_id),
			network_time_since(state_data->reestablish_timestamp),
			g_network_configuration.session.host_transition_timeout_msec,
			m_session_membership.peer_count,
			state_data->reestablish_acknowledged_peer_mask,
			state_data->reestablish_leaving_peer_mask));

		reestablishment_complete = true;
	}

	if (reestablishment_complete)
	{
		bool desire_leave_session = state_data->reestablish_host_leaving;
		bool desire_handoff = state_data->reestablish_handoff_upon_establishment;
		dword disband_peer_flags = (MASK(m_session_membership.peer_count) & ~state_data->reestablish_acknowledged_peer_mask) | state_data->reestablish_leaving_peer_mask;

		change_local_state_host_established();

		if (disband_peer_flags != 0)
		{
			for (long peer_index = m_session_membership.peer_count - 1; peer_index >= 0; peer_index--)
			{
				if (peer_index != m_local_peer_index && TEST_BIT(disband_peer_flags, peer_index))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:protocol: [%s] host-reestablish give-up disbanding peer [%s]",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index)));

					session_membership_disband_peer(peer_index);
				}
			}
		}

		check_to_send_membership_update();
		check_to_send_parameters_update();

		if (desire_leave_session)
		{
			initiate_leave_protocol(false);
		}
		else if (desire_handoff)
		{
			change_local_state_host_handoff(false, NONE, false);
		}
	}
}

void c_network_session::check_to_send_host_reestablish()
{
	s_local_state_data_host_reestablish *state_data = &m_local_state_data.host_reestablish;
	bool ok_to_send_to_original_host = false;
	long peer_index;

	match_assert(THIS_FILE, 11230, m_local_state==_network_session_state_host_reestablish);
	match_assert(THIS_FILE, 11232, state_data->resestablish_original_host_peer_index>=0&&state_data->resestablish_original_host_peer_index<m_session_membership.peer_count);

	if ((state_data->reestablish_acknowledged_peer_mask | state_data->reestablish_leaving_peer_mask | FLAG(state_data->resestablish_original_host_peer_index)) == MASK(m_session_membership.peer_count) ||
		network_time_since(state_data->reestablish_timestamp) >= g_network_configuration.session.host_reestablish_timeout_msec)
	{
		ok_to_send_to_original_host = true;
	}

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		if ((peer_index != state_data->resestablish_original_host_peer_index || ok_to_send_to_original_host) &&
			!TEST_BIT(state_data->reestablish_sent_peer_mask, peer_index))
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			if (local_peer->is_remote_peer &&
				m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:mode: [%s] sending host-reestablish to [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index)));

				s_network_message_host_reestablish message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				send_message_to_peer(_session_message_reliable, peer_index, _network_message_host_reestablish, sizeof(message), &message);
				SET_BIT(state_data->reestablish_sent_peer_mask, peer_index, true);
			}
		}
	}
}

bool c_network_session::create_session(
	long session_class,
	long secure_key_platform,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *session_key,
	long player_count,
	s_player_identifier const *player_ids,
	long const *player_skill_levels,
	s_transport_secure_nonce const *party_nonce,
	long player_reservation_timeout_msec)
{
	bool succeeded = true;
	s_transport_secure_address local_address;

	match_assert(THIS_FILE, 241, disconnected());
	match_assert(THIS_FILE, 242, session_class>=0 && session_class<k_network_session_class_count);
	match_assert(THIS_FILE, 243, player_count>=0);
	match_assert(THIS_FILE, 244, player_count==0||(player_ids!=NULL&&player_skill_levels!=NULL));

	NETWORK_EVENT(_network_event_level_message, (
		"session:create: attempting to create session class=%s type=%s",
		get_class_string(session_class),
		get_type_string(m_session_type)));

	if (succeeded)
	{
		if (session_class == _network_session_class_offline)
		{
			csmemset(&local_address, 0, sizeof(local_address));
		}
		else if (transport_secure_address_get(&local_address, NULL))
		{
			bool has_provided_key = (session_id != NULL && session_key != NULL);
			if (has_provided_key)
			{
				if (!session_key_register(secure_key_platform, session_class, session_id, session_key))
				{
					NETWORK_EVENT(_network_event_level_error, ("session:create: unable to register provided session key"));
					succeeded = false;
				}
			}
			else if (!session_key_create(secure_key_platform, session_class))
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:create: unable to create %s session key",
					get_type_string(m_session_type)));
				succeeded = false;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("session:create: unable to get a local secure address, networking unavailable"));
			succeeded = false;
		}
	}

	if (succeeded)
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:create: new session created id=%s, type=%s",
			transport_secure_identifier_to_string(&m_session_id),
			get_type_string(m_session_type)));

		m_session_class = session_class;
		csmemset(&m_session_parameters, 0, sizeof(m_session_parameters));
		m_session_parameters.session_mode = _network_session_mode_idle;
		m_session_parameters.session_mode_sequence_number = 0;
		m_session_parameters.session_mode_timestamp = network_time_get();
		m_session_parameters.update_number = 0;
		m_session_parameters.language = get_current_language();
		m_session_parameters.privacy_mode = _network_game_privacy_open;
		m_session_parameters.maximum_peer_count = k_network_maximum_machines_per_session;
		m_session_parameters.maximum_player_count = k_network_maximum_players_per_session;
		m_session_parameters.start_mode = _network_game_start_mode_none;
		m_session_parameters.hopper = _network_game_hopper_none;
		m_session_parameters.campaign_id = _campaign_id_none;
		m_session_parameters.map_id = _map_id_none;
		transport_secure_random(sizeof(m_session_parameters.game_instance), (byte *)&m_session_parameters.game_instance);
		m_session_parameters.random_seed = 0xDEADBEEF;
		m_session_parameters.simulation_protocol = _network_game_simulation_protocol_synchronous;
		m_session_parameters.campaign_difficulty = NONE;
		m_session_parameters.countdown_timer_active = false;
		m_session_parameters.countdown_timer_msec = 0;
		m_session_parameters.countdown_delayed_reason = _network_game_countdown_delayed_reason_none;
		m_session_parameters.countdown_delayed_timer = NONE;
		m_session_parameters.voice_repeater_peer_index = NONE;

		csmemset(&m_session_membership, 0, sizeof(m_session_membership));
		m_session_membership_invalid = false;
		m_session_host_peer_index = 0;
		m_local_peer_index = 0;
		session_membership_add_peer(m_session_membership.peer_count, &local_address, false, NONE, party_nonce);
		m_session_membership.leader_peer_index = 0;
		m_session_membership.update_number = 0;
		m_local_membership_update_number++;
		verify_membership();
		verify_local_state();

		csmemset(&m_session_transmitted_membership, 0, sizeof(m_session_transmitted_membership));
		m_session_transmitted_membership.update_number = NONE;
		csmemset(&m_session_transmitted_parameters, 0, sizeof(m_session_transmitted_parameters));
		m_session_transmitted_parameters.update_number = NONE;

		time_set(-(long)network_time_get());
		m_creation_time = system_seconds();
		change_local_state_host_established();

		if (player_reservation_timeout_msec == k_network_session_player_reservation_timeout_never || player_reservation_timeout_msec > 0)
		{
			add_player_reservations(player_count, player_reservation_timeout_msec, player_ids, player_skill_levels, party_nonce);
		}
	}

	return succeeded;
}

bool c_network_session::join_remote_session(
	long session_class,
	long secure_key_platform,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *key,
	s_transport_secure_address const *remote_secure_address,
	long joining_player_count,
	s_player_identifier const *joining_player_ids,
	long const *joining_player_skill_levels,
	long const *joining_player_experiences,
	bool create_player_reservations,
	long player_reservation_timeout_msec,
	s_transport_secure_nonce const *party_nonce,
	s_network_session_join_request_payload const *payload)
{
	long observer_channel_index = NONE;
	bool success = false;
	s_transport_secure_address local_address;
	transport_address remote_usable_address;

	match_assert(THIS_FILE, 379, disconnected());
	match_assert(THIS_FILE, 380, session_class>=0 && session_class<k_network_session_class_count);
	match_assert(THIS_FILE, 381, session_class!=_network_session_class_offline);
	match_assert(THIS_FILE, 382, session_id);
	match_assert(THIS_FILE, 383, key);
	match_assert(THIS_FILE, 384, remote_secure_address);
	match_assert(THIS_FILE, 385, joining_player_count>0);
	match_assert(THIS_FILE, 386, joining_player_ids!=NULL);
	match_assert(THIS_FILE, 387, party_nonce!=NULL);

	{
		s_transport_unique_identifier remote_host_identifier;

		transport_secure_address_extract_identifier(remote_secure_address, &remote_host_identifier);

		NETWORK_EVENT(_network_event_level_message, (
			"session:join: [%s] attempting to join remote session class=%s, type=%s",
			transport_secure_identifier_to_string(&m_session_id),
			get_class_string(session_class),
			get_type_string(m_session_type)));
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:join: remote join to id %s",
				transport_secure_identifier_to_string(session_id)));
		}
		NETWORK_EVENT(_network_event_level_message, (
			"session:join: remote join to key %02X %02X %02X %02X %02X %02X %02X %02X, %02X %02X %02X %02X %02X %02X %02X %02X",
			key->data[0], key->data[1], key->data[2], key->data[3], key->data[4], key->data[5], key->data[6], key->data[7],
			key->data[8], key->data[9], key->data[10], key->data[11], key->data[12], key->data[13], key->data[14], key->data[15]));
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:join: remote join to host-address %02X %02X %02X %02X %02X %02X",
				remote_host_identifier.data[0], remote_host_identifier.data[1], remote_host_identifier.data[2],
				remote_host_identifier.data[3], remote_host_identifier.data[4], remote_host_identifier.data[5]));
		}
	}

	{
		c_network_session *existing_session = m_session_manager->get_session(session_id);
		if (existing_session != NULL)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:join: initiating join must kill existing %s session (state %s) with this id [%s]",
				get_type_string(existing_session->session_type()),
				existing_session->get_state_string(),
				transport_secure_identifier_to_string(session_id)));
			existing_session->disconnect();
		}
	}

	if (transport_secure_address_get(&local_address, NULL))
	{
		if (session_key_register(secure_key_platform, session_class, session_id, key))
		{
			if (transport_secure_address_decode(m_managed_session_index, secure_key_platform, remote_secure_address, k_network_port_out_of_band, &remote_usable_address))
			{
				if (!transport_address_is_loopback(&remote_usable_address))
				{
					success = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:join: [%s] attempting to join self (using loopback address)",
						transport_secure_identifier_to_string(&m_session_id)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:join: [%s] unable to decode remote session's secure address (slot %d platform %d)",
					transport_secure_identifier_to_string(&m_session_id),
					m_managed_session_index,
					secure_key_platform));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:join: [%s] unable to register session key",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:join: [%s] unable to get a local secure address, networking unavailable",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	if (success)
	{
		observer_channel_index = m_observer->observer_channel_request(observer_owner(), remote_secure_address);
		if (observer_channel_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:join: [%s] uable to obtain observer channel",
				transport_secure_identifier_to_string(&m_session_id)));
			success = false;
		}
	}

	if (success)
	{
		match_assert(THIS_FILE, 479, observer_channel_index!=NONE);

		NETWORK_EVENT(_network_event_level_message, (
			"session:join: [%s] initiated join to remote %s session at '%s'",
			transport_secure_identifier_to_string(&m_session_id),
			get_type_string(m_session_type),
			transport_address_get_string(&remote_usable_address)));

		m_session_class = session_class;
		csmemset(&m_session_parameters, 0, sizeof(m_session_parameters));
		m_session_parameters.update_number = NONE;
		m_session_membership_invalid = false;
		csmemset(&m_session_membership, 0, sizeof(m_session_membership));
		m_session_membership.update_number = NONE;
		m_session_host_peer_index = NONE;
		csmemset(m_local_peer_state, 0, sizeof(m_local_peer_state));
		m_local_peer_index = NONE;
		time_set(-(long)network_time_get());

		s_network_session_join_request join_request;
		csmemset(&join_request, 0, sizeof(join_request));
		join_request.joining_player_count = joining_player_count;
		csmemcpy(join_request.joining_player_ids, joining_player_ids, joining_player_count * sizeof(s_player_identifier));
		csmemcpy(join_request.joining_player_skill_levels, joining_player_skill_levels, joining_player_count * sizeof(long));
		csmemcpy(join_request.joining_player_experiences, joining_player_experiences, joining_player_count * sizeof(long));
		join_request.create_player_reservations = create_player_reservations;
		if (create_player_reservations)
		{
			join_request.player_reservation_timeout_msec = player_reservation_timeout_msec;
		}
		join_request.party_nonce = *party_nonce;
		join_request.joining_machine_address = local_address;
		if (payload != NULL)
		{
			join_request.payload = *payload;
		}

		change_local_state_peer_joining(observer_channel_index, remote_secure_address, &remote_usable_address, &join_request);
	}

	if (!success)
	{
		session_key_discard();
		if (observer_channel_index != NONE)
		{
			m_observer->observer_channel_release(observer_owner(), observer_channel_index);
			observer_channel_index = NONE;
		}
	}

	return success;
}

bool c_network_session::join_accept(
	s_transport_secure_nonce const *join_nonce,
	s_transport_secure_address const *joining_machine_address,
	long joining_player_count,
	s_player_identifier const *joining_player_ids,
	long const *joining_player_skill_levels,
	bool create_player_reservations,
	long player_reservation_timeout_msec,
	s_transport_secure_nonce const *party_nonce,
	long *refuse_reason)
{
	long ignore_join_request = false;
	long existing_machine_peer_index = NONE;
	bool existing_machine_new_secure_address = false;
	bool success = true;

	match_assert(THIS_FILE, 3741, joining_player_count>=0 && joining_player_count<=k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 3742, join_nonce);
	match_assert(THIS_FILE, 3743, joining_machine_address);
	match_assert(THIS_FILE, 3744, refuse_reason);
	match_assert(THIS_FILE, 3747, established() && is_host());
	match_assert(THIS_FILE, 3748, !membership_is_locked());
	match_assert(THIS_FILE, 3751, join_allowed_by_privacy());
	match_assert(THIS_FILE, 3752, peer_is_member(joining_machine_address)||(!session_is_full(1, joining_player_count) && player_space_is_available(joining_player_count, create_player_reservations, joining_player_ids)));
	match_assert(THIS_FILE, 3753, joining_player_ids!=NULL);

	long joining_observer_channel_index = NONE;
	s_transport_unique_identifier machine_unique_identifier;
	transport_secure_address_extract_identifier(joining_machine_address, &machine_unique_identifier);
	existing_machine_peer_index = get_peer_from_unique_identifier(&machine_unique_identifier);

	if (existing_machine_peer_index == NONE)
	{
		joining_observer_channel_index = m_observer->observer_channel_request(observer_owner(), joining_machine_address);
		if (joining_observer_channel_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:join: [%s] host failed to create observer for new machine at [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				transport_secure_address_get_string(joining_machine_address)));
			success = false;
			*refuse_reason = _network_join_refuse_reason_too_many_observers;
		}
	}
	else
	{
		s_local_session_peer *local_peer = get_local_peer(existing_machine_peer_index);
		if (!local_peer->is_remote_peer)
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:join: [%s] machine tried to join with host's local secure address",
				transport_secure_identifier_to_string(&m_session_id)));
			success = false;
			*refuse_reason = _network_join_refuse_reason_address_invalid;
		}
		else if (transport_secure_address_compare(&m_session_membership.peers[existing_machine_peer_index].secure_address, joining_machine_address))
		{
			long elapsed = network_time_since(local_peer->last_message_timestamp);
			if (!m_session_membership.peers[existing_machine_peer_index].peer_in_session && elapsed < g_network_configuration.session.host_rejoin_accept_timeout_msec)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:join: [%s] session join for existing peer [%s] ignoring duplicate request [%dmsec<%dmsec]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(existing_machine_peer_index),
					elapsed,
					g_network_configuration.session.host_rejoin_accept_timeout_msec));
				ignore_join_request = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:join: [%s] session join for existing peer [%s] evicting %s peer [%dmsec<%dmsec]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(existing_machine_peer_index),
					m_session_membership.peers[existing_machine_peer_index].peer_in_session ? "in-session" : "not-in-session",
					elapsed,
					g_network_configuration.session.host_rejoin_accept_timeout_msec));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:join: [%s] session join address [%s] != existing peer [%s] secure address [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				transport_secure_address_get_string(joining_machine_address),
				get_peer_description(existing_machine_peer_index),
				transport_secure_address_get_string(&m_session_membership.peers[existing_machine_peer_index].secure_address)));
			existing_machine_new_secure_address = true;
		}
	}

	if (success)
	{
		if (ignore_join_request)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:join: [%s] '%s' session ignoring duplicate join of %d users from [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_type_string(m_session_type),
				joining_player_count,
				transport_secure_address_get_string(joining_machine_address)));
		}
		else
		{
			if (existing_machine_peer_index != NONE)
			{
				s_local_session_peer *local_peer = get_local_peer(existing_machine_peer_index);
				match_assert(THIS_FILE, 3856, local_peer->is_remote_peer);
				match_assert(THIS_FILE, 3857, local_peer->observer_channel_index!=NONE);
				long existing_observer_channel_index = local_peer->observer_channel_index;
				match_assert(THIS_FILE, 3859, existing_observer_channel_index!=NONE);

				NETWORK_EVENT(_network_event_level_message, (
					"session:join: [%s] '%s' session evicting existing peer [%s] for new join at [%s] (%s secure address)",
					transport_secure_identifier_to_string(&m_session_id),
					get_type_string(m_session_type),
					get_peer_description(existing_machine_peer_index),
					transport_secure_address_get_string(joining_machine_address),
					existing_machine_new_secure_address ? "new" : "old"));

				session_membership_remove_peer_internal(existing_machine_peer_index);
				joining_observer_channel_index = m_observer->observer_channel_request(observer_owner(), joining_machine_address);
				match_assert(THIS_FILE, 3876, existing_machine_new_secure_address || joining_observer_channel_index==existing_observer_channel_index);

				if (joining_observer_channel_index == NONE)
				{
					match_assert(THIS_FILE, 3880, existing_machine_new_secure_address);
					NETWORK_EVENT(_network_event_level_message, (
						"session:join: [%s] failed to get observer channel when joining an existing machine at new secure address, failing join",
						transport_secure_identifier_to_string(&m_session_id)));
					success = false;
					*refuse_reason = _network_join_refuse_reason_too_many_observers;
				}
				else
				{
					m_observer->observer_channel_reset(observer_owner(), joining_observer_channel_index);
				}
			}

			if (success)
			{
				match_assert(THIS_FILE, 3896, m_session_membership.peer_count<k_network_maximum_machines_per_session);
				match_assert(THIS_FILE, 3897, m_session_membership.peer_count<m_session_parameters.maximum_peer_count);

				if (create_player_reservations)
				{
					for (long player_index = 0; player_index < joining_player_count; player_index++)
					{
						s_network_session_player_reservation *existing_reservation;
						if (find_reservation(&joining_player_ids[player_index], &existing_reservation))
						{
							NETWORK_EVENT(_network_event_level_message, (
								"session:join: [%s] found pre-existing player reservation for player %s, removing old reservation",
								transport_secure_identifier_to_string(&m_session_id),
								player_identifier_get_string(&existing_reservation->player_identifier)));
							remove_player_reservation(&joining_player_ids[player_index]);
						}
						add_player_reservation(
							player_reservation_timeout_msec,
							&joining_player_ids[player_index],
							joining_player_skill_levels[player_index],
							party_nonce);
					}
				}

				session_membership_add_peer(
					m_session_membership.peer_count,
					joining_machine_address,
					true,
					joining_observer_channel_index,
					party_nonce);
				m_observer->observer_channel_initiate_connection(observer_owner(), joining_observer_channel_index);
				verify_membership();
				verify_local_state();
				m_session_membership.update_number++;
				m_local_membership_update_number++;

				NETWORK_EVENT(_network_event_level_message, (
					"session:join: [%s] '%s' session accepted a new machine with %d users",
					transport_secure_identifier_to_string(&m_session_id),
					get_type_string(m_session_type),
					joining_player_count));
			}
		}
	}

	return success;
}

static bool compare_peers_as_hosts(long peer_index_a, long peer_index_b, long peer_count, s_network_session_peer const *peers)
{
	s_network_session_peer const *peer_a = &peers[peer_index_a];
	s_network_session_peer const *peer_b = &peers[peer_index_b];
	bool result = true;

	match_assert(THIS_FILE, 10315, peers);
	match_assert(THIS_FILE, 10316, peer_index_a>=0 && peer_index_a<peer_count);
	match_assert(THIS_FILE, 10317, peer_index_b>=0 && peer_index_b<peer_count);

	long a_connections = count_bits<dword>(peer_a->properties.connectivity.connectivity_mask);
	long b_connections = count_bits<dword>(peer_b->properties.connectivity.connectivity_mask);
	long a_player_count = peer_a->player_count;
	long b_player_count = peer_b->player_count;

	if (a_connections > b_connections)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: compare peer #%d [connect-%d/0x%04X] > peer #%d [connect-%d/0x%04X]",
			peer_index_a,
			a_connections,
			peer_a->properties.connectivity.connectivity_mask,
			peer_index_b,
			b_connections,
			peer_b->properties.connectivity.connectivity_mask));
		result = true;
	}
	else if (a_connections < b_connections)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: compare peer #%d [connect-%d/0x%04X] < peer #%d [connect-%d/0x%04X]",
			peer_index_a,
			a_connections,
			peer_a->properties.connectivity.connectivity_mask,
			peer_index_b,
			b_connections,
			peer_b->properties.connectivity.connectivity_mask));
		result = false;
	}
	else if (a_player_count < b_player_count)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: compare peer #%d [local player count %d] < peer #%d [local player count %d]",
			peer_index_a,
			a_player_count,
			peer_index_b,
			b_player_count));
		result = true;
	}
	else if (a_player_count > b_player_count)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: compare peer #%d [local player count %d] > peer #%d [local player count %d]",
			peer_index_a,
			a_player_count,
			peer_index_b,
			b_player_count));
		result = false;
	}
	else
	{
		long latency_msec_a = peer_a->properties.connectivity.latency_estimate_msec;
		long latency_msec_b = peer_b->properties.connectivity.latency_estimate_msec;

		match_assert(THIS_FILE, 10377, peer_count>1 && peer_count<=k_network_maximum_machines_per_session);

		long peer_a_upstream_bandwidth_bps = MIN(
			peer_a->properties.get_estimated_upstream_bandwidth_bps(),
			g_network_configuration.bandwidth.upstream_bandwidth_desired_bps[peer_count]);
		long peer_b_upstream_bandwidth_bps = MIN(
			peer_b->properties.get_estimated_upstream_bandwidth_bps(),
			g_network_configuration.bandwidth.upstream_bandwidth_desired_bps[peer_count]);

		real host_advantage = (real)(peer_a_upstream_bandwidth_bps - peer_b_upstream_bandwidth_bps) * g_network_configuration.bandwidth.handoff_bandwidth_weight;
		real weighted_latency_delta = (real)(latency_msec_b - latency_msec_a) * g_network_configuration.bandwidth.handoff_latency_weight;
		if (weighted_latency_delta > 0.0f)
		{
			host_advantage += pow(weighted_latency_delta, g_network_configuration.bandwidth.handoff_latency_exponent);
		}
		else
		{
			host_advantage -= pow(-weighted_latency_delta, g_network_configuration.bandwidth.handoff_latency_exponent);
		}

		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: compare peer #%d [%dms %.1fkb] %c peer #%d [%dms %.1fkb] (score %.2f)",
			peer_index_a,
			latency_msec_a,
			peer_a_upstream_bandwidth_bps / 1024.0f,
			(char)(host_advantage > 0.0f ? '>' : (host_advantage < 0.0f ? '<' : '=')),
			peer_index_b,
			latency_msec_b,
			peer_b_upstream_bandwidth_bps / 1024.0f,
			host_advantage));

		result = host_advantage > 0.3f;
	}

	return result;
}

void c_network_session::idle_host_handoff()
{
	bool abort_host_handoff = false;
	s_local_state_data_host_handoff *state_data = &m_local_state_data.host_handoff;

#ifdef OPENH2_NATIVE
	/* port: each current peer can contribute at most one candidate to the handoff. */
	if (m_local_state != _network_session_state_host_handoff || !established() || !is_host() ||
		!network_session_membership_players_valid(&m_session_membership, m_local_peer_index) ||
		m_session_host_peer_index != m_local_peer_index)
		return;

	/* port: membership is locked, so abort a stale selection and honour a pending leave. */
	long selected_peer_index = state_data->handoff_peer_index;
	if (m_session_membership.peer_count <= 1 ||
		(state_data->handoff_eligable_peer_mask & ~MASK(m_session_membership.peer_count)) ||
		TEST_BIT(state_data->handoff_eligable_peer_mask, m_local_peer_index) ||
		(selected_peer_index != NONE && (selected_peer_index < 0 ||
			selected_peer_index >= m_session_membership.peer_count || selected_peer_index == m_local_peer_index)))
	{
		bool host_leaving = state_data->host_leaving;
		change_local_state_host_established();
		if (host_leaving)
			initiate_leave_protocol(true);
		return;
	}
#endif
	match_assert(THIS_FILE, 10413, m_local_state==_network_session_state_host_handoff);
	match_assert(THIS_FILE, 10416, is_host() && established());
	match_assert(THIS_FILE, 10417, m_session_membership.peer_count>1);

	bool exclude_unsuitable_hosts = network_life_cycle_matchmaking_is_in_progress();
	if (g_network_configuration.unknown17d5)
	{
		exclude_unsuitable_hosts = false;
	}

	if (state_data->handoff_peer_index == NONE)
	{
		s_network_session_peer const *host_peer = &m_session_membership.peers[m_local_peer_index];
		if (state_data->handoff_eligable_peer_mask != 0)
		{
			dword currently_eligible_peer_mask = state_data->host_leaving ? 0 : FLAG(m_local_peer_index);

			for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(state_data->handoff_eligable_peer_mask, peer_index))
				{
					s_local_session_peer *local_peer = get_local_peer(peer_index);
					s_network_session_peer const *peer = &m_session_membership.peers[peer_index];
					if (local_peer->membership_update_number == m_session_membership.update_number &&
						local_peer->parameters_update_number == m_session_parameters.update_number)
					{
						if (state_data->host_leaving ||
							peer->properties.connectivity.connectivity_mask == MASK(m_session_membership.peer_count))
						{
							SET_BIT(currently_eligible_peer_mask, peer_index, true);
						}
					}
				}
			}

			if ((state_data->handoff_eligable_peer_mask & ~currently_eligible_peer_mask) == 0 ||
				network_time_since(state_data->handoff_selection_timestamp) >= g_network_configuration.session.host_handoff_connectivity_wait_msec)
			{
				long best_peer_count = 0;
				dword best_peer_mask = 0;
				long best_peer_indices[k_network_maximum_machines_per_session];
				for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
				{
					bool unsuitable_host = exclude_unsuitable_hosts &&
						m_session_membership.peers[peer_index].properties.get_host_banned();
					if (TEST_BIT(currently_eligible_peer_mask, peer_index) && !unsuitable_host)
					{
						bool best_peer = true;
						for (long other_peer_index = 0; other_peer_index < m_session_membership.peer_count; other_peer_index++)
						{
							if (TEST_BIT(currently_eligible_peer_mask, other_peer_index) && other_peer_index != peer_index &&
								compare_peers_as_hosts(other_peer_index, peer_index, m_session_membership.peer_count, m_session_membership.peers))
							{
								best_peer = false;
								break;
							}
						}
						if (best_peer)
						{
							match_assert(THIS_FILE, 10510, best_peer_count<=NUMBEROF(best_peer_indices));
							best_peer_indices[best_peer_count++] = peer_index;
							SET_BIT(best_peer_mask, peer_index, true);
						}
					}
				}

				long best_peer_index;
				if (best_peer_count == 0)
				{
					best_peer_index = NONE;
				}
				else
				{
					if (state_data->handoff_randomize_selection)
					{
						long random_index = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 10532, 0, (short)best_peer_count);
						best_peer_index = best_peer_indices[random_index];
						NETWORK_EVENT(_network_event_level_message, (
							"session:handoff: [%s] host-handoff selected randomly [%d] among best [%d/0x%04X] candidates, chose peer [%s]",
							transport_secure_identifier_to_string(&m_session_id),
							random_index,
							best_peer_count,
							best_peer_mask,
							get_peer_description(best_peer_index)));
					}
					else if (TEST_BIT(best_peer_mask, m_local_peer_index))
					{
						best_peer_index = m_local_peer_index;
						NETWORK_EVENT(_network_event_level_message, (
							"session:handoff: [%s] host-handoff selected ourselves among best [%d/0x%04X] candidates",
							transport_secure_identifier_to_string(&m_session_id),
							best_peer_count,
							best_peer_mask));
					}
					else
					{
						best_peer_index = best_peer_indices[0];
						NETWORK_EVENT(_network_event_level_message, (
							"session:handoff: [%s] host-handoff selected sequentially among best [%d/0x%04X] candidates, chose peer [%s]",
							transport_secure_identifier_to_string(&m_session_id),
							best_peer_count,
							best_peer_mask,
							get_peer_description(best_peer_index)));
					}

					match_assert(THIS_FILE, 10561, best_peer_index>=0 && best_peer_index<k_network_maximum_machines_per_session);
					match_assert(THIS_FILE, 10563,
						TEST_BIT(state_data->handoff_eligable_peer_mask, best_peer_index) || (best_peer_index==m_local_peer_index && !state_data->host_leaving));
				}

				if (best_peer_index == m_local_peer_index)
				{
					match_assert(THIS_FILE, 10568, !state_data->host_leaving);
					NETWORK_EVENT(_network_event_level_message, (
						"session:handoff: [%s] host-handoff (remain) aborting handoff, we were the best (host up %d down %d latency %d)",
						transport_secure_identifier_to_string(&m_session_id),
						host_peer->properties.get_estimated_upstream_bandwidth_bps(),
						host_peer->properties.estimated_downstream_bandwidth_bps,
						host_peer->properties.connectivity.latency_estimate_msec));
					abort_host_handoff = true;
				}
				else if (best_peer_index != NONE)
				{
					s_network_session_peer const *best_peer = &m_session_membership.peers[best_peer_index];
					NETWORK_EVENT(_network_event_level_message, (
						"session:handoff: [%s] host-handoff (%s) attempting to delegate to peer [%s] (host up %d down %d latency %d)(peer up %d down %d latency %d)",
						transport_secure_identifier_to_string(&m_session_id),
						state_data->host_leaving ? "leaving" : "remain",
						get_peer_description(best_peer_index),
						host_peer->properties.get_estimated_upstream_bandwidth_bps(),
						host_peer->properties.estimated_downstream_bandwidth_bps,
						host_peer->properties.connectivity.latency_estimate_msec,
						best_peer->properties.get_estimated_upstream_bandwidth_bps(),
						best_peer->properties.estimated_downstream_bandwidth_bps,
						best_peer->properties.connectivity.latency_estimate_msec));
					state_data->handoff_peer_index = best_peer_index;
					SET_BIT(state_data->handoff_eligable_peer_mask, best_peer_index, false);
				}
			}
		}
		else
		{
			abort_host_handoff = true;
		}
	}

	if (state_data->handoff_peer_index != NONE)
	{
		match_assert(THIS_FILE, 10622, state_data->handoff_peer_index>=0 && state_data->handoff_peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 10623, state_data->handoff_peer_index!=m_local_peer_index);
		match_assert(THIS_FILE, 10624, state_data->handoff_peer_index!=m_session_host_peer_index);

		if (!state_data->handoff_initiated)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:protocol: [%s] host-handoff (%s) initiated to peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				state_data->host_leaving ? "leaving" : "remain",
				get_peer_description(state_data->handoff_peer_index)));

			s_network_message_host_handoff message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.new_host_peer_index = (short)state_data->handoff_peer_index;
			csmemcpy(&message.new_host_address, &m_session_membership.peers[state_data->handoff_peer_index].secure_address, sizeof(message.new_host_address));
			send_message_to_all_peers(_session_message_reliable, _network_message_host_handoff, sizeof(message), &message);
			state_data->handoff_initiated = true;
			state_data->handoff_initiated_timestamp = network_time_get();
			state_data->handoff_initiate_acknowledged_peer_mask = FLAG(m_local_peer_index);
		}

		if (state_data->handoff_initiated && !state_data->handoff_transition_sent)
		{
			long time_since_initiated = network_time_since(state_data->handoff_initiated_timestamp);
			bool send_transition = false;

			if (state_data->handoff_initiate_acknowledged_peer_mask == MASK(m_session_membership.peer_count))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:handoff: [%s] host-handoff (%s) transition to peer [%s] after %dmsec, all peers have replied (%d/0x%04X)",
					transport_secure_identifier_to_string(&m_session_id),
					state_data->host_leaving ? "leaving" : "remain",
					get_peer_description(state_data->handoff_peer_index),
					time_since_initiated,
					m_session_membership.peer_count,
					state_data->handoff_initiate_acknowledged_peer_mask));
				send_transition = true;
			}
			else if (time_since_initiated >= g_network_configuration.session.host_handoff_initiate_timeout_msec)
			{
				if (TEST_BIT(state_data->handoff_initiate_acknowledged_peer_mask, state_data->handoff_peer_index))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:handoff: [%s] host-handoff (%s) transition to peer [%s] after %d>%dmsec, give up on replies (%d/0x%04X)",
						transport_secure_identifier_to_string(&m_session_id),
						state_data->host_leaving ? "leaving" : "remain",
						get_peer_description(state_data->handoff_peer_index),
						time_since_initiated,
						g_network_configuration.session.host_handoff_initiate_timeout_msec,
						m_session_membership.peer_count,
						state_data->handoff_initiate_acknowledged_peer_mask));
					send_transition = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:handoff: [%s] host-handoff (%s) transition to peer [%s] failed after %d>%dmsec, give up on replies (%d/0x%04X)",
						transport_secure_identifier_to_string(&m_session_id),
						state_data->host_leaving ? "leaving" : "remain",
						get_peer_description(state_data->handoff_peer_index),
						time_since_initiated,
						g_network_configuration.session.host_handoff_initiate_timeout_msec,
						m_session_membership.peer_count,
						state_data->handoff_initiate_acknowledged_peer_mask));
					handoff_remove_peer_from_consideration(state_data->handoff_peer_index);
				}
			}

			if (send_transition)
			{
				s_network_message_host_transition message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				NETWORK_EVENT(_network_event_level_message, (
					"session:handoff: [%s] host-handoff (%s) sending host-transition to peer [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					state_data->host_leaving ? "leaving" : "remain",
					get_peer_description(state_data->handoff_peer_index)));
				send_message_to_peer(_session_message_reliable, state_data->handoff_peer_index, _network_message_host_transition, sizeof(message), &message);
				state_data->handoff_transition_sent = true;
				state_data->handoff_transition_timestamp = network_time_get();
				m_session_host_transition_peer_index = state_data->handoff_peer_index;
			}
		}

		if (state_data->handoff_transition_sent &&
			network_time_since(state_data->handoff_transition_timestamp) >= g_network_configuration.session.host_handoff_selection_timeout_msec)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:handoff: [%s] host-handoff (%s) to peer [%s] failed after %d>%dmsec, giving up",
				transport_secure_identifier_to_string(&m_session_id),
				state_data->host_leaving ? "leaving" : "remain",
				get_peer_description(state_data->handoff_peer_index),
				network_time_since(state_data->handoff_transition_timestamp),
				g_network_configuration.session.host_handoff_selection_timeout_msec));
			handoff_remove_peer_from_consideration(state_data->handoff_peer_index);
		}
	}
	else if (network_time_since(state_data->handoff_selection_timestamp) >= g_network_configuration.session.host_handoff_selection_delay_msec)
	{
		abort_host_handoff = true;
	}

	if (abort_host_handoff)
	{
		bool host_leaving = state_data->host_leaving;
		change_local_state_host_established();
		if (host_leaving)
		{
			initiate_leave_protocol(true);
		}
	}
}

void c_network_session::idle_election()
{
	s_local_state_data_election *state_data = &m_local_state_data.election;

	match_assert(THIS_FILE, 10906, m_local_state==_network_session_state_election);
	match_assert(THIS_FILE, 10907, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);

	for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		if (peer_index != m_local_peer_index)
		{
			if (TEST_BIT(state_data->participating_peer_mask, peer_index) &&
				network_time_since(state_data->peer_decision_receive_timestamps[peer_index]) >= g_network_configuration.session.election_peer_timeout_msec)
			{
				SET_BIT(state_data->participating_peer_mask, peer_index, false);
				SET_BIT(state_data->refusing_peer_mask, peer_index, true);
				NETWORK_EVENT(_network_event_level_message, (
					"session:election: [%s] electing peer [#%d] has gone quiet, discarding",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}

			if (!TEST_BIT(state_data->participating_peer_mask, peer_index) &&
				!TEST_BIT(state_data->refusing_peer_mask, peer_index) &&
				network_time_since(state_data->initiate_timestamp) >= g_network_configuration.session.election_peer_timeout_msec)
			{
				SET_BIT(state_data->refusing_peer_mask, peer_index, true);
				NETWORK_EVENT(_network_event_level_message, (
					"session:election: [%s]never heard from peer [#%d], discarding",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}
		}
	}

	if (state_data->current_decision_peer_index == m_local_peer_index)
	{
		long peer_index;
		long refused_count = 0;
		long non_agreeing_count = 0;
		c_network_election_decision_manipulator *current_manipulator = c_network_election_decision_manipulator::create(&state_data->current_decision);

		for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			if (TEST_BIT(state_data->refusing_peer_mask, peer_index))
			{
				refused_count++;
			}
			else
			{
				bool agreeing = current_manipulator->is_agreeing_peer(&m_session_membership.peers[peer_index].secure_address);
				if (!agreeing)
				{
					non_agreeing_count++;
				}
			}
		}

		if (refused_count > 0 &&
			(network_time_since(state_data->initiate_timestamp) < g_network_configuration.session.election_peer_timeout_msec ||
				network_time_since(state_data->last_election_change_timestamp) < g_network_configuration.session.election_ignore_dissension_msec))
		{
			/* give the peers that refused some more time */
		}
		else if (non_agreeing_count == 0)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:election: [%s] becoming new host peer [#%d] (%d agreeing peers)",
				transport_secure_identifier_to_string(&m_session_id),
				m_local_peer_index,
				current_manipulator->get_agreeing_peer_count()));
			change_local_state_host_reestablish(true);
		}
	}
	else
	{
		match_assert(THIS_FILE, 10994, state_data->current_decision_peer_index>=0 && state_data->current_decision_peer_index<m_session_membership.peer_count);
		if (TEST_BIT(state_data->refusing_peer_mask, state_data->current_decision_peer_index))
		{
			state_data->current_decision_peer_index = election_generate_initial_decision(&state_data->current_decision);
			state_data->last_election_change_timestamp = network_time_get();
		}
	}

	if (m_local_state == _network_session_state_election)
	{
		bool send_update = false;
		if (state_data->last_election_message_timestamp == 0)
		{
			send_update = true;
		}
		if (!send_update &&
			network_time_since(state_data->last_election_message_timestamp) >= g_network_configuration.session.guaranteed_election_send_interval_msec)
		{
			send_update = true;
		}
		if (!send_update &&
			network_time_difference_msec(state_data->last_election_message_timestamp, state_data->last_election_change_timestamp) > 0)
		{
			long const minimum_send_interval_msec = 500;
			match_assert(THIS_FILE, 11037, state_data->last_election_message_timestamp!=0);
			if (network_time_since(state_data->last_election_message_timestamp) >= minimum_send_interval_msec)
			{
				send_update = true;
			}
		}

		if (send_update)
		{
			s_network_message_election message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.decision = state_data->current_decision;
			send_message_to_all_peers(_session_message_out_of_band, _network_message_election, sizeof(message), &message);
			state_data->last_election_message_timestamp = network_time_get();
		}

		if (network_time_since(state_data->initiate_timestamp) >= g_network_configuration.session.election_failsafe_timeout_msec)
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:election: [%s] host election hit failsafe timer, aborting",
				transport_secure_identifier_to_string(&m_session_id)));
			disconnect();
		}
	}
}

bool c_network_session::handle_host_reestablish(
	transport_address const *incoming_address,
	s_network_message_host_reestablish const *message)
{
	long peer_index = get_peer_from_incoming_address(incoming_address);
	bool handled_message = false;
	bool was_host = false;
	bool desire_leave_session = false;

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		bool accept_host = false;

		if (m_local_state == _network_session_state_election)
		{
			if (peer_index == m_local_state_data.election.current_decision_peer_index)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:protocol: [%s] host-reestablish accepted from elected host [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
				accept_host = true;
			}
			else
			{
				c_network_election_decision_manipulator *manipulator = c_network_election_decision_manipulator::create(&m_local_state_data.election.current_decision);
				NETWORK_EVENT(_network_event_level_message, (
					"session:protocol: [%s] host-reestablish accepted, terminating our election process (peer [%s], agreeing %d), accepting alternate reestablishment of [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(m_local_state_data.election.current_decision_peer_index),
					manipulator->get_agreeing_peer_count(),
					get_peer_description(peer_index)));
				accept_host = true;
			}
		}
		else if (established())
		{
			if (peer_index == m_session_host_peer_index)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:protocol: [%s] host-reestablish received from current host [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index)));
			}
			else if (peer_index == m_session_host_transition_peer_index)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:protocol: [%s] host-reestablish accepted from transition host [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index)));
				accept_host = true;
			}
			else if (!is_host())
			{
				s_local_session_peer *host_local_peer = get_local_peer(m_session_host_peer_index);
				if (!m_observer->observer_channel_currently_alive(observer_owner(), host_local_peer->observer_channel_index))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:protocol: [%s] host-reestablish accepted from new host [%s] as host [%s] is not alive",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						get_peer_description(m_session_host_peer_index)));
					accept_host = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:protocol: [%s] host-reestablish discarded from peer [%s], current host [%s] is connected and alive",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						get_peer_description(m_session_host_peer_index)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:protocol: [%s] host-reestablish discarded, local host not expecting it (peer [%s]!=transition [%s])",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index),
					get_peer_description(m_session_host_transition_peer_index)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:protocol: [%s] host-reestablish discarded, not established (%s)",
				transport_secure_identifier_to_string(&m_session_id),
				get_state_string()));
		}

		if (accept_host)
		{
			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_message, (
					"lifecycle: [%s] HOST-RELINQUISH %s",
					transport_secure_identifier_to_string(&m_session_id),
					get_type_string(m_session_type)));

				s_network_message_host_decline decline_message;
				csmemset(&decline_message, 0, sizeof(decline_message));
				decline_message.session_id = m_session_id;
				decline_message.session_exists = true;
				decline_message.peer_exists = true;
				decline_message.host_exists = true;
				decline_message.host_secure_address = m_session_membership.peers[peer_index].secure_address;
				send_message_to_all_peers(_session_message_reliable, _network_message_host_decline, sizeof(decline_message), &decline_message);
				was_host = true;

				if (m_local_state == _network_session_state_host_handoff && m_local_state_data.host_handoff.host_leaving)
				{
					desire_leave_session = true;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"lifecycle: [%s] HOST-REESTABLISH %s",
					transport_secure_identifier_to_string(&m_session_id),
					get_type_string(m_session_type)));
			}

			m_session_host_peer_index = peer_index;
			m_session_host_transition_peer_index = NONE;
			if (was_host)
			{
				reset_local_host_state(false);
			}
			if (m_local_state != _network_session_state_peer_leaving)
			{
				change_local_state_peer_established();
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] host-reestablish received from channel not in our session",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	if (host_exists_at_incoming_address(incoming_address))
	{
		match_assert(THIS_FILE, 6319, (established() || peer_joining()) && !is_host());

		s_network_message_peer_reestablish reply_message;
		csmemset(&reply_message, 0, sizeof(reply_message));
		reply_message.session_id = m_session_id;
		send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_peer_reestablish, sizeof(reply_message), &reply_message);

		if (desire_leave_session)
		{
			initiate_leave_protocol(false);
		}
		handled_message = true;
	}

	return handled_message;
}

bool c_network_session::handle_election(
	transport_address const *incoming_address,
	s_network_message_election const *message,
	long *refuse_reason,
	bool *alternate_host_valid,
	s_transport_secure_address *alternate_host_address)
{
	long incoming_peer_index = get_peer_from_incoming_address(incoming_address);
	bool handled_message = false;
	bool desire_election = false;
	bool ignore_message = false;
	bool send_host_reestablish = false;

	match_assert(THIS_FILE, 6512, incoming_address);
	match_assert(THIS_FILE, 6513, message);
	match_assert(THIS_FILE, 6514, refuse_reason);
	match_assert(THIS_FILE, 6515, alternate_host_valid);
	match_assert(THIS_FILE, 6516, alternate_host_address);
	match_assert(THIS_FILE, 6518, *refuse_reason==_network_election_refuse_reason_none);

	if (disconnected() || dead())
	{
		*refuse_reason = _network_election_refuse_reason_no_session;
	}
	else if (m_local_state == _network_session_state_election)
	{
		desire_election = true;
	}
	else if (!established())
	{
		*refuse_reason = _network_election_refuse_reason_not_established;
	}
	else if (leaving_session() && !is_host())
	{
		*refuse_reason = _network_election_refuse_reason_leaving;
	}
	else if (m_local_state == _network_session_state_host_reestablish)
	{
		ignore_message = true;
		if (incoming_peer_index != NONE)
		{
			send_host_reestablish = true;
		}
	}
	else
	{
		s_network_session_peer *host_peer = get_peer(m_session_host_peer_index);
		s_local_session_peer *host_local_peer = get_local_peer(m_session_host_peer_index);
		bool replacing_current_host = transport_secure_address_compare(&host_peer->secure_address, &message->decision.previous_host_address);

		if (is_host())
		{
			if (incoming_peer_index != NONE)
			{
				ignore_message = true;
				send_host_reestablish = true;
			}
			else
			{
				*refuse_reason = _network_election_refuse_reason_local_host;
				*alternate_host_valid = true;
				*alternate_host_address = host_peer->secure_address;
			}
		}
		else if (m_observer->observer_channel_currently_alive(observer_owner(), host_local_peer->observer_channel_index))
		{
			if (replacing_current_host)
			{
				*refuse_reason = _network_election_refuse_reason_still_connected;
				*alternate_host_valid = true;
				*alternate_host_address = host_peer->secure_address;
			}
			else
			{
				*refuse_reason = _network_election_refuse_reason_alternate_host;
				*alternate_host_valid = true;
				*alternate_host_address = host_peer->secure_address;
			}
		}
		else if (m_session_membership.update_number == NONE)
		{
			*refuse_reason = _network_election_refuse_reason_waiting_for_update;
		}
		else if (!m_observer->observer_channel_connected(observer_owner(), host_local_peer->observer_channel_index))
		{
			desire_election = true;
		}
		else if (replacing_current_host)
		{
			desire_election = true;
		}
		else
		{
			ignore_message = true;
		}
	}

	match_assert(THIS_FILE, 6623, desire_election || ignore_message || *refuse_reason!=_network_election_refuse_reason_none);

	if (desire_election && m_local_state != _network_session_state_election)
	{
		change_local_state_election();
	}

	if (desire_election)
	{
		s_local_state_data_election *state_data = &m_local_state_data.election;
		match_assert(THIS_FILE, 6636, m_local_state==_network_session_state_election);

		if (incoming_peer_index != NONE && incoming_peer_index != m_local_peer_index)
		{
			s_network_session_peer const *incoming_peer_data = &m_session_membership.peers[incoming_peer_index];
			s_network_session_peer const *local_peer = &m_session_membership.peers[m_local_peer_index];
			c_network_election_decision_manipulator *incoming_manipulator = NULL;
			c_network_election_decision_manipulator *our_manipulator = NULL;
			bool adopt_decision = false;
			bool same_as_current_decision = false;
			bool corrupt = false;

			s_network_election_decision proposed_decision;
			csmemcpy(&proposed_decision, &message->decision, sizeof(proposed_decision));
			election_update_decision_connectivity(&proposed_decision, &local_peer->secure_address, &incoming_peer_data->secure_address);
			election_update_decision_connectivity(&state_data->current_decision, &local_peer->secure_address, &incoming_peer_data->secure_address);
			incoming_manipulator = c_network_election_decision_manipulator::create(&proposed_decision);
			our_manipulator = c_network_election_decision_manipulator::create(&state_data->current_decision);

			long incoming_decision_host_peer_index = get_peer_from_secure_address(&proposed_decision.host_address);

			if (proposed_decision.host_update_number > state_data->current_decision.host_update_number)
			{
				if (incoming_decision_host_peer_index != NONE)
				{
					adopt_decision = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:election: [%s] election message from peer [#%d] specifies host not found in our peer list",
						transport_secure_identifier_to_string(&m_session_id),
						incoming_peer_index));
				}
			}
			else if (proposed_decision.host_update_number == state_data->current_decision.host_update_number)
			{
				if (incoming_decision_host_peer_index != NONE &&
					incoming_decision_host_peer_index == proposed_decision.host_peer)
				{
					if (incoming_decision_host_peer_index == state_data->current_decision.host_peer)
					{
						same_as_current_decision = true;
					}
					else
					{
						bool incoming_host_banned = incoming_manipulator->get_host_banned();
						bool current_host_banned = our_manipulator->get_host_banned();
						if (m_session_parameters.matchmaking_composition_exists && !incoming_host_banned && current_host_banned)
						{
							adopt_decision = true;
						}
						else if (incoming_manipulator->get_connected_peer_count() > our_manipulator->get_connected_peer_count())
						{
							adopt_decision = true;
						}
						else if (incoming_manipulator->get_connected_peer_count() == our_manipulator->get_connected_peer_count())
						{
							long incoming_bandwidth = incoming_manipulator->get_host_upstream_bandwidth();
							long current_bandwidth = our_manipulator->get_host_upstream_bandwidth();
							if (incoming_bandwidth > current_bandwidth ||
								(incoming_bandwidth == current_bandwidth && proposed_decision.host_peer < state_data->current_decision.host_peer))
							{
								adopt_decision = true;
							}
						}
					}
				}
				else
				{
					if (incoming_decision_host_peer_index == NONE)
					{
						NETWORK_EVENT(_network_event_level_warning, (
							"session:election: [%s] message appears corrupt, unable to find incoming descision host peer index from host secure addres (%s)",
							transport_secure_identifier_to_string(&m_session_id),
							transport_secure_address_get_string(&proposed_decision.host_address)));
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, (
							"session:election: [%s] message appears corrupt, decision host peer indices basd on same session membership differ (%d!=%d)",
							transport_secure_identifier_to_string(&m_session_id),
							incoming_decision_host_peer_index,
							proposed_decision.host_peer));
					}
					corrupt = true;
				}
			}

			if (corrupt)
			{
				SET_BIT(state_data->participating_peer_mask, incoming_peer_index, false);
				SET_BIT(state_data->refusing_peer_mask, incoming_peer_index, true);
				NETWORK_EVENT(_network_event_level_warning, (
					"session:election: [%s] failed to handle corrupt election message from peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					incoming_peer_index));
				*refuse_reason = _network_election_refuse_reason_decision_corrupt;
			}
			else
			{
				SET_BIT(state_data->participating_peer_mask, incoming_peer_index, true);
				SET_BIT(state_data->refusing_peer_mask, incoming_peer_index, false);
				state_data->peer_decision_receive_timestamps[incoming_peer_index] = network_time_get();

				if (same_as_current_decision)
				{
					if (election_update_decision_agreement(&state_data->current_decision, &incoming_peer_data->secure_address, true))
					{
						c_network_election_decision_manipulator *decision_manipulator = c_network_election_decision_manipulator::create(&state_data->current_decision);
						state_data->last_election_change_timestamp = network_time_get();
						NETWORK_EVENT(_network_event_level_message, (
							"session:election: [%s] received new agreement from peer [#%d] to elect peer [#%d] (now %d of %d agree)",
							transport_secure_identifier_to_string(&m_session_id),
							incoming_peer_index,
							state_data->current_decision_peer_index,
							decision_manipulator->get_agreeing_peer_count(),
							m_session_membership.peer_count));
					}
				}
				else if (adopt_decision)
				{
					match_assert(THIS_FILE, 6792, incoming_decision_host_peer_index>=0 && incoming_decision_host_peer_index<m_session_membership.peer_count);
					state_data->current_decision = proposed_decision;
					state_data->current_decision_peer_index = incoming_decision_host_peer_index;
					state_data->last_election_change_timestamp = network_time_get();
					election_update_decision_agreement(&state_data->current_decision, &local_peer->secure_address, true);
					NETWORK_EVENT(_network_event_level_message, (
						"session:election: [%s] adopting decision from peer [#%d] to elect peer [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						incoming_peer_index,
						incoming_decision_host_peer_index));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_status, (
						"session:election: [%s] not adopting decision from peer [#%d] to elect peer [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						incoming_peer_index,
						incoming_decision_host_peer_index));
				}

				handled_message = true;
			}

			if (!same_as_current_decision && !adopt_decision &&
				election_update_decision_agreement(&state_data->current_decision, &incoming_peer_data->secure_address, false))
			{
				state_data->last_election_change_timestamp = network_time_get();
				NETWORK_EVENT(_network_event_level_message, (
					"session:election: [%s] election message removing agreement from peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					incoming_peer_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:election: [%s] unknown peer, refusing election",
				transport_secure_identifier_to_string(&m_session_id)));
			*refuse_reason = _network_election_refuse_reason_unknown_stranger;
		}
	}

	if (send_host_reestablish)
	{
		match_assert(THIS_FILE, 6796, incoming_peer_index!=NONE);

		NETWORK_EVENT(_network_event_level_message, (
			"session:election: [%s] host (%s) responding with host-reestablish to peer [#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string(),
			incoming_peer_index));

		s_network_message_host_reestablish reestablish_message;
		csmemset(&reestablish_message, 0, sizeof(reestablish_message));
		reestablish_message.session_id = m_session_id;
		send_message_to_peer(_session_message_fastest, incoming_peer_index, _network_message_host_reestablish, sizeof(reestablish_message), &reestablish_message);

		m_local_peer_state[incoming_peer_index].membership_update_number = NONE;
		m_local_peer_state[incoming_peer_index].parameters_update_number = NONE;
		m_local_peer_state[incoming_peer_index].peer_needs_reestablishment = true;

		if (m_local_state == _network_session_state_host_handoff)
		{
			handoff_remove_peer_from_consideration(incoming_peer_index);
		}
	}
	else
	{
		match_assert(THIS_FILE, 6867, !is_host()||(incoming_peer_index==NONE));
	}

	if (handled_message)
	{
		/* nothing left to do */
	}
	else if (ignore_message)
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:election: [%s] silently ignoring election message",
			transport_secure_identifier_to_string(&m_session_id)));
		handled_message = true;
	}
	else
	{
		match_assert(THIS_FILE, 6884, *refuse_reason!=_network_election_refuse_reason_none);
		NETWORK_EVENT(_network_event_level_message, (
			"session:election: [%s] refusing election message (state '%s' refuse-reason '%s')",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string(),
			network_message_election_refuse_get_reason_string(*refuse_reason)));
	}

	return handled_message;
}

void c_network_session::describe_status(char *buffer, long buffer_length) const
{
	switch (current_local_state())
	{
	case _network_session_state_none:
		csstrnzcpy(buffer, "Network session disconnected", buffer_length);
		break;

	case _network_session_state_peer_joining:
		if (m_local_state_data.peer_joining.join_secure_connection_timestamp == 0)
		{
			long remaining_timeout = g_network_configuration.session.join_secure_connection_timeout_msec - network_time_since(m_local_state_data.peer_joining.join_initiated_timestamp);
			csnzprintf(
				buffer,
				buffer_length,
				"Joining session, waiting for secure connection...|n(attempt %d, abort in %3.1fsec)",
				m_local_state_data.peer_joining.join_attempt_count,
				remaining_timeout / 1000.0f);
		}
		else
		{
			long remaining_timeout = g_network_configuration.session.join_initial_update_timeout_msec - network_time_since(m_local_state_data.peer_joining.join_secure_connection_timestamp);
			csnzprintf(
				buffer,
				buffer_length,
				"Joining session, waiting for initial updates...|n(attempt %d, abort in %3.1fsec)",
				m_local_state_data.peer_joining.join_attempt_count,
				remaining_timeout / 1000.0f);
		}
		break;

	case _network_session_state_peer_join_abort:
		{
			long remaining_timeout = g_network_configuration.session.join_abort_timeout_msec - network_time_since(m_local_state_data.peer_join_abort.join_abort_initiated_timestamp);
			csnzprintf(
				buffer,
				buffer_length,
				"Aborting session join...|n(timeout %3.1fsec)",
				remaining_timeout / 1000.0f);
		}
		break;

	case _network_session_state_peer_leaving:
		{
			long remaining_timeout = g_network_configuration.session.leave_timeout_msec - network_time_since(m_local_state_data.peer_leaving.leave_initiated_timestamp);
			csnzprintf(
				buffer,
				buffer_length,
				"Leaving session...|n(timeout %3.1fsec)",
				remaining_timeout / 1000.0f);
		}
		break;

	case _network_session_state_host_handoff:
		if (m_local_state_data.host_handoff.handoff_transition_sent)
		{
			long remaining_timeout = g_network_configuration.session.host_handoff_selection_timeout_msec - network_time_since(m_local_state_data.host_handoff.handoff_transition_timestamp);
			csnzprintf(
				buffer,
				buffer_length,
				"Session host-handoff waiting for new host...|n(timeout %3.1fsec)",
				remaining_timeout / 1000.0f);
		}
		else if (m_local_state_data.host_handoff.handoff_initiated)
		{
			long remaining_timeout = g_network_configuration.session.host_handoff_initiate_timeout_msec - network_time_since(m_local_state_data.host_handoff.handoff_initiated_timestamp);
			long reply_peer_count = 0;
			long peer_index;
			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(m_local_state_data.host_handoff.handoff_initiate_acknowledged_peer_mask, peer_index))
				{
					reply_peer_count++;
				}
			}
			csnzprintf(
				buffer,
				buffer_length,
				"Session host-handoff waiting for peers...|n(reply %d of %d, timeout %3.1fsec)",
				reply_peer_count,
				m_session_membership.peer_count,
				remaining_timeout / 1000.0f);
		}
		else
		{
			csstrnzcpy(buffer, "Session host-handoff pending", buffer_length);
		}
		break;

	case _network_session_state_host_reestablish:
		{
			long remaining_timeout = g_network_configuration.session.host_transition_timeout_msec - network_time_since(m_local_state_data.host_reestablish.reestablish_timestamp);
			long sent_peer_count = 0;
			long acknowledged_peer_count = 0;
			long peer_index;
			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(m_local_state_data.host_reestablish.reestablish_sent_peer_mask, peer_index))
				{
					sent_peer_count++;
				}
				if (TEST_BIT(m_local_state_data.host_reestablish.reestablish_acknowledged_peer_mask, peer_index))
				{
					acknowledged_peer_count++;
				}
			}
			csnzprintf(
				buffer,
				buffer_length,
				"Session host-restablish waiting for peers...|n(sent %d, acked %d of %d, timeout %3.1fsec)",
				sent_peer_count,
				acknowledged_peer_count,
				m_session_membership.peer_count,
				remaining_timeout / 1000.0f);
		}
		break;

	case _network_session_state_election:
		{
			long remaining_timeout = g_network_configuration.session.election_peer_timeout_msec - network_time_since(m_local_state_data.election.initiate_timestamp);
			long peer_participation_count = 0;
			long election_refusal_count = 0;
			char peer_name[0x100];
			s_network_session_peer const *selected_host_peer;

			if (m_local_state_data.election.current_decision_peer_index != NONE)
			{
				selected_host_peer = get_peer(m_local_state_data.election.current_decision_peer_index);
				wchar_string_to_ascii_string(selected_host_peer->properties.peer_name, peer_name, sizeof(peer_name));
			}
			else
			{
				csstrnzcpy(peer_name, "<none>", sizeof(peer_name));
			}

			long peer_index;
			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(m_local_state_data.election.participating_peer_mask, peer_index))
				{
					peer_participation_count++;
				}
				if (TEST_BIT(m_local_state_data.election.refusing_peer_mask, peer_index))
				{
					election_refusal_count++;
				}
			}

			c_network_election_decision_manipulator const *decision_manipulator = c_network_election_decision_manipulator::create(&m_local_state_data.election.current_decision);
			csnzprintf(
				buffer,
				buffer_length,
				"Session electing new host...|n('%s' agree/conn %d/%d, elect/refuse %d/%d of %d, timeout %4.1fsec)",
				peer_name,
				decision_manipulator->get_agreeing_peer_count(),
				decision_manipulator->get_connected_peer_count(),
				peer_participation_count,
				election_refusal_count,
				m_session_membership.peer_count,
				remaining_timeout / 1000.0f);
		}
		break;

	default:
		csnzprintf(
			buffer,
			buffer_length,
			"Network session %s: %s",
			established() ? "established" : "not established",
			get_state_string());
		break;
	}
}

#ifdef OPENH2_NATIVE
/* port: the two peer maps require a unique address for each slot in both rosters. */
static bool membership_peers_valid(s_network_session_membership const *membership, long local_peer_index)
{
	if (!network_session_membership_players_valid(membership, local_peer_index))
		return false;

	for (long i = 0; i < membership->peer_count; i++)
	{
		for (long j = 0; j < i; j++)
		{
			if (transport_secure_address_compare(&membership->peers[i].secure_address, &membership->peers[j].secure_address))
				return false;
		}
	}
	return true;
}

/* port: check player ownership in message order without altering the current membership. */
static bool membership_player_updates_valid(
	s_network_session_membership const *membership,
	s_network_message_membership_update const *message,
	long const *old_to_new_peer_indices,
	long peer_count)
{
	struct s_player_slot
	{
		long peer_index;
		long user_index;
		s_player_identifier const *identifier;
	};

	s_player_slot slots[k_network_maximum_players_per_session] = {};
	if (message->incremental_update_number != NONE)
	{
		for (long i = 0; i < k_network_maximum_players_per_session; i++)
		{
			if (TEST_BIT(membership->player_valid_flags, i))
			{
				s_network_session_player const *player = &membership->players[i];
				long peer_index = old_to_new_peer_indices[player->peer_index];
				if (peer_index != NONE)
				{
					slots[i].peer_index = peer_index;
					slots[i].user_index = player->peer_user_index;
					slots[i].identifier = &player->player_identifier;
				}
			}
		}
	}

	for (long i = 0; i < message->player_update_count; i++)
	{
		s_network_message_membership_update_player const *update = &message->player_updates[i];
		if (update->player_index < 0 || update->player_index >= k_network_maximum_players_per_session)
			return false;

		s_player_slot *slot = &slots[update->player_index];
		if (update->player_update_type == _network_player_update_type_set)
		{
			if (slot->identifier || update->peer_index < 0 || update->peer_index >= peer_count ||
				update->peer_user_index < 0 || update->peer_user_index >= k_number_of_users)
				return false;

			for (long j = 0; j < k_network_maximum_players_per_session; j++)
			{
				if (slots[j].identifier &&
					((slots[j].peer_index == update->peer_index && slots[j].user_index == update->peer_user_index) ||
					csmemcmp(slots[j].identifier, &update->player_identifier, sizeof(update->player_identifier)) == 0))
					return false;
			}

			slot->peer_index = update->peer_index;
			slot->user_index = update->peer_user_index;
			slot->identifier = &update->player_identifier;
		}
		else if (!slot->identifier)
			return false;
		else if (update->player_update_type == _network_player_update_type_clear)
			slot->identifier = NULL;
		else if (update->player_update_type != _network_player_update_type_update)
			return false;
	}
	return true;
}

/* port: validate the complete mapping before the session changes peers or observer channels. */
static bool membership_update_valid(
	s_network_session_membership const *membership,
	long local_peer_index,
	long host_peer_index,
	s_network_message_membership_update const *message)
{
	if (!message || !membership_peers_valid(membership, local_peer_index) ||
		host_peer_index < 0 || host_peer_index >= membership->peer_count || host_peer_index == local_peer_index ||
		message->update_number < 0 ||
		message->peer_update_count < 0 || message->peer_update_count >= 2 * k_network_maximum_machines_per_session ||
		message->player_update_count < 0 || message->player_update_count >= 2 * k_network_maximum_players_per_session)
		return false;

	bool incremental = message->incremental_update_number != NONE;
	if ((incremental && (message->incremental_update_number != membership->update_number ||
		message->update_number <= message->incremental_update_number)) ||
		(!incremental && !message->leader_updated))
		return false;

	s_transport_secure_address const *addresses[k_network_maximum_machines_per_session] = {};
	long old_to_new_peer_indices[k_network_maximum_machines_per_session];
	dword changed_peers = 0;
	csmemset(old_to_new_peer_indices, NONE, sizeof(old_to_new_peer_indices));

	for (long i = 0; i < message->peer_update_count; i++)
	{
		s_network_message_membership_update_peer const *update = &message->peer_updates[i];
		long old_index = update->old_peer_index;
		long new_index = update->new_peer_index;
		if (old_index != NONE)
		{
			if (!incremental || old_index < 0 || old_index >= membership->peer_count ||
				TEST_BIT(changed_peers, old_index) ||
				!transport_secure_address_compare(&membership->peers[old_index].secure_address, &update->peer_address))
				return false;
			changed_peers |= FLAG(old_index);
			old_to_new_peer_indices[old_index] = new_index;
		}

		if (new_index == NONE)
		{
			if (old_index == NONE || update->peer_properties_updated)
				return false;
		}
		else
		{
			if (new_index < 0 || new_index >= k_network_maximum_machines_per_session || addresses[new_index] ||
				((old_index == NONE || old_index == new_index) && !update->peer_properties_updated))
				return false;
			addresses[new_index] = &update->peer_address;
		}
	}

	if (incremental)
	{
		for (long i = 0; i < membership->peer_count; i++)
		{
			if (!TEST_BIT(changed_peers, i))
			{
				if (addresses[i])
					return false;
				addresses[i] = &membership->peers[i].secure_address;
				old_to_new_peer_indices[i] = i;
			}
		}
	}

	long peer_count = 0;
	for (long i = 0; i < k_network_maximum_machines_per_session; i++)
	{
		if (addresses[i])
		{
			if (i != peer_count)
				return false;
			for (long j = 0; j < i; j++)
			{
				if (transport_secure_address_compare(addresses[i], addresses[j]))
					return false;
			}
			if (!incremental)
			{
				for (long j = 0; j < membership->peer_count; j++)
				{
					if (transport_secure_address_compare(addresses[i], &membership->peers[j].secure_address))
						old_to_new_peer_indices[j] = i;
				}
			}
			peer_count++;
		}
	}

	long leader_peer_index = message->leader_updated ? message->leader_peer_index : membership->leader_peer_index;
	return old_to_new_peer_indices[local_peer_index] != NONE && old_to_new_peer_indices[host_peer_index] != NONE &&
		leader_peer_index >= 0 && leader_peer_index < peer_count &&
		membership_player_updates_valid(membership, message, old_to_new_peer_indices, peer_count);
}
#endif

void c_network_session::check_to_send_membership_update()
{
	s_network_message_membership_update incremental_update_message;
	s_network_message_membership_update complete_update_message;
	dword incremental_update_flags = 0;
	dword complete_update_flags = 0;
	long peer_index;

#ifdef OPENH2_NATIVE
	/* port: require a consistent host roster before building either update. */
	if (!established() || !is_host() || m_session_membership_invalid ||
		m_session_membership.update_number < 0 || m_local_peer_index != m_session_host_peer_index ||
		!membership_peers_valid(&m_session_membership, m_local_peer_index) ||
		m_session_membership.leader_peer_index < 0 || m_session_membership.leader_peer_index >= m_session_membership.peer_count)
		return;
#endif
	match_assert(THIS_FILE, 11284, established() && is_host());

	if (m_session_membership.update_number != m_session_transmitted_membership.update_number)
	{
		membership_updated();
	}

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		bool send_update = true;
		send_update = send_update && local_peer->is_remote_peer;

		match_assert(THIS_FILE, 11302, !local_peer->peer_needs_reestablishment || (local_peer->membership_update_number==NONE&&local_peer->parameters_update_number==NONE));

		send_update = send_update && !local_peer->peer_needs_reestablishment;
		send_update = send_update && m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index);
		send_update = send_update && local_peer->membership_update_number != m_session_membership.update_number;

		if (send_update && m_observer->observer_channel_backlogged(observer_owner(), local_peer->observer_channel_index, _network_message_membership_update))
		{
			send_update = false;
			m_observer->observer_channel_set_waiting_on_backlog(observer_owner(), local_peer->observer_channel_index, _network_message_membership_update);
		}

		if (send_update && m_local_state == _network_session_state_host_reestablish)
		{
			send_update = false;
		}

		if (send_update)
		{
			if (local_peer->membership_update_number == NONE ||
				local_peer->membership_update_number != m_session_transmitted_membership.update_number)
			{
				SET_BIT(complete_update_flags, peer_index, true);
			}
			else
			{
				match_assert(THIS_FILE, 11099, local_peer->membership_update_number==m_session_transmitted_membership.update_number);
				SET_BIT(incremental_update_flags, peer_index, true);
			}
		}
	}

	if (complete_update_flags != 0)
	{
		build_membership_update(&m_session_membership, NULL, &complete_update_message);
	}
	if (incremental_update_flags != 0)
	{
#ifdef OPENH2_NATIVE
		/* port: validate the prior roster in its own peer order. */
		if (!membership_peers_valid(&m_session_transmitted_membership, m_session_transmitted_membership.leader_peer_index) ||
			m_session_transmitted_membership.update_number >= m_session_membership.update_number)
			return;
#endif
		build_membership_update(&m_session_membership, &m_session_transmitted_membership, &incremental_update_message);
#ifdef OPENH2_NATIVE
		/* port: use a complete update when a change list exceeds the five-bit wire count. */
		if (incremental_update_message.peer_update_count >= 2 * k_network_maximum_machines_per_session ||
			incremental_update_message.player_update_count >= 2 * k_network_maximum_players_per_session)
			build_membership_update(&m_session_membership, NULL, &incremental_update_message);
#endif
	}

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		s_network_message_membership_update *update_message = NULL;

		if (TEST_BIT(incremental_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 11357, local_peer->membership_update_number==m_session_transmitted_membership.update_number);
			update_message = &incremental_update_message;
			NETWORK_EVENT(_network_event_level_verbose, (
				"session:membership: [%s] sending incremental update [#%d]->[#%d] to peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				local_peer->membership_update_number,
				m_session_membership.update_number,
				peer_index));
		}
		else if (TEST_BIT(complete_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 11367, local_peer->membership_update_number==NONE || local_peer->membership_update_number!=m_session_transmitted_membership.update_number);
			update_message = &complete_update_message;
			NETWORK_EVENT(_network_event_level_verbose, (
				"session:membership: [%s] sending complete update #-1->[#%d] to peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				m_session_membership.update_number,
				peer_index));
		}

		if (update_message != NULL)
		{
			match_assert(THIS_FILE, 11376, local_peer->is_remote_peer);
			match_assert(THIS_FILE, 11377, local_peer->observer_channel_index!=NONE);
			match_assert(THIS_FILE, 11378, m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index));

			local_peer->membership_update_number = m_session_membership.update_number;
			send_message_to_peer(_session_message_reliable, peer_index, _network_message_membership_update, sizeof(*update_message), update_message);
		}
	}

	csmemcpy(&m_session_transmitted_membership, &m_session_membership, sizeof(m_session_transmitted_membership));
	verify_local_state();
}

void c_network_session::check_to_send_parameters_update()
{
	s_network_message_parameters_update incremental_update_message;
	s_network_message_parameters_update complete_update_message;
	dword incremental_update_flags = 0;
	dword complete_update_flags = 0;
	long peer_index;

	match_assert(THIS_FILE, 11408, established() && is_host());

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		bool send_update = true;
		send_update = send_update && local_peer->is_remote_peer;

		match_assert(THIS_FILE, 11420, !local_peer->peer_needs_reestablishment || (local_peer->membership_update_number==NONE&&local_peer->parameters_update_number==NONE));

		send_update = send_update && !local_peer->peer_needs_reestablishment;
		send_update = send_update && m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index);
		send_update = send_update && local_peer->parameters_update_number != m_session_parameters.update_number;

		if (send_update && m_observer->observer_channel_backlogged(observer_owner(), local_peer->observer_channel_index, _network_message_parameters_update))
		{
			send_update = false;
			m_observer->observer_channel_set_waiting_on_backlog(observer_owner(), local_peer->observer_channel_index, _network_message_parameters_update);
		}

		if (send_update && m_local_state == _network_session_state_host_reestablish)
		{
			send_update = false;
		}

		if (send_update)
		{
			if (local_peer->parameters_update_number == NONE ||
				local_peer->parameters_update_number != m_session_transmitted_parameters.update_number)
			{
				SET_BIT(complete_update_flags, peer_index, true);
			}
			else
			{
				match_assert(THIS_FILE, 11217, local_peer->parameters_update_number==m_session_transmitted_parameters.update_number);
				SET_BIT(incremental_update_flags, peer_index, true);
			}
		}
	}

	if (complete_update_flags != 0)
	{
		build_parameters_update(&m_session_parameters, NULL, &complete_update_message);
	}
	if (incremental_update_flags != 0)
	{
		build_parameters_update(&m_session_parameters, &m_session_transmitted_parameters, &incremental_update_message);
	}

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		s_network_message_parameters_update *update_message = NULL;

		if (TEST_BIT(incremental_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 11475, local_peer->parameters_update_number==m_session_transmitted_parameters.update_number);
			update_message = &incremental_update_message;
		}
		else if (TEST_BIT(complete_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 11481, local_peer->parameters_update_number==NONE || local_peer->parameters_update_number!=m_session_transmitted_parameters.update_number);
			update_message = &complete_update_message;
		}

		if (update_message != NULL)
		{
			match_assert(THIS_FILE, 11487, local_peer->is_remote_peer);
			match_assert(THIS_FILE, 11488, local_peer->observer_channel_index!=NONE);
			match_assert(THIS_FILE, 11489, m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index));

			local_peer->parameters_update_number = m_session_parameters.update_number;
			send_message_to_peer(_session_message_reliable, peer_index, _network_message_parameters_update, sizeof(*update_message), update_message);
		}
	}

	csmemcpy(&m_session_transmitted_parameters, &m_session_parameters, sizeof(m_session_transmitted_parameters));
	verify_local_state();
}

void c_network_session::build_parameters_update(
	s_network_session_parameters const *parameters,
	s_network_session_parameters const *baseline_parameters,
	s_network_message_parameters_update *message) const
{
	match_assert(THIS_FILE, 9148, parameters);
	match_assert(THIS_FILE, 9149, message);

	csmemset(message, 0, sizeof(*message));
	message->session_id = m_session_id;
	message->update_number = parameters->update_number;
	message->incremental_update_number = baseline_parameters == NULL ? NONE : baseline_parameters->update_number;

	match_assert(THIS_FILE, 9155, message->incremental_update_number==NONE || message->incremental_update_number<message->update_number);

	if (!baseline_parameters ||
		parameters->session_mode_sequence_number != baseline_parameters->session_mode_sequence_number ||
		parameters->session_mode != baseline_parameters->session_mode)
	{
		message->session_mode_valid = true;
		message->session_mode = parameters->session_mode;
		message->session_mode_sequence_number = parameters->session_mode_sequence_number;
		message->session_mode_request_acknowledgement = m_local_pending_mode_transition;
	}

	if (!baseline_parameters || parameters->language != baseline_parameters->language)
	{
		message->language_valid = true;
		message->language = parameters->language;
	}

	if (!baseline_parameters || parameters->privacy_mode != baseline_parameters->privacy_mode)
	{
		message->privacy_mode_valid = true;
		message->privacy_mode = parameters->privacy_mode;
	}

	if (!baseline_parameters ||
		parameters->maximum_peer_count != baseline_parameters->maximum_peer_count ||
		parameters->maximum_player_count != baseline_parameters->maximum_player_count)
	{
		message->maximum_counts_valid = true;
		message->maximum_peer_count = parameters->maximum_peer_count;
		message->maximum_player_count = parameters->maximum_player_count;
	}

	if (!baseline_parameters ||
		parameters->gateway_session_exists != baseline_parameters->gateway_session_exists ||
		csmemcmp(&parameters->gateway_session_id, &baseline_parameters->gateway_session_id, sizeof(parameters->gateway_session_id)) != 0)
	{
		message->gateway_session_valid = true;
		message->gateway_session_exists = parameters->gateway_session_exists;
		if (message->gateway_session_exists)
		{
			message->gateway_session_id = parameters->gateway_session_id;
		}
	}

	if (!baseline_parameters || parameters->start_mode != baseline_parameters->start_mode)
	{
		message->start_mode_valid = true;
		message->start_mode = parameters->start_mode;
	}

	if (!baseline_parameters || parameters->end_game != baseline_parameters->end_game)
	{
		message->end_game_valid = true;
		message->end_game = parameters->end_game;
	}

	if (!baseline_parameters || parameters->hopper != baseline_parameters->hopper)
	{
		message->hopper_valid = true;
		message->hopper = parameters->hopper;
	}

	if (!baseline_parameters || parameters->matchmaking_abort_requested != baseline_parameters->matchmaking_abort_requested)
	{
		message->matchmaking_abort_valid = true;
		message->matchmaking_abort = parameters->matchmaking_abort_requested;
	}

	if (!baseline_parameters || parameters->matchmaking_result != baseline_parameters->matchmaking_result)
	{
		message->matchmaking_result_valid = true;
		message->matchmaking_result = parameters->matchmaking_result;
	}

	if (!baseline_parameters || csmemcmp(&parameters->matchmaking_state, &baseline_parameters->matchmaking_state, sizeof(parameters->matchmaking_state)) != 0)
	{
		message->matchmaking_state_valid = true;
		message->matchmaking_state = parameters->matchmaking_state.m_state;
		message->matchmaking_gathering_give_up_time_seconds = 0;
		message->matchmaking_gathering_start_time_seconds = 0;
		message->matchmaking_searching_current_iteration = 0;
		message->matchmaking_searching_games_found = 0;
		message->matchmaking_searching_maximum_iteration = 0;
		message->matchmaking_searching_players_in_games_found = 0;

		if (message->matchmaking_state == _network_matchmaking_state_searching)
		{
			message->matchmaking_searching_current_iteration = parameters->matchmaking_state.m_searching_current_iteration;
			message->matchmaking_searching_games_found = parameters->matchmaking_state.m_searching_games_found;
			message->matchmaking_searching_maximum_iteration = parameters->matchmaking_state.m_searching_maximum_iteration;
			message->matchmaking_searching_players_in_games_found = parameters->matchmaking_state.m_searching_players_in_games_found;
		}
		else if (message->matchmaking_state == _network_matchmaking_state_gathering_waiting_for_players)
		{
			message->matchmaking_gathering_give_up_time_seconds = parameters->matchmaking_state.m_gathering_give_up_time_seconds;
		}
		else if (message->matchmaking_state == _network_matchmaking_state_gathering_waiting_to_start)
		{
			message->matchmaking_gathering_start_time_seconds = parameters->matchmaking_state.m_gathering_start_time_seconds;
		}
	}

	if (!baseline_parameters ||
		parameters->matchmaking_composition_exists != baseline_parameters->matchmaking_composition_exists ||
		csmemcmp(&parameters->matchmaking_composition, &baseline_parameters->matchmaking_composition, sizeof(parameters->matchmaking_composition)) != 0)
	{
		message->matchmaking_composition_valid = true;
		message->matchmaking_composition_exists = parameters->matchmaking_composition_exists;
		message->matchmaking_composition = parameters->matchmaking_composition;
	}

	if (!baseline_parameters ||
		parameters->round_id_exists != baseline_parameters->round_id_exists ||
		csmemcmp(&parameters->round_id, &baseline_parameters->round_id, sizeof(parameters->round_id)) != 0)
	{
		message->round_id_valid = true;
		message->round_id_exists = parameters->round_id_exists;
		message->round_id = parameters->round_id;
	}

	if (!baseline_parameters ||
		parameters->campaign_id != baseline_parameters->campaign_id ||
		parameters->map_id != baseline_parameters->map_id ||
		strncmp_debug(parameters->scenario_path, baseline_parameters->scenario_path, sizeof(message->scenario_path)) != 0)
	{
		message->map_valid = true;
		message->campaign_id = parameters->campaign_id;
		message->map_id = parameters->map_id;
		csstrnzcpy(message->scenario_path, parameters->scenario_path, sizeof(message->scenario_path));
	}

	if (!baseline_parameters ||
		parameters->game_instance != baseline_parameters->game_instance)
	{
		message->game_instance_valid = true;
		message->game_instance = parameters->game_instance;
	}

	if (!baseline_parameters || parameters->random_seed != baseline_parameters->random_seed)
	{
		message->random_seed_valid = true;
		message->random_seed = parameters->random_seed;
	}

	if (!baseline_parameters || parameters->simulation_protocol != baseline_parameters->simulation_protocol)
	{
		message->simulation_protocol_valid = true;
		message->simulation_protocol = parameters->simulation_protocol;
	}

	if (!baseline_parameters || csmemcmp(&parameters->game_variant, &baseline_parameters->game_variant, sizeof(parameters->game_variant)) != 0)
	{
		message->variant_valid = true;
		csmemcpy(&message->variant, &parameters->game_variant, sizeof(message->variant));
	}

	if (!baseline_parameters || ustrncmp(parameters->playlist_name, baseline_parameters->playlist_name, k_network_session_playlist_name_length) != 0)
	{
		message->playlist_name_valid = true;
		ustrnzcpy(message->playlist_name, parameters->playlist_name, k_network_session_playlist_name_length);
	}

	if (!baseline_parameters ||
		parameters->initial_participants_exist != baseline_parameters->initial_participants_exist ||
		csmemcmp(&parameters->initial_machines, &baseline_parameters->initial_machines, sizeof(parameters->initial_machines)) != 0 ||
		csmemcmp(parameters->initial_players, baseline_parameters->initial_players, sizeof(parameters->initial_players)) != 0)
	{
		message->initial_participants_valid = true;
		message->initial_participants_exist = parameters->initial_participants_exist;
		csmemcpy(&message->initial_machines, &parameters->initial_machines, sizeof(message->initial_machines));
		csmemcpy(message->initial_players, parameters->initial_players, sizeof(message->initial_players));
	}

	if (!baseline_parameters || csmemcmp(&parameters->ui_state, &baseline_parameters->ui_state, sizeof(parameters->ui_state)) != 0)
	{
		message->ui_state_valid = true;
		message->ui_state = parameters->ui_state;
	}

	if (!baseline_parameters || parameters->campaign_difficulty != baseline_parameters->campaign_difficulty)
	{
		message->campaign_difficulty_valid = true;
		message->campaign_difficulty = parameters->campaign_difficulty;
	}

	if (!baseline_parameters ||
		parameters->countdown_timer_active != baseline_parameters->countdown_timer_active ||
		parameters->countdown_timer_msec != baseline_parameters->countdown_timer_msec ||
		parameters->countdown_delayed_reason != baseline_parameters->countdown_delayed_reason ||
		parameters->countdown_delayed_timer != baseline_parameters->countdown_delayed_timer ||
		csmemcmp(&parameters->countdown_delayed_culprit, &baseline_parameters->countdown_delayed_culprit, sizeof(parameters->countdown_delayed_culprit)) != 0)
	{
		message->countdown_valid = true;
		message->countdown_running = parameters->countdown_timer_active;
		message->countdown_timer = parameters->countdown_timer_msec;
		message->countdown_delayed_reason = parameters->countdown_delayed_reason;
		message->countdown_delayed_timer = parameters->countdown_delayed_timer;
		message->countdown_delayed_culprit = parameters->countdown_delayed_culprit;
	}

	if (!baseline_parameters ||
		parameters->remote_session_join_data_exists != baseline_parameters->remote_session_join_data_exists ||
		csmemcmp(&parameters->remote_session_join_data, &baseline_parameters->remote_session_join_data, sizeof(parameters->remote_session_join_data)) != 0)
	{
		message->remote_join_data_valid = true;
		message->remote_join_data_exists = parameters->remote_session_join_data_exists;
		message->remote_join_data = parameters->remote_session_join_data;
	}

	if (!baseline_parameters || parameters->voice_repeater_peer_index != baseline_parameters->voice_repeater_peer_index)
	{
		message->voice_repeater_peer_index_valid = true;
		message->voice_repeater_peer_index = parameters->voice_repeater_peer_index;
	}
}

bool c_network_session::preflight_parameters_update(
	s_network_message_parameters_update const *message,
	s_network_session_parameters *parameters) const
{
	bool result = false;
	*parameters = m_session_parameters;

	if (message->incremental_update_number == NONE ||
		message->incremental_update_number == m_session_parameters.update_number)
	{
		s_network_session_parameters previous_parameters = m_session_parameters;
		result = true;
		parameters->update_number = message->update_number;

		match_assert(THIS_FILE, 5088, message->incremental_update_number==NONE || message->incremental_update_number==previous_parameters.update_number);

		if (message->session_mode_valid)
		{
			parameters->session_mode = message->session_mode;
			parameters->session_mode_sequence_number = message->session_mode_sequence_number;
			parameters->session_mode_timestamp = network_time_get();
		}

		if (message->language_valid)
		{
			parameters->language = message->language;
		}

		if (message->privacy_mode_valid)
		{
			parameters->privacy_mode = message->privacy_mode;
		}

		if (message->maximum_counts_valid)
		{
			parameters->maximum_peer_count = message->maximum_peer_count;
			parameters->maximum_player_count = message->maximum_player_count;
		}

		if (message->gateway_session_valid)
		{
			parameters->gateway_session_exists = message->gateway_session_exists;
			if (message->gateway_session_exists)
			{
				parameters->gateway_session_id = message->gateway_session_id;
			}
		}

		if (message->start_mode_valid)
		{
			parameters->start_mode = message->start_mode;
		}

		if (message->end_game_valid)
		{
			parameters->end_game = message->end_game;
		}

		if (message->hopper_valid)
		{
			parameters->hopper = message->hopper;
		}

		if (message->matchmaking_abort_valid)
		{
			parameters->matchmaking_abort_requested = message->matchmaking_abort;
		}

		if (message->matchmaking_result_valid)
		{
			parameters->matchmaking_result = message->matchmaking_result;
		}

		if (message->matchmaking_state_valid)
		{
			switch (message->matchmaking_state)
			{
			case _network_matchmaking_state_searching:
				parameters->matchmaking_state.set_searching(
					message->matchmaking_searching_current_iteration,
					message->matchmaking_searching_maximum_iteration,
					message->matchmaking_searching_games_found,
					message->matchmaking_searching_players_in_games_found);
				break;
			case _network_matchmaking_state_gathering_waiting_for_players:
				parameters->matchmaking_state.set_gathering_waiting_for_players(message->matchmaking_gathering_give_up_time_seconds);
				break;
			case _network_matchmaking_state_gathering_waiting_to_start:
				parameters->matchmaking_state.set_gathering_waiting_to_start(message->matchmaking_gathering_start_time_seconds);
				break;
			case _network_matchmaking_state_gathering_waiting_for_map_load:
				parameters->matchmaking_state.set_gathering_waiting_for_map_load();
				break;
			default:
				parameters->matchmaking_state.clear();
				break;
			}
		}

		if (message->matchmaking_composition_valid)
		{
			if (!message->matchmaking_composition_exists)
			{
				parameters->matchmaking_composition_exists = false;
				csmemset(&parameters->matchmaking_composition, 0, sizeof(parameters->matchmaking_composition));
			}
			else if (message->matchmaking_composition.valid())
			{
				parameters->matchmaking_composition_exists = true;
				parameters->matchmaking_composition = message->matchmaking_composition;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:parameters: [%s] parameters-update matchmaking composition failed (invalid matchmaking composition)",
					transport_secure_identifier_to_string(&m_session_id)));
				result = false;
			}
		}

		if (message->round_id_valid)
		{
			parameters->round_id_exists = message->round_id_exists;
			if (!parameters->round_id_exists)
			{
				csmemset(&parameters->round_id, 0, sizeof(parameters->round_id));
			}
			else
			{
				parameters->round_id = message->round_id;
			}
		}

		if (message->map_valid)
		{
			parameters->campaign_id = message->campaign_id;
			parameters->map_id = message->map_id;
			csstrnzcpy(parameters->scenario_path, message->scenario_path, sizeof(message->scenario_path));
		}

		if (message->game_instance_valid)
		{
			parameters->game_instance = message->game_instance;
		}

		if (message->random_seed_valid)
		{
			parameters->random_seed = message->random_seed;
		}

		if (message->simulation_protocol_valid)
		{
			parameters->simulation_protocol = message->simulation_protocol;
		}

		if (message->variant_valid)
		{
			csmemcpy(&parameters->game_variant, &message->variant, sizeof(parameters->game_variant));
		}

		if (message->playlist_name_valid)
		{
			ustrnzcpy(parameters->playlist_name, message->playlist_name, k_network_session_playlist_name_length);
		}

		if (message->initial_participants_valid)
		{
			parameters->initial_participants_exist = message->initial_participants_exist;
			csmemcpy(&parameters->initial_machines, &message->initial_machines, sizeof(parameters->initial_machines));
			csmemcpy(parameters->initial_players, message->initial_players, sizeof(parameters->initial_players));
		}

		if (message->ui_state_valid)
		{
			parameters->ui_state = message->ui_state;
		}

		if (message->campaign_difficulty_valid)
		{
			parameters->campaign_difficulty = message->campaign_difficulty;
		}

		if (message->countdown_valid)
		{
			parameters->countdown_timer_active = message->countdown_running;
			parameters->countdown_timer_msec = message->countdown_timer;
			parameters->countdown_delayed_reason = message->countdown_delayed_reason;

			if (parameters->countdown_delayed_reason == _network_game_countdown_delayed_reason_player)
			{
				parameters->countdown_delayed_timer = message->countdown_delayed_timer;
				parameters->countdown_delayed_culprit = message->countdown_delayed_culprit;
			}
			else
			{
				if (parameters->countdown_delayed_reason == _network_game_countdown_delayed_reason_precache)
				{
					parameters->countdown_delayed_timer = message->countdown_delayed_timer;
				}
				else
				{
					parameters->countdown_delayed_timer = NONE;
				}
				csmemset(&parameters->countdown_delayed_culprit, 0, sizeof(parameters->countdown_delayed_culprit));
			}
		}

		if (message->remote_join_data_valid)
		{
			if (!message->remote_join_data_exists)
			{
				parameters->remote_session_join_data_exists = false;
				csmemset(&parameters->remote_session_join_data, 0, sizeof(parameters->remote_session_join_data));
			}
			else if (remote_session_join_data_valid(&message->remote_join_data))
			{
				parameters->remote_session_join_data_exists = true;
				parameters->remote_session_join_data = message->remote_join_data;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:parameters: [%s] parameters-update remote join data failed (invalid join session [%s])",
					transport_secure_identifier_to_string(&m_session_id),
					transport_secure_identifier_to_string(&message->remote_join_data.session_id)));
				result = false;
			}
		}

		if (message->voice_repeater_peer_index_valid)
		{
			parameters->voice_repeater_peer_index = message->voice_repeater_peer_index;
		}
	}

	return result;
}

bool c_network_session::handle_parameters_update(s_network_message_parameters_update const *message)
{
	bool handled_message = false;
	s_network_session_parameters new_parameters;

	match_assert(THIS_FILE, 5344, (established() || peer_joining()) && !is_host());

	bool initial_update = (m_session_parameters.update_number == NONE);
	handled_message = preflight_parameters_update(message, &new_parameters);

	if (handled_message)
	{
		m_session_parameters = new_parameters;

		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] parameters-update handled %s [#%d]/[#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			message->incremental_update_number == NONE ? "complete" : "incremental",
			message->update_number,
			message->incremental_update_number));

		if (initial_update)
		{
			char leader_name[0x100];
			csstrnzcpy(leader_name, "<unknown>", sizeof(leader_name));
			if (m_session_membership.update_number != NONE)
			{
				match_assert(THIS_FILE, 5370, m_session_membership.leader_peer_index>=0 && m_session_membership.leader_peer_index<m_session_membership.peer_count);
				wchar_string_to_ascii_string(
					m_session_membership.peers[m_session_membership.leader_peer_index].properties.peer_session_name,
					leader_name,
					sizeof(leader_name));
			}

			NETWORK_EVENT(_network_event_level_message, (
				"lifecycle: [%s] %s %s \"%s\" peer/player %d/%d mode %s",
				transport_secure_identifier_to_string(&m_session_id),
				m_session_parameters.session_mode == _network_session_mode_in_game ? "JOIN-IN-PROGRESS" : "JOIN-LOBBY",
				get_type_string(m_session_type),
				leader_name,
				m_session_membership.peer_count,
				m_session_membership.player_count,
				get_mode_string()));
		}

		if (message->session_mode_valid && message->session_mode_request_acknowledgement)
		{
			s_network_message_mode_acknowledge acknowledge;
			csmemset(&acknowledge, 0, sizeof(acknowledge));
			acknowledge.session_id = m_session_id;
			acknowledge.session_mode = m_session_parameters.session_mode;
			acknowledge.session_mode_sequence_number = m_session_parameters.session_mode_sequence_number;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_mode_acknowledge, sizeof(acknowledge), &acknowledge);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] parameters-update current [#%d] couldn't process %s update [#%d]/[#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			m_session_parameters.update_number,
			message->incremental_update_number == NONE ? "complete" : "incremental",
			message->update_number,
			message->incremental_update_number));
		handle_disconnection();
	}

	return handled_message;
}

bool c_network_session::handle_parameters_request(
	long channel_index,
	s_network_message_parameters_request const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);

		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			bool changed = false;
			handled_message = true;

			if (peer_index == m_session_membership.leader_peer_index)
			{
				if (message->session_mode_valid && m_session_parameters.session_mode != message->session_mode)
				{
					session_mode_transition(message->session_mode);
				}

				/* original bug: tests the language, not whether it is valid. A request for the first language does nothing. */
				if (message->language && (m_session_parameters.language != message->language))
				{
					m_session_parameters.language = message->language;
					changed = true;
				}

				if (message->privacy_mode_valid && m_session_parameters.privacy_mode != message->privacy_mode)
				{
					m_session_parameters.privacy_mode = message->privacy_mode;
					changed = true;
				}

				if (message->start_mode_valid && m_session_parameters.start_mode != message->start_mode)
				{
					m_session_parameters.start_mode = message->start_mode;
					changed = true;
				}

				if (message->end_game_valid && m_session_parameters.end_game != message->end_game)
				{
					m_session_parameters.end_game = message->end_game;
					changed = true;
				}

				if (message->hopper_valid && m_session_parameters.hopper != message->hopper)
				{
					m_session_parameters.hopper = message->hopper;
					changed = true;
				}

				if (message->matchmaking_result_valid && m_session_parameters.matchmaking_result != message->matchmaking_result)
				{
					m_session_parameters.matchmaking_result = message->matchmaking_result;
					changed = true;
				}

				if (message->matchmaking_composition_valid &&
					(message->matchmaking_composition_exists != m_session_parameters.matchmaking_composition_exists ||
					csmemcmp(&m_session_parameters.matchmaking_composition, &message->matchmaking_composition, sizeof(m_session_parameters.matchmaking_composition)) != 0))
				{
					if (!message->matchmaking_composition_exists)
					{
						m_session_parameters.matchmaking_composition_exists = false;
						csmemset(&m_session_parameters.matchmaking_composition, 0, sizeof(m_session_parameters.matchmaking_composition));
						changed = true;
					}
					else if (message->matchmaking_composition.valid())
					{
						m_session_parameters.matchmaking_composition_exists = true;
						csmemcpy(&m_session_parameters.matchmaking_composition, &message->matchmaking_composition, sizeof(m_session_parameters.matchmaking_composition));
						changed = true;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, (
							"session:parameters: [%s] parameters-request matchmaking composition change denied (invalid matchmaking composition)",
							transport_secure_identifier_to_string(&m_session_id)));
						handled_message = false;
					}
				}

				if (message->map_valid &&
					(m_session_parameters.campaign_id != message->campaign_id ||
					m_session_parameters.map_id != message->map_id ||
					strncmp_debug(m_session_parameters.scenario_path, message->scenario_path, sizeof(message->scenario_path)) != 0))
				{
					m_session_parameters.campaign_id = message->campaign_id;
					m_session_parameters.map_id = message->map_id;
					csstrnzcpy(m_session_parameters.scenario_path, message->scenario_path, sizeof(message->scenario_path));
					changed = true;
				}

				if (message->simulation_protocol_valid && m_session_parameters.simulation_protocol != message->simulation_protocol)
				{
					m_session_parameters.simulation_protocol = message->simulation_protocol;
					changed = true;
				}

				if (message->variant_valid &&
					csmemcmp(&m_session_parameters.game_variant, &message->variant, sizeof(m_session_parameters.game_variant)) != 0)
				{
					csmemcpy(&m_session_parameters.game_variant, &message->variant, sizeof(m_session_parameters.game_variant));
					changed = true;
				}

				if (message->playlist_name_valid &&
					ustrncmp(m_session_parameters.playlist_name, message->playlist_name, k_network_session_playlist_name_length) != 0)
				{
					ustrnzcpy(m_session_parameters.playlist_name, message->playlist_name, k_network_session_playlist_name_length);
					changed = true;
				}

				if (message->ui_state_valid &&
					csmemcmp(&m_session_parameters.ui_state, &message->ui_state, sizeof(m_session_parameters.ui_state)) != 0)
				{
					m_session_parameters.ui_state = message->ui_state;
					changed = true;
				}

				if (message->campaign_difficulty_valid && m_session_parameters.campaign_difficulty != message->campaign_difficulty)
				{
					m_session_parameters.campaign_difficulty = message->campaign_difficulty;
					changed = true;
				}

				if (message->remote_join_data_valid &&
					(message->remote_join_data_exists != m_session_parameters.remote_session_join_data_exists ||
					csmemcmp(&m_session_parameters.remote_session_join_data, &message->remote_join_data, sizeof(m_session_parameters.remote_session_join_data)) != 0))
				{
					if (!message->remote_join_data_exists)
					{
						m_session_parameters.remote_session_join_data_exists = false;
						csmemset(&m_session_parameters.remote_session_join_data, 0, sizeof(m_session_parameters.remote_session_join_data));
						changed = true;
					}
					else if (remote_session_join_data_valid(&message->remote_join_data))
					{
						m_session_parameters.remote_session_join_data_exists = true;
						csmemcpy(&m_session_parameters.remote_session_join_data, &message->remote_join_data, sizeof(m_session_parameters.remote_session_join_data));
						changed = true;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, (
							"session:parameters: [%s] parameters-request remote join data change denied (invalid join session [%s])",
							transport_secure_identifier_to_string(&m_session_id),
							transport_secure_identifier_to_string(&message->session_id)));
						handled_message = false;
					}
				}
			}

			if (message->matchmaking_abort_valid &&
				m_session_parameters.matchmaking_abort_requested != message->matchmaking_abort)
			{
				m_session_parameters.matchmaking_abort_requested = message->matchmaking_abort;
				changed = true;
			}

			if (changed)
			{
				m_session_parameters.update_number++;
			}

			if (handled_message)
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:parameters: [%s] parameters-request handled from peer [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index)));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:parameters: [%s] parameters-request failed to handle from peer [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:parameters: [%s] parameters-request received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] parameters-request received but not host, can't process request (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

void c_network_session::build_membership_update(
	s_network_session_membership const *membership,
	s_network_session_membership const *baseline_membership,
	s_network_message_membership_update *message) const
{
	match_assert(THIS_FILE, 8850, membership);
	match_assert(THIS_FILE, 8851, message);

	csmemset(message, 0, sizeof(*message));
	message->session_id = m_session_id;
	message->update_number = membership->update_number;
	message->incremental_update_number = baseline_membership == NULL ? NONE : baseline_membership->update_number;

	match_assert(THIS_FILE, 8857, message->incremental_update_number==NONE || message->incremental_update_number<message->update_number);

	long peer_index;
	long player_index;
	long old_to_new_peer_indices[k_network_maximum_machines_per_session];
	long new_to_old_peer_indices[k_network_maximum_machines_per_session];
	csmemset(old_to_new_peer_indices, NONE, sizeof(old_to_new_peer_indices));
	csmemset(new_to_old_peer_indices, NONE, sizeof(new_to_old_peer_indices));

	if (baseline_membership != NULL)
	{
		match_assert(THIS_FILE, 8865, membership->peer_count>=0 && membership->peer_count<=k_network_maximum_machines_per_session);
		match_assert(THIS_FILE, 8866, baseline_membership->peer_count>=0 && baseline_membership->peer_count<=k_network_maximum_machines_per_session);

		for (peer_index = 0; peer_index < baseline_membership->peer_count; peer_index++)
		{
			bool found = false;
			for (long test_peer_index = 0; test_peer_index < membership->peer_count; test_peer_index++)
			{
				if (transport_secure_address_compare(
						&baseline_membership->peers[peer_index].secure_address,
						&membership->peers[test_peer_index].secure_address))
				{
					match_vassert(THIS_FILE, 8879, !found, "c_network_session::build_membership_update: duplicate peer addresses!");
					match_assert(THIS_FILE, 8880, old_to_new_peer_indices[peer_index]==NONE);
					match_assert(THIS_FILE, 8881, new_to_old_peer_indices[test_peer_index]==NONE);
					old_to_new_peer_indices[peer_index] = test_peer_index;
					new_to_old_peer_indices[test_peer_index] = peer_index;
					found = true;
				}
			}
		}
	}

	if (baseline_membership != NULL)
	{
		for (peer_index = 0; peer_index < baseline_membership->peer_count; peer_index++)
		{
			if (old_to_new_peer_indices[peer_index] == NONE)
			{
				s_network_message_membership_update_peer *update_data = &message->peer_updates[message->peer_update_count++];
				s_network_session_peer const *baseline_peer = &baseline_membership->peers[peer_index];
				NETWORK_EVENT(_network_event_level_status, ("session:membership:update: removing peer [#%d]", peer_index));
				match_assert(THIS_FILE, 8903, message->peer_update_count<=NUMBEROF(message->peer_updates));
				update_data->old_peer_index = (short)peer_index;
				update_data->new_peer_index = NONE;
				update_data->peer_address = baseline_peer->secure_address;
				update_data->peer_properties_updated = false;
			}
		}
	}

	for (peer_index = 0; peer_index < membership->peer_count; peer_index++)
	{
		if (new_to_old_peer_indices[peer_index] == NONE)
		{
			s_network_message_membership_update_peer *update_data = &message->peer_updates[message->peer_update_count++];
			s_network_session_peer const *peer = &membership->peers[peer_index];
			NETWORK_EVENT(_network_event_level_status, ("session:membership:update: adding peer [#%d]", peer_index));
			match_assert(THIS_FILE, 8925, message->peer_update_count<=NUMBEROF(message->peer_updates));
			update_data->old_peer_index = NONE;
			update_data->new_peer_index = (short)peer_index;
			update_data->peer_address = peer->secure_address;
			update_data->peer_properties_updated = true;
			update_data->peer_in_session = peer->peer_in_session;
			build_peer_properties_update(&peer->properties, NULL, &update_data->properties_update);
		}
		else
		{
			s_network_session_peer const *peer = &membership->peers[peer_index];
			bool peer_properties_changed = false;

			match_assert(THIS_FILE, 8943, baseline_membership!=NULL);
			match_assert(THIS_FILE, 8944, new_to_old_peer_indices[peer_index]>=0 && new_to_old_peer_indices[peer_index]<baseline_membership->peer_count);

			s_network_session_peer const *baseline_peer = &baseline_membership->peers[new_to_old_peer_indices[peer_index]];
			match_assert(THIS_FILE, 8946, transport_secure_address_compare(&peer->secure_address, &baseline_peer->secure_address));

			if (peer->peer_in_session != baseline_peer->peer_in_session ||
				csmemcmp(&peer->properties, &baseline_peer->properties, sizeof(peer->properties)) != 0)
			{
				peer_properties_changed = true;
				NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: peer properties changed for peer [#%d]", peer_index));
			}

			if (peer_properties_changed || peer_index != new_to_old_peer_indices[peer_index])
			{
				s_network_message_membership_update_peer *update_data = &message->peer_updates[message->peer_update_count++];
				if (!peer_properties_changed)
				{
					NETWORK_EVENT(_network_event_level_status, (
						"session:membership:update: peer properties index changed for peer [#%d]->[#%d]",
						new_to_old_peer_indices[peer_index],
						peer_index));
				}
				match_assert(THIS_FILE, 8968, message->peer_update_count<=NUMBEROF(message->peer_updates));
				update_data->old_peer_index = (short)new_to_old_peer_indices[peer_index];
				update_data->new_peer_index = (short)peer_index;
				update_data->peer_address = peer->secure_address;

				if (peer_properties_changed)
				{
					update_data->peer_properties_updated = true;
					update_data->peer_in_session = peer->peer_in_session;
					build_peer_properties_update(&peer->properties, &baseline_peer->properties, &update_data->properties_update);
				}
			}
		}
	}

	dword preserved_player_mask = 0;

	if (baseline_membership != NULL)
	{
		for (player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(baseline_membership->player_valid_flags, player_index))
			{
				s_network_session_player const *player = &membership->players[player_index];
				s_network_session_player const *baseline_player = &baseline_membership->players[player_index];
				bool preserved = false;

				if (TEST_BIT(membership->player_valid_flags, player_index) &&
					csmemcmp(&player->player_identifier, &baseline_player->player_identifier, sizeof(player->player_identifier)) == 0)
				{
					match_assert(THIS_FILE, 9005, baseline_player->peer_index>=0 && baseline_player->peer_index<baseline_membership->peer_count);
					if (old_to_new_peer_indices[baseline_player->peer_index] != NONE &&
						player->peer_index == old_to_new_peer_indices[baseline_player->peer_index] &&
						player->peer_user_index == baseline_player->peer_user_index)
					{
						preserved = true;
					}
				}

				if (preserved)
				{
					SET_BIT(preserved_player_mask, player_index, true);
				}
				else if (old_to_new_peer_indices[baseline_player->peer_index] == NONE)
				{
					/* the players of a removed peer are removed with it */
				}
				else
				{
					s_network_message_membership_update_player *update_data = &message->player_updates[message->player_update_count++];
					NETWORK_EVENT(_network_event_level_status, ("session:membership:update: player removed [#%d]", player_index));
					match_assert(THIS_FILE, 9031, message->player_update_count<=NUMBEROF(message->player_updates));
					update_data->player_index = (short)player_index;
					update_data->player_update_type = _network_player_update_type_clear;
				}
			}
		}
	}

	for (player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
	{
		if (TEST_BIT(membership->player_valid_flags, player_index))
		{
			s_network_session_player const *player = &membership->players[player_index];
			s_network_session_player const *baseline_player = NULL;
			if (TEST_BIT(preserved_player_mask, player_index))
			{
				baseline_player = &baseline_membership->players[player_index];
			}

			if (baseline_player != NULL &&
				player->controller_index == baseline_player->controller_index &&
				csmemcmp(&player->desired_player_data, &baseline_player->desired_player_data, sizeof(player->desired_player_data)) == 0 &&
				csmemcmp(&player->current_player_data, &baseline_player->current_player_data, sizeof(player->current_player_data)) == 0 &&
				player->player_voice_settings == baseline_player->player_voice_settings)
			{
				/* the player did not change */
			}
			else
			{
				s_network_message_membership_update_player *update_data = &message->player_updates[message->player_update_count++];
				match_assert(THIS_FILE, 9068, message->player_update_count<=NUMBEROF(message->player_updates));
				update_data->player_index = (short)player_index;

				if (baseline_player == NULL)
				{
					update_data->player_update_type = _network_player_update_type_set;
					update_data->player_identifier = player->player_identifier;
					update_data->peer_index = (short)player->peer_index;
					update_data->peer_user_index = (short)player->peer_user_index;
					NETWORK_EVENT(_network_event_level_status, ("session:membership:update: adding player [#%d]", player_index));
				}
				else
				{
					update_data->player_update_type = _network_player_update_type_update;
					NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: updating player [#%d]", player_index));
					if (player->controller_index != baseline_player->controller_index)
					{
						NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: updating player  [#%d] controller index", player_index));
					}
					if (csmemcmp(&player->desired_player_data, &baseline_player->desired_player_data, sizeof(player->desired_player_data)) != 0)
					{
						NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: updating player [#%d] desired player data", player_index));
					}
					if (csmemcmp(&player->current_player_data, &baseline_player->current_player_data, sizeof(player->current_player_data)) != 0)
					{
						NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: updating player [#%d] current player data", player_index));
					}
				}

				if (player->controller_index == k_no_controller)
				{
					update_data->player_properties_updated = false;
				}
				else
				{
					update_data->player_properties_updated = true;
					update_data->controller_index = player->controller_index;
					update_data->desired_player_data = player->desired_player_data;
					update_data->current_player_data = player->current_player_data;
					update_data->player_voice_settings = player->player_voice_settings;
				}
			}
		}
	}

	if (baseline_membership != NULL && membership->leader_peer_index == baseline_membership->leader_peer_index)
	{
		/* the leader did not change */
	}
	else
	{
		message->leader_updated = true;
		message->leader_peer_index = membership->leader_peer_index;
	}
}

bool c_network_session::handle_membership_update(s_network_message_membership_update const *message)
{
	bool critical_failure = false;
	bool success = false;
	s_network_session_membership previous_membership;
	s_local_session_peer old_local_peers[k_network_maximum_machines_per_session];

#ifdef OPENH2_NATIVE
	/* port: reject an inconsistent update before changing the current roster. */
	if ((!established() && !peer_joining()) || is_host() || m_session_membership_invalid ||
		!membership_update_valid(&m_session_membership, m_local_peer_index, m_session_host_peer_index, message))
		return false;
#endif
	match_assert(THIS_FILE, 4283, (established() || peer_joining()) && !is_host());
	match_assert(THIS_FILE, 4284, !m_session_membership_invalid);

	if (message->incremental_update_number == NONE ||
		message->incremental_update_number == m_session_membership.update_number)
	{
		previous_membership = m_session_membership;
		csmemcpy(&previous_membership, &m_session_membership, sizeof(previous_membership));
		csmemcpy(old_local_peers, m_local_peer_state, sizeof(old_local_peers));
		m_session_membership.update_number = message->update_number;
		m_local_membership_update_number++;
		success = true;
		critical_failure = true;

		match_assert(THIS_FILE, 4310, message->incremental_update_number==NONE || message->incremental_update_number==previous_membership.update_number);

		long peer_update_index;
		dword added_peer_flags = 0;
		dword move_target_peer_flags = 0;
		dword move_source_peer_flags = 0;
		dword removed_peer_flags = 0;
		dword unchanged_peer_flags = 0;
		long old_to_new_peer_indices[k_network_maximum_machines_per_session];
		csmemset(old_to_new_peer_indices, NONE, sizeof(old_to_new_peer_indices));

		if (message->incremental_update_number != NONE)
		{
			for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				old_to_new_peer_indices[peer_index] = peer_index;
			}
		}

		match_assert(THIS_FILE, 4342, message->peer_update_count>=0 && message->peer_update_count<2*k_network_maximum_machines_per_session);

		for (peer_update_index = 0; success && peer_update_index < message->peer_update_count; peer_update_index++)
		{
			bool valid = false;
			s_network_message_membership_update_peer const *update_data = &message->peer_updates[peer_update_index];

			if (update_data->old_peer_index == NONE)
			{
				if (update_data->new_peer_index >= 0 &&
					update_data->new_peer_index < k_network_maximum_machines_per_session &&
					update_data->peer_properties_updated)
				{
					valid = true;
				}
			}
			else if (update_data->new_peer_index == NONE)
			{
				if (message->incremental_update_number != NONE &&
					update_data->old_peer_index >= 0 &&
					update_data->old_peer_index < previous_membership.peer_count &&
					!update_data->peer_properties_updated)
				{
					s_network_session_peer const *previous_peer = &previous_membership.peers[update_data->old_peer_index];
					if (transport_secure_address_compare(&previous_peer->secure_address, &update_data->peer_address) &&
						old_to_new_peer_indices[update_data->old_peer_index] == update_data->old_peer_index)
					{
						old_to_new_peer_indices[update_data->old_peer_index] = NONE;
						valid = true;
					}
				}
			}
			else if (message->incremental_update_number != NONE &&
				update_data->old_peer_index >= 0 &&
				update_data->old_peer_index < previous_membership.peer_count &&
				update_data->new_peer_index >= 0 &&
				update_data->new_peer_index < k_network_maximum_machines_per_session)
			{
				s_network_session_peer const *previous_peer = &previous_membership.peers[update_data->old_peer_index];
				if (transport_secure_address_compare(&previous_peer->secure_address, &update_data->peer_address) &&
					old_to_new_peer_indices[update_data->old_peer_index] == update_data->old_peer_index)
				{
					old_to_new_peer_indices[update_data->old_peer_index] = update_data->new_peer_index;
					valid = true;
				}
			}

			if (!valid)
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] membership-update index [#%d] (old/new peer [#%d]/[#%d]) is invalid",
					transport_secure_identifier_to_string(&m_session_id),
					peer_update_index,
					update_data->old_peer_index,
					update_data->new_peer_index));
				success = false;
				break;
			}
		}

		if (success)
		{
			if (message->incremental_update_number != NONE)
			{
				unchanged_peer_flags = (dword)MASK(previous_membership.peer_count);
			}

			match_assert(THIS_FILE, 4419, message->peer_update_count>=0 && message->peer_update_count<2*k_network_maximum_machines_per_session);

			for (peer_update_index = 0; success && peer_update_index < message->peer_update_count; peer_update_index++)
			{
				s_network_message_membership_update_peer const *update_data = &message->peer_updates[peer_update_index];
				bool valid = false;

				if (update_data->old_peer_index == NONE)
				{
					if (update_data->new_peer_index >= 0 &&
						update_data->new_peer_index < k_network_maximum_machines_per_session &&
						update_data->peer_properties_updated)
					{
						s_network_session_peer *peer = &m_session_membership.peers[update_data->new_peer_index];
						bool peer_collision = false;
						if (message->incremental_update_number != NONE)
						{
							for (long test_peer_index = 0; test_peer_index < previous_membership.peer_count; test_peer_index++)
							{
								if (old_to_new_peer_indices[test_peer_index] == update_data->new_peer_index)
								{
									peer_collision = true;
								}
							}
						}
						if (!peer_collision)
						{
							csmemset(peer, 0, sizeof(*peer));
							peer->peer_in_session = update_data->peer_in_session;
							peer->secure_address = update_data->peer_address;
							csmemset(peer->user_player_indices, NONE, sizeof(peer->user_player_indices));
							apply_peer_properties_update(&peer->properties, &update_data->properties_update);
							SET_BIT(added_peer_flags, update_data->new_peer_index, true);
							valid = true;
						}
					}
				}
				else if (update_data->new_peer_index == NONE)
				{
					if (message->incremental_update_number != NONE &&
						update_data->old_peer_index >= 0 &&
						update_data->old_peer_index < previous_membership.peer_count &&
						!update_data->peer_properties_updated)
					{
						s_network_session_peer const *previous_peer = &previous_membership.peers[update_data->old_peer_index];
						if (transport_secure_address_compare(&previous_peer->secure_address, &update_data->peer_address))
						{
							match_assert(THIS_FILE, 4476, old_to_new_peer_indices[update_data->old_peer_index]==NONE);
							SET_BIT(removed_peer_flags, update_data->old_peer_index, true);
							SET_BIT(unchanged_peer_flags, update_data->old_peer_index, false);
							valid = true;
						}
					}
				}
				else if (message->incremental_update_number != NONE &&
					update_data->old_peer_index >= 0 &&
					update_data->old_peer_index < previous_membership.peer_count &&
					update_data->new_peer_index >= 0 &&
					update_data->new_peer_index < k_network_maximum_machines_per_session)
				{
					s_network_session_peer const *previous_peer = &previous_membership.peers[update_data->old_peer_index];
					if (transport_secure_address_compare(&previous_peer->secure_address, &update_data->peer_address))
					{
						s_network_session_peer *new_peer = &m_session_membership.peers[update_data->new_peer_index];

						if (update_data->old_peer_index != update_data->new_peer_index)
						{
							*new_peer = *previous_peer;
						}

						if (update_data->peer_properties_updated)
						{
							new_peer->peer_in_session = update_data->peer_in_session;
							apply_peer_properties_update(&new_peer->properties, &update_data->properties_update);
						}

						if (update_data->old_peer_index != update_data->new_peer_index)
						{
							match_assert(THIS_FILE, 4513, old_to_new_peer_indices[update_data->old_peer_index]==update_data->new_peer_index);
							old_to_new_peer_indices[update_data->old_peer_index] = update_data->new_peer_index;
							SET_BIT(move_target_peer_flags, update_data->new_peer_index, true);
							SET_BIT(move_source_peer_flags, update_data->old_peer_index, true);
							SET_BIT(unchanged_peer_flags, update_data->old_peer_index, false);
						}

						valid = update_data->peer_properties_updated || (update_data->old_peer_index != update_data->new_peer_index);
					}
				}

				if (!valid)
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:membership: [%s] membership-update index [#%d] (peer [#%d]/[#%d] %s) is invalid",
						transport_secure_identifier_to_string(&m_session_id),
						peer_update_index,
						update_data->old_peer_index,
						update_data->new_peer_index,
						update_data->peer_properties_updated ? "with-properties" : "no-properties"));
					success = false;
					break;
				}
			}
		}

		if (success)
		{
			if (message->incremental_update_number == NONE)
			{
				if (added_peer_flags == (dword)MASK(message->peer_update_count))
				{
					match_assert(THIS_FILE, 4552, removed_peer_flags==0);
					match_assert(THIS_FILE, 4553, move_source_peer_flags==0);
					match_assert(THIS_FILE, 4554, move_target_peer_flags==0);
					match_assert(THIS_FILE, 4555, unchanged_peer_flags==0);

					m_session_membership.peer_count = message->peer_update_count;

					for (long peer_index = 0; peer_index < previous_membership.peer_count; peer_index++)
					{
						match_assert(THIS_FILE, 4562, old_to_new_peer_indices[peer_index]==NONE);

						for (long test_peer_index = 0; test_peer_index < m_session_membership.peer_count; test_peer_index++)
						{
							if (transport_secure_address_compare(
									&previous_membership.peers[peer_index].secure_address,
									&m_session_membership.peers[test_peer_index].secure_address))
							{
								match_vassert(THIS_FILE, 4573, old_to_new_peer_indices[peer_index]==NONE, "c_network_session::handle_membership_update: duplicate peer addresses!");
								old_to_new_peer_indices[peer_index] = test_peer_index;
							}
						}

						if (old_to_new_peer_indices[peer_index] == NONE)
						{
							SET_BIT(removed_peer_flags, peer_index, true);
						}
						else if (old_to_new_peer_indices[peer_index] == peer_index)
						{
							SET_BIT(added_peer_flags, peer_index, false);
							SET_BIT(unchanged_peer_flags, peer_index, true);
						}
						else
						{
							match_assert(THIS_FILE, 4595, old_to_new_peer_indices[peer_index]>=0 && old_to_new_peer_indices[peer_index]<m_session_membership.peer_count);
							match_assert(THIS_FILE, 4596, TEST_BIT(added_peer_flags, old_to_new_peer_indices[peer_index]));
							match_assert(THIS_FILE, 4597, !TEST_BIT(unchanged_peer_flags, old_to_new_peer_indices[peer_index]));
							SET_BIT(move_source_peer_flags, peer_index, true);
							SET_BIT(move_target_peer_flags, old_to_new_peer_indices[peer_index], true);
							SET_BIT(added_peer_flags, old_to_new_peer_indices[peer_index], false);
						}
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:membership: [%s] membership-update post-update peers not all added (peer added mask [0x%08x], expected [0x%08x])",
						transport_secure_identifier_to_string(&m_session_id),
						added_peer_flags,
						(dword)MASK(message->peer_update_count)));
					success = false;
				}
			}
			else
			{
				long peer_index;
				dword peer_valid_mask = added_peer_flags | move_target_peer_flags | unchanged_peer_flags;
				long first_invalid_peer_index = NONE;

				for (peer_index = 0; peer_index < k_network_maximum_machines_per_session; peer_index++)
				{
					if (TEST_BIT(peer_valid_mask, peer_index))
					{
						if (first_invalid_peer_index != NONE)
						{
							NETWORK_EVENT(_network_event_level_error, (
								"session:membership: [%s] membership-update post-incremental-update non-contiguous results (peer valid mask [0x%08x], invalid at [#%d] and [#%d])",
								transport_secure_identifier_to_string(&m_session_id),
								peer_valid_mask,
								first_invalid_peer_index,
								peer_index));
							success = false;
							break;
						}
					}
					else if (first_invalid_peer_index == NONE)
					{
						first_invalid_peer_index = peer_index;
					}
				}

				m_session_membership.peer_count = (first_invalid_peer_index == NONE) ? k_network_maximum_machines_per_session : first_invalid_peer_index;
			}
		}

		long new_to_old_peer_indices[k_network_maximum_machines_per_session];

		if (success)
		{
			long peer_index;
			csmemset(new_to_old_peer_indices, NONE, sizeof(new_to_old_peer_indices));

			match_assert(THIS_FILE, 4657, (unchanged_peer_flags|removed_peer_flags|move_source_peer_flags)==(dword)MASK(previous_membership.peer_count));
			match_assert(THIS_FILE, 4660, (unchanged_peer_flags&removed_peer_flags)==0);
			match_assert(THIS_FILE, 4661, (unchanged_peer_flags&move_source_peer_flags)==0);
			match_assert(THIS_FILE, 4662, (removed_peer_flags&move_source_peer_flags)==0);

			for (peer_index = 0; peer_index < previous_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(removed_peer_flags, peer_index))
				{
					match_assert(THIS_FILE, 4669, old_to_new_peer_indices[peer_index]==NONE);
				}
				else
				{
					match_assert(THIS_FILE, 4673, old_to_new_peer_indices[peer_index]>=0 && old_to_new_peer_indices[peer_index]<m_session_membership.peer_count);
					match_assert(THIS_FILE, 4674, !TEST_BIT(added_peer_flags, old_to_new_peer_indices[peer_index]));
					match_assert(THIS_FILE, 4675, new_to_old_peer_indices[old_to_new_peer_indices[peer_index]]==NONE);
					new_to_old_peer_indices[old_to_new_peer_indices[peer_index]] = peer_index;
				}
			}

			match_assert(THIS_FILE, 4681, (unchanged_peer_flags|added_peer_flags|move_target_peer_flags)==(dword)MASK(m_session_membership.peer_count));
			match_assert(THIS_FILE, 4684, (unchanged_peer_flags&added_peer_flags)==0);
			match_assert(THIS_FILE, 4685, (unchanged_peer_flags&move_target_peer_flags)==0);
			match_assert(THIS_FILE, 4686, (added_peer_flags&move_target_peer_flags)==0);

			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(added_peer_flags, peer_index))
				{
					match_assert(THIS_FILE, 4693, new_to_old_peer_indices[peer_index]==NONE);
				}
				else if (TEST_BIT(move_target_peer_flags, peer_index))
				{
					match_assert(THIS_FILE, 4697, new_to_old_peer_indices[peer_index]>=0 && new_to_old_peer_indices[peer_index]<previous_membership.peer_count);
					match_assert(THIS_FILE, 4698, !TEST_BIT(removed_peer_flags, new_to_old_peer_indices[peer_index]));
					match_assert(THIS_FILE, 4699, old_to_new_peer_indices[new_to_old_peer_indices[peer_index]]==peer_index);
				}
			}
		}

		if (success)
		{
			long peer_index;
			for (peer_index = 0; peer_index < previous_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(removed_peer_flags, peer_index))
				{
					disconnect_local_peer(peer_index);
				}
			}

			csmemset(m_local_peer_state, 0, sizeof(m_local_peer_state));

			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (new_to_old_peer_indices[peer_index] != NONE)
				{
					match_assert(THIS_FILE, 4729, new_to_old_peer_indices[peer_index]>=0 && new_to_old_peer_indices[peer_index]<previous_membership.peer_count);
					csmemcpy(
						&m_local_peer_state[peer_index],
						&old_local_peers[new_to_old_peer_indices[peer_index]],
						sizeof(m_local_peer_state[peer_index]));
				}
				else
				{
					match_assert(THIS_FILE, 4738, TEST_BIT(added_peer_flags, peer_index));
					csmemset(&m_local_peer_state[peer_index], 0, sizeof(m_local_peer_state[peer_index]));
					long observer_channel_index = m_observer->observer_channel_request(
						observer_owner(),
						&m_session_membership.peers[peer_index].secure_address);
					if (observer_channel_index != NONE)
					{
						create_local_peer(peer_index, true, observer_channel_index);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, (
							"session:membership: [%s] membership-update can't create observer for new peer [#%d] [%s]",
							transport_secure_identifier_to_string(&m_session_id),
							peer_index,
							transport_secure_address_get_string(&m_session_membership.peers[peer_index].secure_address)));
						success = false;
					}
				}
			}
		}

		if (success)
		{
			match_assert(THIS_FILE, 4766, m_session_host_peer_index>=0 && m_session_host_peer_index<previous_membership.peer_count);
			if (old_to_new_peer_indices[m_session_host_peer_index] == NONE)
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] membership-update incorrectly deleted host peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					m_session_host_peer_index));
				success = false;
			}
			else
			{
				m_session_host_peer_index = old_to_new_peer_indices[m_session_host_peer_index];
				match_assert(THIS_FILE, 4776, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
			}

			match_assert(THIS_FILE, 4780, m_local_peer_index>=0 && m_local_peer_index<previous_membership.peer_count);
			if (old_to_new_peer_indices[m_local_peer_index] == NONE)
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] membership-update incorrectly deleted local peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					m_local_peer_index));
				success = false;
			}
			else
			{
				m_local_peer_index = old_to_new_peer_indices[m_local_peer_index];
				match_assert(THIS_FILE, 4790, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
			}

			if (message->incremental_update_number == NONE)
			{
				/* a complete update has all players */
			}
			else
			{
				for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
				{
					if (TEST_BIT(m_session_membership.player_valid_flags, player_index))
					{
						s_network_session_player *player = &m_session_membership.players[player_index];
						match_assert(THIS_FILE, 4810, player->peer_index>=0 && player->peer_index<previous_membership.peer_count);
						match_assert(THIS_FILE, 4811, player->peer_user_index>=0 && player->peer_user_index<k_number_of_users);
						match_assert(THIS_FILE, 4812, previous_membership.peers[player->peer_index].user_player_indices[player->peer_user_index]==player_index);

						if (old_to_new_peer_indices[player->peer_index] == NONE)
						{
							match_assert(THIS_FILE, 4817, m_session_membership.player_count>0);
							SET_BIT(m_session_membership.player_valid_flags, player_index, false);
							m_session_membership.player_count--;
						}
						else
						{
							player->peer_index = old_to_new_peer_indices[player->peer_index];
							match_assert(THIS_FILE, 4826, player->peer_index>=0 && player->peer_index<m_session_membership.peer_count);
							match_assert(THIS_FILE, 4827, m_session_membership.peers[player->peer_index].user_player_indices[player->peer_user_index]==player_index);
						}
					}
				}
			}
		}

		if (success)
		{
			if (message->incremental_update_number == NONE && !message->leader_updated)
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] membership-update was a full update but didn't specify leader",
					transport_secure_identifier_to_string(&m_session_id)));
				success = false;
			}
			else if (message->leader_updated)
			{
				if (message->leader_peer_index >= 0 && message->leader_peer_index < m_session_membership.peer_count)
				{
					m_session_membership.leader_peer_index = message->leader_peer_index;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:membership: [%s] membership-update specified leader peer [#%d] outside range [0,%d-1]",
						transport_secure_identifier_to_string(&m_session_id),
						message->leader_peer_index,
						m_session_membership.peer_count));
					success = false;
				}
			}
		}

		if (success)
		{
			long player_update_index;
			if (message->incremental_update_number == NONE)
			{
				m_session_membership.player_count = 0;
				m_session_membership.player_valid_flags = 0;
				for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
				{
					s_network_session_peer *peer = &m_session_membership.peers[peer_index];
					csmemset(peer->user_player_indices, NONE, sizeof(peer->user_player_indices));
					peer->player_count = 0;
				}
			}

			match_assert(THIS_FILE, 4884, message->player_update_count>=0 && message->player_update_count<2*k_network_maximum_players_per_session);

			for (player_update_index = 0; success && player_update_index < message->player_update_count; player_update_index++)
			{
				s_network_message_membership_update_player const *update_data = &message->player_updates[player_update_index];
				if (update_data->player_index >= 0 && update_data->player_index < k_network_maximum_players_per_session)
				{
					switch (update_data->player_update_type)
					{
					case _network_player_update_type_clear:
						if (TEST_BIT(m_session_membership.player_valid_flags, update_data->player_index))
						{
							session_membership_remove_player_internal(update_data->player_index);
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, (
								"session:membership: [%s] membership-update player update [#%d] tried to remove unused player [#%d]",
								transport_secure_identifier_to_string(&m_session_id),
								player_update_index,
								update_data->player_index));
							success = false;
						}
						break;

					case _network_player_update_type_set:
						if (!TEST_BIT(m_session_membership.player_valid_flags, update_data->player_index))
						{
							if (update_data->peer_index >= 0 &&
								update_data->peer_index < m_session_membership.peer_count &&
								update_data->peer_user_index >= 0 &&
								update_data->peer_user_index < k_number_of_users)
							{
								if (m_session_membership.peers[update_data->peer_index].user_player_indices[update_data->peer_user_index] == NONE)
								{
									long existing_player_index = get_player_from_identifier(&update_data->player_identifier);
									if (existing_player_index == NONE)
									{
										session_membership_add_player_internal(
											update_data->player_index,
											update_data->peer_index,
											update_data->peer_user_index,
											&update_data->player_identifier);
									}
									else
									{
										s_network_session_player *existing_player = get_player(existing_player_index);
										NETWORK_EVENT(_network_event_level_error, (
											"session:membership: [%s] membership-update player update [#%d] new player [#%d] peer/user [#%d]/[#%d] identifier collision with player [#%d] peer/user [#%d]/[#%d]",
											transport_secure_identifier_to_string(&m_session_id),
											player_update_index,
											update_data->player_index,
											update_data->peer_index,
											update_data->peer_user_index,
											existing_player_index,
											existing_player->peer_index,
											existing_player->peer_user_index));
										success = false;
									}
								}
								else
								{
									NETWORK_EVENT(_network_event_level_error, (
										"session:membership: [%s] membership-update player-update [#%d] tried to add new player [#%d] at peer/user [#%d]/[#%d] on top of player [#%d]",
										transport_secure_identifier_to_string(&m_session_id),
										player_update_index,
										update_data->player_index,
										update_data->peer_index,
										update_data->peer_user_index,
										m_session_membership.peers[update_data->peer_index].user_player_indices[update_data->peer_user_index]));
									success = false;
								}
							}
							else
							{
								NETWORK_EVENT(_network_event_level_error, (
									"session:membership: [%s] membership-update player-update [#%d] adding player at invalid peer/user [#%d]/[#%d] (peer count %d)",
									transport_secure_identifier_to_string(&m_session_id),
									player_update_index,
									update_data->player_index,
									update_data->peer_index,
									update_data->peer_user_index,
									m_session_membership.peer_count));
								success = false;
							}
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, (
								"session:membership: [%s] membership-update player-update [#%d] tried to overwrite in-use player [#%d]",
								transport_secure_identifier_to_string(&m_session_id),
								player_update_index,
								update_data->player_index));
							success = false;
						}
						if (success)
						{
							/* go on with the properties */
						}
						else
						{
							break;
						}

					case _network_player_update_type_update:
						if (TEST_BIT(m_session_membership.player_valid_flags, update_data->player_index))
						{
							s_network_session_player *player = get_player(update_data->player_index);
							player->controller_index = update_data->controller_index;
							csmemcpy(&player->desired_player_data, &update_data->desired_player_data, sizeof(player->desired_player_data));
							csmemcpy(&player->current_player_data, &update_data->current_player_data, sizeof(player->current_player_data));
							player->player_voice_settings = update_data->player_voice_settings;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, (
								"session:membership: [%s] membership-update player-update [#%d] tried to update unused player [#%d]",
								transport_secure_identifier_to_string(&m_session_id),
								player_update_index,
								update_data->player_index));
							success = false;
						}
						break;

					default:
						NETWORK_EVENT(_network_event_level_error, (
							"session:membership: [%s] membership-update player-update [#%d] player [#%d] invalid update-type [#%d]",
							transport_secure_identifier_to_string(&m_session_id),
							player_update_index,
							update_data->player_index,
							update_data->player_update_type));
						success = false;
						break;
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:membership: [%s] membership-update player-update [#%d] invalid player index [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						player_update_index,
						update_data->player_index));
					success = false;
				}
			}
		}

		if (!success)
		{
			NETWORK_EVENT(_network_event_level_critical, (
				"session:membership: [%s] membership-update failed to process incoming update, dumping membership",
				transport_secure_identifier_to_string(&m_session_id)));
			m_session_membership_invalid = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:membership: [%s] incremental membership-update received not based on our current membership",
			transport_secure_identifier_to_string(&m_session_id),
			message->incremental_update_number,
			m_session_membership.update_number));
		success = false;
	}

	if (success)
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:membership: [%s] membership-update applied %s [#%d]/[#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			message->incremental_update_number == NONE ? "complete" : "incremental",
			message->update_number,
			message->incremental_update_number));
		verify_membership();
		verify_local_state();
		membership_updated();
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:membership: [%s] membership-update current [#%d] failed to handle incoming %s update [#%d]/[#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			m_session_membership.update_number,
			message->incremental_update_number == NONE ? "complete" : "incremental",
			message->update_number,
			message->incremental_update_number));

		if (!critical_failure)
		{
			handle_disconnection();
		}
		else
		{
			disconnect();
		}
	}

	match_assert(THIS_FILE, 5063, !m_session_membership_invalid);
	return success;
}
