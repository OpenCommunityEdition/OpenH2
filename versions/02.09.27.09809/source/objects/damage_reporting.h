#ifndef __DAMAGE_REPORTING_H__
#define __DAMAGE_REPORTING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#ifdef TAG_BUILD
#include "tag_files/tag_groups.h"
#endif

/* ---------- constants */

enum
{
	_damage_reporting_type_unknown = 0,
	_damage_reporting_type_falling_damage,
	_damage_reporting_type_collision_damage,
	_damage_reporting_type_melee,
	_damage_reporting_type_explosion,
	_damage_reporting_type_magnum_pistol,
	_damage_reporting_type_plasma_pistol,
	_damage_reporting_type_needler,
	_damage_reporting_type_smg,
	_damage_reporting_type_plasma_rifle,
	_damage_reporting_type_battle_rifle,
	_damage_reporting_type_carbine,
	_damage_reporting_type_shotgun,
	_damage_reporting_type_sniper_rifle,
	_damage_reporting_type_beam_rifle,
	_damage_reporting_type_rocket_launcher,
	_damage_reporting_type_flak_cannon,
	_damage_reporting_type_brute_shot,
	_damage_reporting_type_disintegrator,
	_damage_reporting_type_brute_plasma_rifle,
	_damage_reporting_type_energy_blade,
	_damage_reporting_type_frag_grenade,
	_damage_reporting_type_plasma_grenade,
	_damage_reporting_type_flag,
	_damage_reporting_type_bomb,
	_damage_reporting_type_bomb_explosion,
	_damage_reporting_type_ball,
	_damage_reporting_type_human_turret,
	_damage_reporting_type_plasma_turret,
	_damage_reporting_type_banshee,
	_damage_reporting_type_ghost,
	_damage_reporting_type_mongoose,
	_damage_reporting_type_scorpion,
	_damage_reporting_type_spectre_driver,
	_damage_reporting_type_spectre_gunner,
	_damage_reporting_type_warthog_driver,
	_damage_reporting_type_warthog_gunner,
	_damage_reporting_type_wraith,
	_damage_reporting_type_tank,
	_damage_reporting_type_sentinel_beam,
	_damage_reporting_type_sentinel_rpg,
	_damage_reporting_type_teleporter,
	k_damage_reporting_type_count
};

enum
{
	_damage_reporting_modifier_none = 0,
	_damage_reporting_modifier_headshot,
	_damage_reporting_modifier_silent_melee_or_attached_damage,
	_damage_reporting_modifier_collision_damage,
	k_damage_reporting_modifier_count
};

/* ---------- types */

union s_damage_reporting_info
{
	struct
	{
		byte type : 6;
		byte modifier : 2;
	};
	byte info;
};

/* ---------- prototypes */

void damage_reporting_get_description(unsigned char damage_reporting_info, char *buffer, long buffer_size);

/* ---------- inlines */

inline byte damage_reporting_info_build(byte type, byte modifier)
{
	s_damage_reporting_info damage_reporting_info;

	damage_reporting_info.type = type;
	damage_reporting_info.modifier = modifier;

	return damage_reporting_info.info;
}

/* ---------- inline code */

inline byte damage_reporting_info_get_type(byte damage_reporting_info)
{
	return ((s_damage_reporting_info const *)&damage_reporting_info)->type;
}

inline byte damage_reporting_info_get_modifier(byte damage_reporting_info)
{
	return ((s_damage_reporting_info const *)&damage_reporting_info)->modifier;
}

#ifdef TAG_BUILD
/* ---------- tag definitions */

extern enum_definition damage_reporting_type_enum;
#endif

#endif // __DAMAGE_REPORTING_H__
