/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/error_dialog_channel.h"
#include "interface/gameshell_background_channel.h"
#include "interface/gameshell_channel.h"
#include "interface/screens/screen_custom_game_map_select.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_pause_game.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/screens/screen_press_start_introduction.h"
#include "interface/screens/screen_single_player_profile_select.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_tab_view.h"
#include "interface/user_interface_widget_table_view.h"
#include "interface/user_interface_widget_window.h"
#include "interface/user_interface_text_block.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/online/online.h"
#ifdef _XBOX
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#endif
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface.cpp"

enum
{
	k_user_interface_memory_size = 0x10000,
	k_maximum_screens_to_dispose = 20,
	k_maximum_number_of_test_list_items = 16,
	k_number_of_interface_tag_names = 3
};

/* ---------- types */

struct s_user_interface_globals
{
	s_user_interface_tag_globals *tag_globals;
	bool background_rendered;
	bool game_shell_active;
	bool unknown6;
	short loaded_scenario_type;
	real near_clip_plane_distance;
	real projection_plane_distance;
	real far_clip_plane_distance;
	c_gameshell_background_channel gameshell_background_channel;
	c_gameshell_channel gameshell_channel[k_number_of_render_windows];
	c_user_interface_channel dialog_channel[k_number_of_render_windows];
	c_error_dialog_channel error_dialog_channels[k_number_of_render_windows];
	c_screen_widget *screens_to_dispose[k_maximum_screens_to_dispose];
	long online_logon_task_index;
	unsigned long milliseconds;
};

#ifndef _XBOX
class c_test_list : public c_list_widget
{
public:
	c_test_list(short controller_mask) :
		c_list_widget(controller_mask)
	{
	}

	virtual void initialize();
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);
};

/* shows any screen tag, with everything a screen can have */
class c_screen_test : public c_screen_widget
{
public:
	c_screen_test();
	virtual void allocate_interactive_child_widget_objects();
	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

protected:
	c_tab_view_widget m_tab_view;
	c_button_widget m_button0;
	c_button_widget m_button1;
	c_button_widget m_button2;
	c_button_widget m_button3;
	c_button_widget m_button4;
	c_button_widget m_button5;
	c_button_widget m_button6;
	c_button_widget m_button7;
	c_button_widget m_button8;
	c_button_widget m_button9;
	c_button_widget m_button10;
	c_button_widget m_button11;
	c_button_widget m_button12;
	c_button_widget m_button13;
	c_button_widget m_button14;
	c_button_widget m_button15;
	c_button_widget m_button16;
	c_button_widget m_button17;
	c_button_widget m_button18;
	c_button_widget m_button19;
	c_button_widget m_button20;
	c_button_widget m_button21;
	c_button_widget m_button22;
	c_button_widget m_button23;
	c_button_widget m_button24;
	c_button_widget m_button25;
	c_button_widget m_button26;
	c_button_widget m_button27;
	c_button_widget m_button28;
	c_button_widget m_button29;
	c_button_widget m_button30;
	c_button_widget m_button31;
	c_test_list m_list0;
	c_test_list m_list1;
	c_test_list m_list2;
	c_test_list m_list3;
	c_list_item_widget m_list0_items[k_maximum_number_of_test_list_items];
	c_list_item_widget m_list1_items[k_maximum_number_of_test_list_items];
	c_list_item_widget m_list2_items[k_maximum_number_of_test_list_items];
	c_list_item_widget m_list3_items[k_maximum_number_of_test_list_items];
	c_table_view_widget m_table_view0;
	c_table_view_widget m_table_view1;
	c_table_view_widget m_table_view2;
	c_table_view_widget m_table_view3;
};
#endif

/* ---------- prototypes */

static void unhandled_event(s_event_record *event);

/* ---------- globals */

s_user_interface_globals g_user_interface_globals;

c_signal1<short> g_signal_controller_inserted;
c_signal1<short> g_signal_controller_removed;
c_signal1<short> g_signal_memory_unit_inserted;
c_signal1<short> g_signal_memory_unit_removed;
c_signal1<short> g_signal_microphone_inserted;
c_signal1<short> g_signal_microphone_removed;
c_signal1<short> g_signal_headphone_inserted;
c_signal1<short> g_signal_headphone_removed;
c_signal0 g_signal_network_game_data_updated;
c_signal1<short> g_signal_xbox_live_invite;

