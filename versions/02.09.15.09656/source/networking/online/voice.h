#ifndef __VOICE_H__
#define __VOICE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_maximum_voice_players = 16,
	k_maximum_voice_peers = 16
};

enum e_voice_engine_configuration
{
	_voice_engine_configuration_none = 0,
	_voice_engine_configuration_voice_mail,
	_voice_engine_configuration_voice_chat
};

enum e_voice_processing_mode
{
	_voice_processing_mode_inactive = 0,
	_voice_processing_mode_loopback,
	_voice_processing_mode_voicechat,
	_voice_processing_mode_voicemail,

	k_number_of_voice_processing_modes
};

enum e_voice_lifecycle
{
	_voice_lifecycle_none = 0,
	_voice_lifecycle_in_game,
	_voice_lifecycle_out_of_game,
	_voice_lifecycle_out_of_game_team_only,

	k_number_of_voice_lifecycles
};

enum e_voice_session
{
	_voice_session_none = 0,
	_voice_session_squad_chat,
	_voice_session_group_chat,

	k_number_of_voice_sessions
};

enum e_voice_repeater_usage
{
	_voice_repeater_usage_none = 0,
	_voice_repeater_usage_preferred,
	_voice_repeater_usage_forced,

	k_voice_repeater_usage_count
};

/* the value of s_voice_packet_header::flags */
enum e_voice_packet_header_flag
{
	_voice_packet_header_flag_none = 0,
	_voice_packet_header_flag_push_to_talk,

	k_voice_packet_header_flag_count
};

enum
{
	k_minimum_voice_message_duration_milliseconds = 1000,
	k_maximum_voice_message_duration_milliseconds = 15000
};

/* ---------- macros */

#define voice_player_index_valid(player_index) IN_RANGE(player_index, 0, k_maximum_voice_players - 1)
#define voice_peer_index_valid(peer_index) IN_RANGE(peer_index, 0, k_maximum_voice_peers - 1)

/* ---------- types */

struct s_voice_packet_header
{
	byte flags;
};

#endif // __VOICE_H__
