#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_anti_aliasing.h"
#include "interface/screens/screen_brightness_level.h"
#include "interface/screens/screen_display_mode.h"
#include "interface/screens/screen_gamma_setting.h"
#include "interface/screens/screen_lod_setting.h"
#include "interface/screens/screen_resolution.h"
#include "interface/screens/screen_restore_video_defaults.h"
#include "interface/screens/screen_safe_area_setting.h"
#include "interface/screens/screen_video_settings.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_settings.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_video_settings.cpp"

/* ---------- public code */

c_video_settings_list::c_video_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_video_settings_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("video settings list", k_number_of_video_settings_list_items, sizeof(s_list_item_datum), THIS_FILE, 31);
	match_assert(THIS_FILE, 32, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_video_settings_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_try_and_get(m_list_data, datum_index) != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
		c_screen_widget_setup_parameters parameters;

		switch (index)
		{
		case _video_settings_list_item_resolution:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_resolution_menu::load);
			parameters.load();
			break;
		case _video_settings_list_item_display_mode:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_display_mode_menu::load);
			parameters.load();
			break;
		case _video_settings_list_item_brightness_level:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_brightness_level_menu::load);
			parameters.load();
			break;
		case _video_settings_list_item_gamma:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_gamma_menu::load);
			parameters.load();
			break;
		case _video_settings_list_item_anti_aliasing:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_anti_aliasing_menu::load);
			parameters.load();
			break;
		case _video_settings_list_item_safe_area:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_safe_area_menu::load);
			parameters.load();
			break;
		case _video_settings_list_item_level_of_detail:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_lod_menu::load);
			parameters.load();
			break;
		case _video_settings_list_item_restore_defaults:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_restore_video_defaults_setting_menu::load);
			parameters.load();
			break;
		default:
			match_unreachable(THIS_FILE, 289);
			break;
		}
	}
}
