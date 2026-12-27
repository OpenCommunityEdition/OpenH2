/* ---------- headers */

#include "stdafx.h"
#include "sapien/validation.h"

#include "architect/h2alang/h2alang.h"
#include "game/game_engine_util.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* the order of the temporaries in validate_player_spawns depends on the number of declarations in front: this header was chosen because its number fits, nothing else shows it */
#include "game/players.h"

#include <list>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\architect\\sapien\\validation.cpp"

/* scenario_player.game_types */
enum
{
	_scenario_game_type_none = 0,
	_scenario_game_type_ctf,
	_scenario_game_type_slayer,
	_scenario_game_type_oddball,
	_scenario_game_type_king_of_the_hill,
	_scenario_game_type_race,
	_scenario_game_type_headhunter,
	_scenario_game_type_juggernaut,
	_scenario_game_type_territories,
	_scenario_game_type_stub,
	_scenario_game_type_ignored3,
	_scenario_game_type_ignored4,
	_scenario_game_type_all_game_types,
	_scenario_game_type_all_except_ctf,
	_scenario_game_type_all_except_race_and_ctf
};

/* the items at the top of the window; the names of the numbers are ours */
enum
{
	_warning_category_general = 0,
	_warning_category_slayer,
	_warning_category_ctf,
	_warning_category_oddball,
	_warning_category_hill,
	_warning_category_territories,
	_warning_category_assault,
	_warning_category_juggernaut
};

enum
{
	NUMBER_OF_SCENARIO_PLAYER_GAME_TYPES = 4,
	NUMBER_OF_NETPOINT_HILLS = 8
};

/* ---------- structures */

struct _warning_item
{
	wchar_t *text;
	long severity; // 0 or 1; nothing reads it
	long category;
};

/* ---------- prototypes */

static bool validate_scenario(struct scenario *scenario, std::list<_warning_item *> &warnings);
static _warning_item *validation_warning_new(wchar_t const *text, long severity, long category);
static bool validate_player_spawns(struct scenario *scenario, std::list<_warning_item *> &warnings);
static bool validate_ctf(struct scenario *scenario, std::list<_warning_item *> &warnings);
static bool validate_oddball(struct scenario *scenario, std::list<_warning_item *> &warnings);
static bool validate_weapons(struct scenario *scenario, std::list<_warning_item *> &warnings);
static bool validate_hills(struct scenario *scenario, std::list<_warning_item *> &warnings);
static bool validate_territories(struct scenario *scenario, std::list<_warning_item *> &warnings);
static bool validate_assault(struct scenario *scenario, std::list<_warning_item *> &warnings);

/* ---------- code */

