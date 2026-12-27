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

#define THIS_FILE "..\\interface\\screens\\screen_video_settings.cpp"

/* ---------- prototypes */


/* ---------- private code */

template<unsigned int string_count>
inline void get_resolution_string(long resolution_index, wchar_t (&string)[string_count])
{
	c_resolution_edit_list::get_resolution_string(resolution_index, string, string_count);
}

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

void c_video_settings_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 56, item!=NULL);

	c_text_widget *primary_text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));
	c_text_widget *secondary_text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 1, false));
	string_id primary_string;
	string_id secondary_string;

	if (primary_text != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(item->get_data_index());

		switch (index)
		{
		case _video_settings_list_item_resolution:
		{
			wchar_t resolution_string[32];

			primary_string = _string_id_resolution;
			secondary_string = _string_id_invalid;
			get_resolution_string(rasterizer_settings_get_resolution(), resolution_string);
			match_assert(THIS_FILE, 74, secondary_text);
			secondary_text->set_string(resolution_string);
			break;
		}
		case _video_settings_list_item_display_mode:
		{
			primary_string = _string_id_display_mode;
			long display_mode = rasterizer_settings_get_display_mode();
			if (display_mode == _rasterizer_settings_display_mode_borderless)
			{
				display_mode = _rasterizer_settings_display_mode_fullscreen;
			}
			secondary_string = c_display_mode_edit_list::get_string_id_from_display_mode(display_mode);
			break;
		}
		case _video_settings_list_item_brightness_level:
			primary_string = _string_id_brightness_level;
			secondary_string = c_brightness_level_edit_list::get_string_id_from_brightness_level(rasterizer_settings_get_brightness());
			break;
		case _video_settings_list_item_gamma:
			primary_string = _string_id_gamma_setting;
			secondary_string = c_gamma_edit_list::get_string_id_from_gamma(rasterizer_settings_get_gamma());
			break;
		case _video_settings_list_item_anti_aliasing:
			primary_string = _string_id_anti_aliasing;
			secondary_string = c_anti_aliasing_edit_list::get_string_id_from_anti_aliasing(rasterizer_settings_get_antialiasing());
			break;
		case _video_settings_list_item_safe_area:
			primary_string = _string_id_safe_area;
			secondary_string = c_safe_area_edit_list::get_string_id_from_safe_area(rasterizer_settings_get_safe_area());
			break;
		case _video_settings_list_item_level_of_detail:
			primary_string = _string_id_level_of_detail;
			secondary_string = c_lod_edit_list::get_string_id_from_level_of_detail(rasterizer_settings_get_level_of_detail());
			break;
		case _video_settings_list_item_restore_defaults:
			primary_string = _string_id_restore_video_defaults;
			secondary_string = _string_id_empty_string;
			break;
		default:
			match_vassert(THIS_FILE, 131, false, "primary_string is undefined and will be used");
			break;
		}
	}
	else if (secondary_text != NULL)
	{
		match_vassert(THIS_FILE, 137, false, "secondary_string is undefined and will be used");
	}

	if (primary_text != NULL)
	{
		primary_text->set_string_from_string_id(primary_string);
	}

	if (secondary_text != NULL && secondary_string != _string_id_invalid)
	{
		secondary_text->set_string_from_string_id(secondary_string);
	}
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
