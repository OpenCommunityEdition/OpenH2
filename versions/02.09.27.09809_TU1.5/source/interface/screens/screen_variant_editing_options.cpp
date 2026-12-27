/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_variant_editing_options.h"
#include "interface/screens/screen_variant_settings_new.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_variant_editing_options.cpp"

/* ---------- public code */

c_variant_editing_options_list::c_variant_editing_options_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_variant_editing_options_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"variant editing options list",
		NUMBER_OF_VARIANT_EDITING_OPTIONS,
		sizeof(s_list_item_datum),
		THIS_FILE,
		29);
	match_assert(THIS_FILE, 30, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = (short)index;
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_variant_editing_options_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table const k_table[] =
	{
		{ _variant_editing_option_match, _string_id_match_options },
		{ _variant_editing_option_players, _string_id_player_options },
		{ _variant_editing_option_team, _string_id_team_options },
		{ _variant_editing_option_game, _string_id_gametype_settings },
		{ _variant_editing_option_vehicles, _string_id_vehicle_options },
		{ _variant_editing_option_equipment, _string_id_equipment_options }
	};

	format_text_item(item, skin, 0, k_table, NUMBEROF(k_table));
}

void c_variant_editing_options_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	s_list_item_datum *datum = (s_list_item_datum *)datum_try_and_get(m_list_data, datum_index);

	if (datum != NULL)
	{
		s_game_variant *edit_variant = user_interface_get_edit_variant();
		e_game_engine_setting game_engine_setting = _game_engine_setting_none;

		match_assert(THIS_FILE, 74, edit_variant!=NULL);

		switch (datum->value)
		{
		case _variant_editing_option_match:
			switch (edit_variant->game_engine_index)
			{
			case _game_engine_type_ctf:
				game_engine_setting = _game_engine_setting_match_ctf;
				break;
			case _game_engine_type_slayer:
				game_engine_setting = _game_engine_setting_match_slayer;
				break;
			case _game_engine_type_oddball:
				game_engine_setting = _game_engine_setting_match_oddball;
				break;
			case _game_engine_type_king:
				game_engine_setting = _game_engine_setting_match_king;
				break;
			case _game_engine_type_juggernaut:
				game_engine_setting = _game_engine_setting_match_juggernaut;
				break;
			case _game_engine_type_territories:
				game_engine_setting = _game_engine_setting_match_territories;
				break;
			case _game_engine_type_assault:
				game_engine_setting = _game_engine_setting_match_assault;
				break;
			}
			break;
		case _variant_editing_option_players:
			game_engine_setting = _game_engine_setting_players;
			break;
		case _variant_editing_option_team:
			switch (edit_variant->game_engine_index)
			{
			case _game_engine_type_ctf:
				game_engine_setting = _game_engine_setting_team_ctf;
				break;
			case _game_engine_type_slayer:
				game_engine_setting = _game_engine_setting_team_slayer;
				break;
			case _game_engine_type_oddball:
				game_engine_setting = _game_engine_setting_team_oddball;
				break;
			case _game_engine_type_king:
				game_engine_setting = _game_engine_setting_team_king;
				break;
			case _game_engine_type_juggernaut:
				game_engine_setting = _game_engine_setting_team_juggernaut;
				break;
			case _game_engine_type_territories:
				game_engine_setting = _game_engine_setting_team_territories;
				break;
			case _game_engine_type_assault:
				game_engine_setting = _game_engine_setting_team_assault;
				break;
			}
			break;
		case _variant_editing_option_game:
			switch (edit_variant->game_engine_index)
			{
			case _game_engine_type_ctf:
				game_engine_setting = _game_engine_setting_game_ctf;
				break;
			case _game_engine_type_slayer:
				game_engine_setting = _game_engine_setting_game_slayer;
				break;
			case _game_engine_type_oddball:
				game_engine_setting = _game_engine_setting_game_oddball;
				break;
			case _game_engine_type_king:
				game_engine_setting = _game_engine_setting_game_king;
				break;
			case _game_engine_type_juggernaut:
				game_engine_setting = _game_engine_setting_game_juggernaut;
				break;
			case _game_engine_type_territories:
				game_engine_setting = _game_engine_setting_game_territories;
				break;
			case _game_engine_type_assault:
				game_engine_setting = _game_engine_setting_game_assault;
				break;
			}
			break;
		case _variant_editing_option_vehicles:
			game_engine_setting = _game_engine_setting_vehicles;
			break;
		case _variant_editing_option_equipment:
			game_engine_setting = _game_engine_setting_equipment;
			break;
		}

		if (game_engine_setting != _game_engine_setting_none)
		{
			invoke_variant_category_setting_screen(
				game_engine_setting,
				_user_interface_channel_gameshell_screen,
				_console_window,
				(short)FLAG(event->controller));
		}
	}
}
