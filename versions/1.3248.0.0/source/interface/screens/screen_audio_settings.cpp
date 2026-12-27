#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_audio_settings.h"
#include "interface/screens/screen_restore_audio_defaults.h"
#include "interface/screens/screen_speaker_config.h"
#include "interface/screens/screen_subtitle_display_setting.h"
#include "interface/screens/screen_volume.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_text_block.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "sound/sound_dsound_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_audio_settings.cpp"

/* ---------- public code */

c_audio_settings_list::c_audio_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_audio_settings_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("audio settings list", k_number_of_audio_settings_list_items, sizeof(s_list_item_datum), THIS_FILE, 52);
	match_assert(THIS_FILE, 53, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);

	if (user_interface_get_edit_player_profile_index() == NONE)
	{
		s_player_profile profile;
		long profile_index;
		user_interface_controller_get_player_profile(get_first_responding_controller(), &profile, &profile_index);
		user_interface_begin_player_profile_editing(get_first_responding_controller(), profile_index, &profile);
	}
}

void c_audio_settings_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_try_and_get(m_list_data, datum_index) != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
		c_screen_widget_setup_parameters parameters;

		switch (index)
		{
		case _audio_settings_list_item_volume:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_volume_menu::load);
			parameters.load();
			break;
		case _audio_settings_list_item_speaker_configuration:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_speaker_config_menu::load);
			parameters.load();
			break;
		case _audio_settings_list_item_subtitles:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_subtitle_display_setting::load);
			parameters.load();
			break;
		case _audio_settings_list_item_restore_defaults:
			parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_restore_audio_defaults_setting_menu::load);
			parameters.load();
			break;
		default:
			match_unreachable(THIS_FILE, 283);
			break;
		}
	}
}
