/*
SCREEN_MATCHMAKING_PROGRESS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "bitmaps/bitmap_group.h"
#include "game/game.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_matchmaking_progress.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "memory/static_arrays.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_matchmaking_progress.cpp"

/* what user_interface_matchmaking_get_status returns; only the first name is the original's */
enum
{
	_matchmaker_not_started = 0,
	_matchmaker_searching0 = 2,
	_matchmaker_searching1,
	_matchmaker_gathering0,
	_matchmaker_gathering1,
	_matchmaker_joining,
	_matchmaker_aborted,
	_matchmaker_failed_no_games,
	_matchmaker_failed_timeout0,
	_matchmaker_failed_timeout1,
	_matchmaker_failed
};

/* the text and bitmap blocks of the screen's tag */
enum
{
	_matchmaking_status_text = 2,
	_matchmaking_map_bitmap = 10
};

/* ---------- prototypes */

static e_matchmaking_stage_pane get_matchmaking_stage(void);
static bool party_leader_cancel_matchmaking_callback(e_controller_index controller);

/* ---------- globals */

static e_matchmaking_stage_pane last_matchmaking_stage = k_number_of_matchmaking_stage_panes;
bool g_matchmaking_canceled;

/* ---------- public code */

c_screen_widget *c_screen_matchmaking_progress::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_matchmaking_progress *screen = UI_NEW(THIS_FILE, 49)
		c_screen_matchmaking_progress(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 50, screen!=NULL);
	screen->set_allocated(true);
	g_matchmaking_canceled = false;
	screen->m_unknown225D = false;
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_matchmaking_progress::c_screen_matchmaking_progress(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(_screen_matchmaking_progress, channel, window_index, controller_mask),
	m_matchmaking_started(false),
	m_unknown225E(false)
{
	c_screen_multiplayer_pregame_lobby::set_local_box_canceled_matchmaking(false);
}

void c_screen_matchmaking_progress::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, k_number_of_matchmaking_stage_panes, { { 0, NULL, NULL, 0 }, { 0, NULL, NULL, 0 }, { 0, NULL, NULL, 0 } } };
	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();
}

bool c_screen_matchmaking_progress::handle_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 131, event!=NULL);

	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			leave_matchmaking();
			handled = true;
			break;
		}
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}

void c_screen_matchmaking_progress::update()
{
	if (!get_current_animation_transitioning_out())
	{
		if (!m_unknown225D)
		{
			if (!m_matchmaking_started)
			{
				if (!user_interface_matchmaking_in_progress())
				{
					user_interface_matchmaking_initiate();
				}

				m_matchmaking_started = true;
			}

			if (user_interface_matchmaking_in_progress())
			{
				e_matchmaking_stage_pane stage = get_matchmaking_stage();

				if (last_matchmaking_stage != stage)
				{
					remove_all_flavor_items();
					set_pane_index(static_cast<short>(stage));
					m_button_key_widgets_built = false;
					add_flavor_items_for_pane();
				}

				switch (stage)
				{
				case _matchmaking_stage_pane_searching:
					update_searching();
					break;
				case _matchmaking_stage_pane_gathering:
					update_gathering();
					break;
				case _matchmaking_stage_pane_configuring:
					update_configuring();
					break;
				}

				last_matchmaking_stage = stage;
			}
			else if (user_interface_matchmaking_succeeded())
			{
				user_interface_go_back(_user_interface_channel_gameshell_dialog, _console_window);
				last_matchmaking_stage = k_number_of_matchmaking_stage_panes;
			}
			else if (user_interface_matchmaking_failed())
			{
				error(_error_delayed, "Matchmaking failed -- status %u", user_interface_matchmaking_get_status());

				if (g_matchmaking_canceled)
				{
					g_matchmaking_canceled = false;
				}
				else
				{
					handle_matchmaking_failure(NULL);
				}

				last_matchmaking_stage = k_number_of_matchmaking_stage_panes;
			}
			else if (user_interface_matchmaking_aborted())
			{
				error(_error_delayed, "Matchmaking aborted -- status %u", user_interface_matchmaking_get_status());
				leave_matchmaking();
			}
			else
			{
				match_assert(THIS_FILE, 224, user_interface_matchmaking_get_status()==_matchmaker_not_started);
				last_matchmaking_stage = k_number_of_matchmaking_stage_panes;
			}
		}
	}

	c_user_interface_widget::update();
}