#ifndef _XBOX
static s_data_array *g_list_data = NULL;
static char const *g_test_screen_tag_name = "";
#endif

/* ---------- code */

void user_interface_initialize()
{
	g_user_interface_globals.tag_globals = NULL;
	g_user_interface_globals.background_rendered = false;
	g_user_interface_globals.game_shell_active = false;
	g_user_interface_globals.loaded_scenario_type = NONE;
	g_user_interface_globals.near_clip_plane_distance = 0.0f;
	g_user_interface_globals.projection_plane_distance = 0.0f;
	g_user_interface_globals.far_clip_plane_distance = 0.0f;
	g_user_interface_globals.gameshell_background_channel.initialize();

	for (long i = 0; i < k_number_of_render_windows; i++)
	{
		g_user_interface_globals.gameshell_channel[i].initialize();
		g_user_interface_globals.gameshell_channel[i].set_window_index((e_window_index)i);
		g_user_interface_globals.dialog_channel[i].initialize();
		g_user_interface_globals.dialog_channel[i].set_window_index((e_window_index)i);
		g_user_interface_globals.error_dialog_channels[i].initialize();
		g_user_interface_globals.error_dialog_channels[i].set_window_index((e_window_index)i);
	}

	csmemset(g_user_interface_globals.screens_to_dispose, 0, sizeof(g_user_interface_globals.screens_to_dispose));
	g_user_interface_globals.online_logon_task_index = NONE;

	g_signal_controller_inserted.initialize();
	g_signal_controller_removed.initialize();
	g_signal_memory_unit_inserted.initialize();
	g_signal_memory_unit_removed.initialize();
	g_signal_microphone_inserted.initialize();
	g_signal_microphone_removed.initialize();
	g_signal_headphone_inserted.initialize();
	g_signal_headphone_removed.initialize();
	g_signal_network_game_data_updated.initialize();
	g_signal_xbox_live_invite.initialize();

	user_interface_memory_initialize(k_user_interface_memory_size);
	user_interface_controller_initialize();
	g_user_interface_globals.online_logon_task_index = NONE;
}

void user_interface_dispose()
{
	g_user_interface_globals.gameshell_background_channel.dispose();

	for (long i = 0; i < k_number_of_render_windows; i++)
	{
		g_user_interface_globals.gameshell_channel[i].dispose();
		g_user_interface_globals.dialog_channel[i].dispose();
		g_user_interface_globals.error_dialog_channels[i].dispose();
	}

	user_interface_controller_dispose();
	user_interface_memory_dispose();
}

void user_interface_initialize_for_new_map()
{
	char const *interface_tag_names[k_number_of_interface_tag_names] =
	{
		"ui\\single_player",
		"ui\\multiplayer",
		"ui\\main_menu"
	};
	scenario *scenario = global_scenario_try_and_get();
	s_user_interface_tag_globals *tag_globals = NULL;

	if (scenario != NULL)
	{
		long tag_index = tag_loaded(USER_INTERFACE_GLOBALS_DEFINITION_TAG, interface_tag_names[scenario->type]);

		if (tag_index != NONE)
		{
			tag_globals = (s_user_interface_tag_globals *)tag_get(USER_INTERFACE_GLOBALS_DEFINITION_TAG, tag_index);
		}

		g_user_interface_globals.loaded_scenario_type = scenario->type;

		switch (scenario->type)
		{
		}
	}

	g_user_interface_globals.tag_globals = tag_globals;
	g_user_interface_globals.gameshell_background_channel.initialize_for_new_map();

	for (long i = 0; i < k_number_of_render_windows; i++)
	{
		g_user_interface_globals.gameshell_channel[i].initialize_for_new_map();
		g_user_interface_globals.dialog_channel[i].initialize_for_new_map();
		g_user_interface_globals.error_dialog_channels[i].initialize_for_new_map();
	}
}

void user_interface_dispose_from_old_map()
{
	g_user_interface_globals.gameshell_background_channel.dispose_from_old_map();

	for (long i = 0; i < k_number_of_render_windows; i++)
	{
		g_user_interface_globals.gameshell_channel[i].dispose_from_old_map();
		g_user_interface_globals.dialog_channel[i].dispose_from_old_map();
		g_user_interface_globals.error_dialog_channels[i].dispose_from_old_map();
	}

	g_user_interface_globals.game_shell_active = false;
}

