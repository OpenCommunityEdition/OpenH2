/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "game/game_options.h"

/* ---------- public code */

achievement_level_complete::achievement_level_complete(e_map_id map_id) :
	m_map_id(map_id)
{
}

/* The two levels without a fight, 00a and 01a, never count. */
bool achievement_level_complete::matches_level(e_map_id map_id) const
{
	if (map_id == 1 || map_id == 101)
	{
		return false;
	}

	return m_map_id == map_id || m_map_id == _map_id_none;
}

void achievement_level_complete::initialize_for_level(game_options const *options, bool from_scratch)
{
	if (matches_level(options->map_id))
	{
		set_possible(true);
	}
	else
	{
		set_possible(false);
	}
}

void achievement_level_complete::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_campaign_level_complete)
	{
		s_achievement_event_campaign_level_complete const *level_event = (s_achievement_event_campaign_level_complete const *)event;

		if (matches_level(level_event->map_id))
		{
			achieved();
		}
	}
}
