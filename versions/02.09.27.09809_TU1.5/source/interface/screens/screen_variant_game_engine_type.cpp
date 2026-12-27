/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/screen_custom_game_menu.h"
#include "interface/screens/screen_variant_game_engine_type.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "main/game_preferences.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/game_variant.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_variant_game_engine_type.cpp"

/* ---------- public code */

c_game_engine_category_list::c_game_engine_category_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_editing(false),
	m_creating(false),
	m_editing_playlist(false),
	m_item_selected_slot(this, &c_game_engine_category_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"game engine variant category list",
		NUMBER_OF_GAME_ENGINE_CATEGORIES,
		sizeof(s_list_item_datum),
		THIS_FILE,
		36);
	match_assert(THIS_FILE, 37, m_list_data!=NULL);
	data_make_valid(m_list_data);

	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_slayer;
	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_koth;
	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_oddball;

	if (!user_interface_beta_version())
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_juggernaut;
	}

	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_ctf;
	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_assault;

	if (!user_interface_beta_version())
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_territories;
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_game_engine_category_list::initialize()
{
	c_list_widget::initialize();

	if (!m_editing && !m_creating && !m_editing_playlist)
	{
		try_setting_list_to_last_used_variant_type();
	}
}

void c_game_engine_category_list::try_setting_list_to_last_used_variant_type()
{
	long last_variant_index;
	{
		s_game_variant last_variant;
		last_variant_index = global_preferences_get_last_used_custom_game_variant(&last_variant);

		if (last_variant_index != NONE)
		{
			c_data_iterator<s_list_item_datum> iterator;
			iterator.begin(m_list_data);

			while (iterator.next())
			{
				bool found;
				s_list_item_datum *datum = iterator.get_datum();

				switch (datum->value)
				{
				case _game_engine_category_slayer:
					found = last_variant.game_engine_index == _game_engine_type_slayer;
					break;
				case _game_engine_category_koth:
					found = last_variant.game_engine_index == _game_engine_type_king;
					break;
				case _game_engine_category_oddball:
					found = last_variant.game_engine_index == _game_engine_type_oddball;
					break;
				case _game_engine_category_juggernaut:
					found = last_variant.game_engine_index == _game_engine_type_juggernaut;
					break;
				case _game_engine_category_ctf:
					found = last_variant.game_engine_index == _game_engine_type_ctf;
					break;
				case _game_engine_category_assault:
					found = last_variant.game_engine_index == _game_engine_type_assault;
					break;
				case _game_engine_category_territories:
					found = last_variant.game_engine_index == _game_engine_type_territories;
					break;
				default:
					match_unreachable(THIS_FILE, 108);
					break;
				}

				if (found)
				{
					restore_focused_list_item_by_datum_index(iterator.get_index());
					break;
				}
			}
		}
	}
}

void c_game_engine_category_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table const k_table[] =
	{
		{ _game_engine_category_slayer, _string_id_slayer },
		{ _game_engine_category_koth, _string_id_koth },
		{ _game_engine_category_oddball, _string_id_oddball },
		{ _game_engine_category_juggernaut, _string_id_juggernaut },
		{ _game_engine_category_ctf, _string_id_ctf },
		{ _game_engine_category_assault, _string_id_assault },
		{ _game_engine_category_territories, _string_id_territories }
	};

	format_text_item(item, skin, 0, k_table, NUMBEROF(k_table));
}

