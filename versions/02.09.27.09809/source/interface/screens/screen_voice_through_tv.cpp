/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_voice_through_tv.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/online/voice_xbox.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_voice_through_tv.cpp"

/* ---------- public code */

c_voice_through_tv_list::c_voice_through_tv_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_immediate_save(false),
	m_item_selected_slot(this, &c_voice_through_tv_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"voice through tv list",
		k_voice_output_setting_count,
		sizeof(s_list_item_datum),
		THIS_FILE,
		29);
	match_assert(THIS_FILE, 30, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_voice_through_tv_list::initialize()
{
	s_player_profile *profile = user_interface_get_edit_player_profile();
	c_list_widget::initialize();
	if (profile != NULL)
	{
		restore_focused_list_item_by_absolute_index((short)profile->voice_output_setting);
	}
}

void c_voice_through_tv_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 61, item!=NULL);

	long datum_index = item->get_data_index();
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));
	string_id string;

	if (text_widget != NULL)
	{
		switch (index)
		{
		case _voice_output_setting_default:
			string = _string_id_voice_default;
			break;
		case _voice_output_setting_speakers:
			string = _string_id_voice_output_only_through_tv_speakers;
			break;
		case _voice_output_setting_headset:
			string = _string_id_voice_output_only_through_headset;
			break;
		case _voice_output_setting_disabled:
			string = _string_id_voice_disabled;
			break;
		default:
			string = _string_id_invalid;
			break;
		}

		text_widget->set_string_from_string_id(string);
	}
}

void c_voice_through_tv_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	s_player_profile *profile = user_interface_get_edit_player_profile();
	short absolute_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	match_assert(THIS_FILE, 93, profile!=NULL);

	if (profile != NULL)
	{
		switch (absolute_index)
		{
		case _voice_output_setting_default:
			profile->voice_output_setting = _voice_output_setting_default;
			break;
		case _voice_output_setting_speakers:
			profile->voice_output_setting = _voice_output_setting_speakers;
			break;
		case _voice_output_setting_headset:
			profile->voice_output_setting = _voice_output_setting_headset;
			break;
		case _voice_output_setting_disabled:
			profile->voice_output_setting = _voice_output_setting_disabled;
			break;
		}
	}

	if (m_immediate_save)
	{
		user_interface_save_edit_player_profile_nonblocking();
	}

#ifndef TAG_BUILD
	voice_set_controller_output_preference(event->controller, profile->voice_output_setting);
#endif
	user_interface_go_back(get_channel(), get_render_window());
}
