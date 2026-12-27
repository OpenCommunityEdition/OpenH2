/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_filter_select.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_search_options.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_search_options.cpp"

/* ---------- public code */

c_search_options_list::c_search_options_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_search_options_list::item_selected),
	m_profile(NULL)
{
	m_list_data = user_interface_data_new_tracked("search options list", k_number_of_search_options_list_items, sizeof(s_list_item_datum), THIS_FILE, 47);
	match_assert(THIS_FILE, 48, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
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
	m_profile = user_interface_get_edit_player_profile();

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

c_search_options_list::~c_search_options_list()
{
	user_interface_save_edit_player_profile_nonblocking();
}

void c_search_options_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 84, item!=NULL);

	c_text_widget *text = item->try_and_get_nth_text_widget(0);
	if (text != NULL)
	{
		long datum_index = item->get_data_index();
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

		switch (index)
		{
		case 0:
			text->set_string_from_string_id(_string_id_empty_string);
			break;
		}
	}
}

bool c_search_options_list::handle_event(s_event_record *event)
{
	if (event->type == _event_type_button_press && event->component == _controller_component_button_x)
	{
		c_screen_widget_setup_parameters parameters;

		parameters.initialize(FLAG(event->controller), get_channel(), get_render_window(), c_screen_filter_select::load);
		parameters.load();

		return true;
	}

	return c_list_widget::handle_event(event);
}

void c_search_options_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	void *datum = datum_try_and_get(m_list_data, datum_index);
	if (datum != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
		c_screen_widget_setup_parameters parameters;

		switch (index)
		{
		case 0:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_online_menu, _console_window, c_screen_network_squad_browser::load_for_xbox_live);
			if (user_interface_get_edit_player_profile_index() != NONE)
			{
				user_interface_end_player_profile_editing_nonblocking();
			}
			parameters.m_unknownC++;
			parameters.load();
			break;
		default:
			match_unreachable(THIS_FILE, 178);
		}
	}
}

long c_search_options_list::get_focused_item_value()
{
	s_list_item_datum *datum = (s_list_item_datum *)datum_try_and_get(m_list_data, get_focused_item_index());

	return datum != NULL ? datum->value : NONE;
}

c_screen_widget *c_screen_search_options::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_widget *screen = UI_NEW(THIS_FILE, 200)
		c_screen_search_options(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 201, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_widget *(*c_screen_search_options::get_load_function())(c_screen_widget_setup_parameters *)
{
	return c_screen_search_options::load;
}

c_screen_search_options::c_screen_search_options(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget((e_screen_id)287, channel, window_index, controller_mask),
	m_list(controller_mask)
{
}

void c_screen_search_options::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, &m_list, 0 } } };

	setup_from_tag(tag_index, &layout_map);
	transfer_focus_to_child(&m_list);
	c_user_interface_widget::initialize();

	c_text_widget *key_text = try_and_get_nth_text_widget(1);
	key_text->set_string_from_string_id(_string_id_key_online);
}

void c_screen_search_options::update()
{
	update_options();
	c_user_interface_widget::update();
}

bool c_screen_search_options::handle_event(s_event_record *event)
{
	return c_screen_widget::handle_event(event);
}

/* ---------- private code */

