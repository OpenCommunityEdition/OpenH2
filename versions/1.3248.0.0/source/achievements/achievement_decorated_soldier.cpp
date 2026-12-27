#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "cseries/cseries_errors.h"

bool achievement_debug_enabled(void);

bool game_has_external_host_flag_4(void);

/* ---------- public code */

achievement_decorated_soldier::achievement_decorated_soldier(long required_medal_count) :
	m_required_medal_count(required_medal_count)
{
}

void achievement_decorated_soldier::handle_event(s_achievement_event const *event)
{
	if (game_has_external_host_flag_4() && event->get_type() == _achievement_event_medals_received)
	{
		s_achievement_event_medals_received const *medal_event = (s_achievement_event_medals_received const *)event;

		if (achievement_debug_enabled())
		{
			error(_error_silent, "achievements: decorated soldier: medals received: %d (%d required)", medal_event->medal_count, m_required_medal_count);
		}

		if (medal_event->medal_count >= m_required_medal_count)
		{
			achieved();
		}
	}
}
