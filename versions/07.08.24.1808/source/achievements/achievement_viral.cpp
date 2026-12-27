/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "game/players.h"

/* ---------- public code */

achievement_viral::achievement_viral(long replicated_achievement_index) :
	m_replicated_achievement_index(replicated_achievement_index)
{
}

void achievement_viral::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_multiplayer_kill)
	{
		s_achievement_event_multiplayer_kill const *kill_event = (s_achievement_event_multiplayer_kill const *)event;

		if (kill_event->dead_player_index != NONE)
		{
			player_datum *player = player_get(kill_event->dead_player_index);

			if (player && TEST_FLAG(player->configuration.achievement_flags, m_replicated_achievement_index))
			{
				achieved();
			}
		}
	}
}
