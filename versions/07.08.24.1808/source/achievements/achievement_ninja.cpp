/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "interface/user_interface_controller.h"

/* ---------- public code */

achievement_ninja::achievement_ninja(long required_kill_count) :
	m_kill_count(0),
	m_required_kill_count(required_kill_count)
{
}

void achievement_ninja::initialize_for_level(game_options const *options, bool from_scratch)
{
	m_kill_count = 0;
	achievement_base::initialize_for_level(options, from_scratch);
}

void achievement_ninja::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_multiplayer_kill)
	{
		if (game_engine_has_teams())
		{
			set_possible(false);
		}
		else
		{
			s_achievement_event_multiplayer_kill const *kill_event = (s_achievement_event_multiplayer_kill const *)event;

			if (kill_event->general_event == _game_engine_general_event_kill_stealth_melee)
			{
				m_kill_count++;

				if (m_kill_count >= m_required_kill_count)
				{
					char replicated_achievements = (char)user_interface_controller_get_replicated_achievements(_controller0);

					replicated_achievements |= FLAG(0);
					user_interface_controller_set_replicated_achievements(_controller0, replicated_achievements);
					achieved();
				}
			}
		}
	}
}
