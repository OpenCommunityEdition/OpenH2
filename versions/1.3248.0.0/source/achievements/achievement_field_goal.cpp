#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"
#include "game/game.h"
#include "game/game_options.h"
#include "objects/objects.h"

char const *tag_get_name(long tag_index);

achievement_field_goal::achievement_field_goal(void)
{
}

void achievement_field_goal::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)21 && game_options_get()->map_id == 305)
	{
		s_achievement_event_mcc_index const *goal = (s_achievement_event_mcc_index const *)event;
		object_datum *object = object_get(goal->index);
		char const *name = tag_get_name(object->definition_index);
		if (!strcmp_debug(name, "scenarios\\objects\\solo\\earthcity\\soccer_ball\\soccer_ball"))
		{
			achieved();
		}
	}
}
