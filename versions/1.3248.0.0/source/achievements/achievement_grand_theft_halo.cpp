#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"

void achievement_grand_theft_halo::initialize_for_level(game_options const *options, bool from_scratch)
{
	achievement_base::initialize_for_level(options, from_scratch);
	m_boarding_count = 0;
}

void achievement_grand_theft_halo::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_vehicle_boarded)
	{
		if (++m_boarding_count == 5)
		{
			achieved();
		}
	}
}
