/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_voice_mask.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/online/voice_xbox.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_voice_mask.cpp"

/* ---------- public code */

c_voice_mask_list::c_voice_mask_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_immediate_save(false),
	m_item_selected_slot(this, &c_voice_mask_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"voice mask list",
		k_voice_mask_count,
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

void c_voice_mask_list::initialize()
{
	s_player_profile *profile = user_interface_get_edit_player_profile();
	c_list_widget::initialize();
	if (profile != NULL)
	{
		restore_focused_list_item_by_absolute_index((short)profile->voice_mask);
	}
}

void c_voice_mask_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 62, item!=NULL);

	long datum_index = item->get_data_index();
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	string_id string;

	if (text_widget != NULL)
	{
		switch (index)
		{
		case 0:
			string = _string_id_none;
			break;
		case 1:
			string = _string_id_anonymous;
			break;
		default:
			string = _string_id_invalid;
			break;
		}

		text_widget->set_string_from_string_id(string);
	}
}

void c_voice_mask_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short absolute_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();
	match_assert(THIS_FILE, 91, profile!=NULL);

	if (profile != NULL)
	{
		switch (absolute_index)
		{
		case 0:
			profile->voice_mask = _voice_mask_none;
			break;
		case 1:
			profile->voice_mask = _voice_mask_anonymous;
			break;
		}
	}

	if (m_immediate_save)
	{
		user_interface_save_edit_player_profile_nonblocking();
	}

#ifdef _XBOX
	voice_set_voice_mask(event->controller, profile->voice_mask);
#endif
	user_interface_go_back(get_channel(), get_render_window());
}
