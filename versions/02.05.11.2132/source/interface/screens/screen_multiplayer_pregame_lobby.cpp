/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "input/controllers.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_server_manager.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_multiplayer_pregame_lobby.cpp"

/* ---------- globals */

static unsigned long g_last_status_time;
static unsigned long g_last_add_player_time;

/* ---------- public code */

bool c_network_player_list_item::contains_valid_data()
{
	bool valid;

	if (m_data_index != NONE)
	{
		short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(m_data_index);
		network_game_data *game = network_game_get_game();

		match_assert(THIS_FILE, 36, 0<=absolute_index && absolute_index<NUMBEROF(game->players));
		valid = game != NULL && network_game_player_is_valid(&game->players[absolute_index], game);
	}
	else
	{
		valid = false;
	}

	return valid;
}

c_network_player_list::c_network_player_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_player_selected_slot(this, &c_network_player_list::player_selected)
{
	long i;

	m_list_data = data_new_with_allocator("network player list", NETWORK_GAME_MAXIMUM_PLAYER_COUNT, sizeof(s_datum_header), user_interface_malloc);
	match_assert(THIS_FILE, 62, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (i = 0; i < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; i++)
	{
		datum_new(m_list_data);
	}

	for (i = 0; i < NUMBEROF(m_list_items); i++)
	{
		m_list_items[i] = UI_NEW c_network_player_list_item();
		match_assert(THIS_FILE, 74, m_list_items[i]!=NULL);
		m_list_items[i]->set_allocated(true);
		insert_item(m_list_items[i]);
	}
}

void c_network_player_list::initialize()
{
	connect(&m_item_selected_signal, &m_player_selected_slot);
	c_list_widget::initialize();
}

void c_network_player_list::dispose()
{
	for (unsigned long i = 0; i < NUMBEROF(m_list_items); i++)
	{
		ui_track_delete(m_list_items[i]);
	}

	if (m_list_data != NULL)
	{
		data_dispose_with_deallocator(m_list_data, user_interface_free);
		m_list_data = NULL;
	}

	c_user_interface_widget::dispose();
}

void c_network_player_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 117, item!=NULL);
	match_vassert(THIS_FILE, 118, skin == _list_item_skin_default, "squad browser list skin expected to be the default skin");

	network_game_data *game = network_game_get_game();
	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

	match_assert(THIS_FILE, 125, text!=NULL);
	match_assert(THIS_FILE, 126, 0<=absolute_index && absolute_index<NUMBEROF(game->players));

	if (game != NULL && network_game_player_is_valid(&game->players[absolute_index], game))
	{
		real_rgb_color red = { 1.0f, 0.0f, 0.0f };
		real_rgb_color white = { 1.0f, 1.0f, 1.0f };
		real_rgb_color blue = { 0.0f, 0.0f, 1.0f };

		text->get_text()->set_string(game->players[absolute_index].name);

		if (game->variant.universal_variant.teams == true)
		{
			switch (game->players[absolute_index].team_index)
			{
			case 0:
				item->set_tint_color(red);
				break;
			case 1:
				item->set_tint_color(blue);
				break;
			default:
				item->set_tint_color(white);
				break;
			}
		}
		else
		{
			item->set_tint_color(white);
		}
	}
	else
	{
		text->get_text()->set_string(L"");
	}
}

void c_network_player_list::player_selected(s_event_record *const &event, long const &datum_index)
{
}

c_screen_widget *c_screen_multiplayer_pregame_lobby::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_multiplayer_pregame_lobby *screen = UI_NEW c_screen_multiplayer_pregame_lobby(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 172, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_multiplayer_pregame_lobby::c_screen_multiplayer_pregame_lobby(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_player_list(NULL)
{
	csmemset(&m_game, 0, sizeof(m_game));
	m_id = _screen_multiplayer_pregame_lobby;
}

void c_screen_multiplayer_pregame_lobby::allocate_interactive_child_widget_objects()
{
	m_player_list = UI_NEW c_network_player_list(NONE);
	match_assert(THIS_FILE, 196, m_player_list!=NULL);
	m_player_list->set_allocated(true);
}

void c_screen_multiplayer_pregame_lobby::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	if (tag_index != NONE)
	{
		s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, m_player_list, NULL } } };

		setup_from_tag(tag_index, &layout_map);
	}
	else
	{
		rectangle2d bounds = { 180, -250, 160, -150 };

		m_player_list->set_bounds(&bounds);
		add_child_widget(m_player_list);
	}

	transfer_focus_to_child(m_player_list);
	c_user_interface_widget::initialize();

	{
		network_game_server *server = global_network_game_server_get();

		if (server != NULL)
		{
			network_game_server_pause_countdown(server, false);
		}
	}

	{
		short controller_mask = 0;

		for (char controller_index = user_interface_controller_get_next_controller(k_no_controller);
			controller_index != k_no_controller;
			controller_index = user_interface_controller_get_next_controller(controller_index))
		{
			if (user_interface_controller_is_player_profile_valid(controller_index))
			{
				SET_FLAG(controller_mask, controller_index, true);
			}
		}

		set_driving_controllers_recursive(controller_mask);
	}

	console_printf("NOTE: X starts/speeds countdown, triggers swap teams in a team game");
}

