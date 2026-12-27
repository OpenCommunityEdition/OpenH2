#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_options.h"
#include "main/levels_constants.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_incidents.cpp"

long game_incidents_get_map_id(wchar_t const *scenario_path)
{
	match_assert(THIS_FILE, 116, scenario_path);
	return levels_constants_get_mcc_map_id_from_path(scenario_path);
}

bool game_is_mcc_map_48(void)
{
	return game_incidents_get_map_id(game_options_get()->scenario_path) == 48;
}

bool game_is_mcc_map_52(void)
{
	return game_incidents_get_map_id(game_options_get()->scenario_path) == 52;
}

bool game_is_mcc_map_53(void)
{
	return game_incidents_get_map_id(game_options_get()->scenario_path) == 53;
}

game_options *shell_get_game_options(void);
bool shell_has_external_host(void);
bool shell_flag_4(void);

bool game_is_mcc_map_42(void)
{
	game_options const *options = shell_get_game_options();
	if (!options)
	{
		return false;
	}
	return game_incidents_get_map_id(options->scenario_path) == 42;
}

bool game_has_external_host_flag_4(void)
{
	if (!shell_has_external_host())
	{
		return false;
	}
	return shell_flag_4();
}
