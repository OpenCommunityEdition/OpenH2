/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cseries/sort.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_scoring.h"
#include "game/game_engine_util.h"
#include "game/game_statborg.h"
#include "game/players.h"
#include "memory/data.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\game\\game_engine_scoring.cpp"

enum e_game_engine_rank_compare_key
{
	_game_engine_rank_compare_key_left_game = 0,
	_game_engine_rank_compare_key_connecting_to_game,
	_game_engine_rank_compare_key_out_of_lives,
	_game_engine_rank_compare_key_observer,
	_game_engine_rank_compare_key_rounds_won,
	_game_engine_rank_compare_key_round_score,
	_game_engine_rank_compare_key_total_score,
	_game_engine_rank_compare_key_kills,
	_game_engine_rank_compare_key_deaths,
	_game_engine_rank_compare_key_assists,
	_game_engine_rank_compare_key_team_active,
	_game_engine_rank_compare_key_team_out_of_lives,
	_game_engine_rank_compare_key_team_rounds_won,
	_game_engine_rank_compare_key_team_round_score,
	_game_engine_rank_compare_key_team_total_score,
	_game_engine_rank_compare_key_team_kills,
	_game_engine_rank_compare_key_team_deaths,
	_game_engine_rank_compare_key_team_assists,
	_game_engine_rank_compare_key_team_index,
	k_game_engine_rank_compare_key_count
};

/* ---------- types */

struct s_game_engine_scoring_context
{
	char const *key_set;
	bool building_list_for_display;
};

/* ---------- prototypes */

static long game_engine_scoring_compare_players_by_key_set(long player_index_a, long player_index_b, char const *key_set, bool building_list_for_display);
static long game_engine_scoring_compare_players_by_key(long player_index_a, long player_index_b, char key, bool building_list_for_display);
static long game_engine_scoring_compare_teams_by_key(long team_index_a, long team_index_b, char key, bool building_list_for_display);
static long game_engine_scoring_compare_teams_by_key_set(long team_index_a, long team_index_b, char const *key_set, bool building_list_for_display);
static char const *game_engine_scoring_get_key_set_from_scoring_type(long scoring_type);
static bool game_engine_scoring_sort_players_compare_function(long player_index_a, long player_index_b, void const *compare_data);
static bool game_engine_scoring_sort_teams_compare_function(short team_index_a, short team_index_b, void const *compare_data);
static long game_engine_scoring_build_player_compound_rank_from_score_list(long player_index, s_game_engine_score_list *list, long scoring_type);
static long game_engine_scoring_build_team_compound_rank_from_score_list(long team_index, s_game_engine_score_list *list, long scoring_type);
static void game_engine_scoring_update_leaders_internal(s_game_engine_score_list *old_list, s_game_engine_score_list *new_list);
static long game_engine_scoring_get_player_compound_rank_from_score_list(long player_index, s_game_engine_score_list *list);
static long game_engine_scoring_get_team_compound_rank_from_score_list(long team_index, s_game_engine_score_list *list);

/* ---------- public code */

void game_engine_scoring_initialize_for_new_round(void)
{
	csmemset(&game_engine_globals->round_scoring_list, 0, sizeof(game_engine_globals->round_scoring_list));
}

long game_engine_scoring_get_player_compound_rank(long player_index, long scoring_type, short excluded_team_index)
{
	long players_ahead = 0;
	long players_tied = 0;
	char const *key_set = game_engine_scoring_get_key_set_from_scoring_type(scoring_type);
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		if (player_index != player_iterator.get_index() && player_iterator.get_datum()->configuration.team_index != excluded_team_index)
		{
			long compare_result = game_engine_scoring_compare_players_by_key_set(player_index, player_iterator.get_index(), key_set, false);
			if (compare_result > 0)
			{
				players_ahead++;
			}
			else if (compare_result == 0)
			{
				players_tied++;
			}
		}
	}

	return (players_tied > 0) + 2 * players_ahead;
}

