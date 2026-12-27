#ifndef __TITLE_SPECIFIC_MATCHMAKING_H__
#define __TITLE_SPECIFIC_MATCHMAKING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

enum
{
	k_number_of_query_result_attributes = 7
};

/* ---------- types */

/* what a session tells about itself on Xbox Live */
struct s_title_advertisement_attributes
{
	long hopper;
	long average_skill_level;
	long players_needed;
	long minimum_skill_level;
	long maximum_skill_level;
	long elapsed_time;
	/* bit n is set when a squad of n + 1 players can join */
	dword can_join_mask;
};

/* the same as the matchmaking service returns it, in the order of g_query_result_attributes */
struct s_query_results
{
	__int64 hopper;
	__int64 average_skill_level;
	__int64 players_needed;
	__int64 minimum_skill_level;
	__int64 maximum_skill_level;
	__int64 elapsed_time;
	__int64 can_join_mask;
};

struct s_query_parameters
{
	e_network_game_hopper hopper;
	long average_skill_level;
	bool minimum_skill_valid;
	long minimum_skill_level;
	bool maximum_skill_valid;
	long maximum_skill_level;
	bool squad_size_valid;
	long squad_size;
};

/* ---------- prototypes */

void matchmaking_query_build_title_attributes(s_query_results const *query_results, s_title_advertisement_attributes *title_attributes);
long matchmaking_query_build_xonline_parameters(s_query_parameters const *query_parameters, long maximum_parameter_count, _XONLINE_ATTRIBUTE *params);
long matchmaking_session_build_title_xonline_attributes(s_title_advertisement_attributes const *title_attributes, long maximum_attribute_count, _XONLINE_ATTRIBUTE *attributes);

/* ---------- globals */

extern _XONLINE_ATTRIBUTE_SPEC const g_query_result_attributes[k_number_of_query_result_attributes];

#endif // __TITLE_SPECIFIC_MATCHMAKING_H__