bool validate_scenario_and_show_warnings(struct scenario *scenario, CWarningDlg *dialog)
{
	bool success;
	std::list<_warning_item *> warnings;
	std::list<_warning_item *>::iterator iter;
	c_string_resource general_root_name(5156);
	c_string_resource slayer_root_name(117);
	c_string_resource ctf_root_name(115);
	c_string_resource oddball_root_name(119);
	c_string_resource hill_root_name(121);
	c_string_resource juggernaut_root_name(127);
	c_string_resource territories_root_name(129);
	c_string_resource assault_root_name(5155);
	c_string_resource warning_caption(5157);
	c_string_resource warning_status_saving(5158);

	success = validate_scenario(scenario, warnings);

	if (!success)
	{
		TCHAR dialog_caption[128];
		CTreeItem general_root;
		CTreeItem slayer_root;
		CTreeItem ctf_root;
		CTreeItem oddball_root;
		CTreeItem hill_root;
		CTreeItem juggernaut_root;
		CTreeItem territories_root;
		CTreeItem assault_root;

		swprintf_s(dialog_caption, NUMBEROF(dialog_caption), warning_caption.c_str(), warnings.size());
		dialog->SetWindowText(dialog_caption);
		dialog->m_status.SetWindowText(warning_status_saving.c_str());
		dialog->m_warnings.DeleteAllItems();

		general_root = dialog->m_warnings.InsertItem(general_root_name.c_str(), TVI_ROOT, TVI_LAST);
		slayer_root = dialog->m_warnings.InsertItem(slayer_root_name.c_str(), TVI_ROOT, TVI_LAST);
		ctf_root = dialog->m_warnings.InsertItem(ctf_root_name.c_str(), TVI_ROOT, TVI_LAST);
		oddball_root = dialog->m_warnings.InsertItem(oddball_root_name.c_str(), TVI_ROOT, TVI_LAST);
		hill_root = dialog->m_warnings.InsertItem(hill_root_name.c_str(), TVI_ROOT, TVI_LAST);
		juggernaut_root = dialog->m_warnings.InsertItem(juggernaut_root_name.c_str(), TVI_ROOT, TVI_LAST);
		territories_root = dialog->m_warnings.InsertItem(territories_root_name.c_str(), TVI_ROOT, TVI_LAST);
		assault_root = dialog->m_warnings.InsertItem(assault_root_name.c_str(), TVI_ROOT, TVI_LAST);

		for (iter = warnings.begin(); iter != warnings.end(); iter++)
		{
			if (*iter)
			{
				switch ((*iter)->category)
				{
				case _warning_category_general:
					general_root.AddTail((*iter)->text, 0);
					break;
				case _warning_category_slayer:
					slayer_root.AddTail((*iter)->text, 0);
					break;
				case _warning_category_ctf:
					ctf_root.AddTail((*iter)->text, 0);
					break;
				case _warning_category_oddball:
					oddball_root.AddTail((*iter)->text, 0);
					break;
				case _warning_category_hill:
					hill_root.AddTail((*iter)->text, 0);
					break;
				case _warning_category_territories:
					territories_root.AddTail((*iter)->text, 0);
					break;
				case _warning_category_juggernaut:
					juggernaut_root.AddTail((*iter)->text, 0);
					break;
				case _warning_category_assault:
					assault_root.AddTail((*iter)->text, 0);
					break;
				}
			}
		}

		dialog->ShowWindow(SW_SHOW);
	}

	for (iter = warnings.begin(); iter != warnings.end(); iter++)
	{
		if (*iter)
		{
			delete (*iter)->text;
			delete *iter;
		}
	}

	return success;
}

static bool validate_scenario(struct scenario *scenario, std::list<_warning_item *> &warnings)
{
	bool success = true;

	success = validate_player_spawns(scenario, warnings) && success;
	success = validate_ctf(scenario, warnings) && success;
	success = validate_oddball(scenario, warnings) && success;
	success = validate_weapons(scenario, warnings) && success;
	success = validate_hills(scenario, warnings) && success;
	success = validate_territories(scenario, warnings) && success;
	success = validate_assault(scenario, warnings) && success;

	return success;
}

static _warning_item *validation_warning_new(wchar_t const *text, long severity, long category)
{
	_warning_item *warning = NULL;
	unsigned long warning_text_length = 0;

	__try
	{
		warning = new _warning_item;
		warning_text_length = wcslen(text) + 1;
		warning->text = new wchar_t[warning_text_length];
		wcscpy_s(warning->text, warning_text_length, text);
		warning->severity = severity;
		warning->category = category;
	}
	__except ((warning && warning->text) != false ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_EXECUTION)
	{
		if (warning->text)
		{
			delete[] warning->text;
		}
		delete warning;
	}

	return warning;
}

