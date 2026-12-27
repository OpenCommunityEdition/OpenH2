/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "game/campaign.h"
#include "interface/screens/screen_custom_game_map_select.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_playlist_listing.h"
#include "interface/screens/screen_single_player_difficulty_select.h"
#include "interface/screens/screen_single_player_level_select.h"
#include "interface/screens/screen_squad_privacy_settings.h"
#include "interface/screens/screen_squad_settings.h"
#include "interface/screens/screen_variant_game_engine_type.h"
#include "interface/screens/screen_variant_settings_new.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_squad_settings.cpp"

enum e_squad_setting_item
{
	_squad_setting_item_none = NONE,
	_squad_setting_item_change_map,
	_squad_setting_item_change_variant,
	_squad_setting_item_change_coop_level,
	_squad_setting_item_change_coop_difficulty,
	_squad_setting_item_change_quick_options,
	_squad_setting_item_change_lobby_locked,
	_squad_setting_item_change_to_coop,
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

static void load_playlist_selection_ui(e_controller_index controller_index, bool online);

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
		47);
	match_assert(THIS_FILE, 48, m_list_data!=NULL);
	data_make_valid(m_list_data);

	switch (mode)
	{
	case _active_multiplayer_mode_splitscreen_coop:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_coop_level;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_coop_difficulty;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_to_custom_game;
		break;
	case _active_multiplayer_mode_splitscreen_custom:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_map;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_variant;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_quick_options;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_to_coop;
		break;
	case _active_multiplayer_mode_system_link_coop:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_coop_level;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_coop_difficulty;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_to_custom_game;
		break;
	case _active_multiplayer_mode_system_link_custom:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_map;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_variant;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_quick_options;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_to_coop;
		break;
	case _active_multiplayer_mode_xbox_live_coop:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_coop_level;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_coop_difficulty;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_to_custom_game;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_to_optimatch;
		break;
	case _active_multiplayer_mode_xbox_live_custom:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_map;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_variant;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_quick_options;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_to_coop;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_to_optimatch;
		break;
	case _active_multiplayer_mode_xbox_live_matchmaking:
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_optimatch_hopper;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_squad_setting_datum)->setting = _squad_setting_item_change_to_coop;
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
		{ _squad_setting_item_change_coop_level, _string_id_change_level },
		{ _squad_setting_item_change_coop_difficulty, _string_id_change_difficulty },
		{ _squad_setting_item_change_quick_options, _string_id_quick_options },
		{ _squad_setting_item_change_to_coop, _string_id_switch_to_coop },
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
		case _squad_setting_item_change_coop_level:
			change_coop_level(event);
			break;
		case _squad_setting_item_change_coop_difficulty:
			change_coop_difficulty(event);
			break;
		case _squad_setting_item_change_quick_options:
			change_quick_options(event);
			break;
		case _squad_setting_item_change_to_coop:
			change_to_coop(event);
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
			match_unreachable(THIS_FILE, 175);
			break;
		}
	}
}

void c_squad_settings_list::change_map(s_event_record *const &event)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, &c_screen_custom_game_map_select::load_for_play);
	setup_parameters.load();
}

void c_squad_settings_list::change_variant(s_event_record *const &event)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, &c_screen_game_engine_category::load_for_play);
	setup_parameters.load();
}

void c_squad_settings_list::change_coop_level(s_event_record *const &event)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, &c_screen_single_player_level_select::load_for_coop);
	setup_parameters.load();
}

void c_squad_settings_list::change_coop_difficulty(s_event_record *const &event)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, &c_screen_single_player_difficulty_select::load_for_coop);
	setup_parameters.load();
}

void c_squad_settings_list::change_quick_options(s_event_record *const &event)
{
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();
	e_game_engine_setting setting = _game_engine_setting_none;
	match_assert(THIS_FILE, 260, variant!=NULL);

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
		invoke_variant_category_setting_screen(setting, _user_interface_channel_gameshell_dialog, _console_window, FLAG(event->controller));
	}
}

void c_squad_settings_list::change_lobby_locked(s_event_record *const &event)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, &c_screen_squad_privacy_settings::load);
	setup_parameters.load();
}

