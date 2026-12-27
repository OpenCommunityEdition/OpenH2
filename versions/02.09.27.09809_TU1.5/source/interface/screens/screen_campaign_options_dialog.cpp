/* ---------- headers */

#include "cseries/async.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "input/controllers.h"
#include "interface/screens/screen_4way_signin.h"
#include "interface/screens/screen_campaign_options_dialog.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_loading_progress.h"
#include "interface/screens/screen_saved_game_dialog.h"
#include "interface/screens/screen_single_player_level_select.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_campaign_options_dialog.cpp"

enum e_campaign_option
{
	_campaign_option_resume_solo = 0,
	_campaign_option_new_solo_saved,
	_campaign_option_new_coop_saved,
	_campaign_option_start_solo,
	_campaign_option_start_coop,
	NUMBER_OF_CAMPAIGN_OPTIONS
};

/* ---------- types */

struct s_campaign_option_datum : s_datum_header
{
	short option;
};

/* ---------- public code */

c_campaign_options_list::c_campaign_options_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_campaign_options_list::item_selected),
	m_reading_persistent_storage_header(false)
{
	m_list_data = user_interface_data_new_tracked(
		"campaign options list",
		k_campaign_options_list_item_count,
		sizeof(s_campaign_option_datum),
		THIS_FILE,
		35);
	match_assert(THIS_FILE, 36, m_list_data!=NULL);
	data_make_valid(m_list_data);

	e_controller_index controller_index = user_interface_get_solo_campaign_player_controller_index();
	bool has_saved_game = controller_index != k_no_controller && user_interface_controller_get_saved_a_solo_level(controller_index);
	e_map_id map_id;
	e_campaign_difficulty_level highest_difficulty;
	user_interface_controller_get_highest_completed_solo_level(controller_index, &map_id, &highest_difficulty);
	bool has_beat_level = map_id != _map_id_none;

	if (has_saved_game)
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_campaign_option_datum))->option = _campaign_option_resume_solo;
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_campaign_option_datum))->option = _campaign_option_new_solo_saved;
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_campaign_option_datum))->option = _campaign_option_new_coop_saved;
	}
	else if (has_beat_level)
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_campaign_option_datum))->option = _campaign_option_new_solo_saved;
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_campaign_option_datum))->option = _campaign_option_new_coop_saved;
	}
	else
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_campaign_option_datum))->option = _campaign_option_start_solo;
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_campaign_option_datum))->option = _campaign_option_start_coop;
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
	m_io_completion.done = false;
}

long c_campaign_options_list::get_list_item_array_count()
{
	return m_list_data->actual_count;
}

void c_campaign_options_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table table[NUMBER_OF_CAMPAIGN_OPTIONS] =
	{
		{ _campaign_option_resume_solo, _string_id_resume_solo_campaign },
		{ _campaign_option_new_solo_saved, _string_id_restart_solo_campaign },
		{ _campaign_option_new_coop_saved, _string_id_restart_coop_campaign },
		{ _campaign_option_start_solo, _string_id_solo },
		{ _campaign_option_start_coop, _string_id_coop }
	};
	format_text_item(item, skin, 0, table, NUMBER_OF_CAMPAIGN_OPTIONS);
}

void c_campaign_options_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	s_campaign_option_datum *datum = static_cast<s_campaign_option_datum *>(datum_try_and_get(m_list_data, datum_index));
	bool should_transition_out = true;

	if (datum != NULL)
	{
		c_screen_widget_setup_parameters setup_parameters;
		switch (datum->option)
		{
		case _campaign_option_resume_solo:
			should_transition_out = false;
			if (!m_reading_persistent_storage_header)
			{
				long profile_index = user_interface_get_solo_campaign_player_profile_index();
				if (profile_index != NONE)
				{
					m_reading_persistent_storage_header = game_state_read_persistent_storage_header_nonblocking(
						profile_index,
						m_persistent_storage_header,
						&m_io_completion);
					if (m_reading_persistent_storage_header)
					{
						display_save_game_dialog(
							_console_window,
							FLAG(event->controller),
							_string_id_reading_saved_game_progress,
							&c_campaign_options_list::saved_game_dialog_update,
							NULL,
							(unsigned long)this);
						should_transition_out = false;
					}
				}

				if (!m_reading_persistent_storage_header)
				{
					display_error_dialog_ok(
						_user_interface_channel_game_error,
						_ui_error_saved_game_cannot_be_loaded,
						_console_window,
						FLAG(event->controller),
						NULL,
						NULL);
				}
			}
			break;
		case _campaign_option_new_solo_saved:
		case _campaign_option_start_solo:
		{
			e_controller_index controller = user_interface_get_solo_campaign_player_controller_index();
			if (controller != k_no_controller)
			{
				long profile_index = user_interface_get_solo_campaign_player_profile_index();
				if (saved_game_is_default_from_saved_game_file_index(profile_index))
				{
					user_interface_create_new_profile(event->controller, _context_new_player_profile_name_from_solo_campaign_start);
					should_transition_out = false;
				}
				else
				{
					setup_parameters.initialize(
						FLAG(event->controller),
						_user_interface_channel_gameshell_screen,
						_console_window,
						&c_screen_single_player_level_select::load_for_single_player);
					setup_parameters.load();
				}
			}
			else
			{
				error(_error_silent, "WHAT THE FUCK????");
			}
			break;
		}
		case _campaign_option_new_coop_saved:
		case _campaign_option_start_coop:
			setup_parameters.initialize(
				FLAG(event->controller),
				_user_interface_channel_gameshell_screen,
				_console_window,
				&c_screen_4way_signin::load_for_coop);
			setup_parameters.load();
			break;
		}
	}

	if (should_transition_out)
	{
		get_parent_screen()->transition_out();
	}
}