long game_engine_scoring_get_team_compound_rank(long team_index, long scoring_type)
{
	long teams_ahead = 0;
	long teams_tied = 0;
	char const *key_set = game_engine_scoring_get_key_set_from_scoring_type(scoring_type);
	long team_num;

	for (team_num = 0; team_num < k_multiplayer_team_count; team_num++)
	{
		if (team_index != team_num)
		{
			long compare_result = game_engine_scoring_compare_teams_by_key_set(team_index, team_num, key_set, false);
			if (compare_result > 0)
			{
				teams_ahead++;
			}
			else if (compare_result == 0)
			{
				teams_tied++;
			}
		}
	}

	return (teams_tied > 0) + 2 * teams_ahead;
}

void game_engine_scoring_build_score_list(s_game_engine_score_list *out_list, long scoring_type, bool used_for_display)
{
	char const *key_set = game_engine_scoring_get_key_set_from_scoring_type(scoring_type);

	out_list->player_count = 0;
	out_list->team_count = 0;

	{
		c_data_iterator<player_datum> player_iterator;
		s_game_engine_scoring_context context;
		long player_num;

		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			out_list->player_indices[out_list->player_count++] = player_iterator.get_index();
		}

		context.key_set = key_set;
		context.building_list_for_display = used_for_display;
		qsort_4byte(out_list->player_indices, out_list->player_count, game_engine_scoring_sort_players_compare_function, &context);

		for (player_num = 0; player_num < out_list->player_count; player_num++)
		{
			out_list->player_compound_ranks[player_num] = (char)game_engine_scoring_build_player_compound_rank_from_score_list(out_list->player_indices[player_num], out_list, scoring_type);
		}
	}

	if (game_engine_has_teams())
	{
		s_game_engine_scoring_context context;
		long team_index;

		for (team_index = 0; team_index < k_multiplayer_team_count; team_index++)
		{
			if (game_engine_is_team_ever_active(team_index))
			{
				out_list->team_indices[out_list->team_count++] = (short)team_index;
			}
		}

		context.key_set = key_set;
		context.building_list_for_display = used_for_display;
		qsort_2byte(out_list->team_indices, out_list->team_count, game_engine_scoring_sort_teams_compare_function, &context);

		for (team_index = 0; team_index < out_list->team_count; team_index++)
		{
			out_list->team_compound_ranks[team_index] = (char)game_engine_scoring_build_team_compound_rank_from_score_list(out_list->team_indices[team_index], out_list, scoring_type);
		}
	}
}

void game_engine_scoring_update_leaders_make_dirty(void)
{
	SET_FLAG(game_engine_globals->flags, _game_engine_scoring_update_leaders_dirty_bit, true);
}

bool game_engine_scoring_update_leaders_is_dirty(void)
{
	return TEST_FLAG(game_engine_globals->flags, _game_engine_scoring_update_leaders_dirty_bit);
}

void game_engine_scoring_update_leaders(void)
{
	match_assert(THIS_FILE, 272, !game_is_predicted());

	if (game_engine_in_round() && TEST_FLAG(game_engine_globals->flags, _game_engine_scoring_update_leaders_dirty_bit))
	{
		s_game_engine_score_list new_list;

		game_engine_scoring_build_score_list(&new_list, _game_engine_scoring_type_in_round, false);
		game_engine_scoring_update_leaders_internal(&game_engine_globals->round_scoring_list, &new_list);
		csmemcpy(&game_engine_globals->round_scoring_list, &new_list, sizeof(game_engine_globals->round_scoring_list));
		SET_FLAG(game_engine_globals->flags, _game_engine_scoring_update_leaders_dirty_bit, false);
	}
}

void game_engine_scoring_send_to_data_mine(void)
{
	s_game_engine_score_list score_list;

	game_engine_scoring_build_score_list(&score_list, _game_engine_scoring_type_end_game, false);
	data_mine_insert_multiplayer_statistics(score_list.player_indices, score_list.player_count);
}

/* ---------- private code */

static long game_engine_scoring_compare_players_by_key_set(long player_index_a, long player_index_b, char const *key_set, bool building_list_for_display)
{
	long key_set_index = 0;
	long compare_result = 0;

	while (key_set[key_set_index] != NONE)
	{
		compare_result = game_engine_scoring_compare_players_by_key(player_index_a, player_index_b, key_set[key_set_index], building_list_for_display);
		if (compare_result != 0)
		{
			break;
		}
		key_set_index++;
	}

	return compare_result;
}