static e_matchmaking_stage_pane get_matchmaking_stage(void)
{
	e_matchmaking_stage_pane stage_pane = _matchmaking_stage_pane_searching;

	switch (user_interface_matchmaking_get_status())
	{
	case _matchmaker_not_started:
	case _matchmaker_searching0:
	case _matchmaker_searching1:
	case _matchmaker_aborted:
		stage_pane = _matchmaking_stage_pane_searching;
		break;
	case _matchmaker_gathering0:
	case _matchmaker_gathering1:
		stage_pane = _matchmaking_stage_pane_gathering;
		break;
	case _matchmaker_joining:
		stage_pane = _matchmaking_stage_pane_configuring;
		break;
	}

	return stage_pane;
}

string_id c_screen_matchmaking_progress::get_matchmaking_state_string()
{
	string_id result;

	switch (user_interface_matchmaking_get_status())
	{
	case _matchmaker_failed:
		result = _string_id_matchmaking_failed;
		break;
	case _matchmaker_aborted:
		result = _string_id_matchmaking_aborted;
		break;
	case _matchmaker_searching0:
	case _matchmaker_searching1:
		result = _string_id_searching_for_games;
		break;
	case _matchmaker_gathering0:
		result = _string_id_gathering_game;
		break;
	case _matchmaker_gathering1:
		result = _string_id_gathering_game;
		break;
	case _matchmaker_joining:
		result = _string_id_joining_game;
		break;
	default:
		result = _string_id_empty_string;
		break;
	}

	return result;
}

void c_screen_matchmaking_progress::update_searching()
{
	c_text_widget *status_text = try_and_get_nth_text_widget(_matchmaking_status_text);

	if (status_text != NULL)
	{
		status_text->set_string_from_string_id(get_matchmaking_state_string());
	}
}

void c_screen_matchmaking_progress::update_configuring()
{
	c_text_widget *status_text = try_and_get_nth_text_widget(_matchmaking_status_text);

	if (status_text != NULL)
	{
		status_text->set_string_from_string_id(get_matchmaking_state_string());
	}
}

void c_screen_matchmaking_progress::update_gathering()
{
	c_text_widget *status_text = try_and_get_nth_text_widget(_matchmaking_status_text);

	if (status_text != NULL)
	{
		status_text->set_string_from_string_id(get_matchmaking_state_string());
	}
}

void c_screen_matchmaking_progress::update_map_bitmap()
{
	e_campaign_id current_campaign_id;
	e_map_id selected_map_id;
	s_map_id const *custom_map_id;
	bool valid_map = user_interface_game_settings_get_map(&current_campaign_id, &selected_map_id, &custom_map_id);

	if (valid_map && custom_map_id == NULL)
	{
		c_bitmap_widget *bitmap_widget = NULL;
		long tag_index = 0;
		s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(selected_map_id);

		if (level_definition != NULL)
		{
			tag_index = level_definition->bitmap.index;
			bitmap_widget = try_and_get_nth_bitmap_widget(_matchmaking_map_bitmap);
		}

		if (bitmap_widget != NULL)
		{
			bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(tag_index, 0);
			bitmap_widget->set_bitmap(bitmap);
		}
	}
}

void c_screen_matchmaking_progress::leave_matchmaking()
{
	c_screen_multiplayer_pregame_lobby::set_local_box_canceled_matchmaking(true);
	user_interface_matchmaking_abort();
	g_matchmaking_canceled = true;
	user_interface_go_back(_user_interface_channel_gameshell_dialog, _console_window);
	user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_bungie_news);
}

void c_screen_matchmaking_progress::handle_matchmaking_failure(s_event_record *event)
{
	long status = user_interface_matchmaking_get_status();
	e_ui_error error = _ui_error_matchmaking_failure_generic;

	m_unknown225D = false;

	switch (status)
	{
	case _matchmaker_failed_no_games:
		error = _ui_error_matchmaking_failed_no_games;
		break;
	case _matchmaker_failed_timeout0:
	case _matchmaker_failed_timeout1:
		error = _ui_error_matchmaking_failed_timeout;
		break;
	case _matchmaker_failed:
		break;
	}

	display_error_dialog_ok(
		_user_interface_channel_gameshell_dialog,
		error,
		_console_window,
		event != NULL ? FLAG(event->controller) : user_interface_controller_get_signed_in_controllers_mask(),
		party_leader_cancel_matchmaking_callback,
		NULL);
}

/* ---------- private code */

static bool party_leader_cancel_matchmaking_callback(e_controller_index controller)
{
	c_screen_multiplayer_pregame_lobby::set_local_box_canceled_matchmaking(true);
	user_interface_matchmaking_abort();
	g_matchmaking_canceled = true;
	user_interface_go_back(_user_interface_channel_gameshell_dialog, _console_window);
	user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_bungie_news);
	return true;
}
