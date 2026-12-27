/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "cseries/cseries_errors.h"

/* ---------- public code */

achievement_demon::achievement_demon(short difficulty) :
	achievement_level_complete_with_difficulty(_map_id_none, difficulty)
{
}

void achievement_demon::initialize_for_level(game_options const *options, bool from_scratch)
{
	if (from_scratch)
	{
		achievement_level_complete_with_difficulty::initialize_for_level(options, from_scratch);
		error(_error_silent, "achievements: demon possible: %d", is_possible());
	}
	else
	{
		error(_error_silent, "achievements: demon: initialize_for_level not from scratch.  demon possible: %d", is_possible());
	}
}

void achievement_demon::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_player_died || event->get_type() == _achievement_event_level_reverted)
	{
		set_possible(false);
	}
	else
	{
		achievement_level_complete_with_difficulty::handle_event(event);
	}
}
