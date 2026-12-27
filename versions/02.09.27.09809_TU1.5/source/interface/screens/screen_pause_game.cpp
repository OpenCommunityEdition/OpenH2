/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_multiplayer_controller_settings_menu.h"
#include "interface/screens/screen_pause_game.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_objectives.h"
#include "main/main.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/online/online_account_xbox.h"
#include "scenario/scenario.h"
#include "sound/sound_manager.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_pause_game.cpp"

enum
{
	k_max_number_of_objectives = 5,
	k_ballot_box_character = 0x2610,
	k_ballot_box_with_check_character = 0x2611
};

/* ---------- prototypes */

static string_id objectives_string_id_from_index(long index);
static bool confirm_save_and_exit_campaign_callback(e_controller_index controller_index);
static bool confirm_restart_level_callback(e_controller_index controller_index);

/* ---------- public code */

c_pause_game_list_item::c_pause_game_list_item()
{
}

bool c_pause_game_list_item::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press && event->component == _controller_component_button_start)
	{
		c_screen_pause_game *parent_screen = static_cast<c_screen_pause_game *>(get_parent_screen());
		match_assert(THIS_FILE, 49, parent_screen!=NULL);
		match_assert(THIS_FILE, 50, parent_screen->get_id()==_screen_single_player_pause_game);
		parent_screen->continue_game();
		handled = true;
	}
	else
	{
		handled = c_list_item_widget::handle_event(event);
	}

	return handled;
}

c_pause_game_list::c_pause_game_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_pause_game_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked("pause game list", k_number_of_pause_game_list_items, sizeof(s_list_item_datum), THIS_FILE, 74);
	match_assert(THIS_FILE, 75, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_pause_game_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 93, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = item->try_and_get_nth_text_widget(0);
	string_id text_id;

	if (text != NULL)
	{
		switch (index)
		{
		case _pause_game_list_item_continue:
			text_id = _string_id_continue;
			break;
		case _pause_game_list_item_revert_to_last_save:
			text_id = _string_id_revert_to_last_save;
			break;
		case _pause_game_list_item_restart_level:
			text_id = _string_id_restart_level;
			break;
		case _pause_game_list_item_controller_settings:
			text_id = _string_id_controller_settings;
			break;
		case _pause_game_list_item_save_and_quit:
			if (user_interface_controller_get_signed_in_controller_count() > 1)
			{
				text_id = _string_id_quit;
			}
			else
			{
				text_id = _string_id_save_and_quit;
			}
			break;
		default:
			text_id = _string_id_invalid;
			break;
		}

		text->set_string_from_string_id(text_id);
	}
}

void c_pause_game_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	c_screen_pause_game *parent_screen = static_cast<c_screen_pause_game *>(get_parent_screen());
	match_assert(THIS_FILE, 134, parent_screen!=NULL);
	match_assert(THIS_FILE, 135, parent_screen->get_id()==_screen_single_player_pause_game);

	switch (DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index))
	{
	case _pause_game_list_item_continue:
		parent_screen->continue_game();
		break;
	case _pause_game_list_item_revert_to_last_save:
		parent_screen->revert_to_last_save();
		break;
	case _pause_game_list_item_restart_level:
		parent_screen->restart_level(event);
		break;
	case _pause_game_list_item_controller_settings:
		parent_screen->controller_settings(event);
		break;
	case _pause_game_list_item_save_and_quit:
		parent_screen->save_and_quit(event);
		break;
	default:
		match_unreachable(THIS_FILE, 144);
		break;
	}
}

