#include "mcc/vista.h"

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
#include "shell/halo_guid.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_custom_game_map_select.cpp"

/* ---------- types */

struct s_campaign_level_id;

struct s_map_selection_datum
{
	short identifier;
	unsigned short flags;
	s_halo_guid map_id;
};
static_assert(sizeof(s_map_selection_datum) == 0x14, "s_map_selection_datum");

/* ---------- prototypes */

s_multiplayer_ui_level_definition *levels_get_multiplayer_ui_level(s_campaign_level_id const *map_id);
long legacy_map_id_from_guid(s_halo_guid const &map);
bool user_interface_game_settings_set_map(s_halo_guid const &campaign, s_halo_guid const &map);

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
	m_list_data = user_interface_data_new_tracked("custom game maps", multiplayer_maps->count, sizeof(s_map_selection_datum), THIS_FILE, 45);
	match_assert(THIS_FILE, 46, m_list_data!=NULL);
	data_make_valid(m_list_data);

	c_data_iterator<s_map_selection_datum const> iterator;
	iterator.begin(multiplayer_maps);
	while (iterator.next())
	{
		s_map_selection_datum const *datum = iterator.get_datum();
		long index = datum_new(m_list_data);
		s_map_selection_datum *list_datum = DATUM_GET(m_list_data, index, s_map_selection_datum);
		s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(reinterpret_cast<s_campaign_level_id const *>(&datum->map_id));
		list_datum->flags = 0;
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

void c_custom_game_map_list::custom_game_map_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_map_selection_datum *datum = DATUM_GET(m_list_data, datum_index, s_map_selection_datum);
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
				profile->search.map_id = (e_map_id)legacy_map_id_from_guid(datum->map_id);
#pragma push_macro("memset")
#undef memset
				memset(&profile->search.custom_map_id, 0, sizeof(profile->search.custom_map_id));
#pragma pop_macro("memset")
				s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(reinterpret_cast<s_campaign_level_id const *>(&datum->map_id));
				wcscpy_s(
					profile->search.custom_map_name,
					NUMBEROF(profile->search.custom_map_name),
					multiplayer_ui_level_definition_get_name(level_definition));
				user_interface_save_edit_player_profile_nonblocking();
			}
			else if (!user_interface_game_settings_set_map(k_empty_campaign_id, datum->map_id))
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
