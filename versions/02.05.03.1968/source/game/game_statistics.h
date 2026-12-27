#ifndef __GAME_STATISTICS_H__
#define __GAME_STATISTICS_H__
#pragma once

/* ---------- types */

struct slayer_statistics
{
	short ignored;
};

struct ctf_statistics
{
	short flag_grabs;
	short flag_returns;
	short flag_scores;
};

struct oddball_statistics
{
	short time_with_the_ball;
	short ball_carrier_kills;
	short kills_as_ball_carrier;
};

struct king_statistics
{
	short time_on_hill;
};

struct race_statistics
{
	short last_lap_time;
	short laps;
	short best_lap_time;
};

union multiplayer_statistics
{
	slayer_statistics slayer_statistics;
	ctf_statistics ctf_statistics;
	oddball_statistics oddball_statistics;
	king_statistics king_statistics;
	race_statistics race_statistics;
};

struct game_statistics
{
	short sort_key;
	short games_played;
	short games_won;
	short kills_in_a_row;
	short multiple_kills;
	short last_kill_time;
	short kills[4];
	short assists[4];
	short friendly_fire_kills;
	short deaths;
	short suicides;
	long shots_fired;
	long shots_hit;
	long seconds_online;
	short killed_teammate_since_last_death;
	short custom_data_size;
	multiplayer_statistics multiplayer_statistics;
};

/* ---------- prototypes/GAME_STATISTICS.CPP */

void game_statistics_start(void);
void game_statistics_stop(short winning_team_index);
void game_statistics_record_damage(long object_index, real damage, long owner_player_index, long owner_object_index, short owner_team_index);
void game_statistics_record_kill(long object_index, long owner_player_index, long owner_object_index, short owner_team_index);

#endif // __GAME_STATISTICS_H__