c_screen_pause_game::c_screen_pause_game(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_with_menu(_screen_single_player_pause_game, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask),
	m_objectives_string()
{
	if (!game_time_get_paused())
	{
		game_time_set_paused(true);
		sound_pause(_sound_pause_state_pausing);
	}
}

c_screen_widget *c_screen_pause_game::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_pause_game *screen = UI_NEW(THIS_FILE, 174) c_screen_pause_game(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 175, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

void c_screen_pause_game::initialize(c_screen_widget_setup_parameters *parameters)
{
	c_screen_with_menu::initialize(parameters);

	c_text_widget *text = try_and_get_nth_text_widget(1);
	if (text != NULL && online_connection_established() && !user_interface_controller_xbox_live_is_guest_account(get_first_responding_controller()))
	{
		text->set_string_to_button_key(_button_key_y_xbox_live_players_a_select_b_back);
	}
}

bool c_screen_pause_game::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press && (event->component == _controller_component_button_back || event->component == _controller_component_button_b))
	{
		continue_game();
		handled = true;
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}

void c_screen_pause_game::update()
{
	c_bitmap_widget *notification_bitmap = try_and_get_nth_bitmap_widget(4);
	if (notification_bitmap != NULL)
	{
		e_controller_index controller = get_first_responding_controller();
		if (controller != k_no_controller)
		{
			notification_bitmap->set_visible(user_interface_controller_get_notification_pending(controller));
		}
	}

	c_user_interface_widget::update();
	set_objectives();
}

void c_screen_pause_game::continue_game()
{
	transition_out();
}

void c_screen_pause_game::revert_to_last_save()
{
	main_revert_map();
	transition_out();
}

void c_screen_pause_game::restart_level(s_event_record *const &event)
{
	display_confirmation_dialog(
		_user_interface_channel_gameshell_dialog,
		_console_window,
		FLAG(event->controller),
		confirm_restart_level_callback,
		_ui_error_confirm_restart_level);
	transition_out();
}

void c_screen_pause_game::controller_settings(s_event_record *const &event)
{
	transition_out();

	c_screen_widget_setup_parameters parameters;
	parameters.initialize(FLAG(event->controller), get_channel(), get_render_window(), c_screen_multiplayer_controller_settings::load);
	parameters.load();
}

void c_screen_pause_game::save_and_quit(s_event_record *const &event)
{
	e_ui_error error = _ui_error_confirm_save_and_exit_campaign;

	if (user_interface_controller_get_signed_in_controller_count() > 1)
	{
		error = _ui_error_confirm_exit_campaign;
	}

	display_confirmation_dialog(
		_user_interface_channel_gameshell_dialog,
		_console_window,
		FLAG(event->controller),
		confirm_save_and_exit_campaign_callback,
		error);
	transition_out();
}

void c_screen_pause_game::set_objectives()
{
	static short const tab_stops[] = { 30 };
	c_text_widget *objectives_text = try_and_get_nth_text_widget(2);

	if (objectives_text != NULL)
	{
		c_user_interface_text *text = objectives_text->get_text();

		if (text != NULL)
		{
			text->set_tab_stops(tab_stops, NUMBEROF(tab_stops));
			m_objectives_string.clear();

			long string_list_tag_index = global_scenario_get()->objectives.index;

			if (string_list_tag_index != NONE)
			{
				for (long index = 0; index < k_max_number_of_objectives; index++)
				{
					e_objective_state state = user_interface_objectives_get_state(index);

					if (state != _objective_state_hidden)
					{
						c_static_wchar_string<256> objective_string;

						if (state == _objective_state_shown)
						{
							wchar_t const checkbox[] = { k_ballot_box_character, L'\t', L'\0' };
							m_objectives_string.append(checkbox);
						}
						else
						{
							wchar_t const checkbox[] = { k_ballot_box_with_check_character, L'\t', L'\0' };
							m_objectives_string.append(checkbox);
						}

						string_list_get_normal_string(string_list_tag_index, objectives_string_id_from_index(index), &objective_string);
						m_objectives_string.append(objective_string);
						m_objectives_string.append(L"\r\n");
					}
				}
			}

			objectives_text->set_string(m_objectives_string.get_string());
		}
	}
}

/* ---------- private code */

static string_id objectives_string_id_from_index(long index)
{
	match_assert(THIS_FILE, 378, IN_RANGE(index, NONE, k_max_number_of_objectives-1));

	string_id result;

	switch (index)
	{
	case 0:
		result = _string_id_1;
		break;
	case 1:
		result = _string_id_2;
		break;
	case 2:
		result = _string_id_3;
		break;
	case 3:
		result = _string_id_4;
		break;
	case 4:
		result = _string_id_5;
		break;
	}

	return result;
}

static bool confirm_save_and_exit_campaign_callback(e_controller_index controller_index)
{
	main_save_and_exit_campaign();
	return true;
}

static bool confirm_restart_level_callback(e_controller_index controller_index)
{
	main_reset_map();
	return true;
}
