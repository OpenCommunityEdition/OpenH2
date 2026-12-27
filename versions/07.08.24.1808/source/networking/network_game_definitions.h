#ifndef __NETWORK_GAME_DEFINITIONS_H__
#define __NETWORK_GAME_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/multiplayer_game_hopper.h"
#include "main/levels.h"
#include "networking/network_connectivity_model.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum
{
	k_network_maximum_clans_per_session = 16,
	k_network_maximum_squads_per_group_session = 16,
	k_network_maximum_games_described = 2,
};

enum e_life_cycle_state
{
	_life_cycle_state_none = 0,
	_life_cycle_state_pre_game,
	_life_cycle_state_start_game,
	_life_cycle_state_in_game,
	_life_cycle_state_post_game,
	_life_cycle_state_joining,
	_life_cycle_state_matchmaking,
	k_life_cycle_state_count,
	/* the states of a match are gone in 2007; only code of 2004 that has not been brought to 2007 yet names them */
	_life_cycle_state_start_match,
	_life_cycle_state_in_match,
	_life_cycle_state_post_match,
};

enum e_network_game_start_mode
{
	_network_game_start_mode_none = 0,
	_network_game_start_mode_custom_game,
	k_network_game_start_mode_count
};

enum e_network_game_countdown_delayed_reason
{
	_network_game_countdown_delayed_reason_none = 0,
	_network_game_countdown_delayed_reason_player,
	_network_game_countdown_delayed_reason_precache,
	k_network_game_countdown_delayed_reason_count
};

enum e_network_game_type
{
	_network_game_type_none = 0,
	_network_game_type_custom_game,
	_network_game_type_matchmaking,
	_network_game_type_clan,
	_network_game_type_unknown4,
	k_network_game_type_count
};

enum e_network_game_privacy
{
	_network_game_privacy_open = 0,
	/* new in 2007, the name is ours: open to users who may play online */
	_network_game_privacy_gold_only,
	_network_game_privacy_invitation_only,
	_network_game_privacy_closed,
	k_network_game_privacy_count
};

enum e_network_game_simulation_protocol
{
	_network_game_simulation_protocol_local = 0,
	_network_game_simulation_protocol_synchronous,
	_network_game_simulation_protocol_distributed,
	k_network_game_simulation_protocol_count
};

/* the texts of a squad's status that the online service has allowed; the names are ours */
enum e_network_squad_status_string
{
	_network_squad_status_string_session_description_bit = 0,
	_network_squad_status_string_first_map_name_bit,
	_network_squad_status_string_first_variant_name_bit,
	_network_squad_status_string_second_map_name_bit,
	_network_squad_status_string_second_variant_name_bit,
	k_network_squad_status_string_count
};

enum e_session_game_start_status
{
	_session_game_start_status_none = 0,
	_session_game_start_status_not_pregame,
	_session_game_start_status_no_map_selected,
	_session_game_start_status_join_in_progress,
	_session_game_start_status_downloading_map,
	_session_game_start_status_precaching,
	_session_game_start_status_map_load_failure,
	_session_game_start_status_local_map_load_failure,
	_session_game_start_status_need_teams,
	_session_game_start_status_not_leader,
	_session_game_start_status_ready,
	_session_game_start_status_countdown,
	_session_game_start_status_not_in_squad,
	_session_game_start_status_invalid_hopper,
	_session_game_start_status_levels_not_found,
	_session_game_start_status_experience_not_found,
	_session_game_start_status_level_spread_exceeded,
	_session_game_start_status_squad_too_small,
	_session_game_start_status_squad_too_large,
	_session_game_start_status_players_without_clan,
	_session_game_start_status_players_of_different_clan,
	_session_game_start_status_host_bandwidth_low,
	_session_game_start_status_missing_content,
	_session_game_start_status_guest_not_allowed,
	_session_game_start_status_fakes_not_allowed,
	_session_game_start_status_player_is_joining,
	_session_game_start_status_bn_user_restriction,
	k_session_game_start_status_count
};

/* ---------- forward declarations */

class c_bitstream;
class c_network_session;
struct s_network_session_membership;
struct s_player_configuration;

/* ---------- types */

/* one of the games that a session is playing or plays next */
struct s_network_game_description
{
	e_map_id map_id;
	/* used when map_id is NONE */
	s_map_id custom_map_id;
	s_game_variant variant;
};

