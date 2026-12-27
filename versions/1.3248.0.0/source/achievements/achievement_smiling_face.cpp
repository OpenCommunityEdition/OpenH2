#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"

bool game_is_mcc_map_52(void);

achievement_smiling_face::achievement_smiling_face(void) :
	m_count(0)
{
}

void achievement_smiling_face::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(game_is_mcc_map_52());
}

void achievement_smiling_face::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)28)
	{
		achieved();
	}
}