void c_game_engine_category_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	s_list_item_datum *datum = (s_list_item_datum *)datum_try_and_get(m_list_data, datum_index);

	if (datum != NULL)
	{
		short value = datum->value;

		if (m_creating)
		{
			bool success = false;
			e_saved_game_file_type saved_game_file_type;

			switch (value)
			{
			case _game_engine_category_slayer:
				saved_game_file_type = _saved_game_file_type_game_variant_slayer;
				break;
			case _game_engine_category_oddball:
				saved_game_file_type = _saved_game_file_type_game_variant_oddball;
				break;
			case _game_engine_category_juggernaut:
				saved_game_file_type = _saved_game_file_type_game_variant_juggernaut;
				break;
			case _game_engine_category_ctf:
				saved_game_file_type = _saved_game_file_type_game_variant_ctf;
				break;
			case _game_engine_category_assault:
				saved_game_file_type = _saved_game_file_type_game_variant_assault;
				break;
			case _game_engine_category_territories:
				saved_game_file_type = _saved_game_file_type_game_variant_territories;
				break;
			case _game_engine_category_koth:
				saved_game_file_type = _saved_game_file_type_game_variant_koth;
				break;
			default:
				match_unreachable(THIS_FILE, 169);
				break;
			}

			saved_game_files_reset_last_error();

			{
				wchar_t untitled_name[k_saved_game_file_display_name_length];
				if (saved_game_file_get_useable_untitled_saved_game_file_name(saved_game_file_type, untitled_name))
				{
					long variant_index = game_variant_new(event->controller, saved_game_file_type, untitled_name);
					if (variant_index != NONE)
					{
						s_game_variant *edit_variant;
						s_game_variant new_variant;
						if (game_variant_get_blocking(variant_index, &new_variant))
						{
							user_interface_begin_variant_editing(variant_index, &new_variant);
							edit_variant = user_interface_get_edit_variant();
							match_assert(THIS_FILE, 187, edit_variant!=NULL);
							success = true;
							virtual_keyboard_invoke(event->controller, _context_new_variant_name, edit_variant->name, k_game_variant_name_length);
						}
						else
						{
							error(_error_silent, "unable to retrive newly created game variant from disk");
						}
					}
					else
					{
						error(_error_silent, "failed to create new variant on disk");
					}
				}
				else
				{
					error(_error_silent, "unable to create a new saved game file");
				}
			}

			if (!success)
			{
				user_interface_handle_variant_file_error(get_controller_mask(), saved_game_files_get_last_error());
			}
		}
		else
		{
			c_screen_widget_setup_parameters setup_parameters;
			setup_parameters.initialize((short)FLAG(event->controller), _user_interface_channel_gameshell_screen, _console_window, NULL);

			switch (value)
			{
			case _game_engine_category_slayer:
				if (m_editing)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_slayer;
				}
				else if (m_editing_playlist)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_playlist_slayer;
				}
				else
				{
					setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_play_slayer;
				}
				break;
			case _game_engine_category_koth:
				if (m_editing)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_koth;
				}
				else if (m_editing_playlist)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_playlist_koth;
				}
				else
				{
					setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_play_koth;
				}
				break;
			case _game_engine_category_oddball:
				if (m_editing)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_oddball;
				}
				else if (m_editing_playlist)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_playlist_oddball;
				}
				else
				{
					setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_play_oddball;
				}
				break;
			case _game_engine_category_juggernaut:
				if (m_editing)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_juggernaut;
				}
				else if (m_editing_playlist)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_playlist_juggernaut;
				}
				else
				{
					setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_play_juggernaut;
				}
				break;
			case _game_engine_category_ctf:
				if (m_editing)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_ctf;
				}
				else if (m_editing_playlist)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_playlist_ctf;
				}
				else
				{
					setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_play_ctf;
				}
				break;
			case _game_engine_category_assault:
				if (m_editing)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_assault;
				}
				else if (m_editing_playlist)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_playlist_assault;
				}
				else
				{
					setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_play_assault;
				}
				break;
			case _game_engine_category_territories:
				if (m_editing)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_territories;
				}
				else if (m_editing_playlist)
				{
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_editing_playlist_territories;
				}
				else
				{
					setup_parameters.m_channel = _user_interface_channel_gameshell_dialog;
					setup_parameters.m_load_function = c_screen_custom_game_profile_select::load_for_play_territories;
				}
				break;
			default:
				match_unreachable(THIS_FILE, 292);
				break;
			}

			setup_parameters.load();
		}
	}
}