static long game_engine_scoring_compare_players_by_key(long player_index_a, long player_index_b, char key, bool building_list_for_display)
{
	c_game_statborg *statborg = game_engine_get_statborg();
	player_datum *player_a = player_get(player_index_a);
	player_datum *player_b = player_get(player_index_b);
	long compare_result = 0;

	switch (key)
	{
	case _game_engine_rank_compare_key_left_game:
		if (!game_engine_has_teams())
		{
			compare_result = !TEST_FLAG(player_b->flags, _player_left_game_bit) - !TEST_FLAG(player_a->flags, _player_left_game_bit);
		}
		break;
	case _game_engine_rank_compare_key_connecting_to_game:
		compare_result = TEST_FLAG(player_b->flags, _player_active_in_game_bit) - TEST_FLAG(player_a->flags, _player_active_in_game_bit);
		break;
	case _game_engine_rank_compare_key_out_of_lives:
		compare_result = !game_engine_player_is_out_of_lives(player_index_b) - !game_engine_player_is_out_of_lives(player_index_a);
		break;
	case _game_engine_rank_compare_key_observer:
		compare_result = (player_b->configuration.team_index != NONE) - (player_a->configuration.team_index != NONE);
		break;
	case _game_engine_rank_compare_key_rounds_won:
		compare_result = statborg->get_player_stat(player_index_b, _statborg_entry_rounds_won) - statborg->get_player_stat(player_index_a, _statborg_entry_rounds_won);
		break;
	case _game_engine_rank_compare_key_round_score:
		compare_result = statborg->get_player_stat(player_index_b, _statborg_entry_round_score) - statborg->get_player_stat(player_index_a, _statborg_entry_round_score);
		break;
	case _game_engine_rank_compare_key_total_score:
		compare_result = (statborg->get_player_stat(player_index_b, _statborg_entry_total_score) + statborg->get_player_stat(player_index_b, _statborg_entry_round_score)) -
			(statborg->get_player_stat(player_index_a, _statborg_entry_total_score) + statborg->get_player_stat(player_index_a, _statborg_entry_round_score));
		break;
	case _game_engine_rank_compare_key_kills:
		compare_result = statborg->get_player_stat(player_index_b, _statborg_entry_kills) - statborg->get_player_stat(player_index_a, _statborg_entry_kills);
		break;
	case _game_engine_rank_compare_key_deaths:
		compare_result = statborg->get_player_stat(player_index_a, _statborg_entry_deaths) - statborg->get_player_stat(player_index_b, _statborg_entry_deaths);
		break;
	case _game_engine_rank_compare_key_assists:
		compare_result = statborg->get_player_stat(player_index_b, _statborg_entry_assists) - statborg->get_player_stat(player_index_a, _statborg_entry_assists);
		break;
	case _game_engine_rank_compare_key_team_active:
	case _game_engine_rank_compare_key_team_out_of_lives:
	case _game_engine_rank_compare_key_team_rounds_won:
	case _game_engine_rank_compare_key_team_round_score:
	case _game_engine_rank_compare_key_team_total_score:
	case _game_engine_rank_compare_key_team_kills:
	case _game_engine_rank_compare_key_team_deaths:
	case _game_engine_rank_compare_key_team_assists:
	case _game_engine_rank_compare_key_team_index:
		compare_result = game_engine_scoring_compare_teams_by_key(player_a->configuration.team_index, player_b->configuration.team_index, key, building_list_for_display);
		break;
	}

	return compare_result;
}

