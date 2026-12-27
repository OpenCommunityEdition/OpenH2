/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_custom_game_map_select.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_custom_map_text.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_custom_game_map_select.cpp"

/* ---------- prototypes */

/* of user_interface_memory.cpp */
void user_interface_memory_print_usage(void);

/* ---------- globals */

bool g_force_multiplayer_maps_unlocked = false;

/* for one update after the other list has come */
static bool g_map_list_was_changed;

/* ---------- public code */

c_custom_game_map_list::c_custom_game_map_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_editing_playlist(false),
	m_item_selected_slot(this, &c_custom_game_map_list::custom_game_map_selected),
	m_for_player_search(false)
{
	s_data_array *multiplayer_maps = levels_get_multiplayer_map_handles();
	m_list_data = user_interface_data_new_tracked("custom game maps", multiplayer_maps->count, sizeof(s_level_handle_datum), THIS_FILE, 45);
	match_assert(THIS_FILE, 46, m_list_data!=NULL);
	data_make_valid(m_list_data);

	/* since 2007 every map is unlocked */
	levels_get_campaign_highest_map_id(_campaign_id_default);
	user_interface_get_highest_completed_solo_level();

	c_data_iterator<s_level_handle_datum const> iterator;
	iterator.begin(multiplayer_maps);
	while (iterator.next())
	{
		s_level_handle_datum const *datum = iterator.get_datum();
		long index = datum_new(m_list_data);
		s_level_handle_datum *list_datum = DATUM_GET(m_list_data, index, s_level_handle_datum);
		s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(datum->map_id);
		list_datum->requires_unlock = datum->requires_unlock;
		list_datum->map_id = datum->map_id;
		if (level != NULL && level->bitmap.index != NONE)
		{
			user_interface_precache_bitmaps_from_tag(level->bitmap.index);
		}
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_custom_game_map_list::initialize()
{
	c_list_widget::initialize();

	if (!m_editing_playlist)
	{
		try_setting_list_to_last_used_profile();
	}
}

void c_custom_game_map_list::try_setting_list_to_last_used_profile()
{
	e_map_id last_map = global_preferences_get_last_used_custom_game_map();
	if (last_map != _map_id_none)
	{
		c_data_iterator<s_level_handle_datum> iterator;
		iterator.begin(m_list_data);
		while (iterator.next())
		{
			s_level_handle_datum *datum = iterator.get_datum();
			s_multiplayer_ui_level_definition const *level_def = levels_get_multiplayer_ui_level(datum->map_id);
			if (level_def->map_id == last_map)
			{
				restore_focused_list_item_by_datum_index(iterator.get_index());
				break;
			}
		}
	}
}

void c_custom_game_map_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 143, item!=NULL);

	long datum_index = item->get_data_index();
	if (datum_index != NONE)
	{
		s_level_handle_datum *datum = DATUM_GET(m_list_data, datum_index, s_level_handle_datum);
		s_multiplayer_ui_level_definition const *level_def = levels_get_multiplayer_ui_level(datum->map_id);
		c_text_widget *text = item->try_and_get_nth_text_widget(0);
		if (text != NULL)
		{
			text->set_string(multiplayer_ui_level_definition_get_name(level_def));
		}
	}
}

void c_custom_game_map_list::custom_game_map_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_level_handle_datum *datum = DATUM_GET(m_list_data, datum_index, s_level_handle_datum);
		if (m_editing_playlist)
		{
			console_printf("playlist support removed");
			user_interface_go_back_to_screen(get_channel(), get_render_window(), _screen_playlist_edit);
		}
		else
		{
			if (m_for_player_search)
			{
				s_player_profile *profile = user_interface_get_edit_player_profile();
				profile->search.maps = _player_profile_search_maps_specific;
				profile->search.map_id = datum->map_id;
				csmemset(&profile->search.custom_map_id, 0, sizeof(profile->search.custom_map_id));
				s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(datum->map_id);
				wcscpy_s(
					profile->search.custom_map_name,
					NUMBEROF(profile->search.custom_map_name),
					multiplayer_ui_level_definition_get_name(level_definition));
				user_interface_save_edit_player_profile_nonblocking();
			}
			else if (!user_interface_game_settings_set_map(_campaign_id_none, datum->map_id))
			{
				error(_error_silent, "### ERROR unable to change map in game settings");
			}

			c_screen_widget *screen = get_parent_screen();
			e_user_interface_channel channel = screen->get_channel();
			e_window_index window = screen->get_render_window();
			user_interface_go_back(channel, window);
		}
	}
	else
	{
		error(_error_silent, "!!! INVALID MAP !!!");
	}
}

