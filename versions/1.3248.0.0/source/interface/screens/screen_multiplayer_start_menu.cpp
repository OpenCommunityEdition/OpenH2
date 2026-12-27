#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_handicap_setting.h"
#include "interface/screens/screen_multiplayer_change_teams.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_multiplayer_start_menu.h"
#include "interface/screens/screen_pause_settings.h"
#include "interface/screens/screen_squad_privacy_settings.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_controller_sign_in.h"
#include "interface/user_interface_group_widget.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/online/online_account_xbox.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_multiplayer_start_menu.cpp"

enum e_mp_pause_game_list_item
{
	_mp_pause_game_leave_game = 0,
	_mp_pause_game_settings,
	_mp_pause_game_handicap,
	_mp_pause_game_change_teams,
	_mp_pause_game_squad_leader_admin,
	_mp_pause_game_end_game,
	_mp_pause_game_party_management,
	NUMBER_OF_MP_PAUSE_GAME_LIST_ITEMS
};

/* ---------- types */

struct s_mp_pause_game_list_datum : s_datum_header
{
	short item_type;
};

/* ---------- prototypes */

bool confirm_leave_game_button_callback(e_controller_index controller_index);
bool confirm_end_game_button_callback(e_controller_index controller_index);
bool can_change_teams();

/* ---------- globals */

/* After a system link game was left the main menu shows the squad browser again. The name is a guess. */
bool g_multiplayer_pause_game_left_system_link_game = false;

/* ---------- public code */

c_multiplayer_pause_game_list_item::c_multiplayer_pause_game_list_item()
{
}

bool c_multiplayer_pause_game_list_item::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press &&
		(event->component == _controller_component_button_back ||
		event->component == _controller_component_button_b))
	{
		c_screen_widget *parent_screen = get_parent_screen();
		match_assert(THIS_FILE, 52, parent_screen!=NULL);
		parent_screen->transition_out();
		handled = true;
	}
	else if (event->type == _event_type_button_press &&
		event->component == _controller_component_button_y &&
		user_interface_squad_session_class_is_xbox_live())
	{
		handled = true;
	}
	else
	{
		handled = c_list_item_widget::handle_event(event);
	}

	return handled;
}

c_multiplayer_pause_game_list::c_multiplayer_pause_game_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_multiplayer_pause_game_list::item_selected)
{
	e_active_multiplayer_mode active_mode = user_interface_get_active_multiplayer_mode();
	bool can_end_game = user_interface_squad_is_leader() && active_mode != _active_multiplayer_mode_xbox_live_matchmaking;

	m_list_data = user_interface_data_new_tracked("mp pause game list", NUMBER_OF_MP_PAUSE_GAME_LIST_ITEMS, sizeof(s_mp_pause_game_list_datum), THIS_FILE, 92);
	match_assert(THIS_FILE, 93, m_list_data!=NULL);
	data_make_valid(m_list_data);

	DATUM_GET(m_list_data, datum_new(m_list_data), s_mp_pause_game_list_datum)->item_type = _mp_pause_game_leave_game;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_mp_pause_game_list_datum)->item_type = _mp_pause_game_settings;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_mp_pause_game_list_datum)->item_type = _mp_pause_game_handicap;

	if (can_change_teams())
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_mp_pause_game_list_datum)->item_type = _mp_pause_game_change_teams;
	}

	if (user_interface_squad_is_leader() && !user_interface_is_active_mode_splitscreen())
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_mp_pause_game_list_datum)->item_type = _mp_pause_game_squad_leader_admin;
	}

	if (can_end_game)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_mp_pause_game_list_datum)->item_type = _mp_pause_game_end_game;
	}

	if (user_interface_squad_is_leader() &&
		user_interface_squad_session_class_is_xbox_live() &&
		user_interface_squad_get_player_count() > 1)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_mp_pause_game_list_datum)->item_type = _mp_pause_game_party_management;
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_multiplayer_pause_game_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table table[NUMBER_OF_MP_PAUSE_GAME_LIST_ITEMS] =
	{
		{ _mp_pause_game_leave_game, _string_id_leave_game },
		{ _mp_pause_game_settings, _string_id_settings },
		{ _mp_pause_game_handicap, _string_id_set_handicap },
		{ _mp_pause_game_change_teams, _string_id_change_teams },
		{ _mp_pause_game_squad_leader_admin, _string_id_squad_leader_admininstration },
		{ _mp_pause_game_end_game, _string_id_end_game },
		{ _mp_pause_game_party_management, _string_id_party_management }
	};

	format_text_item(item, skin, 0, table, NUMBER_OF_MP_PAUSE_GAME_LIST_ITEMS);
}

