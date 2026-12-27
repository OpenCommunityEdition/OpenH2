#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "game/campaign.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/screens/screen_custom_game_map_select.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_squad_privacy_settings.h"
#include "interface/screens/screen_squad_settings.h"
#include "interface/screens/screen_variant_game_engine_type.h"
#include "interface/screens/screen_variant_settings_new.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_networking.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_squad_settings.cpp"

enum e_squad_setting_item
{
	_squad_setting_item_none = NONE,
	_squad_setting_item_change_map,
	_squad_setting_item_change_variant,
	_squad_setting_item_change_quick_options,
	_squad_setting_item_change_party_management,
	_squad_setting_item_change_lobby_locked,
	_squad_setting_item_change_to_custom_game,
	_squad_setting_item_change_to_optimatch,
	_squad_setting_item_change_optimatch_hopper,
	k_number_of_squad_setting_items
};

/* ---------- types */

struct s_squad_setting_datum : s_datum_header
{
	short setting;
};

/* ---------- prototypes */

static bool boot_other_player(void);

/* ---------- public code */

c_squad_settings_list::c_squad_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_squad_settings_list::setting_selected)
{
	e_active_multiplayer_mode mode = user_interface_get_active_multiplayer_mode();
	m_list_data = user_interface_data_new_tracked(
		"squad setting list",
		k_number_of_squad_setting_items,
		sizeof(s_squad_setting_datum),
		THIS_FILE,
		41);
	match_assert(THIS_FILE, 42, m_list_data!=NULL);
	data_make_valid(m_list_data);

	m_party_management_removed = true;

	switch (mode)
	{
	case _active_multiplayer_mode_splitscreen_custom:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_map;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_variant;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_quick_options;
		break;
	case _active_multiplayer_mode_system_link_coop:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_map;
		break;
	case _active_multiplayer_mode_system_link_custom:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_map;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_variant;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_quick_options;
		break;
	case _active_multiplayer_mode_xbox_live_custom:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_map;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_variant;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_quick_options;
		if (user_interface_squad_is_leader() && user_interface_squad_get_player_count() > 1)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_party_management;
			m_party_management_removed = false;
		}
		else
		{
			m_party_management_removed = true;
		}
		break;
	case _active_multiplayer_mode_xbox_live_matchmaking:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_optimatch_hopper;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_to_custom_game;
		break;
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_squad_settings_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table const k_table[] =
	{
		{ _squad_setting_item_change_map, _string_id_change_map },
		{ _squad_setting_item_change_variant, _string_id_change_variant },
		{ _squad_setting_item_change_quick_options, _string_id_quick_options },
		{ _squad_setting_item_change_party_management, _string_id_party_management },
		{ _squad_setting_item_change_to_custom_game, _string_id_switch_to_arranged },
		{ _squad_setting_item_change_to_optimatch, _string_id_switch_to_optimatch },
		{ _squad_setting_item_change_optimatch_hopper, _string_id_change_hopper }
	};

	format_text_item(item, skin, 0, k_table, NUMBEROF(k_table));
}

bool c_squad_settings_list::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_automation)
	{
		change_to_optimatch(event);
	}
	if (!handled)
	{
		handled = c_list_widget::handle_event(event);
	}
	return handled;
}

void c_squad_settings_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_squad_setting_datum *datum = DATUM_GET(m_list_data, datum_index, s_squad_setting_datum);
		switch (datum->setting)
		{
		case _squad_setting_item_change_map:
			change_map(event);
			break;
		case _squad_setting_item_change_variant:
			change_variant(event);
			break;
		case _squad_setting_item_change_quick_options:
			change_quick_options(event);
			break;
		case _squad_setting_item_change_party_management:
			change_party_management(event);
			break;
		case _squad_setting_item_change_to_custom_game:
			change_to_custom_game(event);
			break;
		case _squad_setting_item_change_to_optimatch:
			change_to_optimatch(event);
			break;
		case _squad_setting_item_change_optimatch_hopper:
			change_optimatch_hopper(event);
			break;
		default:
			match_unreachable(THIS_FILE, 158);
		}
	}
}

void c_squad_settings_list::change_map(s_event_record *const &event)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(FLAG(event->controller), _user_interface_channel_online_menu, _console_window, &c_screen_custom_game_map_select::load_for_play);
	setup_parameters.load();
}

void c_squad_settings_list::change_variant(s_event_record *const &event)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(FLAG(event->controller), _user_interface_channel_online_menu, _console_window, &c_screen_game_engine_category::load_for_play);
	setup_parameters.load();
}

void c_squad_settings_list::change_quick_options(s_event_record *const &event)
{
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();
	e_game_engine_setting setting = _game_engine_setting_none;
	match_assert(THIS_FILE, 213, variant!=NULL);

	switch (variant->game_engine_index)
	{
	case _game_engine_type_ctf:
		setting = _game_engine_setting_quick_options_ctf;
		break;
	case _game_engine_type_assault:
		setting = _game_engine_setting_quick_options_assault;
		break;
	case _game_engine_type_slayer:
		setting = _game_engine_setting_quick_options_slayer;
		break;
	case _game_engine_type_oddball:
		setting = _game_engine_setting_quick_options_oddball;
		break;
	case _game_engine_type_king:
		setting = _game_engine_setting_quick_options_king;
		break;
	case _game_engine_type_territories:
		setting = _game_engine_setting_quick_options_territories;
		break;
	case _game_engine_type_juggernaut:
		setting = _game_engine_setting_quick_options_juggernaut;
		break;
	default:
		console_printf("unknown game engine type");
		break;
	}

	if (setting != _game_engine_setting_none)
	{
		invoke_variant_category_setting_screen(setting, _user_interface_channel_online_menu, _console_window, FLAG(event->controller));
	}
}

void c_squad_settings_list::change_lobby_locked(s_event_record *const &event)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, &c_screen_squad_privacy_settings::load);
	setup_parameters.load();
}

void c_squad_settings_list::change_party_management(s_event_record *const &event)
{
	if (user_interface_squad_get_player_count() > 1)
	{
		c_user_interface_guide *guide = user_interface_guide_get();

		match_assert(THIS_FILE, 246, guide);

		c_static_wchar_string<512> caption;
		user_interface_guide_get_string(_string_id_guide_party_management_boot_button_caption, &caption);
		guide->set_custom_action(0, caption.get_string(), 1, 0);
		guide->show_party_management(NONE, NONE, boot_other_player);
	}
}

void c_squad_settings_list::change_to_custom_game(s_event_record *const &event)
{
	user_interface_reset_game_settings();
	user_interface_set_desired_multiplayer_mode(_desired_multiplayer_mode_custom);
	user_interface_game_settings_restore_preferred_map_and_game();
	get_parent_screen()->transition_out();
}

void c_squad_settings_list::change_to_optimatch(s_event_record *const &event)
{
	get_parent_screen()->transition_out();
}

void c_squad_settings_list::change_optimatch_hopper(s_event_record *const &event)
{
	get_parent_screen()->transition_out();
}

c_screen_squad_settings::c_screen_squad_settings(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_squad_settings, channel, window_index, controller_mask),
	m_list(controller_mask)
{
}

bool c_screen_squad_settings::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_button_press &&
		event->component == _controller_component_button_x &&
		!user_interface_is_active_mode_splitscreen())
	{
		m_list.change_lobby_locked(event);
		handled = true;
	}
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}
	return handled;
}

/* ---------- private code */

static bool boot_other_player(void)
{
	user_interface_squad_boot_player(1);
	return true;
}
