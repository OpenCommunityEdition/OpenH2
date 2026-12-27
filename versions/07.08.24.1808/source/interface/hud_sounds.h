#ifndef __HUD_SOUNDS_H__
#define __HUD_SOUNDS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* new_hud_sound_element_definition.type_flags */
enum e_hud_sound_flags
{
	_hud_sound_shield_recharging_bit = 0,
	_hud_sound_shield_damaged_bit,
	_hud_sound_shield_low_bit,
	_hud_sound_shield_empty_bit,
	_hud_sound_health_low_bit,
	_hud_sound_health_empty_bit,
	_hud_sound_health_minor_damage_bit,
	_hud_sound_health_major_damage_bit,
	_hud_sound_rocket_locking_bit,
	_hud_sound_rocket_locked_bit,
	k_hud_sound_flags_count
};

/* ---------- forward declarations */

struct tag_block;

/* ---------- prototypes */

void hud_play_sound(long user_index, long type_flags, tag_block *sounds, long *sound_handles, word *sound_flags);

#endif // __HUD_SOUNDS_H__
