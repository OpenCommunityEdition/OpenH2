/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "cseries/cseries_errors.h"
#include "game/game_options.h"
#include "items/weapons.h"
#include "objects/objects.h"

/* ---------- public code */

void achievement_scarab::initialize_for_level(game_options const *options, bool from_scratch)
{
	if (options->map_id == 305)
	{
		error(_error_silent, "achievements: scarab possible this level");
		set_possible(true);
	}
	else
	{
		error(_error_silent, "achievements: scarab not possible this level");
		set_possible(false);
	}
}

void achievement_scarab::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_weapon_picked_up)
	{
		s_achievement_event_weapon_picked_up const *weapon_event = (s_achievement_event_weapon_picked_up const *)event;

		error(_error_silent, "achievements: picked up weapon...");

		if (weapon_event->weapon_index)
		{
			weapon_datum *weapon = weapon_get(weapon_event->weapon_index);

			if (weapon)
			{
				error(_error_silent, "achievements: weapon pos: (%f, %f, %f)", weapon->object.bounding_sphere_center.x, weapon->object.bounding_sphere_center.y, weapon->object.bounding_sphere_center.z);

				if (ABS(weapon->object.bounding_sphere_center.x - 399.5715) < k_real_epsilon &&
					ABS(weapon->object.bounding_sphere_center.y - -17.233921) < k_real_epsilon &&
					ABS(weapon->object.bounding_sphere_center.z - 151.11911) < k_real_epsilon)
				{
					achieved();
				}
			}
		}
	}
}