void c_squad_settings_list::change_to_coop(s_event_record *const &event)
{
	if (user_interface_beta_version())
	{
		display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_beta_feature_disabled, _console_window, FLAG(event->controller), NULL, NULL);
	}
	else
	{
		user_interface_reset_game_settings();
		user_interface_set_desired_multiplayer_mode(_desired_multiplayer_mode_coop);
		long difficulty;
		global_preferences_get_last_campaign_difficulty_coop(&difficulty);
		user_interface_set_selected_campaign_difficulty(difficulty);
		user_interface_set_reload_from_persistent_storage(false);
		user_interface_game_settings_set_campaign_difficulty(static_cast<short>(difficulty));
		get_parent_screen()->transition_out();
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
	if (user_interface_check_matchmaking_files())
	{
		load_playlist_selection_ui(event->controller, true);
		get_parent_screen()->transition_out();
	}
}

void c_squad_settings_list::change_optimatch_hopper(s_event_record *const &event)
{
	load_playlist_selection_ui(event->controller, true);
	get_parent_screen()->transition_out();
}

long c_squad_settings_list::get_focused_item()
{
	long item_index = get_focused_item_index();
	s_squad_setting_datum *datum = static_cast<s_squad_setting_datum *>(datum_try_and_get(m_list_data, item_index));
	long result = (datum != NULL) ? datum->setting : NONE;
	return result;
}

c_screen_widget *c_screen_squad_settings::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_squad_settings *screen = UI_NEW(THIS_FILE, 377)
		c_screen_squad_settings(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 378, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_squad_settings::c_screen_squad_settings(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_squad_settings, channel, window_index, controller_mask),
	m_list(controller_mask)
{
}

void c_screen_squad_settings::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, &m_list, 0 } } };
	setup_from_tag(tag_index, &layout_map);
	transfer_focus_to_child(&m_list);
	c_user_interface_widget::initialize();

	c_text_widget *heading_widget = try_and_get_nth_text_widget(1);
	if (heading_widget != NULL)
	{
		if (user_interface_is_active_mode_splitscreen())
		{
			heading_widget->set_string_from_string_id(_string_id_key_offline);
		}
		else
		{
			heading_widget->set_string_from_string_id(_string_id_key_online);
		}
	}
}