void user_interface_load_tags_for_scenario(long scenario_tag_index)
{
#ifdef TAG_BUILD
	char const *interface_tag_names[k_number_of_interface_tag_names] =
	{
		"ui\\single_player",
		"ui\\multiplayer",
		"ui\\main_menu"
	};
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_tag_index);

	match_vassert(THIS_FILE, 239, scenario->type>=0 && scenario->type<k_number_of_interface_tag_names, "unknown scenario type");

	if (tag_load(USER_INTERFACE_GLOBALS_DEFINITION_TAG, interface_tag_names[scenario->type], 0) == NONE)
	{
		error(_error_silent, "failed to locate the user_interface_globals tag");
	}
#endif
}

void user_interface_unload_tags(void)
{
	g_user_interface_globals.tag_globals = NULL;
}

void user_interface_update(real shell_seconds_elapsed)
{
	g_user_interface_globals.milliseconds += (unsigned long)(shell_seconds_elapsed * 1000.0f);
	user_interface_update_tag_globals();
	user_interface_controller_update();

	for (long screen_index = 0; screen_index < k_maximum_screens_to_dispose; screen_index++)
	{
		if (g_user_interface_globals.screens_to_dispose[screen_index] != NULL)
		{
			user_interface_dispose_screen_internal(g_user_interface_globals.screens_to_dispose[screen_index]);
			g_user_interface_globals.screens_to_dispose[screen_index] = NULL;
		}
		else
		{
			break;
		}
	}

	g_user_interface_globals.gameshell_background_channel.update();

	for (long i = 0; i < k_number_of_render_windows; i++)
	{
		g_user_interface_globals.gameshell_channel[i].update();
		g_user_interface_globals.dialog_channel[i].update();
		g_user_interface_globals.error_dialog_channels[i].update();
	}

	if (user_interface_online_connection_active())
	{
		e_online_logon_result progress = user_interface_get_online_logon_progress();

		switch (progress)
		{
		case _online_logon_none:
			break;
		case _online_logon_pending:
			break;
		case _online_logon_connection_established:
			break;
		case _online_logon_update_required:
			error(_error_silent, "buckle-up, we are auto-updating...");
			online_begin_title_update();
			break;
		default:
			user_interface_online_logout_everyone();
			break;
		}
	}
}

unsigned long user_interface_milliseconds(void)
{
	return g_user_interface_globals.milliseconds;
}

void user_interface_render_begin()
{
	g_user_interface_globals.background_rendered = false;
}

void user_interface_render_end()
{
}

void user_interface_render(e_window_index window, rectangle2d const *bounds)
{
	match_assert(THIS_FILE, 340, window<k_number_of_render_windows);

	if (!bink_playback_active())
	{
		if (!g_user_interface_globals.background_rendered)
		{
			g_user_interface_globals.gameshell_background_channel.render(bounds);
		}

		g_user_interface_globals.gameshell_channel[window].render(bounds);
		g_user_interface_globals.dialog_channel[window].render(bounds);
		g_user_interface_globals.error_dialog_channels[window].render(bounds);
	}

	g_user_interface_globals.background_rendered = true;
}

bool user_interface_is_active()
{
	bool active = false;

	if (g_user_interface_globals.gameshell_background_channel.active())
	{
		active = true;
	}
	else
	{
		for (long i = 0; !active && i < k_number_of_render_windows; i++)
		{
			active = g_user_interface_globals.gameshell_channel[i].active();
			if (!active)
			{
				active = g_user_interface_globals.dialog_channel[i].active();
				if (!active)
				{
					active = g_user_interface_globals.error_dialog_channels[i].active();
				}
			}
		}
	}

	return active;
}

void user_interface_process_one_event(s_event_record *event)
{
	e_window_index window_index;
	bool handled = false;

	match_assert(THIS_FILE, 392, event != NULL);

	if (!bink_playback_active())
	{
		switch (event->controller)
		{
		case _controller0:
			window_index = _window0;
			break;
		case _controller1:
			window_index = _window1;
			break;
		case _controller2:
			window_index = _window2;
			break;
		case _controller3:
			window_index = _window3;
			break;
		default:
			match_unreachable(THIS_FILE, 404);
			break;
		}

		do
		{
			if (g_user_interface_globals.error_dialog_channels[window_index].can_handle_events())
			{
				handled = g_user_interface_globals.error_dialog_channels[window_index].process_one_event(event);
			}
			else if (g_user_interface_globals.dialog_channel[window_index].can_handle_events())
			{
				handled = g_user_interface_globals.dialog_channel[window_index].process_one_event(event);
			}
			else if (g_user_interface_globals.gameshell_channel[window_index].can_handle_events())
			{
				handled = g_user_interface_globals.gameshell_channel[window_index].process_one_event(event);
			}

			if (!handled && window_index == _console_window)
			{
				unhandled_event(event);
				break;
			}

			window_index = _console_window;
		}
		while (!handled);
	}
}

