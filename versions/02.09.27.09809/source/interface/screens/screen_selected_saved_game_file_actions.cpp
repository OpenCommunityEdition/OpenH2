/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "input/input.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_player_profile_edit_menu.h"
#include "interface/screens/screen_playlist_listing.h"
#include "interface/screens/screen_selected_saved_game_file_actions.h"
#include "interface/screens/screen_variant_editing_options.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_selected_saved_game_file_actions.cpp"

/* ---------- public code */

bool delete_player_profile_ok(e_controller_index controller_index)
{
	user_interface_delete_edit_player_profile();
	return true;
}

c_saved_game_file_actions_list::c_saved_game_file_actions_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_saved_game_file_type(_saved_game_file_type_player_profile),
	m_list_items(),
	m_item_selected_slot(this, &c_saved_game_file_actions_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"actions list",
		k_number_of_saved_game_file_actions,
		sizeof(s_datum_header) + sizeof(short),
		THIS_FILE,
		38);
	match_assert(THIS_FILE, 39, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_saved_game_file_actions_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 57, item!=NULL);

	c_text_widget *text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));
	if (text != NULL)
	{
		string_id action_string_id;
		long datum_index = item->get_data_index();
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

		switch (index)
		{
		case _saved_game_file_action_edit:
			action_string_id = _string_id_edit;
			break;
		case _saved_game_file_action_rename:
			action_string_id = _string_id_rename;
			break;
		case _saved_game_file_action_delete:
			action_string_id = _string_id_delete;
			break;
		default:
			action_string_id = _string_id_invalid;
			break;
		}

		text->set_string_from_string_id(action_string_id);
	}
}

void c_saved_game_file_actions_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

		switch (index)
		{
		case _saved_game_file_action_edit:
			switch (m_saved_game_file_type)
			{
			case _saved_game_file_type_player_profile:
				edit_player_profile(event->controller);
				break;
			case _saved_game_file_type_game_variant_slayer:
				edit_variant(event->controller);
				break;
			}
			break;
		case _saved_game_file_action_rename:
			switch (m_saved_game_file_type)
			{
			case _saved_game_file_type_player_profile:
				rename_player_profile(event->controller);
				break;
			case _saved_game_file_type_game_variant_slayer:
				rename_variant(event->controller);
				break;
			}
			break;
		case _saved_game_file_action_delete:
			switch (m_saved_game_file_type)
			{
			case _saved_game_file_type_player_profile:
				delete_player_profile(event->controller);
				break;
			case _saved_game_file_type_game_variant_slayer:
				delete_variant(event->controller);
				break;
			}
			break;
		}
	}

	get_parent_screen()->transition_out();
}

void c_saved_game_file_actions_list::edit_player_profile(e_controller_index controller_index)
{
	long edit_profile_index = user_interface_get_edit_player_profile_index();
	bool default_profile = saved_game_is_default_from_saved_game_file_index(edit_profile_index);

	match_vassert(THIS_FILE, 152, edit_profile_index!=NONE, "we don't appear to be editing a player profile");

	if (default_profile)
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
	else
	{
		c_screen_widget_setup_parameters parameters;
		parameters.initialize(FLAG(controller_index), _user_interface_channel_gameshell_screen, _console_window, &c_screen_player_profile_edit::load_for_edit);
		parameters.load();
	}
}

void c_saved_game_file_actions_list::rename_player_profile(e_controller_index controller_index)
{
	s_player_profile *edit_profile = user_interface_get_edit_player_profile();
	long edit_profile_index = user_interface_get_edit_player_profile_index();
	long storage_block_size = user_interface_get_player_profile_storage_block_size();

	match_vassert(THIS_FILE, 183, edit_profile_index!=NONE, "we don't appear to be editing a player profile");

	if (saved_game_is_default_from_saved_game_file_index(edit_profile_index))
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
	else if (saved_game_files_sufficient_storage_block_available(storage_block_size))
	{
		virtual_keyboard_invoke(controller_index, _context_edit_player_profile_name, edit_profile->name, NUMBEROF(edit_profile->name));
	}
	else
	{
		display_error_dialog_ok_cancel(
			_user_interface_channel_gameshell_dialog,
			_ui_error_need_more_space_for_player_profile,
			_console_window,
			FLAG(controller_index),
			launch_dashboard_need_profile_space,
			allow_backout_cancel_callback,
			NULL);
	}
}

void c_saved_game_file_actions_list::delete_player_profile(e_controller_index controller_index)
{
	long edit_profile_index = user_interface_get_edit_player_profile_index();
	bool default_profile = saved_game_is_default_from_saved_game_file_index(edit_profile_index);

	if (default_profile)
	{
		display_error_dialog_ok(
			_user_interface_channel_game_error,
			_ui_error_cant_delete_default_profile,
			_console_window,
			FLAG(controller_index),
			NULL,
			NULL);
	}
	else if (user_interface_controller_player_profile_in_use(edit_profile_index))
	{
		display_error_dialog_ok(
			_user_interface_channel_game_error,
			_ui_error_cant_delete_profile_in_use,
			_console_window,
			FLAG(controller_index),
			NULL,
			NULL);
	}
	else
	{
		display_error_dialog_ok_cancel(
			_user_interface_channel_game_error,
			_ui_error_confirm_delete_profile,
			_console_window,
			FLAG(controller_index),
			delete_player_profile_ok,
			NULL,
			NULL);
	}
}

