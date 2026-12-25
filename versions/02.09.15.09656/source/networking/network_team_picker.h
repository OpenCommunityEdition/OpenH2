#ifndef __NETWORK_TEAM_PICKER_H__
#define __NETWORK_TEAM_PICKER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

namespace network_team_picker
{
	bool can_pick_teams(
		long in_team_count,
		long in_maximum_team_size,
		bool in_big_squad_restrictions_enabled,
		long in_minimum_big_squad_size,
		long in_maximum_big_squad_size,
		bool in_keep_squads_together,
		long in_player_count,
		long const *in_player_squads,
		long *out_minimum_team_imbalance);
	bool can_add_squad(
		long in_squad_size_to_add,
		long in_team_count,
		long in_maximum_team_size,
		bool in_big_squad_restrictions_enabled,
		long in_minimum_big_squad_size,
		long in_maximum_big_squad_size,
		bool in_keep_squads_together,
		long in_maximum_allowable_team_imbalance,
		long in_player_count,
		long *in_player_squads);
	bool pick_teams(
		long in_team_count,
		long in_maximum_team_size,
		bool in_big_squad_restrictions_enabled,
		long in_minimum_big_squad_size,
		long in_maximum_big_squad_size,
		bool in_keep_squads_together,
		long player_count,
		long const *in_player_squads,
		long const *in_player_skills,
		bool in_improve_teams,
		long *out_player_teams);
}

#endif // __NETWORK_TEAM_PICKER_H__