real user_interface_get_near_clip_plane_distance()
{
	return g_user_interface_globals.near_clip_plane_distance;
}

real user_interface_get_projection_plane_distance()
{
	return g_user_interface_globals.projection_plane_distance;
}

real user_interface_get_far_clip_plane_distance()
{
	return g_user_interface_globals.far_clip_plane_distance;
}

void user_interface_update_tag_globals(void)
{
	s_user_interface_tag_globals *tag_globals = user_interface_tag_globals_try_and_get();

	if (tag_globals != NULL)
	{
		g_user_interface_globals.near_clip_plane_distance = tag_globals->near_clip_plane_distance;
		g_user_interface_globals.projection_plane_distance = tag_globals->projection_plane_distance;
		g_user_interface_globals.far_clip_plane_distance = tag_globals->far_clip_plane_distance;
	}
}

short user_interface_get_loaded_scenario_type()
{
	return g_user_interface_globals.loaded_scenario_type;
}

void user_interface_advance_to_screen(c_screen_widget *new_screen, s_screen_widget_setup_parameters *parameters)
{
	e_window_index window_index;
	e_user_interface_channel channel_type;
	c_user_interface_channel *channel;

	match_assert(THIS_FILE, 486, new_screen!=NULL);
	match_assert(THIS_FILE, 487, parameters!=NULL);

	window_index = new_screen->get_render_window();
	channel_type = parameters->channel;

	match_assert(THIS_FILE, 493, 0<=window_index && window_index<k_number_of_render_windows);
	match_assert(THIS_FILE, 494, 0<=channel_type && channel_type<k_number_of_user_interface_channels);

	switch (channel_type)
	{
	case _error_dialog_channel:
		channel = &g_user_interface_globals.error_dialog_channels[window_index];
		break;
	case _gameshell_dialog_channel:
		channel = &g_user_interface_globals.dialog_channel[window_index];
		break;
	case _gameshell_screen_channel:
		channel = &g_user_interface_globals.gameshell_channel[window_index];
		if (new_screen->get_id() != _screen_press_start_introduction && new_screen->get_id() != _screen_main_menu)
		{
			g_user_interface_globals.gameshell_background_channel.go_forward(NULL, NULL);
		}
		break;
	default:
		match_unreachable(THIS_FILE, 514);
		break;
	}

	channel->go_forward(new_screen, parameters);
}

void user_interface_go_back(e_user_interface_channel channel_type, e_window_index window_index)
{
	match_assert(THIS_FILE, 526, 0<=window_index && window_index<k_number_of_render_windows);

	switch (channel_type)
	{
	case _error_dialog_channel:
		console_printf("cannot back out of error dialogs");
		break;
	case _gameshell_dialog_channel:
		g_user_interface_globals.dialog_channel[window_index].go_backward();
		break;
	case _gameshell_screen_channel:
		g_user_interface_globals.gameshell_channel[window_index].go_backward();
		g_user_interface_globals.gameshell_background_channel.go_backward();
		break;
	default:
		match_unreachable(THIS_FILE, 543);
		break;
	}
}

c_user_interface_process *user_interface_get_active_process(e_window_index window_index)
{
	c_user_interface_process *process = g_user_interface_globals.gameshell_channel[window_index].get_active_process();

	return process;
}

long user_interface_locate_tag(e_screen_id screen_id)
{
	s_user_interface_tag_globals *tag_globals = user_interface_tag_globals_get();
	long result = NONE;

	for (long i = 0; i < tag_globals->screen_widgets.count; i++)
	{
		tag_reference *reference = &((tag_reference *)tag_globals->screen_widgets.address)[i];

		if (reference->index != NONE)
		{
			s_user_interface_screen_widget_definition *definition = (s_user_interface_screen_widget_definition *)tag_get(USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG, reference->index);

			if (definition->screen_id == screen_id)
			{
				result = reference->index;
				break;
			}
		}
	}

	return result;
}