void c_multiplayer_pause_game_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		c_screen_multiplayer_pause_game *parent_screen = static_cast<c_screen_multiplayer_pause_game *>(get_parent_screen());
		s_mp_pause_game_list_datum *datum = DATUM_GET(m_list_data, datum_index, s_mp_pause_game_list_datum);

		match_assert(THIS_FILE, 158, parent_screen->get_id()==_screen_multiplayer_start_menu);

		switch (datum->item_type)
		{
		case _mp_pause_game_leave_game:
			parent_screen->leave_game(event);
			break;
		case _mp_pause_game_settings:
			parent_screen->settings(event);
			break;
		case _mp_pause_game_handicap:
			parent_screen->handicap_settings(event);
			break;
		case _mp_pause_game_change_teams:
			parent_screen->change_teams(event);
			break;
		case _mp_pause_game_squad_leader_admin:
			parent_screen->squad_leader_administration(event);
			break;
		case _mp_pause_game_end_game:
			parent_screen->end_game(event);
			break;
		case _mp_pause_game_party_management:
			parent_screen->party_management(event);
			break;
		default:
			match_unreachable(THIS_FILE, 168);
			break;
		}
	}
}

void c_screen_multiplayer_pause_game::post_initialize()
{
	c_screen_widget::post_initialize();
}

void c_screen_multiplayer_pause_game::update()
{
	c_bitmap_widget *notification_bitmap = try_and_get_nth_bitmap_widget(4);
	if (notification_bitmap != NULL)
	{
		e_controller_index controller = get_first_responding_controller();
		if (controller != k_no_controller)
		{
			notification_bitmap->set_visible(false);
		}
	}

	c_user_interface_widget::update();
}

bool c_screen_multiplayer_pause_game::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press &&
		(event->component == _controller_component_button_back ||
		event->component == _controller_component_button_b))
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

void c_screen_multiplayer_pause_game::continue_game()
{
	transition_out();
}

void c_screen_multiplayer_pause_game::rebuild_button_keys()
{
	setup_button_key_text(false);

	if (user_interface_squad_session_class_is_xbox_live())
	{
		build_button_key_widgets();
	}
}

void c_screen_multiplayer_pause_game::leave_game(s_event_record *const &event)
{
	e_ui_error error = _ui_error_none;
	e_window_index window = user_interface_controller_get_player_specific_render_window(event->controller);

	match_assert(THIS_FILE, 284, _window0<=window && window<=_window3);

	bool one_player_in_squad = user_interface_squad_get_player_count() == 1;
	bool leader = user_interface_squad_is_leader();
	bool one_machine = user_interface_squad_get_machine_count() == 1;

	if (user_interface_is_active_mode_xbox_live())
	{
		if (one_player_in_squad || one_machine)
		{
			error = _ui_error_confirm_exit_game_session_xbox_live_only_player;
		}
		else if (leader)
		{
			error = _ui_error_confirm_exit_game_session_xbox_live_leader;
		}
		else
		{
			error = _ui_error_confirm_exit_game_session_xbox_live;
		}

		g_multiplayer_pause_game_left_system_link_game = false;
	}
	else
	{
		if (one_player_in_squad)
		{
			error = _ui_error_confirm_exit_game_session_only_player;
		}
		else if (leader)
		{
			error = _ui_error_confirm_exit_game_session_leader;
		}
		else
		{
			error = _ui_error_confirm_exit_game_session;
		}

		g_multiplayer_pause_game_left_system_link_game = true;
	}

	if (error != _ui_error_none)
	{
		display_confirmation_dialog(get_channel(), get_render_window(), FLAG(event->controller), confirm_leave_game_button_callback, error);
		transition_out();
	}
}

