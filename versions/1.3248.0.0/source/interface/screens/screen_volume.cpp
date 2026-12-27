#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_volume.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "sound/sound_dsound_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_volume.cpp"

enum
{
	k_number_of_volume_list_items = 11
};

/* ---------- public code */

c_volume_edit_list::c_volume_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_in_game(false),
	m_item_selected_slot(this, &c_volume_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("volume settings edit list", k_number_of_volume_list_items, sizeof(s_list_item_datum), THIS_FILE, 24);
	match_assert(THIS_FILE, 25, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_volume_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 43, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));

	if (text != NULL)
	{
		string_id text_id;

		switch (index)
		{
		case 0:
			text_id = _string_id_volume_0;
			break;
		case 1:
			text_id = _string_id_volume_1;
			break;
		case 2:
			text_id = _string_id_volume_2;
			break;
		case 3:
			text_id = _string_id_volume_3;
			break;
		case 4:
			text_id = _string_id_volume_4;
			break;
		case 5:
			text_id = _string_id_volume_5;
			break;
		case 6:
			text_id = _string_id_volume_6;
			break;
		case 7:
			text_id = _string_id_volume_7;
			break;
		case 8:
			text_id = _string_id_volume_8;
			break;
		case 9:
			text_id = _string_id_volume_9;
			break;
		case 10:
			text_id = _string_id_volume_10;
			break;
		default:
			text_id = _string_id_empty_string;
			break;
		}

		text->set_string_from_string_id(text_id);
	}
}

void c_volume_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	byte volume;

	match_assert(THIS_FILE, 84, 0<=absolute_index && absolute_index<k_number_of_volume_list_items);

	/* the platform counts from the loudest, the list from silence */
	volume = PIN(absolute_index, 0, k_number_of_volume_list_items - 1);
	platform_sound_set_volume(k_number_of_volume_list_items - 1 - volume);

	user_interface_go_back(get_channel(), get_render_window());
}

void c_screen_volume_menu::post_initialize()
{
	m_list.restore_focused_list_item_by_absolute_index(k_number_of_volume_list_items - 1 - platform_sound_get_volume());

	c_screen_widget::post_initialize();
}