static long game_engine_scoring_compare_teams_by_key(long team_index_a, long team_index_b, char key, bool building_list_for_display)
{
	c_game_statborg *statborg = game_engine_get_statborg();
	long compare_result = 0;

	if (team_index_a != NONE && team_index_b != NONE && game_engine_has_teams() && team_index_a != team_index_b)
	{
		switch (key)
		{
		case _game_engine_rank_compare_key_team_active:
			compare_result = (game_engine_is_team_active(team_index_b) ? 1 : 0) - (game_engine_is_team_active(team_index_a) ? 1 : 0);
			break;
		case _game_engine_rank_compare_key_team_out_of_lives:
			compare_result = !game_engine_team_is_out_of_lives(team_index_b) - !game_engine_team_is_out_of_lives(team_index_a);
			break;
		case _game_engine_rank_compare_key_team_rounds_won:
			compare_result = statborg->get_team_stat(team_index_b, _statborg_entry_rounds_won) - statborg->get_team_stat(team_index_a, _statborg_entry_rounds_won);
			break;
		case _game_engine_rank_compare_key_team_round_score:
			compare_result = statborg->get_team_stat(team_index_b, _statborg_entry_round_score) - statborg->get_team_stat(team_index_a, _statborg_entry_round_score);
			break;
		case _game_engine_rank_compare_key_team_total_score:
			compare_result = (statborg->get_team_stat(team_index_b, _statborg_entry_total_score) + statborg->get_team_stat(team_index_b, _statborg_entry_round_score)) -
				(statborg->get_team_stat(team_index_a, _statborg_entry_total_score) + statborg->get_team_stat(team_index_a, _statborg_entry_round_score));
			break;
		case _game_engine_rank_compare_key_team_kills:
			compare_result = statborg->get_team_stat(team_index_b, _statborg_entry_kills) - statborg->get_team_stat(team_index_a, _statborg_entry_kills);
			break;
		case _game_engine_rank_compare_key_team_deaths:
			compare_result = statborg->get_team_stat(team_index_a, _statborg_entry_deaths) - statborg->get_team_stat(team_index_b, _statborg_entry_deaths);
			break;
		case _game_engine_rank_compare_key_team_assists:
			compare_result = statborg->get_team_stat(team_index_b, _statborg_entry_assists) - statborg->get_team_stat(team_index_a, _statborg_entry_assists);
			break;
		case _game_engine_rank_compare_key_team_index:
			if (building_list_for_display)
			{
				compare_result = team_index_a - team_index_b;
			}
			break;
		}
	}

	return compare_result;
}

static long game_engine_scoring_compare_teams_by_key_set(long team_index_a, long team_index_b, char const *key_set, bool building_list_for_display)
{
	long key_set_index = 0;
	long compare_result = 0;

	while (key_set[key_set_index] != NONE)
	{
		compare_result = game_engine_scoring_compare_teams_by_key(team_index_a, team_index_b, key_set[key_set_index], building_list_for_display);
		if (compare_result != 0)
		{
			break;
		}
		key_set_index++;
	}

	return compare_result;
}

static char const *game_engine_scoring_get_key_set_from_scoring_type(long scoring_type)
{
	static char const in_round_set[] =
	{
		_game_engine_rank_compare_key_left_game,
		_game_engine_rank_compare_key_connecting_to_game,
		_game_engine_rank_compare_key_out_of_lives,
		_game_engine_rank_compare_key_observer,
		_game_engine_rank_compare_key_team_active,
		_game_engine_rank_compare_key_team_round_score,
		_game_engine_rank_compare_key_team_index,
		_game_engine_rank_compare_key_round_score,
		NONE
	};
	static char const end_game_set_tie_resolution[] =
	{
		_game_engine_rank_compare_key_left_game,
		_game_engine_rank_compare_key_connecting_to_game,
		_game_engine_rank_compare_key_out_of_lives,
		_game_engine_rank_compare_key_observer,
		_game_engine_rank_compare_key_team_active,
		_game_engine_rank_compare_key_team_rounds_won,
		_game_engine_rank_compare_key_team_total_score,
		_game_engine_rank_compare_key_team_kills,
		_game_engine_rank_compare_key_team_deaths,
		_game_engine_rank_compare_key_team_assists,
		_game_engine_rank_compare_key_team_index,
		_game_engine_rank_compare_key_rounds_won,
		_game_engine_rank_compare_key_total_score,
		_game_engine_rank_compare_key_kills,
		_game_engine_rank_compare_key_deaths,
		_game_engine_rank_compare_key_assists,
		NONE
	};
	static char const end_game_set_no_tie_resolution[] =
	{
		_game_engine_rank_compare_key_left_game,
		_game_engine_rank_compare_key_connecting_to_game,
		_game_engine_rank_compare_key_out_of_lives,
		_game_engine_rank_compare_key_observer,
		_game_engine_rank_compare_key_team_active,
		_game_engine_rank_compare_key_team_rounds_won,
		_game_engine_rank_compare_key_team_total_score,
		_game_engine_rank_compare_key_team_index,
		_game_engine_rank_compare_key_rounds_won,
		_game_engine_rank_compare_key_total_score,
		NONE
	};
	static char const invalid_set[] =
	{
		NONE
	};
	char const *result;

	switch (scoring_type)
	{
	case _game_engine_scoring_type_in_round:
		result = in_round_set;
		break;
	case _game_engine_scoring_type_end_game:
		result = current_game_variant()->game_engine_flags.test(_game_engine_tie_resolution_bit) ? end_game_set_tie_resolution : end_game_set_no_tie_resolution;
		break;
	default:
		result = invalid_set;
		break;
	}

	return result;
}

