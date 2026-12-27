#ifndef __ACHIEVEMENT_LIST_H__
#define __ACHIEVEMENT_LIST_H__
#pragma once

/* The messages of the manager name this file, but not its constants: they are named after what the manager creates for each index.
   The number that Live knows an achievement by (h2v.spa.h in the messages) is the index + 1. */

/* ---------- constants */

enum e_achievement
{
	_achievement_level_01b = 0,
	_achievement_level_03a,
	_achievement_level_03b,
	_achievement_level_04a,
	_achievement_level_04b,
	_achievement_level_05a,
	_achievement_level_05b,
	_achievement_level_06a,
	_achievement_level_06b,
	_achievement_level_07a,
	_achievement_level_07b,
	_achievement_level_08a,
	_achievement_level_08b,
	_achievement_campaign_normal,
	_achievement_campaign_heroic,
	_achievement_campaign_legendary,
	_achievement_scarab,
	_achievement_silent_killer,
	_achievement_demon,
	_achievement_ape_shiv,
	_achievement_kill_sticky_grenade,
	_achievement_kill_sword_carrier,
	_achievement_carjacking,
	_achievement_all_multiplayer_maps,
	_achievement_all_multiplayer_variants,
	_achievement_multikill_2,
	_achievement_multikill_3,
	_achievement_multikill_4,
	_achievement_5_kills_in_a_row,
	_achievement_10_kills_in_a_row,
	_achievement_kill_sniper,
	_achievement_kill_collision,
	_achievement_kill_melee,
	_achievement_kill_stealth_melee,
	_achievement_sword_spree_ended,
	_achievement_killjoy,
	_achievement_kill_flying_vehicle,
	_achievement_decorated_soldier,
	_achievement_ninja,
	_achievement_viral_0,
	_achievement_viral_1,
	k_achievement_count
};

#endif // __ACHIEVEMENT_LIST_H__