static bool validate_player_spawns(struct scenario *scenario, std::list<_warning_item *> &warnings)
{
	match_line_base(143);

	c_string_resource not_enough_spawns(5159);
	c_string_resource no_spawns_for_ctf(5160);
	c_string_resource no_spawns_for_slayer(5161);
	c_string_resource no_spawns_for_oddball(5162);
	c_string_resource no_spawns_for_hill(5163);
	c_string_resource no_spawns_for_juggernaut(5164);
	c_string_resource no_spawns_for_territories(5165);
	c_string_resource no_spawns_for_assault(5166);
	long const number_of_game_types = 7;
	bool success = true;
	bool spawn_for_game_type[number_of_game_types];
	long player_index;
	long game_type_index;

	if (scenario->players.count < 16)
	{
		warnings.push_back(validation_warning_new(not_enough_spawns.c_str(), 1, _warning_category_general));
		success = false;
	}

	csmemset(spawn_for_game_type, 0, sizeof(spawn_for_game_type));

	for (player_index = 0; player_index < scenario->players.count; player_index++)
	{
		scenario_player *player = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 27, scenario)->players, player_index, scenario_player);

		for (game_type_index = 0; game_type_index < NUMBER_OF_SCENARIO_PLAYER_GAME_TYPES; game_type_index++)
		{
			switch (player->game_types[game_type_index])
			{
			case _scenario_game_type_none:
				break;

			case _scenario_game_type_ctf:
				spawn_for_game_type[0] = true;
				break;
			case _scenario_game_type_slayer:
				spawn_for_game_type[1] = true;
				break;
			case _scenario_game_type_oddball:
				spawn_for_game_type[2] = true;
				break;
			case _scenario_game_type_king_of_the_hill:
				spawn_for_game_type[3] = true;
				break;
			case _scenario_game_type_race:
				break;
			case _scenario_game_type_headhunter:
				break;
			case _scenario_game_type_juggernaut:
				spawn_for_game_type[4] = true;
				break;
			case _scenario_game_type_territories:
				spawn_for_game_type[5] = true;
				break;
			case _scenario_game_type_stub:
				break;
			case _scenario_game_type_ignored3:
				break;
			case _scenario_game_type_ignored4:
				break;
			case _scenario_game_type_all_game_types:
				csmemset(spawn_for_game_type, true, sizeof(spawn_for_game_type));
				break;
			case _scenario_game_type_all_except_ctf:
			case _scenario_game_type_all_except_race_and_ctf:
				csmemset(&spawn_for_game_type[1], true, sizeof(spawn_for_game_type) - sizeof(spawn_for_game_type[0]));
				break;
			}
		}
	}

	if (!spawn_for_game_type[0])
	{
		warnings.push_back(validation_warning_new(no_spawns_for_ctf.c_str(), 0, _warning_category_ctf));
		success = false;
	}
	if (!spawn_for_game_type[1])
	{
		warnings.push_back(validation_warning_new(no_spawns_for_slayer.c_str(), 0, _warning_category_slayer));
		success = false;
	}
	if (!spawn_for_game_type[2])
	{
		warnings.push_back(validation_warning_new(no_spawns_for_oddball.c_str(), 0, _warning_category_oddball));
		success = false;
	}
	if (!spawn_for_game_type[3])
	{
		warnings.push_back(validation_warning_new(no_spawns_for_hill.c_str(), 0, _warning_category_hill));
		success = false;
	}
	if (!spawn_for_game_type[4])
	{
		warnings.push_back(validation_warning_new(no_spawns_for_juggernaut.c_str(), 0, _warning_category_juggernaut));
		success = false;
	}
	if (!spawn_for_game_type[5])
	{
		warnings.push_back(validation_warning_new(no_spawns_for_territories.c_str(), 0, _warning_category_territories));
		success = false;
	}
	if (!spawn_for_game_type[6])
	{
		warnings.push_back(validation_warning_new(no_spawns_for_assault.c_str(), 0, _warning_category_assault));
		success = false;
	}

	return success;
}

