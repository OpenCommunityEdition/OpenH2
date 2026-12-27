/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_single_player_difficulty_select.h"
#include "interface/screens/screen_single_player_level_select.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_utilities.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/loading.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_single_player_level_select.cpp"

/* ---------- globals */

bool g_force_campaign_maps_unlocked = false;

/* ---------- public code */

c_single_player_level_list::c_single_player_level_list(short controller_mask, bool coop) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_single_player_level_list::single_player_level_selected),
	m_coop(coop),
	m_has_persistent_storage(false)
{
	e_campaign_id campaign = _campaign_id_default;
	s_data_array *campaign_level_handles = levels_get_campaign_map_handles(campaign);
	e_map_id highest_completed = user_interface_get_highest_completed_solo_level();
	if (get_coop())
	{
		highest_completed = MAX(highest_completed, (e_map_id)(_map_id_first_coop - 1));
	}

	user_interface_set_selected_campaign_id(campaign);
	match_assert(THIS_FILE, 62, campaign_level_handles);

	m_list_data = user_interface_data_new_tracked("campaign level handles", campaign_level_handles->count, sizeof(s_level_handle_datum), THIS_FILE, 67);
	match_assert(THIS_FILE, 68, m_list_data!=NULL);
	data_make_valid(m_list_data);

	c_data_iterator<s_level_handle_datum> iterator;
	iterator.begin(campaign_level_handles);
	while (iterator.next())
	{
		s_level_handle_datum *datum = iterator.get_datum();
		if (get_coop() && datum->map_id < _map_id_first_coop)
		{
			/* not available in co-op */
		}
		else
		{
			long index = datum_new(m_list_data);
			s_level_handle_datum *list_datum = DATUM_GET(m_list_data, index, s_level_handle_datum);
			s_campaign_ui_level_definition const *level_def = levels_get_ui_campaign_map(_campaign_id_default, datum->map_id);
			list_datum->requires_unlock = datum->requires_unlock;
			list_datum->map_id = datum->map_id;
			m_last_map_id = datum->map_id;
			if (level_def != NULL && level_def->bitmap.index != NONE)
			{
				user_interface_precache_bitmaps_from_tag(level_def->bitmap.index);
			}
			if (!g_force_campaign_maps_unlocked && datum->map_id > highest_completed)
			{
				break;
			}
		}
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_single_player_level_list::initialize()
{
	e_map_id last_level = user_interface_get_last_campaign_level();
	c_list_widget::initialize();

	if (last_level <= m_last_map_id)
	{
		c_data_iterator<s_level_handle_datum> iterator;
		iterator.begin(m_list_data);
		while (iterator.next())
		{
			if (last_level == iterator.get_datum()->map_id)
			{
				restore_focused_list_item_by_datum_index(iterator.get_index());
				break;
			}
		}
	}

	set_select_items_on_focus(false);
}

bool c_single_player_level_list::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_automation)
	{
		switch (event->event_value)
		{
		case _automation_mode_campaign_single_player:
		{
			long focused_index = get_focused_item_index();
			single_player_level_selected(event, focused_index);
			handled = true;
			break;
		}
		default:
			console_printf("unhandled automation type");
			break;
		}
	}

	if (!handled)
	{
		handled = c_list_widget::handle_event(event);
	}

	return handled;
}

void c_single_player_level_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 176, item!=NULL);

	long datum_index = item->get_data_index();
	if (datum_index != NONE)
	{
		s_level_handle_datum *datum = DATUM_GET(m_list_data, datum_index, s_level_handle_datum);
		s_campaign_ui_level_definition const *level = levels_get_ui_campaign_map(_campaign_id_default, datum->map_id);
		if (level != NULL)
		{
			c_text_widget *text = item->try_and_get_nth_text_widget(0);
			match_assert(THIS_FILE, 187, text!=NULL);
			text->set_string(campaign_ui_level_definition_get_name(level));
		}
	}
}

void c_single_player_level_list::single_player_level_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		long profile_index = user_interface_get_solo_campaign_player_profile_index();
		if (profile_index != NONE)
		{
			if (game_state_make_valid_persistent_storage(profile_index))
			{
				m_has_persistent_storage = true;
			}
			else
			{
				display_error_dialog_ok(
					_user_interface_channel_game_error,
					_ui_error_need_more_space_for_saved_game,
					_console_window,
					FLAG(event->controller),
					NULL,
					NULL);
			}
		}

		if (m_has_persistent_storage || get_coop())
		{
			s_level_handle_datum *datum = DATUM_GET(m_list_data, datum_index, s_level_handle_datum);
			s_campaign_runtime_level_definition const *level_data = levels_get_runtime_campaign_map(_campaign_id_default, datum->map_id);
			wchar_t scenario_path[256];

			match_assert(THIS_FILE, 227, level_data);
			if (!MultiByteToWideChar(CP_UTF8, 0, level_data->scenario_file, NONE, scenario_path, NUMBEROF(scenario_path)))
			{
				error(_error_silent, "Fail to change scenario_path from char to wchar!");
			}

			user_interface_set_selected_campaign_map_id(level_data->map_id);
			if (user_interface_squad_is_leader())
			{
				user_interface_game_settings_set_map(_campaign_id_default, level_data->map_id);
			}
			user_interface_set_last_campaign_level(level_data->map_id);
			main_load_map(scenario_path, _map_load_type_precache);
			if (get_coop())
			{
				get_parent_screen()->transition_out();
			}
			else
			{
				c_screen_widget_setup_parameters setup_parameters;
				setup_parameters.initialize(
					FLAG(event->controller),
					_user_interface_channel_gameshell_screen,
					_console_window,
					c_screen_single_player_difficulty_select::load_for_single_player);
				setup_parameters.load();
			}
		}
	}
	else
	{
		error(_error_silent, "invalid single player level selected");
	}
}

void c_screen_single_player_level_select::update()
{
	long focused_index = m_list.get_focused_item_index();
	s_level_handle_datum *datum = static_cast<s_level_handle_datum *>(datum_try_and_get(m_list.get_list_data(), focused_index));
	if (datum != NULL)
	{
		s_campaign_ui_level_definition const *level_definition = levels_get_ui_campaign_map(_campaign_id_default, datum->map_id);
		if (level_definition != NULL)
		{
			c_bitmap_widget *level_bitmap = try_and_get_nth_bitmap_widget(0);
			c_text_widget *level_description = try_and_get_nth_text_widget(2);
			if (level_bitmap != NULL)
			{
				bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(level_definition->bitmap.index, 0);
				level_bitmap->set_bitmap(bitmap);
			}
			level_description->set_string(campaign_ui_level_definition_get_description(level_definition));
		}
	}

	c_user_interface_widget::update();
}
