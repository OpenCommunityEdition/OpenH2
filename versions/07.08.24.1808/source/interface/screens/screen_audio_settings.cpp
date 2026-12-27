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

#define THIS_FILE "..\\interface\\screens\\screen_audio_settings.cpp"

/* ---------- public code */

c_audio_settings_list::c_audio_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_audio_settings_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("audio settings list", k_number_of_audio_settings_list_items, sizeof(s_list_item_datum), THIS_FILE, 51);
	match_assert(THIS_FILE, 52, m_list_data!=NULL);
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

void c_audio_settings_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 84, item!=NULL);

	c_text_widget *primary_text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));
	c_text_widget *secondary_text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 1, false));
	string_id primary_string;
	string_id secondary_string;

	if (primary_text != NULL)
	{
		long datum_index = item->get_data_index();
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
		s_player_profile *profile = user_interface_get_edit_player_profile();

		switch (index)
		{
		case _audio_settings_list_item_volume:
			primary_string = _string_id_volume;

			/* the platform counts from the loudest */
			switch (10 - platform_sound_get_volume())
			{
			case 0:
				secondary_string = _string_id_volume_0;
				break;
			case 1:
				secondary_string = _string_id_volume_1;
				break;
			case 2:
				secondary_string = _string_id_volume_2;
				break;
			case 3:
				secondary_string = _string_id_volume_3;
				break;
			case 4:
				secondary_string = _string_id_volume_4;
				break;
			case 5:
				secondary_string = _string_id_volume_5;
				break;
			case 6:
				secondary_string = _string_id_volume_6;
				break;
			case 7:
				secondary_string = _string_id_volume_7;
				break;
			case 8:
				secondary_string = _string_id_volume_8;
				break;
			case 9:
				secondary_string = _string_id_volume_9;
				break;
			case 10:
				secondary_string = _string_id_volume_10;
				break;
			default:
				secondary_string = _string_id_empty_string;
				break;
			}
			break;
		case _audio_settings_list_item_speaker_configuration:
			primary_string = _string_id_speaker_config;

			switch (platform_sound_get_speaker_configuration())
			{
			case 0:
				secondary_string = _string_id_speakers_7;
				break;
			case 1:
				secondary_string = _string_id_headphones;
				break;
			case 2:
				secondary_string = _string_id_speakers_2;
				break;
			case 3:
				secondary_string = _string_id_speakers_4;
				break;
			case 4:
				secondary_string = _string_id_speakers_5;
				break;
			default:
				secondary_string = _string_id_empty_string;
				break;
			}
			break;
		case _audio_settings_list_item_subtitles:
			primary_string = _string_id_subtitles_settings;

			switch (profile->subtitle_setting)
			{
			case _subtitle_setting_automatic:
				secondary_string = _string_id_default;
				break;
			case _subtitle_setting_enabled:
				secondary_string = _string_id_on;
				break;
			case _subtitle_setting_disabled:
				secondary_string = _string_id_off;
				break;
			default:
				secondary_string = _string_id_invalid;
				break;
			}
			break;
		case _audio_settings_list_item_restore_defaults:
			primary_string = _string_id_restore_audio_defaults;
			secondary_string = _string_id_empty_string;
			break;
		default:
			match_vassert(THIS_FILE, 162, false, "primary_string is uninitialized and is going to be used");
			match_vassert(THIS_FILE, 163, secondary_text==NULL, "secondary_string is uninitialized and is going to be used");
			break;
		}
	}
	else
	{
		match_vassert(THIS_FILE, 169, secondary_text==NULL, "secondary_string is uninitialized and is going to be used");
	}

	if (primary_text != NULL)
	{
		primary_text->set_string_from_string_id(primary_string);
	}

	if (secondary_text != NULL)
	{
		secondary_text->set_string_from_string_id(secondary_string);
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
			match_unreachable(THIS_FILE, 282);
			break;
		}
	}
}