struct s_network_squad_status_data
{
	short protocol;
	short platform;
	long executable_type;
	long executable_version;
	long compatible_version;
	short session_class;
	bool server_hosted;
	short session_type;
	short session_privacy_mode;
	wchar_t session_name[32];
	/* not in the packet */
	wchar_t session_description[32];
	e_language session_language;
	/* flags of e_network_squad_status_string */
	short strings_checked;
	s_transport_secure_identifier session_id;
	s_transport_secure_key session_key;
	s_transport_secure_address host_address;
	unsigned __int64 host_xuid;
	short open_public_slot_count;
	short open_private_slot_count;
	short current_public_players;
	short current_private_players;
	s_transport_secure_identifier couch_session_id;
	short network_game_type;
	short life_cycle_state;
	short games_included;
	bool game_uses_playlist;
	s_network_game_description games[k_network_maximum_games_described];
	long game_timer_type;
	long game_timer_seconds;
	short player_count;
	s_player_identifier player_identifiers[k_network_maximum_players_per_session];
	wchar_t player_names[k_network_maximum_players_per_session][32];
	long player_scores[k_network_maximum_players_per_session];
	short player_teams[k_network_maximum_players_per_session];
	s_player_appearance player_appearances[k_network_maximum_players_per_session];
	unsigned long valid_team_mask;
	long team_scores[k_multiplayer_team_count];
};

/* what the host of a group session replies to the squads that search for it */
struct s_network_matchmaking_status_data
{
	short protocol;
	short platform;
	long executable_type;
	long executable_version;
	long compatible_version;
	e_language language;
	s_transport_secure_identifier session_id;
	s_transport_secure_key session_key;
	s_transport_secure_address host_address;
	long best_host_estimated_downstream_bandwidth;
	long best_host_estimated_upstream_bandwidth;
	long player_space_in_use;
	long player_space_reserved;
	long player_space_available;
	long player_space_needed;
	/* no longer in the packet */
	unsigned long squad_can_join_mask;
	unsigned long squad_needed_mask;
	e_network_game_hopper hopper;
	/* seconds since the session was created */
	long creation_time;
	long average_skill_level;
	long maximum_skill_level;
	long minimum_skill_level;
	long adjusted_minimum_skill_level;
	long clan_count;
	s_clan_identifier clan_identifiers[k_network_maximum_clans_per_session];
	e_network_connectivity_model_region region;
	e_network_connectivity_model_connection connection;
};

struct s_network_squad_composition
{
	long average_player_skill_level;
	long maximum_player_skill_level;
	long minimum_player_skill_level;
	long player_count;
	long non_guest_player_count;
	s_player_identifier player_identifiers[k_network_maximum_players_per_session];
	long player_skill_levels[k_network_maximum_players_per_session];
	long player_experiences[k_network_maximum_players_per_session];
	long player_adjusted_skill_levels[k_network_maximum_players_per_session];
	long player_squad_indices[k_network_maximum_players_per_session];
	long squad_count;
	long squad_non_guest_player_counts[k_network_maximum_squads_per_group_session];
	long squad_player_counts[k_network_maximum_squads_per_group_session];
	long squad_average_skill_levels[k_network_maximum_squads_per_group_session];
	s_clan_identifier squad_clan_identifiers[k_network_maximum_squads_per_group_session];
	long team_imbalance;
	/* bit n is set for squads of n + 1 players */
	unsigned long squad_can_join_mask;
	unsigned long squad_needed_mask;
};

/* ---------- prototypes */

bool squad_status_decode_from_block(long block_size, void const *block_data, s_network_squad_status_data *status_data);
bool matchmaking_is_squad_clan_based(s_network_session_membership const *session_membership, s_clan_identifier *out_clan_identifier, bool *out_has_non_clan_player, bool *out_has_multiple_clans);
void matchmaking_calculate_best_possible_host(long current_host_peer_index, s_network_session_membership const *session_membership, long *out_peer_index, long *out_downstream_bandwidth_bps, long *out_upstream_bandwidth_bps, long *out_maximum_player_count);
bool matchmaking_calculate_group_session_squad_composition(c_network_session const *session, s_network_squad_composition *composition);
bool matchmaking_status_decode(c_bitstream *packet, s_network_matchmaking_status_data *status_data);
void matchmaking_status_encode(c_bitstream *packet, s_network_matchmaking_status_data const *status_data);
bool matchmaking_status_verify(s_network_matchmaking_status_data const *status_data);
bool squad_status_decode(c_bitstream *packet, s_network_squad_status_data *status_data, bool game_details_only);
void squad_status_encode(c_bitstream *packet, s_network_squad_status_data const *status_data, bool game_details_only);
bool matchmaking_status_decode_from_block(long block_size, void const *block_data, s_network_matchmaking_status_data *status_data);
bool squad_status_verify(s_network_squad_status_data const *status_data);
void player_configuration_encode(c_bitstream *packet, s_player_configuration const *player);
bool player_configuration_decode(c_bitstream *packet, s_player_configuration *player);
void game_variant_encode(c_bitstream *packet, s_game_variant const *variant);
bool game_variant_decode(c_bitstream *packet, s_game_variant *variant);
void player_appearance_encode(c_bitstream *packet, s_player_appearance const *appearance);
bool player_appearance_decode(c_bitstream *packet, s_player_appearance *appearance);
long player_appearance_required_bits(void);

#endif // __NETWORK_GAME_DEFINITIONS_H__