void c_screen_multiplayer_pregame_lobby::update()
{
	network_game_client *client = global_network_game_client_get();
	network_game_data *game_data = network_game_get_game();
	bool game_changed = false;

	if (game_data != NULL)
	{
		unsigned long const add_player_period_milliseconds = 100;
		unsigned long now = system_milliseconds();
		word progress;

		game_changed = csmemcmp(&m_game, game_data, sizeof(m_game)) != 0;
		csmemcpy(&m_game, game_data, sizeof(m_game));

		if (client != NULL &&
			network_game_client_get_state(client, &progress) == _network_game_client_state_pregame &&
			now - g_last_add_player_time > add_player_period_milliseconds)
		{
			g_last_add_player_time = now;

			for (char controller_index = user_interface_controller_get_next_controller(k_no_controller);
				controller_index != k_no_controller;
				controller_index = user_interface_controller_get_next_controller(controller_index))
			{
				if (user_interface_controller_is_player_profile_valid(controller_index))
				{
					bool add_player = true;

					for (long i = 0; i < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; i++)
					{
						if (network_player_is_valid(&game_data->players[i]) &&
							network_game_player_is_local(&game_data->players[i]) &&
							game_data->players[i].machine_controller_index == controller_index)
						{
							add_player = false;
						}
					}

					if (add_player && !network_game_client_add_player(client, controller_index))
					{
						match_assert(THIS_FILE, 325, !"failed to request player join into game");
					}
				}
			}
		}
	}

	if (game_changed)
	{
		console_printf("the game settings changed, need some ui here...");
	}

	unsigned long const update_interval = 1000;
	unsigned long current_time_milliseconds = system_milliseconds();

	if (current_time_milliseconds - g_last_status_time >= update_interval)
	{
		network_game_client *client;
		network_game_server *server;
		short seconds_to_game_start;
		bool needs_another_machine;
		bool needs_another_player;
		network_game_data *game;
		char status_string[128];
		bool needs_two_teams;

		game = network_game_get_game();
		server = global_network_game_server_get();
		client = global_network_game_client_get();
		seconds_to_game_start = client == NULL ? 30 : network_game_client_get_seconds_to_game_start(client);
		needs_another_machine = false;
		needs_another_player = false;
		needs_two_teams = false;

		if (server != NULL && !network_game_is_splitscreen_local() && game != NULL && game->machine_count < 2)
		{
			needs_another_machine = true;
		}
		else if (server != NULL && network_game_is_splitscreen_local() && game != NULL && game->player_count < 2)
		{
			needs_another_player = true;
		}

		if (!needs_another_machine && !needs_another_player && game != NULL && game->variant.universal_variant.teams == true)
		{
			long red_team_count;
			long blue_team_count;
			long i;

			for (i = red_team_count = blue_team_count = 0; i < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; i++)
			{
				if (network_player_is_valid(&game->players[i]))
				{
					switch (game->players[i].team_index)
					{
					case 0:
						red_team_count++;
						break;
					case 1:
						blue_team_count++;
						break;
					}
				}
			}

			if (red_team_count == 0 || blue_team_count == 0)
			{
				needs_two_teams = true;
			}
		}

		if (seconds_to_game_start == 0)
		{
			_snprintf(status_string, sizeof(status_string), "loading...");
		}
		else if (seconds_to_game_start > 0)
		{
			if (seconds_to_game_start < 60)
			{
				_snprintf(status_string, sizeof(status_string), "0:%02d", seconds_to_game_start);
			}
			else if (seconds_to_game_start < 60 * 60)
			{
				long minutes = seconds_to_game_start / 60;
				long seconds = seconds_to_game_start - minutes * 60;

				_snprintf(status_string, sizeof(status_string), "%02d:%02d", minutes, seconds);
			}
			else
			{
				long hours = seconds_to_game_start / (60 * 60);
				long minutes = (seconds_to_game_start - hours * (60 * 60)) / 60;
				long seconds = seconds_to_game_start - hours * (60 * 60) - minutes * 60;

				_snprintf(status_string, sizeof(status_string), "%d:%02d:%02d", hours, minutes, seconds);
			}
		}
		else if (needs_another_machine)
		{
			_snprintf(status_string, sizeof(status_string), "need another xbox");
		}
		else if (needs_two_teams)
		{
			_snprintf(status_string, sizeof(status_string), "need to form 2 teams");
		}
		else if (needs_another_player)
		{
			_snprintf(status_string, sizeof(status_string), "need another player");
		}
		else
		{
			_snprintf(status_string, sizeof(status_string), "Press the X button to start the countdown");
		}

		console_printf(status_string);
		g_last_status_time = current_time_milliseconds;
	}

	c_screen_widget::update();
}

bool c_screen_multiplayer_pregame_lobby::handle_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 460, event!=NULL);

	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			if (global_network_game_server_get() == NULL)
			{
				network_game_client *client = global_network_game_client_get();

				if (client != NULL)
				{
					network_game_client_leave_game(client);
				}
			}
			break;
		case _controller_component_button_x:
			{
				network_game_client *client = global_network_game_client_get();

				if (client != NULL)
				{
					network_game_client_request_start_time_change(client, 1);
					console_printf("requested game start");
				}

				handled = true;
			}
			break;
		case _controller_component_button_left_trigger:
		case _controller_component_button_right_trigger:
			{
				network_game_data *game = network_game_get_game();

				if (game != NULL && game->variant.universal_variant.teams == true)
				{
					short local_machine_index = network_game_client_get_local_machine_index();

					if (local_machine_index != NONE)
					{
						bool found = false;
						long i;

						for (i = 0; i < NETWORK_GAME_MAXIMUM_PLAYER_COUNT; i++)
						{
							if (network_player_is_valid(&game->players[i]) &&
								game->players[i].machine_index == local_machine_index &&
								game->players[i].machine_controller_index == event->controller)
							{
								found = true;
								break;
							}
						}

						if (found)
						{
							network_player player = game->players[i];

							player.team_index = player.team_index == 0 ? 1 : 0;

							if (network_game_client_update_player(global_network_game_client_get(), event->controller, &player))
							{
								console_printf("requested team change");
							}
							else
							{
								error(_error_silent, "failed to update player's team for multiplayer game");
							}
						}
					}
				}

				handled = true;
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
