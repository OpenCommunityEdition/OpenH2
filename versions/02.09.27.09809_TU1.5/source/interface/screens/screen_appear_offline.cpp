/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_appear_offline.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_appear_offline.cpp"

/* ---------- public code */

c_xbox_live_appear_offline_list::c_xbox_live_appear_offline_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_xbox_live_appear_offline_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"xbox live appear offline list",
		k_number_of_appear_offline_settings,
		sizeof(s_list_item_datum),
		THIS_FILE,
		28);
	match_assert(THIS_FILE, 29, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_xbox_live_appear_offline_list::initialize()
{
	s_player_profile *edit_profile = user_interface_get_edit_player_profile();
	c_list_widget::initialize();

	if (user_interface_get_edit_player_profile_index() == NONE)
	{
		s_player_profile profile;
		long profile_index;

		user_interface_controller_get_player_profile(get_first_responding_controller(), &profile, &profile_index);
		restore_focused_list_item_by_absolute_index(profile.appear_offline ? _appear_offline_setting_offline : _appear_offline_setting_online);
	}
	else if (edit_profile != NULL)
	{
		restore_focused_list_item_by_absolute_index(edit_profile->appear_offline ? _appear_offline_setting_offline : _appear_offline_setting_online);
	}
}

void c_xbox_live_appear_offline_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 69, item!=NULL);

	long datum_index = item->get_data_index();
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	string_id string;

	if (text_widget != NULL)
	{
		switch (index)
		{
		case _appear_offline_setting_offline:
			string = _string_id_enabled;
			break;
		case _appear_offline_setting_online:
			string = _string_id_disabled;
			break;
		default:
			string = _string_id_invalid;
			break;
		}

		text_widget->set_string_from_string_id(string);
	}
}

void c_xbox_live_appear_offline_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	long edit_profile_index = user_interface_get_edit_player_profile_index();
	s_player_profile *editing_profile = user_interface_get_edit_player_profile();
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	bool should_save = true;
	bool restore_editing = true;
	s_player_profile player_profile;
	long controller_profile_index;

	user_interface_controller_get_player_profile(event->controller, &player_profile, &controller_profile_index);

	if (edit_profile_index == NONE)
	{
		user_interface_begin_player_profile_editing(event->controller, controller_profile_index, &player_profile);
		editing_profile = user_interface_get_edit_player_profile();
		restore_editing = false;
	}
	else if (edit_profile_index != controller_profile_index)
	{
		should_save = false;
	}

	if (editing_profile != NULL)
	{
		switch (index)
		{
		case _appear_offline_setting_offline:
			editing_profile->appear_offline = true;
			break;
		case _appear_offline_setting_online:
			editing_profile->appear_offline = false;
			break;
		}
	}

	if (should_save)
	{
		user_interface_end_player_profile_editing_nonblocking();

		if (restore_editing)
		{
			user_interface_controller_get_player_profile(event->controller, &player_profile, &controller_profile_index);
			user_interface_begin_player_profile_editing(event->controller, controller_profile_index, &player_profile);
		}
	}

	user_interface_go_back(get_channel(), get_render_window());
}