void c_screen_custom_game_map_select::initialize(c_screen_widget_setup_parameters *parameters)
{
	m_header_strings[_map_list_default] = _string_id_mp_base_map_select_default_map_header;
	m_header_strings[_map_list_custom] = _string_id_mp_base_map_select_custom_map_header;

	s_user_interface_screen_widget_definition const *definition = get_screen_definition();
	match_assert(THIS_FILE, 231, definition);
	if (definition->panes.count <= 0)
	{
		error(_error_silent, "screen tag for screen id #%d had no pane blocks defined", m_id);
	}
	else
	{
		match_assert(THIS_FILE, 238, definition->screen_id == m_id);
		c_screen_with_menu::initialize(parameters);

		/* the second list is set up from the same block of the tag */
		remove_one_child(m_menu);
		add_child_widget(&m_custom_map_list);
		m_custom_map_list.initialize();
		m_custom_map_list.remove_all_items();
		m_custom_map_list.setup_from_tag_block(false);
		remove_one_child(&m_custom_map_list);
		add_child_widget(m_menu);

		m_custom_map_list.set_select_items_on_focus(false);
		m_list.set_select_items_on_focus(false);

		c_normal_text_widget *text = (c_normal_text_widget *)try_and_get_nth_text_widget(4);
		m_respect_rights_text = *text;
		m_respect_rights_text.set_string(custom_map_get_respect_rights_text());
		m_respect_rights_text.clear_links();

		rectangle2d bounds;
		bounds.x0 = -530;
		bounds.y0 = -410;
		bounds.x1 = 580;
		bounds.y1 = -550;
		m_respect_rights_text.set_bounds(&bounds);
		m_respect_rights_text.set_font((e_font_id)5);

		real_rgb_color color;
		color.red = 99.f / 255.f;
		color.green = 148.f / 255.f;
		color.blue = 193.f / 255.f;
		m_respect_rights_text.get_text()->set_color(&color);
		add_child_widget(&m_respect_rights_text);
	}
}

void c_screen_custom_game_map_select::dispose()
{
	m_menu = &m_list;
	m_custom_map_list.dispose();
	c_screen_with_menu::dispose();
	remove_one_child(&m_respect_rights_text);
}

bool c_screen_custom_game_map_select::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_mouse_click)
	{
		handled = handle_mouse_event_for_tabs(event);
	}

	if (!handled)
	{
		if (event->type == _event_type_tab_left)
		{
			m_active_list++;
			m_active_list_changed = true;
			handled = true;
		}
		else if (event->type == _event_type_tab_right)
		{
			m_active_list--;
			m_active_list_changed = true;
			handled = true;
		}

		m_active_list = m_active_list < 0 ? k_number_of_map_lists - 1 : (m_active_list == k_number_of_map_lists ? 0 : m_active_list);

		if (!handled)
		{
			handled = c_screen_with_menu::handle_event(event);
		}
	}

	return handled;
}

bool c_screen_custom_game_map_select::handle_mouse_event_for_tabs(s_event_record *event)
{
	bool handled = true;
	point2d cursor;
	user_interface_get_cursor_position(&cursor);

	if (m_special_widgets[_special_widget_tab_left] != NULL && m_special_widgets[_special_widget_tab_left]->point_in_unprojected_bounds(&cursor))
	{
		event->type = _event_type_tab_left;
		handle_event(event);
	}
	else if (m_special_widgets[_special_widget_tab_right] != NULL && m_special_widgets[_special_widget_tab_right]->point_in_unprojected_bounds(&cursor))
	{
		event->type = _event_type_tab_right;
		handle_event(event);
	}
	else
	{
		handled = false;
	}

	return handled;
}

