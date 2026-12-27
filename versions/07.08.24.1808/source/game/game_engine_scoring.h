#ifndef __GAME_ENGINE_SCORING_H__
#define __GAME_ENGINE_SCORING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_game_engine_scoring_type
{
	_game_engine_scoring_type_in_round = 0,
	_game_engine_scoring_type_end_game,
	k_game_engine_scoring_type_count
};

/* ---------- forward declarations */

struct s_game_engine_score_list;

/* ---------- prototypes */

void game_engine_scoring_initialize_for_new_round(void);
long game_engine_scoring_get_player_compound_rank(long player_index, long scoring_type, short excluded_team_index);
long game_engine_scoring_get_team_compound_rank(long team_index, long scoring_type);
void game_engine_scoring_update_leaders(void);
void game_engine_scoring_build_score_list(s_game_engine_score_list *out_list, long scoring_type, bool used_for_display);
void game_engine_scoring_update_leaders_make_dirty(void);
void game_engine_scoring_send_to_data_mine(void);
bool game_engine_scoring_update_leaders_is_dirty(void);

#endif // __GAME_ENGINE_SCORING_H__