static bool game_engine_scoring_sort_players_compare_function(long player_index_a, long player_index_b, void const *compare_data)
{
	match_assert(THIS_FILE, 577, current_game_engine()!=NULL);

	s_game_engine_scoring_context const *context = (s_game_engine_scoring_context const *)compare_data;
	long compare_result = game_engine_scoring_compare_players_by_key_set(player_index_a, player_index_b, context->key_set, context->building_list_for_display);

	return compare_result > 0;
}

static bool game_engine_scoring_sort_teams_compare_function(short team_index_a, short team_index_b, void const *compare_data)
{
	match_assert(THIS_FILE, 590, current_game_engine()!=NULL);

	s_game_engine_scoring_context const *context = (s_game_engine_scoring_context const *)compare_data;
	long compare_result = game_engine_scoring_compare_teams_by_key_set(team_index_a, team_index_b, context->key_set, context->building_list_for_display);

	return compare_result > 0;
}

static long game_engine_scoring_build_player_compound_rank_from_score_list(long player_index, s_game_engine_score_list *list, long scoring_type)
{
	long players_ahead = 0;
	long players_tied = 0;
	char const *key_set = game_engine_scoring_get_key_set_from_scoring_type(scoring_type);
	long player_num;

	for (player_num = 0; player_num < list->player_count; player_num++)
	{
		if (player_index == list->player_indices[player_num])
		{
			// never ranked against itself
		}
		else
		{
			long compare_result = game_engine_scoring_compare_players_by_key_set(player_index, list->player_indices[player_num], key_set, false);
			if (compare_result > 0)
			{
				players_ahead++;
			}
			else if (compare_result == 0)
			{
				players_tied++;
			}
			else
			{
				break;
			}
		}
	}

	return (players_tied > 0) + 2 * players_ahead;
}

static long game_engine_scoring_build_team_compound_rank_from_score_list(long team_index, s_game_engine_score_list *list, long scoring_type)
{
	long teams_ahead = 0;
	long teams_tied = 0;
	char const *key_set = game_engine_scoring_get_key_set_from_scoring_type(scoring_type);
	long team_num;

	for (team_num = 0; team_num < list->team_count; team_num++)
	{
		if (team_index == list->team_indices[team_num])
		{
			// never ranked against itself
		}
		else
		{
			long compare_result = game_engine_scoring_compare_teams_by_key_set(team_index, list->team_indices[team_num], key_set, false);
			if (compare_result > 0)
			{
				teams_ahead++;
			}
			else if (compare_result == 0)
			{
				teams_tied++;
			}
			else
			{
				break;
			}
		}
	}

	return (teams_tied > 0) + 2 * teams_ahead;
}

