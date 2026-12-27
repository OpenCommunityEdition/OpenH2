#ifndef __SIMULATION_GAME_INTERFACE_H__
#define __SIMULATION_GAME_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_simulation_type_collection;
struct player_action;
struct s_aim_assist_targeting_result;
struct s_player_motion;
struct s_player_predicted_aim_assist;
struct s_player_prediction;
struct s_simulation_view_telemetry_data;
struct unit_control_data;

/* ---------- prototypes */

void simulation_game_build_predicted_aim_assist(s_aim_assist_targeting_result const *aim_assist_targeting, s_player_predicted_aim_assist *predicted_aim_assist);
void simulation_game_reconstruct_predicted_aim_assist(s_player_predicted_aim_assist const *predicted_aim_assist, s_aim_assist_targeting_result *aim_assist_targeting);
inline long simulation_calculate_transmission_period(real relevance, real max_relevance, real min_relevance, long min_period, long max_period);
void simulation_game_register_types(c_simulation_type_collection *type_collection, long *entity_type_count, long *event_type_count);
void simulation_game_build_motion_data_from_control(unit_control_data const *control, long unit_index, s_player_motion *motion);
void simulation_game_reconstruct_simulated_control(s_player_motion const *motion, unit_control_data *control);
void simulation_game_build_motion_data_from_action(player_action const *action, long unit_index, s_player_motion *motion);
void simulation_game_reconstruct_simulated_action(s_player_motion const *motion, player_action *action);
bool simulation_game_build_player_prediction(long player_index, s_player_prediction *player_prediction);
void simulation_game_calculate_control_relevance(long unit_index, s_simulation_view_telemetry_data const *telemetry_data, real *relevance, long *transmission_period);
void simulation_game_process_player_prediction(long player_index, s_player_prediction const *player_prediction);

/* ---------- inline functions */

inline long simulation_calculate_transmission_period(
	real relevance,
	real max_relevance,
	real min_relevance,
	long min_period,
	long max_period)
{
	long period;

	if (relevance >= max_relevance)
	{
		period = min_period;
	}
	else if (relevance <= min_relevance)
	{
		period = max_period;
	}
	else
	{
		period = (long)(max_period - (relevance - min_relevance) / (max_relevance - min_relevance) * (max_period - min_period));
	}

	return period;
}

#endif // __SIMULATION_GAME_INTERFACE_H__
