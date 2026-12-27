/* No assertion names this file. It is one of its own because the program calls the functions of achievement_base.cpp from here instead of inlining them. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "game/game_options.h"
#include "interface/user_interface_controller.h"

/* ---------- public code */

achievement_campaign_completion::achievement_campaign_completion(short difficulty, long replicated_achievement_index) :
	m_difficulty(difficulty),
	m_replicated_achievement_index(replicated_achievement_index)
{
}

void achievement_campaign_completion::initialize_for_level(game_options const *options, bool from_scratch)
{
	if (options->campaign_difficulty >= m_difficulty)
	{
		achievement_base::initialize_for_level(options, from_scratch);
	}
	else
	{
		set_possible(false);
	}
}

void achievement_campaign_completion::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_new_campaign_difficulty)
	{
		s_achievement_event_new_campaign_difficulty const *difficulty_event = (s_achievement_event_new_campaign_difficulty const *)event;

		if (difficulty_event->difficulty >= m_difficulty)
		{
			achieved();

			if (m_replicated_achievement_index != NONE)
			{
				char replicated_achievements = (char)user_interface_controller_get_replicated_achievements(_controller0);

				user_interface_controller_set_replicated_achievements(_controller0, replicated_achievements | (char)FLAG(m_replicated_achievement_index));
			}
		}
	}
}
