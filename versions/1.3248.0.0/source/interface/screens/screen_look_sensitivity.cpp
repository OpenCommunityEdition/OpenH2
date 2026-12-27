#define CSERIES_ASSERT_ACTION_LOOP
/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_look_sensitivity.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_look_sensitivity.cpp"

enum
{
	k_number_of_look_sensitivity_settings = 19
};

/* ---------- public code */

c_look_sensitivity_edit_list::c_look_sensitivity_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_immediate_save(false),
	m_item_selected_slot(this, &c_look_sensitivity_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"look sensitivity settings edit list",
		k_number_of_look_sensitivity_settings,
		sizeof(s_datum_header) + sizeof(short),
		THIS_FILE,
		29);
	match_assert(THIS_FILE, 30, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_look_sensitivity_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 48, item!=NULL);

	long datum_index = item->get_data_index();
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	short sensitivity = index + 1;
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	string_id string;

	if (text_widget != NULL)
	{
		switch (sensitivity)
		{
		case 1:
			string = _string_id_look_sensitivity_1;
			break;
		case 3:
			string = _string_id_look_sensitivity_2;
			break;
		case 5:
			string = _string_id_look_sensitivity_3;
			break;
		case 7:
			string = _string_id_look_sensitivity_4;
			break;
		case 9:
			string = _string_id_look_sensitivity_5;
			break;
		case 11:
			string = _string_id_look_sensitivity_6;
			break;
		case 13:
			string = _string_id_look_sensitivity_7;
			break;
		case 15:
			string = _string_id_look_sensitivity_8;
			break;
		case 17:
			string = _string_id_look_sensitivity_9;
			break;
		case 19:
			string = _string_id_look_sensitivity_10;
			break;
		default:
			string = _string_id_empty_string;
			break;
		}

		text_widget->set_string_from_string_id(string);
	}
}

void c_look_sensitivity_edit_list::setting_selected(s_event_record * const &event, long const &data_index)
{
	short absolute_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();

	match_assert(THIS_FILE, 87, 0<=absolute_index && absolute_index<k_number_of_look_sensitivity_settings);

	unsigned char sensitivity = (unsigned char)PIN(absolute_index + 1, 1, k_number_of_look_sensitivity_settings);

	if (m_mouse)
	{
		profile->controller_settings.mouse_look_sensitivity = sensitivity;
	}
	else
	{
		profile->controller_settings.look_sensitivity = sensitivity;
		profile->controller_settings.look_sensitivity_y = sensitivity;
	}

	if (m_immediate_save)
	{
		user_interface_save_edit_player_profile_nonblocking();
	}

	user_interface_go_back(get_channel(), get_render_window());
}
