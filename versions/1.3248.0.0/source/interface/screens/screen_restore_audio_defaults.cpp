#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/audio_settings.h"
#include "interface/screens/screen_restore_audio_defaults.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "sound/sound_dsound_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_restore_audio_defaults.cpp"

enum
{
	_restore_audio_defaults_use_default = 0,
	_restore_audio_defaults_use_current,
	k_number_of_restore_audio_defaults_list_items
};

/* ---------- public code */

c_restore_audio_defaults_setting_edit_list::c_restore_audio_defaults_setting_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_in_game(false),
	m_item_selected_slot(this, &c_restore_audio_defaults_setting_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("restore audio defaults list", k_number_of_restore_audio_defaults_list_items, sizeof(s_list_item_datum), THIS_FILE, 23);
	match_assert(THIS_FILE, 24, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_restore_audio_defaults_setting_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 42, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));

	if (text != NULL)
	{
		string_id text_id;

		switch (index)
		{
		case _restore_audio_defaults_use_default:
			text_id = _string_id_use_default_audio_settings;
			break;
		case _restore_audio_defaults_use_current:
			text_id = _string_id_use_current_audio_settings;
			break;
		default:
			text_id = _string_id_invalid;
			break;
		}

		text->set_string_from_string_id(text_id);
	}
}

void c_restore_audio_defaults_setting_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();

	bool restore_defaults = false;

	switch (index)
	{
	case _restore_audio_defaults_use_default:
		restore_defaults = true;
		break;
	case _restore_audio_defaults_use_current:
		restore_defaults = false;
		break;
	}

	if (restore_defaults)
	{
		platform_sound_set_volume(0);
		platform_sound_set_speaker_configuration(0);
		audio_settings_write();
		profile->subtitle_setting = _subtitle_setting_automatic;
		user_interface_save_edit_player_profile_nonblocking();
	}

	user_interface_go_back(get_channel(), get_render_window());
}
