#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"

void achievement_hes_running_a_marathon::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)20)
	{
		s_achievement_event_mcc_index const *progress = (s_achievement_event_mcc_index const *)event;
		if (progress->index == 1)
		{
			achieved();
		}
	}
}