void c_screen_search_options::update_options()
{
	s_player_profile *search_profile = m_list.get_profile();
	match_assert(THIS_FILE, 287, search_profile);

	s_player_profile_search search = search_profile->search;

	c_bitmap_widget *map_bitmap_block = (c_bitmap_widget *)try_and_get_nth_widget_of_type(_widget_type_bitmap, 1, false);
	c_bitmap_widget *gametype_bitmap_block = (c_bitmap_widget *)try_and_get_nth_widget_of_type(_widget_type_bitmap, 2, false);
	c_text_widget *map_text_block = try_and_get_nth_text_widget(4);
	c_text_widget *gametype_text_block = try_and_get_nth_text_widget(3);
	c_text_widget *gold_only_text_block = try_and_get_nth_text_widget(5);
	c_text_widget *dedicated_server_text_block = try_and_get_nth_text_widget(6);
	c_text_widget *max_players_text_block = try_and_get_nth_text_widget(7);
	c_text_widget *favorites_text_block = try_and_get_nth_text_widget(8);
	c_text_widget *show_full_games_text_block = try_and_get_nth_text_widget(9);
	c_text_widget *description_text_block = try_and_get_nth_text_widget(10);

	match_assert(THIS_FILE, 307, map_text_block);

	map_text_block->set_string_from_string_id(_string_id_search_map);
	gametype_text_block->set_string_from_string_id(_string_id_search_gametype);
	gold_only_text_block->set_string_from_string_id(_string_id_search_gold_only);
	dedicated_server_text_block->set_string_from_string_id(_string_id_search_dedicated_server);
	max_players_text_block->set_string_from_string_id(_string_id_search_max_players);
	favorites_text_block->set_string_from_string_id(_string_id_search_favorites);
	show_full_games_text_block->set_string_from_string_id(_string_id_search_show_full_games);
	description_text_block->set_string_from_string_id(_string_id_search_description);
	map_bitmap_block->set_bitmap(NULL);
	gametype_bitmap_block->set_bitmap(NULL);

	if (search.specific_variant)
	{
		gametype_text_block->get_text()->set_string(search.game_variant_name);
	}
	else if (search.gametype == _player_profile_search_gametype_all)
	{
		gametype_text_block->set_string_from_string_id(_string_id_search_all_gametypes);
	}
	else
	{
		c_static_wchar_string<512> gametype_name;

		switch (search.gametype)
		{
		case _player_profile_search_gametype_slayer:
			user_interface_global_string_get(_string_id_slayer, &gametype_name);
			gametype_text_block->set_string(gametype_name.get_string());
			break;
		case _player_profile_search_gametype_oddball:
			user_interface_global_string_get(_string_id_oddball, &gametype_name);
			gametype_text_block->set_string(gametype_name.get_string());
			break;
		case _player_profile_search_gametype_juggernaut:
			user_interface_global_string_get(_string_id_juggernaut, &gametype_name);
			gametype_text_block->set_string(gametype_name.get_string());
			break;
		case _player_profile_search_gametype_king_of_the_hill:
			user_interface_global_string_get(_string_id_koth, &gametype_name);
			gametype_text_block->set_string(gametype_name.get_string());
			break;
		case _player_profile_search_gametype_capture_the_flag:
			user_interface_global_string_get(_string_id_ctf, &gametype_name);
			gametype_text_block->set_string(gametype_name.get_string());
			break;
		case _player_profile_search_gametype_assault:
			user_interface_global_string_get(_string_id_assault, &gametype_name);
			gametype_text_block->set_string(gametype_name.get_string());
			break;
		case _player_profile_search_gametype_territories:
			user_interface_global_string_get(_string_id_territories, &gametype_name);
			gametype_text_block->set_string(gametype_name.get_string());
			break;
		}
	}
	gametype_text_block->set_visible(true);

	short gametype_sprite_frame;
	if (search.gametype == _player_profile_search_gametype_all)
	{
		gametype_sprite_frame = 10;
	}
	else
	{
		switch (search.gametype)
		{
		case _player_profile_search_gametype_slayer:
			gametype_sprite_frame = 0;
			break;
		case _player_profile_search_gametype_oddball:
			gametype_sprite_frame = 3;
			break;
		case _player_profile_search_gametype_juggernaut:
			gametype_sprite_frame = 4;
			break;
		case _player_profile_search_gametype_king_of_the_hill:
			gametype_sprite_frame = 1;
			break;
		case _player_profile_search_gametype_capture_the_flag:
			gametype_sprite_frame = 6;
			break;
		case _player_profile_search_gametype_assault:
			gametype_sprite_frame = 7;
			break;
		case _player_profile_search_gametype_territories:
			gametype_sprite_frame = 8;
			break;
		default:
			match_unreachable(THIS_FILE, 423);
		}
	}
	gametype_bitmap_block->set_current_sprite_frame(gametype_sprite_frame);
	gametype_bitmap_block->set_visible(true);

	switch (search.maps)
	{
	case _player_profile_search_maps_all:
		map_text_block->append_string_from_string_id(_string_id_search_all_maps);
		break;
	case _player_profile_search_maps_default:
		map_text_block->append_string_from_string_id(_string_id_search_default_maps);
		break;
	case _player_profile_search_maps_custom:
		map_text_block->append_string_from_string_id(_string_id_search_custom_maps);
		break;
	default:
		if (search.maps == _player_profile_search_maps_specific)
		{
			s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(search.map_id);

			map_text_block->get_text()->append_string(multiplayer_ui_level_definition_get_name(level_definition));
			map_bitmap_block->set_bitmap(bitmap_group_try_and_get_bitmap(level_definition->bitmap.index, 0));
			break;
		}
		else
		{
			s_multiplayer_map_level_definition level_definition;

			if (levels_get_multiplayer_level_from_map_id(&search.custom_map_id, &level_definition))
			{
				map_text_block->get_text()->append_string(multiplayer_map_level_definition_get_name(&level_definition));
				map_bitmap_block->set_bitmap(level_definition.bitmap);
			}
		}
		break;
	}

	switch (search.gold_only)
	{
	case _player_profile_search_setting_on:
		gold_only_text_block->append_string_from_string_id(_string_id_on);
		break;
	case _player_profile_search_setting_only:
		gold_only_text_block->append_string_from_string_id(_string_id_only);
		break;
	case _player_profile_search_setting_off:
		gold_only_text_block->append_string_from_string_id(_string_id_off);
		break;
	}

	switch (search.dedicated_server)
	{
	case 0:
		dedicated_server_text_block->append_string_from_string_id(_string_id_on);
		break;
	case 1:
		dedicated_server_text_block->append_string_from_string_id(_string_id_off);
		break;
	case 2:
		dedicated_server_text_block->append_string_from_string_id(_string_id_only);
		break;
	}

	max_players_text_block->append_string_from_string_id(string_id_number(search.max_players));
	favorites_text_block->append_string_from_string_id(search.favorites_only ? _string_id_only : _string_id_on);
	show_full_games_text_block->append_string_from_string_id(search.show_full_games ? _string_id_enabled : _string_id_disabled);
	description_text_block->get_text()->append_string(search.description);
}
