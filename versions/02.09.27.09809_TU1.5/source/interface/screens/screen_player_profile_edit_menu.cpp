/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/screen_appear_offline.h"
#include "interface/screens/screen_controller_settings_menu.h"
#include "interface/screens/screen_multiplayer_profile_settings_menu.h"
#include "interface/screens/screen_player_profile_edit_menu.h"
#include "interface/screens/screen_subtitle_display_setting.h"
#include "interface/screens/screen_voice_mask.h"
#include "interface/screens/screen_voice_through_tv.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_controller_sign_in.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_player_profile_edit_menu.cpp"

/* ---------- public code */

c_player_profile_edit_list::c_player_profile_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_player_profile_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"player profile edit list",
		k_number_of_player_profile_edit_menu_items,
		sizeof(s_list_item_datum),
		THIS_FILE,
		40);
	match_assert(THIS_FILE, 41, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_player_profile_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 59, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = item->try_and_get_nth_text_widget(0);
	string_id string;

	if (text_widget != NULL)
	{
		switch (index)
		{
		case _player_profile_edit_menu_item_controller_settings:
			string = _string_id_controller_settings;
			break;
		case _player_profile_edit_menu_item_multiplayer_settings:
			string = _string_id_appearance_settings;
			break;
		case _player_profile_edit_menu_item_appear_offline:
			string = _string_id_xbox_live_settings;
			break;
		case _player_profile_edit_menu_item_voice_through_tv:
			string = _string_id_voice_output;
			break;
		case _player_profile_edit_menu_item_voice_mask:
			string = _string_id_voice_masking;
			break;
		case _player_profile_edit_menu_item_subtitles:
			string = _string_id_subtitles_settings;
			break;
		default:
			string = _string_id_invalid;
			break;
		}

		text_widget->set_string_from_string_id(string);
	}
}

void c_player_profile_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	void *datum = datum_try_and_get(m_list_data, datum_index);
	if (datum != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

		switch (index)
		{
		case _player_profile_edit_menu_item_controller_settings:
			load_console_screen(FLAG(event->controller), c_screen_controller_settings_menu::load);
			break;
		case _player_profile_edit_menu_item_multiplayer_settings:
			load_console_screen(FLAG(event->controller), c_screen_multiplayer_setting_menu::load);
			break;
		case _player_profile_edit_menu_item_appear_offline:
			{
				c_screen_widget_setup_parameters setup_parameters;
				setup_parameters.initialize(
					FLAG(event->controller),
					_user_interface_channel_gameshell_dialog,
					_console_window,
					c_screen_xbox_live_appear_offline::load);
				setup_parameters.load();
			}
			break;
		case _player_profile_edit_menu_item_voice_through_tv:
			{
				c_screen_widget_setup_parameters setup_parameters;
				setup_parameters.initialize(
					FLAG(event->controller),
					_user_interface_channel_gameshell_dialog,
					get_render_window(),
					c_screen_voice_through_tv::load);
				setup_parameters.load();
			}
			break;
		case _player_profile_edit_menu_item_voice_mask:
			{
				c_screen_widget_setup_parameters setup_parameters;
				setup_parameters.initialize(
					FLAG(event->controller),
					_user_interface_channel_gameshell_dialog,
					get_render_window(),
					c_screen_voice_mask::load);
				setup_parameters.load();
			}
			break;
		case _player_profile_edit_menu_item_subtitles:
			{
				c_screen_widget_setup_parameters setup_parameters;
				setup_parameters.initialize(
					FLAG(event->controller),
					_user_interface_channel_gameshell_dialog,
					get_render_window(),
					c_screen_subtitle_display_setting::load);
				setup_parameters.load();
			}
			break;
		default:
			error(_error_silent, "c_player_profile_edit_list::setting_selected invalid item selected");
			break;
		}
	}
}

bool c_screen_player_profile_edit::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			{
				long profile_index = user_interface_get_edit_player_profile_index();
				if (m_sign_in_after_edit)
				{
					if (user_interface_controller_is_player_profile_valid(event->controller))
					{
						c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(event->controller);
						sign_in_setup->switch_profile(profile_index);
					}
					else
					{
						user_interface_controller_sign_in_profile(event->controller, profile_index);
					}
				}
				user_interface_end_player_profile_editing_nonblocking();
				user_interface_go_back(get_channel(), get_render_window());
				handled = true;
			}
			break;
		}
	}
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}
	return handled;
}
