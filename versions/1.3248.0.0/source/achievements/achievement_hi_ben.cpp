#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"

achievement_hi_ben::achievement_hi_ben(void) :
	achievement_only_for_this_level((e_map_id)505),
	m_count(0)
{
}

void achievement_hi_ben::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)19)
	{
		achieved();
	}
}
