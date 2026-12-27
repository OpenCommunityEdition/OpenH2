#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"

bool game_is_mcc_map_48(void);

achievement_why_am_i_here::achievement_why_am_i_here(void) :
	m_count(0)
{
}

void achievement_why_am_i_here::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(game_is_mcc_map_48());
}

void achievement_why_am_i_here::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)24)
	{
		achieved();
	}
}
