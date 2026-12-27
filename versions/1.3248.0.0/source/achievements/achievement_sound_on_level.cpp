#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"

achievement_sound_on_level::achievement_sound_on_level(char const *sound_name, e_map_id map_id) :
	achievement_only_for_this_level(map_id),
	m_sound_index(NONE),
	m_sound_name(sound_name)
{
}

void achievement_sound_on_level::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)22 && is_possible())
	{
		s_achievement_event_mcc_index const *sound = (s_achievement_event_mcc_index const *)event;
		if (sound->index == m_sound_index)
		{
			achieved();
		}
	}
}
