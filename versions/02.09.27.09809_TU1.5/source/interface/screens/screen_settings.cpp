/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_settings.h"
#include "interface/screens/screen_single_player_profile_select.h"
#include "interface/screens/screen_variant_game_engine_type.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_settings.cpp"

/* ---------- public code */

c_settings_list::c_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_settings_list::setting_selected),
	m_has_third_item(false)
{
	m_list_data = user_interface_data_new_tracked("settings list", get_list_item_array_count(), sizeof(s_list_item_datum), THIS_FILE, 42);
	match_assert(THIS_FILE, 43, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

long c_settings_list::get_list_item_array_count()
{
	return m_has_third_item ? 3 : 2;
}

void c_settings_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 68, item!=NULL);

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
		case 2:
			break;
		default:
			match_unreachable(THIS_FILE, 177);
			break;
		}
	}
}
