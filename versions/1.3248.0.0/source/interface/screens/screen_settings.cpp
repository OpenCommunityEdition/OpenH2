#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_about_dialog.h"
#include "interface/screens/screen_audio_settings.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_network_adapter.h"
#include "interface/screens/screen_settings.h"
#include "interface/screens/screen_single_player_profile_select.h"
#include "interface/screens/screen_variant_game_engine_type.h"
#include "interface/screens/screen_video_settings.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "shell/shell.h"
#include "shell/shell_title_version.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_settings.cpp"

/* ---------- public code */

c_settings_list::c_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_settings_list::setting_selected),
	m_has_last_item(false)
{
	m_list_data = user_interface_data_new_tracked("settings list", get_list_item_array_count(), sizeof(s_list_item_datum), THIS_FILE, 35);
	match_assert(THIS_FILE, 36, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

long c_settings_list::get_list_item_array_count()
{
	return m_has_last_item ? k_settings_list_item_count : k_settings_list_item_count - 1;
}

void c_settings_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	void *datum = datum_try_and_get(m_list_data, datum_index);
	if (datum != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
		c_screen_widget_setup_parameters parameters;

		switch (index)
		{
		case _settings_list_item_player_profiles:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_screen, _console_window, c_screen_single_player_profile_select_fancy::load);
			parameters.load();
			break;
		case _settings_list_item_game_types:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_screen, _console_window, c_screen_game_engine_category::load_for_editing);
			parameters.load();
			break;
		case _settings_list_item_video:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_screen, _console_window, c_screen_video_settings::load);
			parameters.load();
			break;
		case _settings_list_item_audio:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_screen, _console_window, c_screen_audio_settings::load);
			parameters.load();
			break;
		case _settings_list_item_network_adapter:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_network_adapter_menu::load);
			parameters.load();
			break;
		case _settings_list_item_about:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_about_dialog_menu::load);
			parameters.load();
			break;
		case _settings_list_item_last:
			break;
		default:
			match_unreachable(THIS_FILE, 174);
		}
	}
}
