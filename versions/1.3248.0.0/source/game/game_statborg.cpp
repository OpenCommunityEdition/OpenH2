#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_engine_scoring.h"
#include "game/game_engine_util.h"
#include "game/game_grief.h"
#include "game/game_results.h"
#include "game/game_statborg.h"
#include "game/game_time.h"
#include "game/players.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage_reporting.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_statborg.h"
#include "text/unicode.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_statborg.cpp"

enum
{
	k_stat_minimum_value = -30000,
	k_stat_maximum_value = 30000
};

/* ---------- structures */

class c_game_engine;

/* ---------- globals */

bool game_engine_debug_statborg;

static char const *game_engine_type_names[k_number_of_game_engine_types] =
{
	"none",
	"ctf",
	"slayer",
	"oddball",
	"king",
	"race",
	"headhunter",
	"juggernaut",
	"territories",
	"assault",
	"stub"
};

/* ---------- public code */

/* the name is a guess, nothing calls it */

c_game_statborg::c_game_statborg()
{
	csmemset(this, 0, sizeof(*this));
}

void c_game_statborg::build_statborg_update(unsigned long *update_mask, long state_data_size, void *state_data)
{
	s_simulation_game_statborg_state_data *statborg_state = (s_simulation_game_statborg_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	for (long player_index = 0; player_index < k_maximum_multiplayer_players; player_index++)
	{
		s_game_statborg_player_stats *player_stats = &m_player_stats[player_index];

		if (TEST_BIT(*update_mask, player_index + _simulation_game_statborg_update_first_player_bit))
		{
			long stat_index;
			bool unchanged = true;

			for (stat_index = 0; stat_index < k_statborg_entry_total_stat_count; stat_index++)
			{
				if (statborg_state->player_data[player_index].stats[stat_index] != player_stats->stats[stat_index])
				{
					statborg_state->player_data[player_index].stats[stat_index] = player_stats->stats[stat_index];
					unchanged = false;
				}
			}

			SET_BIT(actual_update_mask, player_index + _simulation_game_statborg_update_first_player_bit, !unchanged);
		}
	}

	for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		s_game_statborg_team_stats *team_stats = &m_team_stats[team_index];

		if (TEST_BIT(*update_mask, team_index + _simulation_game_statborg_update_first_team_bit))
		{
			long stat_index;
			bool unchanged = true;

			for (stat_index = 0; stat_index < k_statborg_entry_total_stat_count; stat_index++)
			{
				if (statborg_state->team_data[team_index].stats[stat_index] != team_stats->stats[stat_index])
				{
					statborg_state->team_data[team_index].stats[stat_index] = team_stats->stats[stat_index];
					unchanged = false;
				}
			}

			SET_BIT(actual_update_mask, team_index + _simulation_game_statborg_update_first_team_bit, !unchanged);
		}
	}

	*update_mask = actual_update_mask;
}

bool c_game_statborg::apply_statborg_update(unsigned long update_mask, long state_data_size, void const *state_data)
{
	s_simulation_game_statborg_state_data const *statborg_state = (s_simulation_game_statborg_state_data const *)state_data;

	for (long player_index = 0; player_index < k_maximum_multiplayer_players; player_index++)
	{
		s_game_statborg_player_stats *player_stats = &m_player_stats[player_index];

		if (TEST_BIT(update_mask, player_index + _simulation_game_statborg_update_first_player_bit))
		{
			for (long statistic = 0; statistic < k_statborg_entry_total_stat_count; statistic++)
			{
				if (statistic == _statborg_entry_betrayals || statistic == _statborg_entry_friendly_assists)
				{
					long difference = statborg_state->player_data[player_index].stats[statistic] - player_stats->stats[statistic];

					if (difference > 0 && datum_try_and_get_absolute(player_data, player_index))
					{
						long actual_player_index = player_index_from_absolute_player_index(player_index);

						if (actual_player_index != NONE)
						{
							player_datum *player = player_try_and_get(actual_player_index);

							if (player && player->user_index != NONE)
							{
								while (difference--)
								{
									if (statistic == _statborg_entry_friendly_assists)
									{
										game_grief_record_betrayal_assist(actual_player_index);
									}
									else
									{
										game_grief_record_betrayal(actual_player_index);
									}
								}
							}
						}
					}
				}

				player_stats->stats[statistic] = statborg_state->player_data[player_index].stats[statistic];
			}
		}
	}

	for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		s_game_statborg_team_stats *team_stats = &m_team_stats[team_index];

		if (TEST_BIT(update_mask, team_index + _simulation_game_statborg_update_first_team_bit))
		{
			for (long statistic = 0; statistic < k_statborg_entry_total_stat_count; statistic++)
			{
				team_stats->stats[statistic] = statborg_state->team_data[team_index].stats[statistic];
			}
		}
	}

	return true;
}

void c_game_statborg::reset_player_stat(long player_index, long statistic)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 313, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);
	match_assert(THIS_FILE, 314, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	m_player_stats[absolute_player_index].stats[statistic] = 0;
	simulation_action_game_statborg_update(FLAG(absolute_player_index + _simulation_game_statborg_update_first_player_bit));
}