void c_campaign_options_list::update()
{
	c_list_widget::update();
	if (m_reading_persistent_storage_header && m_io_completion.done)
	{
		m_reading_persistent_storage_header = false;
		e_map_id map;
		e_campaign_difficulty_level difficulty;
		if (m_io_completion.success)
		{
			game_state_query_persistent_storage_header(m_persistent_storage_header, &map, &difficulty);
			user_interface_set_selected_campaign_id(_campaign_id_default);
			user_interface_set_selected_campaign_map_id(map);
			user_interface_set_selected_campaign_difficulty(difficulty);
			user_interface_set_reload_from_persistent_storage(true);

			c_screen_widget_setup_parameters setup_parameters;
			setup_parameters.initialize(
				get_controller_mask(),
				_user_interface_channel_gameshell_screen,
				_console_window,
				&c_screen_loading_progress::load);
			c_screen_loading_progress *screen = (c_screen_loading_progress *)setup_parameters.load();
			match_assert(THIS_FILE, 242, screen!=NULL);
			screen->set_loading_mode(_loading_mode_campaign);
			get_parent_screen()->transition_out();
		}
		else
		{
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				_ui_error_saved_game_cannot_be_loaded,
				_console_window,
				get_controller_mask(),
				NULL,
				NULL);
		}
	}
}

void c_campaign_options_list::dispose()
{
	c_list_widget::dispose();
	if (m_reading_persistent_storage_header)
	{
		m_io_completion.cancel = true;
		async_yield_until_done(&m_io_completion.done, true);
	}
}

e_saved_game_dialog_result c_campaign_options_list::saved_game_dialog_update(
	unsigned long context_data,
	string_id *out_title,
	real *out_progress,
	e_saved_game_file_error *out_error)
{
	c_campaign_options_list *self = (c_campaign_options_list *)context_data;
	e_saved_game_dialog_result result = self->m_io_completion.done ?
		_saved_game_dialog_done :
		_saved_game_dialog_notdone;

	*out_progress = self->m_io_completion.progress;
	if (self->m_io_completion.done)
	{
		if (self->m_io_completion.success)
		{
			*out_error = _saved_game_file_error_none;
		}
		else
		{
			*out_error = self->m_io_completion.error;
		}
	}

	return result;
}

short c_campaign_options_list::get_highlighted_item_option()
{
	long focused_index = get_focused_item_index();
	s_campaign_option_datum *datum = static_cast<s_campaign_option_datum *>(datum_try_and_get(m_list_data, focused_index));
	short option = datum != NULL ? datum->option : NONE;
	return option;
}

void c_screen_campaign_options::update()
{
	short highlighted_option = m_campaign_options_list.get_highlighted_item_option();
	c_text_widget *help_widget = try_and_get_nth_text_widget(2);
	string_id description;

	switch (highlighted_option)
	{
	case _campaign_option_resume_solo:
		description = _string_id_resume_solo_help;
		break;
	case _campaign_option_new_solo_saved:
		description = _string_id_restart_solo_help;
		break;
	case _campaign_option_new_coop_saved:
		description = _string_id_coop_help;
		break;
	case _campaign_option_start_solo:
		description = _string_id_solo_help;
		break;
	case _campaign_option_start_coop:
		description = _string_id_coop_help;
		break;
	default:
		description = _string_id_invalid;
		break;
	}

	if (help_widget != NULL && description != _string_id_invalid)
	{
		help_widget->set_string_from_string_id(description);
	}

	c_user_interface_widget::update();
}
