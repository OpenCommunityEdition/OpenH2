/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "achievements/achievement_manager.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "saved_games/game_state.h"

/* ---------- constants */

#define THIS_FILE "..\\achievements\\achievement_silent_killer.cpp"

/* ---------- private variables */

achievement_silent_killer::s_state *achievement_silent_killer::m_state_in_checkpoint;

/* ---------- public code */

achievement_silent_killer::achievement_silent_killer(long required_kill_count, long minimum_ticks) :
	m_required_kill_count(required_kill_count),
	m_minimum_ticks(minimum_ticks)
{
	match_assert(THIS_FILE, 15, !m_state_in_checkpoint);

	if (!m_state_in_checkpoint)
	{
		m_state_in_checkpoint = (s_state *)game_state_malloc("achievement silent killer", NULL, sizeof(s_state));
		match_assert(THIS_FILE, 21, m_state_in_checkpoint);
	}

	csmemset(&m_state, 0, sizeof(m_state));
}

void achievement_silent_killer::initialize_for_level(game_options const *options, bool from_scratch)
{
	if (achievement_manager::get()->is_loading_checkpoint())
	{
		m_state = *m_state_in_checkpoint;
		error(_error_silent, "achievements: initializing silent killer from checkpoint (kills: %d, time of first: %d, now: %d)",
			m_state.kill_count, m_state.time_of_first_kill, game_time_initialized() ? game_time_get() : NONE);
	}
	else
	{
		m_state.kill_count = 0;
		m_state.time_of_first_kill = 0;
		error(_error_silent, "achievements: initializing silent killer (no checkpoint) (kills: %d, time of first: %d, now: %d)",
			m_state.kill_count, m_state.time_of_first_kill, game_time_initialized() ? game_time_get() : NONE);
		csmemset(m_state_in_checkpoint, 0, sizeof(*m_state_in_checkpoint));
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
				error(_error_silent, "trying to farm silent killer achievement?");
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

	m_state_in_checkpoint->kill_count = m_state.kill_count;
	m_state_in_checkpoint->time_of_first_kill = m_state.time_of_first_kill;
}

void achievement_silent_killer::set_possible(bool possible)
{
	if (!possible)
	{
		csmemset(m_state_in_checkpoint, 0, sizeof(*m_state_in_checkpoint));
	}

	achievement_base::set_possible(possible);
}
