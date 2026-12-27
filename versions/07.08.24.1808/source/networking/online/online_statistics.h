#ifndef __ONLINE_STATISTICS_H__
#define __ONLINE_STATISTICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"

/* ---------- constants */

#define ONLINE_STATISTICS_H "e:\\h2v\\main\\source\\networking\\online\\online_statistics.h"

/* the negative ones are the columns that Xbox Live itself keeps for every leaderboard */
enum e_leaderboard_statistic
{
	_leaderboard_statistic_player_name = -4,
	_leaderboard_statistic_rating = -3,
	_leaderboard_statistic_experience = 0,
	_leaderboard_statistic_skill_level,
	_leaderboard_statistic_max_skill_level,
	_leaderboard_statistic_games_played,
	_leaderboard_statistic_games_completed,
	_leaderboard_statistic_games_won,

	k_leaderboard_statistic_count
};

enum e_online_stat_type
{
	_online_stat_type_none = 0,
	_online_stat_type_long,
	_online_stat_type_int64,
	_online_stat_type_double,
	_online_stat_type_string
};

enum e_online_stat_procedure_type
{
	_online_stat_procedure_update_replace = 0x8001,
	_online_stat_procedure_update_increment = 0x8003,
	_online_stat_procedure_conditional = 0x8007
};

/* how the stored statistic has to compare with the one of a conditional procedure */
enum e_online_stat_comparison
{
	_online_stat_comparison_equal = 1,
	_online_stat_comparison_greater,
	_online_stat_comparison_greater_or_equal,
	_online_stat_comparison_less,
	_online_stat_comparison_less_or_equal,
	_online_stat_comparison_exists,
	_online_stat_comparison_not_exists,
	_online_stat_comparison_not_equal
};

/* ---------- types */

struct s_network_leaderboard_string;

struct s_leaderboard_identifier
{
	dword value;
};

struct s_online_arbitration_round_id
{
	unsigned __int64 value;
};

struct s_stat_identifier
{
	word index;

	s_stat_identifier &operator=(e_leaderboard_statistic statistic)
	{
		index = (word)(statistic + 1);
		match_assert(ONLINE_STATISTICS_H, 42, index!=0);
		return *this;
	}

	operator e_leaderboard_statistic()
	{
		return (e_leaderboard_statistic)(index - 1);
	}
};

struct s_online_stat
{
	s_stat_identifier identifier;
	e_online_stat_type type;
	union
	{
		long long_value;
		__int64 int64_value;
		double double_value;
		s_network_leaderboard_string *string_value;
	};
};

struct s_online_stat_spec
{
	s_player_identifier identifier;
	s_leaderboard_identifier leaderboard_identifier;
	unsigned long number_of_stats;
	s_online_stat *stats;
};

struct s_online_stat_procedure
{
	word type;
	byte pad2[0x6];
	s_player_identifier identifier;
	s_leaderboard_identifier leaderboard_identifier;
	union
	{
		struct
		{
			byte comparison;
			s_online_stat stat;
		} condition;
		struct
		{
			/* one more than the index of the conditional procedure, or 0 */
			long condition_index;
			long number_of_stats;
			s_online_stat *stats;
		} update;
		/* room for the largest procedure of the Xbox SDK, which rates two teams */
		byte unknown18[0x70];
	};
};

#endif // __ONLINE_STATISTICS_H__
