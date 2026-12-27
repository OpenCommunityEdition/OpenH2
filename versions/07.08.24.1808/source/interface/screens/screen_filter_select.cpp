/*
SCREEN_FILTER_SELECT.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "interface/screens/screen_filter_select.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_search_option_dedicated_server.h"
#include "interface/screens/screen_search_option_favorites.h"
#include "interface/screens/screen_search_option_gametype.h"
#include "interface/screens/screen_search_option_gold_only.h"
#include "interface/screens/screen_search_option_maps.h"
#include "interface/screens/screen_search_option_max_players.h"
#include "interface/screens/screen_search_option_show_full_games.h"
#include "interface/screens/screen_search_option_variant.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_filter_select.cpp"

/* ---------- public code */

c_filter_select_list::c_filter_select_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_filter_select_list::item_selected),
	m_search_profile(NULL)
{
	m_list_data = user_interface_data_new_tracked("filter_select list", k_number_of_filter_select_items, sizeof(s_list_item_datum), THIS_FILE, 54);
	match_assert(THIS_FILE, 55, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	if (user_interface_get_edit_player_profile_index() != NONE)
	{
		user_interface_end_player_profile_editing_nonblocking();
	}

	s_player_profile profile;
	long profile_index;

	user_interface_controller_get_player_profile(get_first_responding_controller(), &profile, &profile_index);
	user_interface_begin_player_profile_editing(get_first_responding_controller(), profile_index, &profile);
	m_search_profile = user_interface_get_edit_player_profile();

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

c_filter_select_list::~c_filter_select_list()
{
	user_interface_save_edit_player_profile_nonblocking();
}

void c_filter_select_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 96, item!=NULL);
	match_assert(THIS_FILE, 97, m_search_profile);

	c_text_widget *primary_text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	c_text_widget *secondary_text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 1, false);
	s_player_profile_search search = m_search_profile->search;
	string_id primary_string;
	string_id secondary_string;

	if (primary_text != NULL)
	{
		switch ((short)DATUM_INDEX_TO_ABSOLUTE_INDEX(item->get_data_index()))
		{
		case _filter_select_item_map:
			primary_string = _string_id_search_map;

			switch (search.maps)
			{
			case _player_profile_search_maps_all:
				secondary_string = _string_id_search_all_maps;
				break;
			case _player_profile_search_maps_default:
				secondary_string = _string_id_search_default_maps;
				break;
			case _player_profile_search_maps_custom:
				secondary_string = _string_id_search_custom_maps;
				break;
			default:
				match_assert(THIS_FILE, 131, secondary_text);

				if (search.maps == _player_profile_search_maps_specific)
				{
					s_multiplayer_ui_level_definition const *level_data = levels_get_multiplayer_ui_level(search.map_id);

					match_assert(THIS_FILE, 137, level_data);
					secondary_text->get_text()->set_string(level_data->name[get_current_language()]);
				}
				else
				{
					secondary_text->get_text()->set_string(search.custom_map_id.map_name);
				}

				secondary_text = NULL;
				break;
			}
			break;
		case _filter_select_item_gametype:
			primary_string = _string_id_search_gametype;

			if (search.gametype == _player_profile_search_gametype_all)
			{
				secondary_string = _string_id_search_all_gametypes;
			}
			else
			{
				secondary_string = _string_id_empty_string;

				switch (search.gametype)
				{
				case _player_profile_search_gametype_slayer:
					secondary_string = _string_id_variant_slayer;
					break;
				case _player_profile_search_gametype_oddball:
					secondary_string = _string_id_variant_oddball;
					break;
				case _player_profile_search_gametype_juggernaut:
					secondary_string = _string_id_variant_juggernaut;
					break;
				case _player_profile_search_gametype_king_of_the_hill:
					secondary_string = _string_id_variant_king;
					break;
				case _player_profile_search_gametype_capture_the_flag:
					secondary_string = _string_id_variant_ctf;
					break;
				case _player_profile_search_gametype_assault:
					secondary_string = _string_id_variant_assault;
					break;
				case _player_profile_search_gametype_territories:
					secondary_string = _string_id_variant_territories;
					break;
				}

				c_static_wchar_string<512> string;

				game_engine_get_universal_string(secondary_string, &string);
				match_assert(THIS_FILE, 168, secondary_text);
				secondary_text->set_string(string);
				secondary_text = NULL;
			}
			break;
		case _filter_select_item_variant:
			primary_string = _string_id_search_variant;

			if (!search.specific_variant)
			{
				secondary_string = _string_id_search_all_variants;
			}
			else if (secondary_text != NULL)
			{
				secondary_text->get_text()->set_string(search.game_variant_name);
				secondary_text = NULL;
			}
			break;
		case _filter_select_item_gold_only:
			primary_string = _string_id_search_gold_only;

			switch (search.gold_only)
			{
			case _player_profile_search_setting_on:
				secondary_string = _string_id_on;
				break;
			case _player_profile_search_setting_only:
				secondary_string = _string_id_only;
				break;
			case _player_profile_search_setting_off:
				secondary_string = _string_id_off;
				break;
			}
			break;
		case _filter_select_item_dedicated_server:
			primary_string = _string_id_search_dedicated_server;

			switch (search.dedicated_server)
			{
			case 0:
				secondary_string = _string_id_on;
				break;
			case 1:
				secondary_string = _string_id_off;
				break;
			case 2:
				secondary_string = _string_id_only;
				break;
			}
			break;
		case _filter_select_item_max_players:
			primary_string = _string_id_search_max_players;
			match_assert(THIS_FILE, 214, search.max_players >= 2 && search.max_players <= 16);
			secondary_string = string_id_number(PIN(search.max_players, 2, 16));
			break;
		case _filter_select_item_favorites:
			primary_string = _string_id_search_favorites;
			secondary_string = search.favorites_only ? _string_id_only : _string_id_on;
			break;
		case _filter_select_item_description:
			primary_string = _string_id_search_description;

			if (secondary_text != NULL)
			{
				secondary_text->get_text()->set_string(search.description);
			}

			secondary_text = NULL;
			break;
		case _filter_select_item_show_full_games:
			primary_string = _string_id_search_show_full_games;
			secondary_string = search.show_full_games ? _string_id_enabled : _string_id_disabled;
			break;
		case _filter_select_item_restore_search_options:
			primary_string = _string_id_restore_search_options;
			secondary_string = _string_id_empty_string;
			break;
		default:
			match_vassert(THIS_FILE, 237, false, "primary_string is uninitialized and is going to be used");
			match_vassert(THIS_FILE, 238, secondary_text==NULL, "secondary_string is uninitialized and is going to be used");
			break;
		}
	}
	else
	{
		match_vassert(THIS_FILE, 244, secondary_text==NULL, "secondary_string is uninitialized and is going to be used");
	}

	if (primary_text != NULL)
	{
		primary_text->set_string_from_string_id(primary_string);
	}

	if (secondary_text != NULL)
	{
		secondary_text->set_string_from_string_id(secondary_string);
	}
}