static bool validate_ctf(struct scenario *scenario, std::list<_warning_item *> &warnings)
{
	match_line_base(254);

	c_string_resource no_alpha_flag_spawn(5167);
	c_string_resource no_bravo_flag_spawn(5168);
	c_string_resource no_alpha_flag_return(5169);
	c_string_resource no_bravo_flag_return(5170);
	bool success = true;
	long netpoint_index;
	bool alpha_flag_spawn = false;
	bool bravo_flag_spawn = false;
	bool alpha_flag_return = false;
	bool bravo_flag_return = false;

	for (netpoint_index = 0; netpoint_index < scenario->netgame_flags.count; netpoint_index++)
	{
		scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 13, scenario)->netgame_flags, netpoint_index, scenario_netpoint);

		switch (netpoint->type)
		{
		case _netpoint_type_ctf_flag_spawn:
			switch (netpoint->team_index)
			{
			case 0:
				alpha_flag_spawn = true;
				break;
			case 1:
				bravo_flag_spawn = true;
				break;
			}
			break;
		case _netpoint_type_ctf_flag_return:
			switch (netpoint->team_index)
			{
			case 0:
				alpha_flag_return = true;
				break;
			case 1:
				bravo_flag_return = true;
				break;
			}
			break;
		}
	}

	if (!alpha_flag_spawn)
	{
		warnings.push_back(validation_warning_new(no_alpha_flag_spawn.c_str(), 1, _warning_category_ctf));
		success = false;
	}
	if (!bravo_flag_spawn)
	{
		warnings.push_back(validation_warning_new(no_bravo_flag_spawn.c_str(), 1, _warning_category_ctf));
		success = false;
	}
	if (!alpha_flag_return)
	{
		warnings.push_back(validation_warning_new(no_alpha_flag_return.c_str(), 1, _warning_category_ctf));
		success = false;
	}
	if (!bravo_flag_return)
	{
		warnings.push_back(validation_warning_new(no_bravo_flag_return.c_str(), 1, _warning_category_ctf));
		success = false;
	}

	return success;
}

static bool validate_oddball(struct scenario *scenario, std::list<_warning_item *> &warnings)
{
	match_line_base(315);

	c_string_resource not_enough_balls(5171);
	bool success = true;
	long netpoint_index;
	long ball_count = 0;

	for (netpoint_index = 0; netpoint_index < scenario->netgame_flags.count; netpoint_index++)
	{
		scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 8, scenario)->netgame_flags, netpoint_index, scenario_netpoint);

		if (netpoint->type == _netpoint_type_oddball_spawn)
		{
			ball_count++;
		}
	}

	if (ball_count < 2)
	{
		warnings.push_back(validation_warning_new(not_enough_balls.c_str(), 1, _warning_category_oddball));
		success = false;
	}

	return success;
}

static bool validate_weapons(struct scenario *scenario, std::list<_warning_item *> &warnings)
{
	match_line_base(340);

	c_string_resource no_weapons(5172);
	bool success = true;
	long weapon_count = 0;

	for (long equipment_index = 0; equipment_index < scenario->netgame_equipment.count; equipment_index++)
	{
		scenario_netgame_equipment *equipment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 8, scenario)->netgame_equipment, equipment_index, scenario_netgame_equipment);

		if (equipment->classification == 0)
		{
			weapon_count++;
		}
	}

	if (weapon_count < 1)
	{
		warnings.push_back(validation_warning_new(no_weapons.c_str(), 0, _warning_category_general));
		success = false;
	}

	return success;
}