void user_interface_dispose_screen(c_screen_widget *screen)
{
	bool already_queued = false;
	long i;

	for (i = 0; i < k_maximum_screens_to_dispose; i++)
	{
		if (g_user_interface_globals.screens_to_dispose[i] == screen)
		{
			already_queued = true;
			break;
		}
		if (g_user_interface_globals.screens_to_dispose[i] == NULL)
		{
			break;
		}
	}

	if (!already_queued)
	{
		for (i = 0; i < k_maximum_screens_to_dispose; i++)
		{
			if (g_user_interface_globals.screens_to_dispose[i] == NULL)
			{
				g_user_interface_globals.screens_to_dispose[i] = screen;
				break;
			}
		}

		match_vassert(THIS_FILE, 614, i<k_maximum_screens_to_dispose, "trying to delete too many screens, what is up?");
	}
}

void user_interface_sign_in_controller(char controller_index)
{
	s_screen_widget_setup_parameters parameters;
	c_screen_widget *screen;

	match_assert(THIS_FILE, 627, !user_interface_controller_is_player_profile_valid(controller_index));

	parameters.flags = 0;
	parameters.controller_mask = FLAG(controller_index);
	parameters.channel = _gameshell_dialog_channel;
	parameters.window_index = _console_window;
	csmemset(&parameters.state, NONE, sizeof(parameters.state));
	parameters.load_function = c_screen_single_player_profile_select::load;
	screen = parameters.load_function(&parameters);

	match_assert(THIS_FILE, 639, screen!=NULL);
}

void user_interface_dispose_screen_internal(c_screen_widget *screen)
{
	e_window_index window_index;
	e_user_interface_channel channel_type;
	c_user_interface_channel *channel;
	bool still_active;

	match_assert(THIS_FILE, 649, screen!=NULL);
	match_assert(THIS_FILE, 650, screen->get_parent()==NULL);

	window_index = screen->get_render_window();
	channel_type = screen->get_channel();

	switch (channel_type)
	{
	case _error_dialog_channel:
		channel = &g_user_interface_globals.error_dialog_channels[window_index];
		break;
	case _gameshell_dialog_channel:
		channel = &g_user_interface_globals.dialog_channel[window_index];
		break;
	case _gameshell_screen_channel:
		channel = &g_user_interface_globals.gameshell_channel[window_index];
		break;
	case _gameshell_background_channel:
		channel = &g_user_interface_globals.gameshell_background_channel;
		break;
	default:
		match_unreachable(THIS_FILE, 662);
		break;
	}

	channel->dispose_screen(screen);

	still_active = g_user_interface_globals.gameshell_background_channel.active();
	for (long i = 0; !still_active && i < k_number_of_render_windows; i++)
	{
		still_active = g_user_interface_globals.gameshell_channel[i].active() || g_user_interface_globals.dialog_channel[i].active() || g_user_interface_globals.error_dialog_channels[i].active();
	}

	if (!still_active)
	{
		g_user_interface_globals.game_shell_active = false;
	}
}

s_user_interface_tag_globals *user_interface_tag_globals_get()
{
	match_vassert(THIS_FILE, 687, g_user_interface_globals.tag_globals!=NULL, "the ui globals tag failed to load");

	return g_user_interface_globals.tag_globals;
}

s_user_interface_tag_globals *user_interface_tag_globals_try_and_get()
{
	return g_user_interface_globals.tag_globals;
}

s_list_item_skin_definition *user_interface_get_list_item_skin(short skin_index)
{
	s_list_item_skin_definition *result = NULL;
	s_user_interface_tag_globals *tag_globals = user_interface_tag_globals_try_and_get();

	if (tag_globals != NULL && skin_index >= 0 && skin_index < tag_globals->list_item_skins.count)
	{
		tag_reference *reference = &((tag_reference *)tag_globals->list_item_skins.address)[skin_index];

		if (reference->index != NONE)
		{
			result = (s_list_item_skin_definition *)tag_get(USER_INTERFACE_LIST_SKIN_DEFINITION_TAG, reference->index);
		}
	}

	return result;
}

