#ifndef __ONLINE_H__
#define __ONLINE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define ONLINE_H "e:\\h2v\\main\\source\\networking\\online\\online.h"

enum
{
	k_online_xuid_guest_mask = 0x3
};

enum e_online_peer_reply
{
	_online_peer_reply_no = 0,
	_online_peer_reply_yes,
	_online_peer_reply_never
};

/* what a player with this or another Bungie title is doing, as friends see it */
enum e_mgs_player_state
{
	_mgs_player_state_none = 0,
	_mgs_player_state_in_menu,
	_mgs_player_state_downloading,
	_mgs_player_state_replay,
	_mgs_player_state_searching_for_games,
	_mgs_player_state_solo_game,
	_mgs_player_state_multiplayer_game,
	k_mgs_player_state_count
};

enum e_game_state
{
	_game_state_not_in_game = 0,
	_game_state_in_arranged_game,
	_game_state_in_ranked_game,
	_game_state_in_unranked_game
};

enum e_party_state
{
	_party_state_not_in_party = 0,
	_party_state_in_open_party,
	_party_state_in_invite_only_party,
	_party_state_in_closed_party
};

/* ---------- types */

struct s_file_time
{
	dword low_date_time;
	dword high_date_time;
};

#pragma pack(push, 4)
struct s_xuid
{
	unsigned __int64 userid;
#ifdef _XBOX
	unsigned long user_flags;
#endif
};
#pragma pack(pop)

/* ---------- macros */

/* without Xbox Live there are no identifiers of users */
#ifdef _XBOX
#define XUID_VALID(xuid) ((xuid).userid != 0)
#else
#define XUID_VALID(xuid) false
#endif

/* ---------- inline code */

inline bool online_users_are_identical(s_xuid const *a, s_xuid const *b, bool include_guest_index)
{
	bool identical = false;

	if (a != NULL && b != NULL)
	{
#ifdef _XBOX
		identical = include_guest_index
			? a->userid == b->userid && (a->user_flags & k_online_xuid_guest_mask) == (b->user_flags & k_online_xuid_guest_mask)
			: a->userid == b->userid;
#else
		/* the Windows programs have no guests of accounts */
		identical = a->userid == b->userid;
#endif
	}

	return identical;
}

inline bool online_xuid_is_guest(s_xuid const *xuid)
{
#ifdef _XBOX
	return (xuid->user_flags & k_online_xuid_guest_mask) != 0;
#else
	return false;
#endif
}

#ifdef _XBOX
inline void online_xuid_build_fake(s_xuid *xuid, long fake_index)
{
	s_transport_unique_identifier const *unique_id = transport_unique_identifier_get();

	csmemset(xuid, 0, sizeof(*xuid));
	match_assert(ONLINE_H, 260, sizeof(*unique_id)==6);
	xuid->userid =
		((__int64)unique_id->data[0] << 16) |
		((__int64)unique_id->data[1] << 24) |
		((__int64)unique_id->data[2] << 32) |
		((__int64)unique_id->data[3] << 40) |
		((__int64)unique_id->data[4] << 48) |
		((__int64)unique_id->data[5] << 56) |
		fake_index;
}

inline bool online_xuid_is_fake(s_xuid const *xuid)
{
	/* 2004 had flags beside the number; what marks a fake one now is not known, nothing asks for it */
	return false;
}
#endif

#endif // __ONLINE_H__
