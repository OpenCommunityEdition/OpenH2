/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "objects/damage_effect_definitions.h"

/* halo2.exe has this file without optimization. */
#pragma optimize("", off)

/* ---------- public code */

void achievement_ape_shiv::handle_event(s_achievement_event const *event)
{
	switch (event->get_type())
	{
	case _achievement_event_enemy_killed:
		s_achievement_event_enemy_killed const *kill_event = (s_achievement_event_enemy_killed const *)event;
		bool is_berserking = kill_event->berserking_brute;
		bool is_melee = kill_event->damage_category == _damage_category_melee;

		if (is_berserking && is_melee)
		{
			achieved();
		}
		break;
	}
}
