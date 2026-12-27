#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"
#include "game/game.h"

void achievement_six_pedals_four_directions::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(game_is_campaign());
}
