#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "achievements/achievement_manager.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"

bool achievement_debug_enabled(void);

/* ---------- public code */

achievement_silent_killer::achievement_silent_killer(long required_kill_count, long minimum_ticks) :
	m_required_kill_count(required_kill_count),
	m_minimum_ticks(minimum_ticks)
{
}

void achievement_silent_killer::initialize_for_level(game_options const *options, bool from_scratch)
{
	if (!achievement_manager::get()->is_loading_checkpoint())
	{
		m_state.kill_count = 0;
		m_state.time_of_first_kill = 0;
		if (achievement_debug_enabled())
		{
			error(_error_silent, "achievements: initializing silent killer (no checkpoint) (kills: %d, time of first: %d, now: %d)",
				m_state.kill_count, m_state.time_of_first_kill, game_time_initialized() ? game_time_get() : NONE);
		}
	}

	achievement_base::initialize_for_level(options, from_scratch);
}

void achievement_silent_killer::handle_event(s_achievement_event const *event)
{
	switch (event->get_type())
	{
	case _achievement_event_enemy_killed:
		if (m_state.kill_count == 0)
		{
			m_state.time_of_first_kill = game_time_get();
		}

		m_state.kill_count++;

		if (m_state.kill_count >= m_required_kill_count)
		{
			if (game_time_get() - m_state.time_of_first_kill > m_minimum_ticks)
			{
				achieved();
			}
			else
			{
				if (achievement_debug_enabled())
				{
					error(_error_silent, "trying to farm silent killer achievement?");
				}
				m_state.kill_count = 0;
			}
		}
		break;
	case _achievement_event_player_noticed:
		m_state.kill_count = 0;
		break;
	default:
		return;
	}
}

void achievement_silent_killer::set_possible(bool possible)
{
	achievement_base::set_possible(possible);
}
