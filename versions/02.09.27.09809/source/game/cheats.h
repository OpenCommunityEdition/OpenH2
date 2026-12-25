#ifndef __CHEATS_H__
#define __CHEATS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* the skulls */
enum e_ice_cream_flavor
{
	_ice_cream_flavor_envy = 0,
	_ice_cream_flavor_grunt_birthday_party,
	_ice_cream_flavor_assassin,
	_ice_cream_flavor_thunderstorm,
	_ice_cream_flavor_famine,
	_ice_cream_flavor_iwhbyd,
	_ice_cream_flavor_blind,
	_ice_cream_flavor_ghost,
	_ice_cream_flavor_black_eye,
	_ice_cream_flavor_catch,
	_ice_cream_flavor_sputnik,
	_ice_cream_flavor_iron,
	_ice_cream_flavor_mythic,
	_ice_cream_flavor_angry,
	_ice_cream_flavor_whuppopotamus,
	k_ice_cream_flavor_count
};

/* ---------- forward declarations */

struct gamepad_state;

/* ---------- types */

struct cheat_globals
{
	bool deathless_player;
	bool valhalla;
	bool jetpack;
	bool infinite_ammo;
	bool bump_possession;
	bool super_jump;
	bool reflexive_damage_effects;
	bool medusa;
	bool omnipotent;
	bool controller_enabled;
	bool bottomless_clip;
	bool chevy;
};

/* ---------- prototypes */

bool ice_cream_flavor_available(long flavor);
void cheat_teleport_to_camera(void);
bool cheats_process_gamepad(long user_index, gamepad_state const *gamepad);
void cheats_initialize(void);
void cheats_dispose(void);
void cheats_initialize_for_new_map(void);
void cheats_dispose_from_old_map(void);
void cheats_load(void);
void cheat_all_weapons(void);
void cheat_all_powerups(void);
void cheat_all_vehicles(void);
void cheat_active_camouflage(bool enable);
void cheat_active_camouflage_by_user(long user_index, bool enable);
void cheat_drop_tag_name(char const *tag_name);
bool cheat_drop_tag(unsigned long group_tag, char const *tag_path, bool local);
void ice_cream_flavor_stock(long flavor);
void game_arcani_unlock_stylus(long unused_game_value_that_probably_represents_hs_ticks);
bool game_arcani_get_unlockability(void);

/* ---------- globals */

extern cheat_globals cheat;

#endif // __CHEATS_H__
