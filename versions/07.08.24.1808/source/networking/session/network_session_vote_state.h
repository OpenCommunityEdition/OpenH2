/* The name of this file is a guess: no assertion shows it. */
#ifndef __NETWORK_SESSION_VOTE_STATE_H__
#define __NETWORK_SESSION_VOTE_STATE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/players.h"

/* ---------- constants */

/* 1 and 2 are not named by any assertion */
enum e_ballot_type
{
	_ballot_type_none = 0,
	_ballot_type_unknown1,
	_ballot_type_unknown2,
	_ballot_type_custom_match,
	_ballot_type_boot_player,
	k_ballot_type_count
};

enum
{
	k_network_vote_match_name_length = 32
};

/* ---------- types */

/* what the players of a dedicated server are voting on, or voted on last */
struct s_network_session_vote_state
{
	long update_number;
	e_ballot_type ballot_type;
	union
	{
		byte ballot_data[sizeof(wchar_t) * 2 * k_network_vote_match_name_length];
		/* _ballot_type_boot_player */
		s_player_identifier kicked_player_identifier;
		/* _ballot_type_custom_match */
		struct
		{
			wchar_t match_variant[k_network_vote_match_name_length];
			wchar_t match_map[k_network_vote_match_name_length];
		};
	};
	long decision;
	s_player_identifier sponsor_identifier;
	short votes_for;
	short votes_against;
	short votes_pending;
	long time_remaining;
};

#endif // __NETWORK_SESSION_VOTE_STATE_H__
