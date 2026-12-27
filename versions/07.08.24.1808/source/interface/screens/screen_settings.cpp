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

#define THIS_FILE "..\\interface\\screens\\screen_settings.cpp"

/* ---------- public code */

c_settings_list::c_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_settings_list::setting_selected),
	m_has_last_item(false)
{
	m_list_data = user_interface_data_new_tracked("settings list", get_list_item_array_count(), sizeof(s_list_item_datum), THIS_FILE, 41);
	match_assert(THIS_FILE, 42, m_list_data!=NULL);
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

void c_settings_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 67, item!=NULL);

	c_text_widget *text = item->try_and_get_nth_text_widget(0);
	if (text != NULL)
	{
		long datum_index = item->get_data_index();
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

		switch (index)
		{
		case _settings_list_item_player_profiles:
			text->set_string_from_string_id(_string_id_settings_player_profile);
			break;
		case _settings_list_item_game_types:
			text->set_string_from_string_id(_string_id_settings_variant);
			break;
		case _settings_list_item_video:
			text->set_string_from_string_id(_string_id_settings_video);
			break;
		case _settings_list_item_audio:
			text->set_string_from_string_id(_string_id_settings_audio);
			break;
		case _settings_list_item_network_adapter:
			text->set_string_from_string_id(_string_id_settings_network);
			break;
		case _settings_list_item_about:
			text->set_string_from_string_id(_string_id_settings_about);
			break;
		}
	}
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
			match_unreachable(THIS_FILE, 180);
		}
	}
}

void c_settings_list::display_about_dialog()
{
	wchar_t const *product_id = shell_get_product_id();
	unsigned long version = shell_get_title_version();
	c_static_wchar_string<512> version_string;

	if (version == NONE)
	{
		get_parent_screen()->get_string_by_string_id(_string_id_settings_invalid_version, &version_string);
	}
	else
	{
		version_string.print(L"%u.%u.%u.%u", shell_title_version_get_major(version), shell_title_version_get_minor(version), shell_title_version_get_build(version), shell_title_version_get_qfe(version));
	}

	c_static_wchar_string<512> format;
	get_parent_screen()->get_string_by_string_id(_string_id_settings_about_format, &format);

	c_static_wchar_string<512> about_string;
	about_string.print(format.get_string(), product_id, version_string.get_string());

	c_screen_widget_setup_parameters parameters;
	parameters.initialize(NONE, _user_interface_channel_game_error, _console_window, &c_screen_error_dialog_ok::load);

	c_screen_error_dialog *dialog = (c_screen_error_dialog *)parameters.load();
	if (dialog != NULL)
	{
		dialog->set_text(NULL, about_string.get_string());
	}
}
