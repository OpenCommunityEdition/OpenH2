/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"

/* ---------- public code */

void achievement_carjacking::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_vehicle_boarded)
	{
		achieved();
	}
}
