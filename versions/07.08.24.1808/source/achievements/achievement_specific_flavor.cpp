/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"

/* ---------- public code */

achievement_specific_flavor::achievement_specific_flavor(long event_type, long event) :
	m_event_type(event_type),
	m_event(event)
{
}

void achievement_specific_flavor::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_game_engine_event)
	{
		s_achievement_event_game_engine_event const *game_engine_event = (s_achievement_event_game_engine_event const *)event;

		if (game_engine_event->event_type == m_event_type && game_engine_event->event == m_event)
		{
			achieved();
		}
	}
}
