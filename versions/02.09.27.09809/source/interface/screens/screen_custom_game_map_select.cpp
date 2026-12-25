/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_custom_game_map_select.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_custom_game_map_select.cpp"

/* ---------- globals */

bool g_force_multiplayer_maps_unlocked = false;

/* ---------- public code */

c_custom_game_map_list::c_custom_game_map_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_editing_playlist(false),
	m_item_selected_slot(this, &c_custom_game_map_list::custom_game_map_selected)
{
	s_data_array *multiplayer_maps = levels_get_multiplayer_map_handles();
	m_list_data = user_interface_data_new_tracked("custom game maps", multiplayer_maps->count, sizeof(s_level_handle_datum), THIS_FILE, 44);
	match_assert(THIS_FILE, 45, m_list_data!=NULL);
	data_make_valid(m_list_data);

	bool unlocked = g_force_multiplayer_maps_unlocked;
	e_map_id campaign_final_map = levels_get_campaign_highest_map_id(_campaign_id_default);
	e_map_id max_solo_level = user_interface_get_highest_completed_solo_level();
	if (max_solo_level >= campaign_final_map)
	{
		unlocked = true;
	}

	c_data_iterator<s_level_handle_datum const> iterator;
	iterator.begin(multiplayer_maps);
	while (iterator.next())
	{
		s_level_handle_datum const *datum = iterator.get_datum();
		if (!datum->requires_unlock || unlocked)
		{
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
	match_assert(THIS_FILE, 140, item!=NULL);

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
			if (!user_interface_game_settings_set_map(_campaign_id_none, datum->map_id))
			{
				error(_error_silent, "### ERROR unable to change map in game settings");
			}
			get_parent_screen()->transition_out();
		}
	}
	else
	{
		error(_error_silent, "!!! INVALID MAP !!!");
	}
}

void c_screen_custom_game_map_select::update()
{
	c_bitmap_widget *map_bitmap = try_and_get_nth_bitmap_widget(1);
	c_text_widget *description_text = try_and_get_nth_text_widget(2);
	s_level_handle_datum *datum = static_cast<s_level_handle_datum *>(datum_try_and_get(m_list.get_list_data(), m_list.get_focused_item_index()));
	if (datum != NULL)
	{
		s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(datum->map_id);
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

	c_user_interface_widget::update();
}
