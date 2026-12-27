#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"
#include "game/game_options.h"

void achievement_id_iwhbyd::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(options->campaign_difficulty >= 2 && options->map_id == 301);
}
