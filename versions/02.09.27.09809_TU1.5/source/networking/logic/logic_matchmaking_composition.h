#ifndef __LOGIC_MATCHMAKING_COMPOSITION_H__
#define __LOGIC_MATCHMAKING_COMPOSITION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/multiplayer_game_hopper.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	k_maximum_network_matchmaking_composition_squads = 16,
	k_maximum_network_matchmaking_composition_players = 16
};

/* ---------- forward declarations */

class c_bitstream;

/* ---------- types */

class c_network_matchmaking_composition
{
public:
	bool valid() const;
	void spew() const;
	void encode(c_bitstream *packet) const;
	bool decode(c_bitstream *packet);
	bool add_squad(
		s_transport_secure_nonce const *squad_nonce,
		s_clan_identifier const *squad_clan_identifier,
		long player_count,
		s_player_identifier const *player_identifiers,
		long const *player_skill_levels,
		long const *player_experiences);
	bool remove_squad(s_transport_secure_nonce const *squad_nonce);
	long find_squad(s_transport_secure_nonce const *squad_nonce) const;
	long find_clan(s_clan_identifier const *clan_identifier) const;
	long find_player(s_player_identifier const *player_identifier) const;
	s_transport_secure_nonce const *get_player_squad_nonce(s_player_identifier const *player_identifier) const;
	bool find_players(long player_count, s_player_identifier const *player_identifiers) const;
	long get_squad_maximum_skill_level(long squad_index) const;
	long get_player_adjusted_skill_level(long player_index, e_network_game_hopper hopper) const;

	long m_squad_count;
	s_transport_secure_nonce m_squad_nonces[k_maximum_network_matchmaking_composition_squads];
	s_clan_identifier m_squad_clan_identifiers[k_maximum_network_matchmaking_composition_squads];
	dword m_squad_timestamps[k_maximum_network_matchmaking_composition_squads];
	long m_player_count;
	s_player_identifier m_player_identifiers[k_maximum_network_matchmaking_composition_players];
	long m_player_skill_levels[k_maximum_network_matchmaking_composition_players];
	long m_player_experiences[k_maximum_network_matchmaking_composition_players];
	long m_player_squad_indices[k_maximum_network_matchmaking_composition_players];

#ifdef OPENH2_NATIVE
	/* port: decode fields on a temporary composition before committing them. */
private:
	bool decode_fields(c_bitstream *packet);
#endif
};

#endif // __LOGIC_MATCHMAKING_COMPOSITION_H__
