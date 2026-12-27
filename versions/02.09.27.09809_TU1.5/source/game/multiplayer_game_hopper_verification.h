#ifndef __MULTIPLAYER_GAME_HOPPER_VERIFICATION_H__
#define __MULTIPLAYER_GAME_HOPPER_VERIFICATION_H__
#pragma once

/* ---------- headers */

#include "game/multiplayer_game_hopper.h"
#include "memory/secure_signature.h"
#include "saved_games/playlist.h"

/* ---------- types */

struct s_multiplayer_game_config
{
	c_hopper_configuration hopper_configurations[k_maximum_hoppers];
	s_game_variant_playlist playlists[k_maximum_hoppers];
};

struct s_hopper_verification_failure
{
	long type;
	long reason;
	e_network_game_hopper hopper_index;
	s_secure_signature signature;
};

/* ---------- prototypes */

bool multiplayer_game_hopper_store_signatures(s_multiplayer_game_config *game_config_ptr, s_hopper_verification_failure *failure_cause_out_ptr);
bool multiplayer_game_hopper_verify_playlist(e_network_game_hopper hopper_index, s_game_variant_playlist *playlist_ptr, s_hopper_verification_failure *failure_cause_out_ptr);
void hopper_verify_force_failures_enable();
void hopper_verify_ignore_failures_enable();
void hopper_verify_force_failures_disable();
void hopper_verify_ignore_failures_disable();

#endif // __MULTIPLAYER_GAME_HOPPER_VERIFICATION_H__