void c_screen_custom_game_map_select::update()
{
	c_bitmap_widget *map_bitmap = try_and_get_nth_bitmap_widget(1);
	map_bitmap->set_bitmap(NULL);
	c_text_widget *description_text = try_and_get_nth_text_widget(2);
	description_text->set_string_from_string_id(_string_id_mp_map_select_no_maps_found);
	c_text_widget *header_text = try_and_get_nth_text_widget(3);

	if (g_map_list_was_changed)
	{
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(m_menu->get_focused_item_index()) && m_menu->get_children() != NULL)
		{
			m_menu->get_children()->lost_focus(_user_interface_focus_controller);
		}
		g_map_list_was_changed = false;
	}

	if (m_active_list_changed)
	{
		user_interface_play_sound(_user_interface_sound_effect_selection);
		set_focus(_user_interface_focus_controller, true);
		m_menu->remove_highlight_from_all_items(_user_interface_focus_controller);
		m_menu->remove_highlight_from_all_items(_user_interface_focus_mouse);
		remove_one_child(m_menu);
		m_menu->set_visible(false);

		if (m_active_list == _map_list_default)
		{
			m_menu = &m_list;
		}
		else
		{
			m_menu = &m_custom_map_list;
		}

		add_child_widget(m_menu);
		m_active_list_changed = false;
		m_menu->set_visible(true);
		m_menu->reset_list_item_indices();
		m_menu->set_focus(_user_interface_focus_controller, true);

		if (m_active_list == _map_list_default)
		{
			m_list.try_setting_list_to_last_used_profile();
		}
		else
		{
			m_custom_map_list.try_setting_list_to_last_used_map();
		}

		long focused_item_index = m_menu->get_focused_item_index();
		if (focused_item_index != NONE)
		{
			m_menu->remove_highlight_from_all_items(_user_interface_focus_controller);
			m_menu->restore_focused_list_item_by_absolute_index((short)focused_item_index);
		}

		user_interface_memory_print_usage();
		g_map_list_was_changed = true;
	}

	if (m_active_list == _map_list_custom)
	{
		header_text->set_string_from_string_id(_string_id_mp_base_map_select_custom_map_header);

		if (user_interface_guide_get()->has_user_created_content_privilege())
		{
			s_data_array *list_data = m_custom_map_list.get_list_data();
			if (list_data != NULL)
			{
				s_map_id *map_id = static_cast<s_map_id *>(datum_try_and_get(list_data, m_custom_map_list.get_focused_item_index()));
				s_multiplayer_map_level_definition level_definition;
				if (map_id != NULL && levels_get_multiplayer_level_from_map_id(map_id, &level_definition))
				{
					if (map_bitmap != NULL)
					{
						map_bitmap->set_bitmap(level_definition.bitmap);
					}
					if (description_text != NULL)
					{
						description_text->set_string(level_definition.description[get_current_language()]);
					}
				}
			}
		}
		else if (description_text != NULL)
		{
			description_text->set_string(custom_map_get_member_content_disabled_text());
		}
	}
	else
	{
		s_level_handle_datum *datum = static_cast<s_level_handle_datum *>(datum_try_and_get(m_list.get_list_data(), m_list.get_focused_item_index()));
		header_text->set_string_from_string_id(_string_id_mp_base_map_select_default_map_header);

		if (datum != NULL)
		{
			s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(datum->map_id);
			header_text->set_string_from_string_id(_string_id_mp_base_map_select_default_map_header);
			if (level_definition != NULL)
			{
				if (map_bitmap != NULL)
				{
					bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(level_definition->bitmap.index, 0);
					map_bitmap->set_bitmap(bitmap);
				}
				if (description_text != NULL)
				{
					description_text->set_string(level_definition->description[get_current_language()]);
				}
			}
		}
	}

	m_respect_rights_text.set_visible(m_active_list == _map_list_custom);
	c_user_interface_widget::update();
}
