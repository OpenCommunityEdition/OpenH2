/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"

/* ---------- public code */

achievement_simple::achievement_simple(e_achievement_event_type event_type) :
	m_event_type(event_type)
{
}

void achievement_simple::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == m_event_type)
	{
		achieved();
	}
}
