#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"

bool game_is_mcc_map_53(void);

achievement_hippo::achievement_hippo(void) :
	m_count(0)
{
}

void achievement_hippo::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(game_is_mcc_map_53());
}

void achievement_hippo::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)29)
	{
		achieved();
	}
}
