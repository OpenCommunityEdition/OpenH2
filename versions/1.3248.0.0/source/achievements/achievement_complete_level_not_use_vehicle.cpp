#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"
#include "cseries/cseries_errors.h"

bool achievement_debug_enabled(void);

achievement_complete_level_not_use_vehicle::achievement_complete_level_not_use_vehicle(e_map_id map_id, short difficulty) :
	achievement_level_complete_with_difficulty(map_id, difficulty)
{
}

void achievement_complete_level_not_use_vehicle::initialize_for_level(game_options const *options, bool from_scratch)
{
	if (from_scratch)
	{
		achievement_level_complete_with_difficulty::initialize_for_level(options, from_scratch);
		if (achievement_debug_enabled())
		{
			error(_error_silent, "achievements: commuter possible: %d", is_possible());
		}
	}
	else if (achievement_debug_enabled())
	{
		error(_error_silent, "achievements: commuter: initialize_for_level not from scratch.  commuter possible: %d", is_possible());
	}
}

void achievement_complete_level_not_use_vehicle::handle_event(s_achievement_event const *event)
{
	switch (event->get_type())
	{
	case (e_achievement_event_type)16:
		set_possible(false);
		break;
	default:
		achievement_level_complete_with_difficulty::handle_event(event);
		break;
	}
}
