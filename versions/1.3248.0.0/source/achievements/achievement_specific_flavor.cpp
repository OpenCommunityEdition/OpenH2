#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"

#include "game/game.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\achievements\\achievement_specific_flavor.cpp"

bool game_has_external_host_flag_4(void);

/* ---------- public code */

achievement_specific_flavor::achievement_specific_flavor(long event_type, long event, long mode) :
	m_event_type(event_type),
	m_event(event),
	m_mode(mode)
{
}

void achievement_specific_flavor::initialize_for_level(game_options const *options, bool from_scratch)
{
	switch (m_mode)
	{
	case 0:
		set_possible(game_is_multiplayer());
		break;
	case 1:
		set_possible(game_has_external_host_flag_4());
		break;
	default:
		match_assert(THIS_FILE, 45, false);
		break;
	}
}

void achievement_specific_flavor::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_game_engine_event)
	{
		s_achievement_event_game_engine_event const *game_engine_event = (s_achievement_event_game_engine_event const *)event;

		if (game_engine_event->event_type == m_event_type && game_engine_event->event == m_event)
		{
			achieved();
		}
	}
}
