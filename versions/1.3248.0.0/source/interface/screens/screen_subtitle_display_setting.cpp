#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_subtitle_display_setting.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_subtitle_display_setting.cpp"

/* ---------- public code */

c_subtitle_display_setting_list::c_subtitle_display_setting_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_subtitle_display_setting_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("subtitle setting list", k_subtitle_setting_count, sizeof(s_list_item_datum), THIS_FILE, 28);
	match_assert(THIS_FILE, 29, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_subtitle_display_setting_list::initialize()
{
	s_player_profile *profile = user_interface_get_edit_player_profile();
	c_list_widget::initialize();

	if (profile != NULL)
	{
		short index = 0;

		switch (profile->subtitle_setting)
		{
		case _subtitle_setting_automatic:
			index = 0;
			break;
		case _subtitle_setting_enabled:
			index = 1;
			break;
		case _subtitle_setting_disabled:
			index = 2;
			break;
		}

		restore_focused_list_item_by_absolute_index(index);
	}
}

void c_subtitle_display_setting_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 76, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = item->try_and_get_nth_text_widget(0);

	if (text != NULL)
	{
		string_id text_id;

		switch (index)
		{
		case 0:
			text_id = _string_id_default;
			break;
		case 1:
			text_id = _string_id_on;
			break;
		case 2:
			text_id = _string_id_off;
			break;
		default:
			text_id = _string_id_invalid;
			break;
		}

		text->set_string_from_string_id(text_id);
	}
}

void c_subtitle_display_setting_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();

	match_assert(THIS_FILE, 115, profile!=NULL);

	if (profile != NULL)
	{
		c_enum<e_subtitle_setting, byte, _subtitle_setting_automatic, k_subtitle_setting_count> setting;
		setting = _subtitle_setting_automatic;

		switch (index)
		{
		case 0:
			setting = _subtitle_setting_automatic;
			break;
		case 1:
			setting = _subtitle_setting_enabled;
			break;
		case 2:
			setting = _subtitle_setting_disabled;
			break;
		default:
			match_vassert(THIS_FILE, 136, false, "invalid index");
			return;
		}

		profile->subtitle_setting = setting;
	}

	user_interface_go_back(get_channel(), get_render_window());
}