static bool validate_hills(struct scenario *scenario, std::list<_warning_item *> &warnings)
{
	match_line_base(364);

	c_string_resource not_enough_vertices(5173);
	c_string_resource not_enough_hills(5174);
	bool success = true;
	short hill[NUMBER_OF_NETPOINT_HILLS];
	long hill_count = 0;
	long index;

	csmemset(hill, 0, sizeof(hill));

	for (index = 0; index < scenario->netgame_flags.count; index++)
	{
		scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 11, scenario)->netgame_flags, index, scenario_netpoint);

		if (netpoint->type >= _netpoint_type_hill_first)
		{
			hill[netpoint->type - _netpoint_type_hill_first]++;
		}
	}

	for (index = 0; index < NUMBER_OF_NETPOINT_HILLS; index++)
	{
		if (hill[index] > 0)
		{
			hill_count++;

			if (hill[index] < 3)
			{
				wchar_t *text = new wchar_t[34]; // nobody frees it: the warning has a copy

				swprintf_s(text, 34, not_enough_vertices.c_str(), index);
				warnings.push_back(validation_warning_new(text, 0, _warning_category_hill));
				success = false;
			}
		}
	}

	if (hill_count < 2)
	{
		warnings.push_back(validation_warning_new(not_enough_hills.c_str(), 1, _warning_category_hill));
		success = false;
	}

	return success;
}

static bool validate_territories(struct scenario *scenario, std::list<_warning_item *> &warnings)
{
	match_line_base(405);

	c_string_resource few_territories(5175);
	bool success = true;
	long netpoint_index;
	long territory_count = 0;

	for (netpoint_index = 0; netpoint_index < scenario->netgame_flags.count; netpoint_index++)
	{
		scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 8, scenario)->netgame_flags, netpoint_index, scenario_netpoint);

		if (netpoint->type == _netpoint_type_territories)
		{
			territory_count++;
		}
	}

	if (territory_count < 2)
	{
		warnings.push_back(validation_warning_new(few_territories.c_str(), 1, _warning_category_territories));
		success = false;
	}

	return success;
}

/* As in the original: the spawns fall through to the returns, the returns count as spawns, and the result is always true. */
static bool validate_assault(struct scenario *scenario, std::list<_warning_item *> &warnings)
{
	match_line_base(430);

	c_string_resource few_alpha_bomb_spawns(5176);
	c_string_resource few_bravo_bomb_spawns(5177);
	c_string_resource few_alpha_bomb_returns(5178);
	c_string_resource few_bravo_bomb_returns(5179);
	bool success = true;
	long netpoint_index;
	long alpha_bomb_spawns = 0;
	long alpha_bomb_returns = 0;
	long bravo_bomb_spawns = 0;
	long bravo_bomb_returns = 0;
	long bomb_spawns = 0;
	long bomb_returns = 0;

	for (netpoint_index = 0; netpoint_index < scenario->netgame_flags.count; netpoint_index++)
	{
		scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 13, scenario)->netgame_flags, netpoint_index, scenario_netpoint);

		switch (netpoint->type)
		{
		case _netpoint_type_assault_bomb_spawn:
			bomb_spawns++;
			switch (netpoint->team_index)
			{
			case 0:
				alpha_bomb_spawns++;
				break;
			case 1:
				bravo_bomb_spawns++;
				break;
			}
		case _netpoint_type_assault_bomb_return:
			bomb_returns++;
			switch (netpoint->team_index)
			{
			case 0:
				alpha_bomb_spawns++;
				break;
			case 1:
				bravo_bomb_spawns++;
				break;
			}
			break;
		}
	}

	if (alpha_bomb_spawns < 2)
	{
		warnings.push_back(validation_warning_new(few_alpha_bomb_spawns.c_str(), 1, _warning_category_assault));
		success = false;
	}
	if (bravo_bomb_spawns < 2)
	{
		warnings.push_back(validation_warning_new(few_bravo_bomb_spawns.c_str(), 1, _warning_category_assault));
		success = false;
	}
	if (alpha_bomb_returns < 1)
	{
		warnings.push_back(validation_warning_new(few_alpha_bomb_returns.c_str(), 1, _warning_category_assault));
		success = false;
	}
	if (bravo_bomb_returns < 1)
	{
		warnings.push_back(validation_warning_new(few_bravo_bomb_returns.c_str(), 1, _warning_category_assault));
		success = false;
	}

	return true;
}