void c_saved_game_file_actions_list::edit_variant(e_controller_index controller_index)
{
	long edit_variant_index = user_interface_get_edit_variant_index();

	match_vassert(THIS_FILE, 268, edit_variant_index!=NONE, "we don't appear to be editing a variant");

	bool default_variant = saved_game_is_default_from_saved_game_file_index(edit_variant_index);

#ifndef TAG_BUILD
	if (default_variant)
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
	else
#endif
	{
		c_screen_widget_setup_parameters parameters;
		parameters.initialize(FLAG(controller_index), _user_interface_channel_gameshell_screen, _console_window, &c_screen_variant_editing_options::load);
		parameters.load();
	}
}

void c_saved_game_file_actions_list::rename_variant(e_controller_index controller_index)
{
	long storage_block_size = user_interface_get_variant_storage_block_size();
	long variant_index = user_interface_get_edit_variant_index();

	match_vassert(THIS_FILE, 303, variant_index!=NONE, "we don't appear to be editing a variant");

	bool default_variant = saved_game_is_default_from_saved_game_file_index(variant_index);

	if (default_variant)
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
	else if (saved_game_files_sufficient_storage_block_available(storage_block_size))
	{
		s_game_variant *edit_variant = user_interface_get_edit_variant();
		match_assert(THIS_FILE, 314, edit_variant!=NULL);
		virtual_keyboard_invoke_for_variant_name(
			controller_index,
			_context_edit_variant_name,
			game_variant_get_file_type(edit_variant),
			edit_variant->name,
			NUMBEROF(edit_variant->name));
	}
	else
	{
		display_error_dialog_ok_cancel(
			_user_interface_channel_gameshell_dialog,
			_ui_error_need_more_space_for_variant,
			_console_window,
			FLAG(controller_index),
			launch_dashboard_need_variant_space,
			allow_backout_cancel_callback,
			NULL);
	}
}

void c_saved_game_file_actions_list::delete_variant(e_controller_index controller_index)
{
	long edit_variant_index = user_interface_get_edit_variant_index();

	match_vassert(THIS_FILE, 344, edit_variant_index!=NONE, "we don't appear to be editing a variant");

	bool default_variant = saved_game_is_default_from_saved_game_file_index(edit_variant_index);

	if (default_variant)
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
	else
	{
		display_confirmation_dialog(
			_user_interface_channel_gameshell_dialog,
			get_render_window(),
			FLAG(controller_index),
			&c_screen_variant_editing_options::delete_edit_variant_confirmation_callback,
			_ui_error_confirm_delete_variant);
	}
}

void c_saved_game_file_actions_list::edit_playlist(e_controller_index controller_index)
{
	c_screen_widget_setup_parameters parameters;
	parameters.initialize(FLAG(controller_index), _user_interface_channel_gameshell_screen, _console_window, &c_screen_playlist_listing::load_for_editing);
	parameters.load();
}

void c_saved_game_file_actions_list::rename_playlist(e_controller_index controller_index)
{
	console_printf("do something intelligent here");
}

void c_saved_game_file_actions_list::delete_playlist(e_controller_index controller_index)
{
	console_printf("do something intelligent here");
}

c_screen_widget *c_screen_saved_game_file_actions::load_for_player_profile(c_screen_widget_setup_parameters *parameters)
{
	c_screen_saved_game_file_actions *screen = UI_NEW(THIS_FILE, 401)
		c_screen_saved_game_file_actions(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 402, screen != NULL);
	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_player_profile);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_widget *c_screen_saved_game_file_actions::load_for_multiplayer_variant(c_screen_widget_setup_parameters *parameters)
{
	c_screen_saved_game_file_actions *screen = UI_NEW(THIS_FILE, 413)
		c_screen_saved_game_file_actions(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 414, screen != NULL);
	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_slayer);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_saved_game_file_actions::c_screen_saved_game_file_actions(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_with_menu(_screen_saved_game_file_actions, channel, window_index, controller_mask, &m_list),
	m_saved_game_file_type(_saved_game_file_type_player_profile),
	m_list(controller_mask)
{
}

void c_screen_saved_game_file_actions::post_initialize()
{
	short const k_title_text_index = 2;
	c_text_widget *title_text = static_cast<c_text_widget *>(try_and_get_nth_widget_of_type(_widget_type_text, k_title_text_index, false));
	if (title_text != NULL)
	{
		string_id title_id;
		string_id header_id = _string_id_header;

		switch (m_saved_game_file_type)
		{
		case _saved_game_file_type_player_profile:
			title_id = _string_id_player_profile_chosen_for_edit;
			header_id = _string_id_profile_header;
			break;
		case _saved_game_file_type_game_variant_slayer:
			title_id = _string_id_multiplayer_variant_chosen_for_edit;
			header_id = _string_id_variant_header;
			break;
		default:
			title_id = _string_id_invalid;
			break;
		}

		title_text->set_string_from_string_id(title_id);
		m_header_text.set_string_from_string_id(header_id);
	}

	c_screen_widget::post_initialize();
}

c_screen_widget *(*c_screen_saved_game_file_actions::get_load_function())(c_screen_widget_setup_parameters *)
{
	c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *) = NULL;

	switch (m_saved_game_file_type)
	{
	case _saved_game_file_type_player_profile:
		load_function = &c_screen_saved_game_file_actions::load_for_player_profile;
		break;
	case _saved_game_file_type_game_variant_slayer:
		load_function = &c_screen_saved_game_file_actions::load_for_multiplayer_variant;
		break;
	default:
		match_unreachable(THIS_FILE, 491);
		break;
	}

	return load_function;
}

bool c_screen_saved_game_file_actions::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			switch (m_saved_game_file_type)
			{
			case _saved_game_file_type_player_profile:
				user_interface_cancel_player_profile_editing();
				break;
			case _saved_game_file_type_game_variant_slayer:
				user_interface_cancel_variant_editing();
				break;
			default:
				match_unreachable(THIS_FILE, 520);
				break;
			}
			break;
		}
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}