void c_screen_multiplayer_pause_game::settings(s_event_record *const &event)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(FLAG(event->controller), get_channel(), get_render_window(), c_screen_pause_settings::load);
	setup_parameters.load();
}

void c_screen_multiplayer_pause_game::handicap_settings(s_event_record *const &event)
{
	transition_out();

	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(FLAG(event->controller), get_channel(), get_render_window(), c_screen_handicap_setting_menu::load);
	setup_parameters.load();
}

void c_screen_multiplayer_pause_game::change_teams(s_event_record *const &event)
{
	if (can_change_teams())
	{
		c_screen_widget_setup_parameters setup_parameters;
		setup_parameters.initialize(FLAG(event->controller), get_channel(), get_render_window(), c_screen_multiplayer_change_team::load);
		setup_parameters.load();
	}
}

void c_screen_multiplayer_pause_game::squad_leader_administration(s_event_record *const &event)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(FLAG(event->controller), get_channel(), get_render_window(), c_screen_squad_privacy_settings::load);
	setup_parameters.load();
}

void c_screen_multiplayer_pause_game::end_game(s_event_record *const &event)
{
	e_active_multiplayer_mode active_mode = user_interface_get_active_multiplayer_mode();
	bool can_end_game = user_interface_squad_is_leader() && active_mode != _active_multiplayer_mode_xbox_live_matchmaking;

	if (can_end_game)
	{
		display_confirmation_dialog(get_channel(), get_render_window(), FLAG(event->controller), confirm_end_game_button_callback, _ui_error_confirm_end_game_session);
		transition_out();
	}
	else
	{
		console_printf("you cannot end the game!");
	}
}

void c_screen_multiplayer_pause_game::party_management(s_event_record *const &event)
{
	if (user_interface_squad_get_player_count() > 1)
	{
		c_user_interface_guide *guide = user_interface_guide_get();
		match_assert(THIS_FILE, 460, guide);

		c_static_wchar_string<512> button_caption;
		user_interface_guide_get_string(_string_id_guide_party_management_boot_button_caption, &button_caption);
		guide->set_custom_action(0, button_caption.get_string(), 1, _guide_party_action_boot);
		guide->show_party_management(NONE, NONE, 0);
	}
}

/* ---------- private code */

bool confirm_leave_game_button_callback(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 498, 0<=controller_index && controller_index<k_number_of_controllers);

	user_interface_leave_squad_and_show_progress(controller_index);
	user_interface_networking_set_xbox_voluntarily_left_session(true);

	return true;
}

bool confirm_end_game_button_callback(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 509, 0<=controller_index && controller_index<k_number_of_controllers);

	user_interface_squad_end_game();

	return true;
}

bool can_change_teams()
{
	bool result = false;
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();

	if (variant != NULL && user_interface_is_active_mode_custom())
	{
		if ((variant->game_engine_flags.test(_game_engine_teams_enabled_bit) ||
			variant->game_engine_flags.test(_game_engine_observers_bit)) &&
			variant->game_engine_flags.test(_game_engine_team_changing_bit))
		{
			result = true;
		}
	}

	return result;
}

void c_screen_multiplayer_pause_game::initialize(c_screen_widget_setup_parameters *parameters)
{
	c_screen_with_menu::initialize(parameters);
}
