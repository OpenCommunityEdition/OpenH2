#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_speaker_config.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "sound/sound_dsound_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_speaker_config.cpp"

/* ---------- public code */

c_speaker_config_edit_list::c_speaker_config_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_speaker_config_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("speaker config settings edit list", k_number_of_speaker_config_list_items, sizeof(s_list_item_datum), THIS_FILE, 24);
	match_assert(THIS_FILE, 25, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_speaker_config_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 43, item!=NULL);

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text_widget != NULL)
	{
		string_id string;
		switch (absolute_index)
		{
		case _speaker_config_7:
			string = _string_id_speakers_7;
			break;
		case _speaker_config_headphones:
			string = _string_id_headphones;
			break;
		case _speaker_config_2:
			string = _string_id_speakers_2;
			break;
		case _speaker_config_4:
			string = _string_id_speakers_4;
			break;
		case _speaker_config_5:
			string = _string_id_speakers_5;
			break;
		default:
			string = _string_id_empty_string;
			break;
		}
		text_widget->set_string_from_string_id(string);
	}
}

void c_speaker_config_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

	match_assert(THIS_FILE, 79, 0<=absolute_index && absolute_index<k_number_of_speaker_config_list_items);

	byte speaker_configuration = PIN(absolute_index, 0, k_number_of_speaker_config_list_items - 1);
	platform_sound_set_speaker_configuration(speaker_configuration);

	user_interface_go_back(get_channel(), get_render_window());
}

void c_screen_speaker_config_menu::post_initialize()
{
	m_edit_list.restore_focused_list_item_by_absolute_index(platform_sound_get_speaker_configuration());
	c_screen_widget::post_initialize();
}