void user_interface_enter_game_shell(long entry_point)
{
	if (!g_user_interface_globals.game_shell_active)
	{
		s_screen_widget_setup_parameters parameters;

		g_user_interface_globals.game_shell_active = true;

		switch (entry_point)
		{
		case _main_menu_entry_point_default:
			parameters.flags = FLAG(_screen_widget_setup_clear_history_bit);
			parameters.controller_mask = NONE;
			parameters.channel = _gameshell_screen_channel;
			parameters.window_index = _console_window;
			csmemset(&parameters.state, NONE, sizeof(parameters.state));
			parameters.load_function = c_screen_press_start_introduction::load;
			parameters.load_function(&parameters);
			break;
		case _main_menu_entry_point_splitscreen_pregame:
		case _main_menu_entry_point_server_pregame:
			parameters.flags = FLAG(_screen_widget_setup_clear_history_bit);
			parameters.controller_mask = NONE;
			parameters.channel = _gameshell_screen_channel;
			parameters.window_index = _console_window;
			csmemset(&parameters.state, NONE, sizeof(parameters.state));
			parameters.load_function = c_screen_custom_game_map_select::load;
			parameters.load_function(&parameters);
			break;
		case _main_menu_entry_point_client_pregame:
			parameters.flags = FLAG(_screen_widget_setup_clear_history_bit);
			parameters.controller_mask = NONE;
			parameters.channel = _gameshell_screen_channel;
			parameters.window_index = _console_window;
			csmemset(&parameters.state, NONE, sizeof(parameters.state));
			parameters.load_function = c_screen_multiplayer_pregame_lobby::load;
			parameters.load_function(&parameters);
			break;
		}
	}
	else
	{
		error(_error_silent, "some evil code is trying to load the gameshell ui over itself!");
	}
}

void user_interface_load_postgame_stats()
{
	s_screen_widget_setup_parameters parameters;

	parameters.flags = FLAG(_screen_widget_setup_clear_history_bit);
	parameters.controller_mask = NONE;
	parameters.channel = _gameshell_screen_channel;
	parameters.window_index = _console_window;
	csmemset(&parameters.state, NONE, sizeof(parameters.state));
	parameters.load_function = c_screen_postgame_statistics::load;
	parameters.load_function(&parameters);
}

void user_interface_online_logon(void)
{
	bool need_to_logon = false;
	s_online_user online_users[k_number_of_controllers];
	char controller_index;

	match_assert(THIS_FILE, 817, g_user_interface_globals.online_logon_task_index==NONE);

	csmemset(online_users, 0, sizeof(online_users));

	for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_xbox_live_account_selected(controller_index) && user_interface_controller_xbox_live_account_passcode_verified(controller_index))
		{
			user_interface_controller_get_xbox_live_account(controller_index, &online_users[controller_index]);
			need_to_logon = true;
		}
	}

	if (need_to_logon)
	{
		g_user_interface_globals.online_logon_task_index = online_logon_players(online_users);
	}
}

void user_interface_online_logout_one_controller(char controller_index)
{
	match_assert(THIS_FILE, 844, user_interface_controller_xbox_live_account_signed_in(controller_index));

	console_printf("XBox Live signout of a single controller not supported currently");
}

void user_interface_online_logout_everyone(void)
{
	for (char controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_xbox_live_account_signed_in(controller_index))
		{
			user_interface_online_logout_one_controller(controller_index);
		}
	}

	if (g_user_interface_globals.online_logon_task_index != NONE)
	{
		console_printf("logging out of xbox live...");
		online_logout_players(g_user_interface_globals.online_logon_task_index);
		g_user_interface_globals.online_logon_task_index = NONE;
	}
}

bool user_interface_online_connection_active(void)
{
	return g_user_interface_globals.online_logon_task_index != NONE;
}

e_online_logon_result user_interface_get_online_logon_progress(void)
{
	return g_user_interface_globals.online_logon_task_index != NONE ? online_get_player_logon_results(g_user_interface_globals.online_logon_task_index) : _online_logon_none;
}

void debug_user_interface_load_main_menu()
{
	user_interface_enter_game_shell(_main_menu_entry_point_default);
}

void debug_enable_text_bounds(bool enable)
{
	debug_frame_text_bounds(enable);
}

#ifndef _XBOX
void c_test_list::initialize()
{
	m_list_data = g_list_data;
	c_list_widget::initialize();
}

void c_test_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 939, item!=NULL);
	match_vassert(THIS_FILE, 940, skin == _list_item_skin_default, "skin==_list_skin_default");

	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(item->get_data_index());
	wchar_t *item_names[k_maximum_number_of_test_list_items] =
	{
		L"item 0",
		L"item 1",
		L"item 2",
		L"item 3",
		L"item 4",
		L"item 5",
		L"item 6",
		L"item 7",
		L"item 8",
		L"item 9",
		L"item 10",
		L"item 11",
		L"item 12",
		L"item 13",
		L"item 14",
		L"item 15"
	};
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

	match_assert(THIS_FILE, 951, text!=NULL);
	match_assert(THIS_FILE, 952, 0<=absolute_index && absolute_index<k_maximum_number_of_test_list_items);

	text->get_text()->set_string(item_names[absolute_index]);
}

