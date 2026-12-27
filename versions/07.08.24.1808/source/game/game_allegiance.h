#ifndef __GAME_ALLEGIANCE_H__
#define __GAME_ALLEGIANCE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"

/* ---------- constants */

enum
{
	_allegiance_incident_accident = 0,
	_allegiance_incident_betrayal,
	_allegiance_incident_forgive
};

/* ---------- prototypes */

bool game_team_is_enemy(short our_team, short other_team);
bool game_team_is_ally(short our_team, short other_team);
void game_allegiance_provoke(short aggressor_team_index, short victim_team_index);
bool game_team_is_traitor(short our_team, short other_team);
void game_allegiance_create(short team1_index, bool team1_suspicious, short team2_index, bool team2_suspicious, short incident_threshold, short incident_decay_time);
bool game_allegiance_remove(short team1_index, short team2_index);
bool game_allegiance_incident(short aggressor_team_index, short victim_team_index, short type);
void game_allegiance_initialize(void);
void game_allegiance_dispose(void);
void game_allegiance_initialize_for_new_map(void);
void game_allegiance_dispose_from_old_map(void);
void game_allegiance_update(void);
bool game_team_ally_status_changed(short our_team_index, short other_team_index);
short game_allegiance_get_incidents(short our_team_index, short other_team_index, short *incident_threshold);
void game_allegiance_notify_change(short aggressor_team_index, short victim_team_index);

/* ---------- globals */

extern char const *global_campaign_team_names[k_campaign_team_count];

#endif // __GAME_ALLEGIANCE_H__
