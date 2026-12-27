/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"

/* ---------- public code */

achievement_specific_kill::achievement_specific_kill(long general_event) :
	m_general_event(general_event)
{
}

void achievement_specific_kill::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_multiplayer_kill)
	{
		s_achievement_event_multiplayer_kill const *kill_event = (s_achievement_event_multiplayer_kill const *)event;

		if (kill_event->general_event == m_general_event)
		{
			achieved();
		}
	}
}
