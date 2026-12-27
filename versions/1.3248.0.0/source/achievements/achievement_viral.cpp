#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "game/players.h"

bool game_has_external_host_flag_4(void);

/* ---------- public code */

achievement_viral::achievement_viral(long replicated_achievement_index, bool requires_host_flag) :
	m_replicated_achievement_index(replicated_achievement_index),
	m_requires_host_flag(requires_host_flag)
{
}

void achievement_viral::initialize_for_level(game_options const *options, bool from_scratch)
{
	if (m_requires_host_flag)
	{
		set_possible(game_has_external_host_flag_4());
	}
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