void c_game_statborg::player_stat_max_candidate(long player_index, long statistic, short new_max, bool propagate_to_teams)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 328, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);
	match_assert(THIS_FILE, 329, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	new_max = PIN(new_max, k_stat_minimum_value, k_stat_maximum_value);
	if (m_player_stats[absolute_player_index].stats[statistic] < new_max)
	{
		m_player_stats[absolute_player_index].stats[statistic] = new_max;
		simulation_action_game_statborg_update(FLAG(absolute_player_index + _simulation_game_statborg_update_first_player_bit));
	}

	if (propagate_to_teams && current_game_engine() && game_engine_has_teams())
	{
		player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, absolute_player_index);

		if (player && player->configuration.team_index != NONE)
		{
			team_stat_max_candidate(player->configuration.team_index, statistic, new_max);
		}
	}
}

void c_game_statborg::adjust_player_stat(long player_index, long statistic, short adjustment, long game_results_statistic, bool propagate_to_teams)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 364, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);
	match_assert(THIS_FILE, 365, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	m_player_stats[absolute_player_index].stats[statistic] = PIN(m_player_stats[absolute_player_index].stats[statistic] + adjustment, k_stat_minimum_value, k_stat_maximum_value);
	simulation_action_game_statborg_update(FLAG(absolute_player_index + _simulation_game_statborg_update_first_player_bit));

	if (game_results_statistic != NONE)
	{
		game_results_statistic_set(absolute_player_index, NONE, (e_game_results_statistic)game_results_statistic, m_player_stats[absolute_player_index].stats[statistic]);
	}

	if (propagate_to_teams && current_game_engine() && game_engine_has_teams())
	{
		player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, absolute_player_index);

		if (player && player->configuration.team_index != NONE)
		{
			adjust_team_stat(player->configuration.team_index, statistic, adjustment, game_results_statistic);
		}
	}
}

short c_game_statborg::get_player_stat(long player_index, long statistic)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 397, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);
	match_assert(THIS_FILE, 398, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	return m_player_stats[absolute_player_index].stats[statistic];
}

void c_game_statborg::reset_team_stat(long team_index, long statistic)
{
	match_assert(THIS_FILE, 407, team_index>=0 && team_index<k_multiplayer_team_count);
	match_assert(THIS_FILE, 408, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	m_team_stats[team_index].stats[statistic] = 0;
	simulation_action_game_statborg_update(FLAG(team_index + _simulation_game_statborg_update_first_team_bit));
}

void c_game_statborg::team_stat_max_candidate(long team_index, long statistic, short new_max)
{
	match_assert(THIS_FILE, 419, team_index>=0 && team_index<k_multiplayer_team_count);
	match_assert(THIS_FILE, 420, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	new_max = PIN(new_max, k_stat_minimum_value, k_stat_maximum_value);
	if (m_team_stats[team_index].stats[statistic] < new_max)
	{
		m_team_stats[team_index].stats[statistic] = new_max;
		simulation_action_game_statborg_update(FLAG(team_index + _simulation_game_statborg_update_first_team_bit));
	}
}

void c_game_statborg::adjust_team_stat(long team_index, long statistic, short adjustment, long game_results_statistic)
{
	match_assert(THIS_FILE, 440, team_index>=0 && team_index<k_multiplayer_team_count);
	match_assert(THIS_FILE, 441, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	m_team_stats[team_index].stats[statistic] = PIN(m_team_stats[team_index].stats[statistic] + adjustment, k_stat_minimum_value, k_stat_maximum_value);
	simulation_action_game_statborg_update(FLAG(team_index + _simulation_game_statborg_update_first_team_bit));

	if (game_results_statistic != NONE)
	{
		game_results_statistic_set(NONE, team_index, (e_game_results_statistic)game_results_statistic, m_team_stats[team_index].stats[statistic]);
	}
}

short c_game_statborg::get_team_stat(long team_index, long statistic)
{
	match_assert(THIS_FILE, 459, team_index>=0 && team_index<k_multiplayer_team_count);
	match_assert(THIS_FILE, 460, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	return m_team_stats[team_index].stats[statistic];
}

short c_game_statborg::get_player_kills_in_a_row(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 519, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].kills_in_a_row;
}

short c_game_statborg::get_player_energy_blade_kills_in_a_row(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 528, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].energy_blade_kills_in_a_row;
}

void c_game_statborg::player_changed_teams(long player_index, short old_team_index, short new_team_index)
{
	if (!game_is_predicted())
	{
		reset_player_stat(player_index, _statborg_entry_round_score);
	}
}

void c_game_statborg::record_player_assist(long assisting_player_index)
{
	adjust_player_stat(assisting_player_index, _statborg_entry_assists, 1, _game_results_statistic_assists, true);
	game_engine_scoring_update_leaders_make_dirty();

	if (assisting_player_index != NONE && game_engine_debug_statborg)
	{
		player_datum *player = player_get(assisting_player_index);
		char buff[80];

		buff[0] = 0;
		wchar_string_to_ascii_string(player->configuration.name, buff, sizeof(buff));
		console_printf("player [%s] scored an assist", buff);
	}
}

void c_game_statborg::record_player_friendly_assist(long dead_player_index, long assisting_player_index)
{
	if (assisting_player_index != NONE && dead_player_index != assisting_player_index)
	{
		player_datum *player = player_get(assisting_player_index);

		if (player->user_index != NONE)
		{
			game_grief_record_betrayal_assist(assisting_player_index);
		}
		game_engine_respond_to_betrayal(dead_player_index, assisting_player_index);
		adjust_player_stat(assisting_player_index, _statborg_entry_friendly_assists, 1, NONE, false);
	}
}
