/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_squad_join_progress_dialog.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_squad_join_progress_dialog.cpp"

/* ---------- public code */

c_screen_widget *c_screen_squad_join_progress_dialog::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_squad_join_progress_dialog *screen = UI_NEW(THIS_FILE, 22)
		c_screen_squad_join_progress_dialog(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 23, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_squad_join_progress_dialog::c_screen_squad_join_progress_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_squad_join_progress_dialog, channel, window_index, controller_mask)
{
}

void c_screen_squad_join_progress_dialog::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, 0 } } };
	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();
}

void c_screen_squad_join_progress_dialog::update()
{
	if (!get_current_animation_transitioning())
	{
		bool abort = false;
		e_ui_error error = _ui_error_unknown;

		switch (user_interface_join_squad_get_result())
		{
		case _session_join_result_in_progress:
			break;
		case _session_join_result_unused1:
			break;
		case _session_join_result_aborted:
			error = _ui_error_join_aborted;
			break;
		case _session_join_result_success:
			user_interface_join_squad_terminate();
			break;
		case _session_join_result_failed_to_find_session:
			error = _ui_error_join_session_not_found;
			abort = true;
			break;
		case _session_join_result_qos_failed:
			error = _ui_error_join_qos_failure;
			abort = true;
			break;
		case _session_join_result_qos_decode_failed:
			error = _ui_error_join_data_decode_failure;
			abort = true;
			break;
		case _session_join_result_not_enough_space:
			error = _ui_error_join_game_full;
			abort = true;
			break;
		case _session_join_result_game_not_open:
			error = _ui_error_join_game_closed;
			abort = true;
			break;
		case _session_join_result_incompatible_build:
			error = _ui_error_join_version_mismatch;
			abort = true;
			break;
		case _session_join_result_target_is_in_matchmaking:
			error = _ui_error_join_failed_friend_in_matchmade_game;
			abort = true;
			break;
		default:
			error = _ui_error_join_failed_unknown_reason;
			abort = true;
			break;
		}

		if (error != _ui_error_unknown)
		{
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				error,
				_console_window,
				user_interface_controller_get_signed_in_controllers_mask(),
				NULL,
				NULL);
		}

		if (abort)
		{
			user_interface_join_squad_abort();
		}

		if (!user_interface_join_squad_active())
		{
			transition_out();
		}
	}

	c_user_interface_widget::update();
}

void user_interface_display_squad_join_progress_dialog(void)
{
	c_screen_widget_setup_parameters parameters;

	parameters.initialize(
		0,
		_user_interface_channel_gameshell_dialog,
		_console_window,
		&c_screen_squad_join_progress_dialog::load);
	parameters.load();
}
