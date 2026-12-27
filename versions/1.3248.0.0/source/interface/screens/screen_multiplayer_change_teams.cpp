#include "mcc/vista.h"

/*
SCREEN_MULTIPLAYER_CHANGE_TEAMS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "input/controllers.h"
#include "interface/screens/screen_multiplayer_change_teams.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_multiplayer_change_teams.cpp"

/* ---------- types */

struct s_team_list_datum : s_datum_header
{
	short team_index;
};

/* ---------- public code */

c_multiplayer_change_team_list::c_multiplayer_change_team_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_multiplayer_change_team_list::item_selected)
{
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();
	match_assert(THIS_FILE, 30, variant!=NULL);
	match_vassert(
		THIS_FILE,
		33,
		variant->game_engine_flags.test(_game_engine_teams_enabled_bit) || variant->game_engine_flags.test(_game_engine_observers_bit),
		"can't have team-changing ui when the game has no teams or observers");

	m_list_data = user_interface_data_new_tracked(
		"mp change teams list",
		k_multiplayer_team_count + 1,
		sizeof(s_team_list_datum),
		THIS_FILE,
		38);
	match_assert(THIS_FILE, 39, m_list_data!=NULL);
	data_make_valid(m_list_data);

	if (variant->game_engine_flags.test(_game_engine_teams_enabled_bit))
	{
		unsigned short available_teams = game_engine_get_available_teams();
		for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
		{
			if (TEST_BIT(available_teams, team_index))
			{
				long datum_index = datum_new(m_list_data);
				if (datum_index != NONE)
				{
					DATUM_GET(m_list_data, datum_index, s_team_list_datum)->team_index = static_cast<short>(team_index);
				}
			}
		}
	}

	if (variant->game_engine_flags.test(_game_engine_observers_bit))
	{
		long datum_index = datum_new(m_list_data);
		if (datum_index != NONE)
		{
			DATUM_GET(m_list_data, datum_index, s_team_list_datum)->team_index = NONE;
		}
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_multiplayer_change_team_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table table[k_multiplayer_team_count + 1] =
	{
		{ _multiplayer_team_red, _string_id_red },
		{ _multiplayer_team_blue, _string_id_blue },
		{ _multiplayer_team_green, _string_id_green },
		{ _multiplayer_team_yellow, _string_id_yellow },
		{ _multiplayer_team_purple, _string_id_purple },
		{ _multiplayer_team_orange, _string_id_orange },
		{ _multiplayer_team_brown, _string_id_brown },
		{ _multiplayer_team_grey, _string_id_grey },
		{ _game_team_none, _string_id_observers }
	};
	format_text_item(item, skin, 0, table, k_multiplayer_team_count + 1);
}

void c_multiplayer_change_team_list::item_selected(s_event_record * const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_team_list_datum *datum = DATUM_GET(m_list_data, datum_index, s_team_list_datum);
		long player_index = user_interface_squad_get_player_at_local_controller(event->controller);
		if (player_index != NONE)
		{
			s_player_configuration const *player_data = user_interface_squad_get_player_data(player_index);
			if (player_data->team_index != datum->team_index)
			{
				switch (datum->team_index)
				{
				case _game_team_none:
				case _multiplayer_team_red:
				case _multiplayer_team_blue:
				case _multiplayer_team_green:
				case _multiplayer_team_yellow:
				case _multiplayer_team_purple:
				case _multiplayer_team_orange:
				case _multiplayer_team_brown:
				case _multiplayer_team_grey:
					user_interface_controller_set_desired_team_index(event->controller, datum->team_index);
					user_interface_controller_update_network_properties(event->controller);
					break;
				default:
					match_unreachable(THIS_FILE, 131);
					break;
				}
			}
		}
		else
		{
			console_printf("sorry, you don't have a game player - can't change teams");
		}
	}

	get_parent_screen()->transition_out();
}