c_screen_widget *c_screen_test::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_test *screen = UI_NEW c_screen_test();

	match_assert(THIS_FILE, 987, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_test::c_screen_test() :
	c_screen_widget(_gameshell_screen_channel, _console_window, NONE),
	m_tab_view(NONE),
	m_button0(0),
	m_button1(1),
	m_button2(2),
	m_button3(3),
	m_button4(4),
	m_button5(5),
	m_button6(6),
	m_button7(7),
	m_button8(8),
	m_button9(9),
	m_button10(10),
	m_button11(11),
	m_button12(12),
	m_button13(13),
	m_button14(14),
	m_button15(15),
	m_button16(16),
	m_button17(17),
	m_button18(18),
	m_button19(19),
	m_button20(20),
	m_button21(21),
	m_button22(22),
	m_button23(23),
	m_button24(24),
	m_button25(25),
	m_button26(26),
	m_button27(27),
	m_button28(28),
	m_button29(29),
	m_button30(30),
	m_button31(31),
	m_list0(NONE),
	m_list1(NONE),
	m_list2(NONE),
	m_list3(NONE)
{
	m_id = (e_screen_id)0;
}

void c_screen_test::allocate_interactive_child_widget_objects()
{
}

void c_screen_test::initialize(s_screen_widget_setup_parameters *parameters)
{
	if (g_list_data == NULL)
	{
		g_list_data = data_new_with_allocator("text list", k_maximum_number_of_test_list_items, sizeof(s_datum_header), NULL);
		match_assert(THIS_FILE, 1022, g_list_data!=NULL);
		data_make_valid(g_list_data);

		for (long i = 0; i < k_maximum_number_of_test_list_items; i++)
		{
			datum_new(g_list_data);
		}
	}

	for (unsigned long item_index = 0; item_index < k_maximum_number_of_test_list_items; item_index++)
	{
		m_list0.insert_item(&m_list0_items[item_index]);
		m_list1.insert_item(&m_list1_items[item_index]);
		m_list2.insert_item(&m_list2_items[item_index]);
		m_list3.insert_item(&m_list3_items[item_index]);
	}

	long tag_index = tag_loaded(USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG, g_test_screen_tag_name);

	if (tag_index != NONE)
	{
		c_button_widget *pane0_buttons[] =
		{
			&m_button0,
			&m_button1,
			&m_button2,
			&m_button3,
			&m_button4,
			&m_button5,
			&m_button6,
			&m_button7
		};
		c_button_widget *pane1_buttons[] =
		{
			&m_button8,
			&m_button9,
			&m_button10,
			&m_button11,
			&m_button12,
			&m_button13,
			&m_button14,
			&m_button15
		};
		c_button_widget *pane2_buttons[] =
		{
			&m_button16,
			&m_button17,
			&m_button18,
			&m_button19,
			&m_button20,
			&m_button21,
			&m_button22,
			&m_button23
		};
		c_button_widget *pane3_buttons[] =
		{
			&m_button24,
			&m_button25,
			&m_button26,
			&m_button27,
			&m_button28,
			&m_button29,
			&m_button30,
			&m_button31
		};
		s_screen_layout_map layout_map =
		{
			&m_tab_view,
			NONE,
			{
				{ NONE, pane0_buttons, &m_list0, &m_table_view0 },
				{ NONE, pane1_buttons, &m_list1, &m_table_view1 },
				{ NONE, pane2_buttons, &m_list2, &m_table_view2 },
				{ NONE, pane3_buttons, &m_list3, &m_table_view3 }
			}
		};

		setup_from_tag(tag_index, &layout_map);
	}
	else
	{
		error(_error_silent, "failed to find that user interface screen definition tag");
	}

	c_user_interface_widget::initialize();
}
#endif

void user_interface_test_screen(char const *screen_name)
{
#ifndef _XBOX
	s_screen_widget_setup_parameters parameters;

	g_test_screen_tag_name = screen_name;
	parameters.flags = 0;
	parameters.controller_mask = NONE;
	parameters.channel = _gameshell_screen_channel;
	parameters.window_index = _console_window;
	csmemset(&parameters.state, NONE, sizeof(parameters.state));
	parameters.load_function = c_screen_test::load;
	parameters.load_function(&parameters);
#endif
}

void user_interface_test_transition_out_console_screen()
{
	if (g_user_interface_globals.gameshell_channel[_console_window].active())
	{
		g_user_interface_globals.gameshell_channel[_console_window].force_transition_out();
	}

	if (g_user_interface_globals.gameshell_background_channel.active())
	{
		g_user_interface_globals.gameshell_background_channel.force_transition_out();
	}
}

s_animation_keyframe_reference *user_interface_globals_get_gameshell_background_animation(short animation_index, long *period_milliseconds, short *direction, short *number_of_keyframes)
{
	return g_user_interface_globals.gameshell_background_channel.get_gameshell_background_animation_keyframes(animation_index, period_milliseconds, direction, number_of_keyframes);
}

c_user_interface_widget *user_interface_globals_get_focused_widget(e_user_interface_channel channel_index, e_window_index window_index)
{
	c_user_interface_channel *channel;

	match_assert(THIS_FILE, 1176, 0<=channel_index && channel_index<k_number_of_user_interface_channels);
	match_assert(THIS_FILE, 1177, 0<=window_index && window_index<k_number_of_render_windows);

	switch (channel_index)
	{
	case _error_dialog_channel:
		channel = &g_user_interface_globals.error_dialog_channels[window_index];
		break;
	case _gameshell_dialog_channel:
		channel = &g_user_interface_globals.dialog_channel[window_index];
		break;
	case _gameshell_screen_channel:
		channel = &g_user_interface_globals.gameshell_channel[window_index];
		break;
	case _gameshell_background_channel:
		channel = &g_user_interface_globals.gameshell_background_channel;
		break;
	default:
		match_unreachable(THIS_FILE, 1185);
	}

	return channel->get_focused_widget();
}

void user_interface_globals_set_focused_widget(e_user_interface_channel channel_index, e_window_index window_index, c_user_interface_widget *widget)
{
	c_user_interface_channel *channel;

	match_assert(THIS_FILE, 1197, 0<=channel_index && channel_index<k_number_of_user_interface_channels);
	match_assert(THIS_FILE, 1198, 0<=window_index && window_index<k_number_of_render_windows);

	switch (channel_index)
	{
	case _error_dialog_channel:
		channel = &g_user_interface_globals.error_dialog_channels[window_index];
		break;
	case _gameshell_dialog_channel:
		channel = &g_user_interface_globals.dialog_channel[window_index];
		break;
	case _gameshell_screen_channel:
		channel = &g_user_interface_globals.gameshell_channel[window_index];
		break;
	case _gameshell_background_channel:
		channel = &g_user_interface_globals.gameshell_background_channel;
		break;
	default:
		match_unreachable(THIS_FILE, 1206);
	}

	channel->set_focused_widget(widget);
}

bool user_interface_overlayed_elements_present(e_window_index window_index)
{
	match_assert(THIS_FILE, 1217, 0<=window_index && window_index<k_number_of_render_windows);

	return g_user_interface_globals.error_dialog_channels[window_index].active() || g_user_interface_globals.dialog_channel[window_index].active();
}

/* ---------- private code */

static void unhandled_event(s_event_record *event)
{
	switch (g_user_interface_globals.loaded_scenario_type)
	{
	case _scenario_type_solo:
		switch (event->type)
		{
		case _event_type_button_press:
			switch (event->component)
			{
			case _controller_component_button_start:
				if (false)
				{
					s_screen_widget_setup_parameters parameters;

					parameters.flags = 0;
					parameters.controller_mask = FLAG(event->controller);
					parameters.channel = _gameshell_screen_channel;
					parameters.window_index = _console_window;
					csmemset(&parameters.state, NONE, sizeof(parameters.state));
					parameters.load_function = c_screen_pause_game::load;
					parameters.load_function(&parameters);
				}
				break;
			}
			break;
		}
		break;
	}
}

/* ---------- public code */

void user_interface_dispose_all_active_ui()
{
	g_user_interface_globals.gameshell_background_channel.dispose();

	for (long i = 0; i < k_number_of_render_windows; i++)
	{
		g_user_interface_globals.gameshell_channel[i].dispose();
		g_user_interface_globals.dialog_channel[i].dispose();
	}
}