void c_screen_squad_settings::update()
{
	c_bitmap_widget *icon;
	e_map_id map_id;
	long selected_item = m_list.get_focused_item();
	c_text_widget *help_text = static_cast<c_text_widget *>(try_and_get_nth_widget_of_type(_widget_type_text, 2, false));
	c_text_widget *current_text = static_cast<c_text_widget *>(try_and_get_nth_widget_of_type(_widget_type_text, 3, false));
	c_text_widget *setting_text = static_cast<c_text_widget *>(try_and_get_nth_widget_of_type(_widget_type_text, 4, false));
	icon = static_cast<c_bitmap_widget *>(try_and_get_nth_widget_of_type(_widget_type_bitmap, 4, false));

	string_id item_help_id;
	string_id current_item_id;
	string_id value_id;
	short bitmap_frame = 0;

	e_campaign_id campaign_id;
	bool has_map = user_interface_game_settings_get_map(&campaign_id, &map_id);

	if (icon != NULL)
	{
		icon->set_bitmap(NULL);
	}

	switch (selected_item)
	{
	case _squad_setting_item_change_map:
		item_help_id = _string_id_change_map_help;
		current_item_id = _string_id_current_map;
		value_id = _string_id_map;
		if (has_map && icon != NULL)
		{
			s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(map_id);
			if (level != NULL)
			{
				icon->set_bitmap(bitmap_group_try_and_get_bitmap(level->bitmap.index, 0));
			}
		}
		break;
	case _squad_setting_item_change_variant:
		match_assert(THIS_FILE, 483, user_interface_is_active_mode_custom());
		item_help_id = _string_id_change_variant_help;
		current_item_id = _string_id_current_variant;
		value_id = _string_id_variant;
		{
			s_game_variant const *variant = user_interface_game_settings_get_game_variant();
			if (icon != NULL && variant != NULL && variant->game_engine_index != _game_engine_type_none)
			{
				long bitmap_index = NONE;
				switch (variant->game_engine_index)
				{
				case _game_engine_type_ctf:
					bitmap_index = _game_engine_category_ctf;
					break;
				case _game_engine_type_slayer:
					bitmap_index = _game_engine_category_slayer;
					break;
				case _game_engine_type_oddball:
					bitmap_index = _game_engine_category_oddball;
					break;
				case _game_engine_type_king:
					bitmap_index = _game_engine_category_koth;
					break;
				case _game_engine_type_juggernaut:
					bitmap_index = _game_engine_category_juggernaut;
					break;
				case _game_engine_type_territories:
					bitmap_index = _game_engine_category_territories;
					break;
				case _game_engine_type_assault:
					bitmap_index = _game_engine_category_assault;
					break;
				}
				if (bitmap_index != NONE)
				{
					icon->set_bitmap_from_tag_local_bitmap(1, bitmap_index);
				}
			}
		}
		break;
	case _squad_setting_item_change_coop_level:
		match_assert(THIS_FILE, 516, user_interface_is_active_mode_coop());
		item_help_id = _string_id_change_level_help;
		current_item_id = _string_id_current_level;
		value_id = _string_id_level;
		if (has_map && icon != NULL)
		{
			s_campaign_ui_level_definition const *level = levels_get_ui_campaign_map(campaign_id, map_id);
			if (level != NULL)
			{
				icon->set_bitmap(bitmap_group_try_and_get_bitmap(level->bitmap.index, 0));
			}
		}
		break;
	case _squad_setting_item_change_coop_difficulty:
		match_assert(THIS_FILE, 536, user_interface_is_active_mode_coop());
		item_help_id = _string_id_change_difficulty_help;
		current_item_id = _string_id_current_difficulty;
		value_id = _string_id_difficulty;
		{
			short difficulty = user_interface_game_settings_get_campaign_difficulty();
			match_assert(THIS_FILE, 543, IN_RANGE(difficulty, 0, k_campaign_difficulty_levels_count));
			if (icon != NULL)
			{
				long bitmap_index = NONE;
				switch (difficulty)
				{
				case _campaign_difficulty_level_easy:
					bitmap_index = 0;
					break;
				case _campaign_difficulty_level_normal:
					bitmap_index = 1;
					break;
				case _campaign_difficulty_level_hard:
					bitmap_index = 2;
					break;
				case _campaign_difficulty_level_impossible:
					bitmap_index = 3;
					break;
				}
				if (bitmap_index != NONE)
				{
					icon->set_bitmap_from_tag_local_bitmap(0, bitmap_index);
				}
			}
		}
		break;
	case _squad_setting_item_change_quick_options:
		item_help_id = _string_id_quick_options_help;
		current_item_id = _string_id_current_variant;
		value_id = _string_id_variant;
		bitmap_frame = 2;
		break;
	case _squad_setting_item_change_to_coop:
		item_help_id = _string_id_switch_to_coop_help;
		current_item_id = _string_id_switch_to_coop;
		value_id = _string_id_empty_string;
		bitmap_frame = 7;
		break;
	case _squad_setting_item_change_to_custom_game:
		item_help_id = _string_id_switch_to_custom_game_help;
		current_item_id = _string_id_switch_to_arranged;
		value_id = _string_id_empty_string;
		bitmap_frame = 6;
		break;
	case _squad_setting_item_change_to_optimatch:
		item_help_id = _string_id_switch_to_optimatch_help;
		current_item_id = _string_id_switch_to_optimatch;
		value_id = _string_id_empty_string;
		bitmap_frame = 0;
		break;
	case _squad_setting_item_change_optimatch_hopper:
		item_help_id = _string_id_change_hopper_help;
		current_item_id = _string_id_current_hopper;
		value_id = _string_id_hopper;
		bitmap_frame = 4;
		break;
	default:
		item_help_id = _string_id_empty_string;
		current_item_id = _string_id_empty_string;
		value_id = _string_id_empty_string;
		bitmap_frame = 0;
		break;
	}

	if (help_text != NULL)
	{
		help_text->set_string_from_string_id(item_help_id);
	}
	if (current_text != NULL)
	{
		current_text->set_string_from_string_id(current_item_id);
	}
	if (setting_text != NULL)
	{
		setting_text->set_string_from_string_id(value_id);
	}
	if (icon != NULL)
	{
		icon->set_current_sprite_frame(bitmap_frame);
	}

	c_user_interface_widget::update();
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

static void load_playlist_selection_ui(e_controller_index controller_index, bool online)
{
	c_screen_widget_setup_parameters setup_parameters;
	c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *) = online ? &c_screen_playlist_listing::load_for_online_play : &c_screen_playlist_listing::load_for_offline_play;
	setup_parameters.initialize(FLAG(controller_index), _user_interface_channel_gameshell_dialog, _console_window, load_function);
	setup_parameters.load();
}