bool c_filter_select_list::handle_event(s_event_record *event)
{
	return c_list_widget::handle_event(event);
}

#ifndef TAG_BUILD
/* Nobody calls this in the game; the name is ours. */
long c_filter_select_list::get_focused_item_value()
{
	s_list_item_datum *item = (s_list_item_datum *)datum_try_and_get(m_list_data, get_focused_item_index());

	return item ? item->value : NONE;
}
#endif

void c_filter_select_list::item_selected(s_event_record * const &event, long const &data_index)
{
	if (datum_try_and_get(m_list_data, data_index) != NULL)
	{
		short item_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);
		c_screen_widget_setup_parameters parameters;

		switch (item_index)
		{
		case _filter_select_item_map:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_maps_menu::load);
			parameters.load();
			break;
		case _filter_select_item_gametype:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_gametype_menu::load);
			parameters.load();
			break;
		case _filter_select_item_variant:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_variant_menu::load);
			parameters.load();
			break;
		case _filter_select_item_gold_only:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_gold_only_menu::load);
			parameters.load();
			break;
		case _filter_select_item_dedicated_server:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_dedicated_server_menu::load);
			parameters.load();
			break;
		case _filter_select_item_max_players:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_max_players_menu::load);
			parameters.load();
			break;
		case _filter_select_item_favorites:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_favorites_menu::load);
			parameters.load();
			break;
		case _filter_select_item_description:
			virtual_keyboard_invoke(event->controller, _context_new_clan_name, m_search_profile->search.description, NUMBEROF(m_search_profile->search.description));
			break;
		case _filter_select_item_show_full_games:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_search_option_show_full_games_menu::load);
			parameters.load();
			break;
		case _filter_select_item_restore_search_options:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_network_squad_browser::load_for_xbox_live);
			build_default_search(&m_search_profile->search);
			break;
		default:
			match_unreachable(THIS_FILE, 433);
		}
	}
}

c_screen_filter_select::c_screen_filter_select(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_filter_select, channel, window_index, controller_mask),
	m_list(controller_mask)
{
}

void c_screen_filter_select::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, &m_list, 0 } } };

	setup_from_tag(tag_index, &layout_map);
	transfer_focus_to_child(&m_list);
	c_user_interface_widget::initialize();

	c_text_widget *header_text = try_and_get_nth_text_widget(1);

	header_text->set_string_from_string_id(_string_id_key_online);
}

void c_screen_filter_select::update()
{
	c_user_interface_widget::update();
}

bool c_screen_filter_select::handle_event(s_event_record *event)
{
	if (event->type == _event_type_button_press && event->component == _controller_component_button_b)
	{
		user_interface_end_player_profile_editing_nonblocking();
	}

	return c_screen_widget::handle_event(event);
}

c_screen_widget *c_screen_filter_select::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_filter_select *screen = UI_NEW(THIS_FILE, 522)
		c_screen_filter_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 523, screen != NULL);

	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}
