/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "game/game_options.h"

/* ---------- public code */

achievement_level_complete_with_difficulty::achievement_level_complete_with_difficulty(e_map_id map_id, short difficulty) :
	achievement_level_complete(map_id),
	m_difficulty(difficulty)
{
}

void achievement_level_complete_with_difficulty::initialize_for_level(game_options const *options, bool from_scratch)
{
	if (options->campaign_difficulty >= m_difficulty)
	{
		achievement_level_complete::initialize_for_level(options, from_scratch);
	}
	else
	{
		set_possible(false);
	}
}