static void game_engine_scoring_update_leaders_internal(s_game_engine_score_list *old_list, s_game_engine_score_list *new_list)
{
	bool teams = game_engine_has_teams();

	{
		long entry_count = teams ? old_list->team_count : old_list->player_count;

		for (long entry_num = 0; entry_num < entry_count; entry_num++)
		{
			char old_entry_compound_rank = teams ? old_list->team_compound_ranks[entry_num] : old_list->player_compound_ranks[entry_num];
			if (old_entry_compound_rank / 2 > 0)
			{
				break;
			}

			char new_entry_compound_rank = (char)(teams ?
				game_engine_scoring_get_team_compound_rank_from_score_list(old_list->team_indices[entry_num], new_list) :
				game_engine_scoring_get_player_compound_rank_from_score_list(old_list->player_indices[entry_num], new_list));
			bool was_tied_for_first = old_entry_compound_rank & 1;
			if (new_entry_compound_rank == NONE)
			{
				// no longer in the list
			}
			else
			{
				long event_index = NONE;
				bool in_first = new_entry_compound_rank < 2;
				bool tied_for_first = in_first && new_entry_compound_rank == 1;
				if (in_first)
				{
					if (was_tied_for_first && !tied_for_first)
					{
						event_index = teams ? _game_engine_general_event_gained_team_lead : _game_engine_general_event_gained_lead;
					}
				}
				else
				{
					event_index = teams ? _game_engine_general_event_lost_team_lead : _game_engine_general_event_lost_lead;
				}

				if (event_index != NONE)
				{
					s_game_engine_event_data event_data;

					game_engine_initialize_event(_game_engine_event_type_general, event_index, &event_data);
					if (teams)
					{
						event_data.cause_team_index = old_list->team_indices[entry_num];
					}
					else
					{
						event_data.cause_player_index = old_list->player_indices[entry_num];
					}
					game_engine_send_event(&event_data);
				}
			}
		}
	}

	{
		long entry_count = teams ? new_list->team_count : new_list->player_count;

		for (long entry_num = 0; entry_num < entry_count; entry_num++)
		{
			long entry_compound_rank = teams ? new_list->team_compound_ranks[entry_num] : new_list->player_compound_ranks[entry_num];
			if (entry_compound_rank >= 2)
			{
				break;
			}

			char old_compound_rank = (char)(teams ?
				game_engine_scoring_get_team_compound_rank_from_score_list(new_list->team_indices[entry_num], old_list) :
				game_engine_scoring_get_player_compound_rank_from_score_list(new_list->player_indices[entry_num], old_list));
			if (old_compound_rank == NONE)
			{
				// was not in the list
			}
			else
			{
				bool tied_for_first = entry_compound_rank == 1;
				bool was_in_first = old_compound_rank < 2;
				long event_index = NONE;
				if (was_in_first)
				{
					// already in the lead
				}
				else if (tied_for_first)
				{
					if (current_game_variant()->game_engine_index != _game_engine_type_oddball &&
						current_game_variant()->game_engine_index != _game_engine_type_king &&
						current_game_variant()->game_engine_index != _game_engine_type_territories)
					{
						event_index = teams ? _game_engine_general_event_tied_team_leader : _game_engine_general_event_tied_leader;
					}
				}
				else
				{
					event_index = teams ? _game_engine_general_event_gained_team_lead : _game_engine_general_event_gained_lead;
				}

				if (event_index != NONE)
				{
					s_game_engine_event_data event_data;

					game_engine_initialize_event(_game_engine_event_type_general, event_index, &event_data);
					if (teams)
					{
						event_data.cause_team_index = new_list->team_indices[entry_num];
					}
					else
					{
						event_data.cause_player_index = new_list->player_indices[entry_num];
					}
					game_engine_send_event(&event_data);
				}
			}
		}
	}
}

static long game_engine_scoring_get_player_compound_rank_from_score_list(long player_index, s_game_engine_score_list *list)
{
	long result = NONE;
	long player_num;

	for (player_num = 0; player_num < k_maximum_players; player_num++)
	{
		if (player_index == list->player_indices[player_num])
		{
			result = list->player_compound_ranks[player_num];
			break;
		}
	}

	return result;
}

static long game_engine_scoring_get_team_compound_rank_from_score_list(long team_index, s_game_engine_score_list *list)
{
	long result = NONE;
	long team_num;

	for (team_num = 0; team_num < k_multiplayer_team_count; team_num++)
	{
		if (team_index == list->team_indices[team_num])
		{
			result = list->team_compound_ranks[team_num];
			break;
		}
	}

	return result;
}
