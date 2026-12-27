/*
USER_INTERFACE.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/multiplayer_game_hopper.h"
#include "input/controllers.h"
#include "input/input.h"
#include "interface/attract_mode.h"
#include "interface/damaged_media.h"
#include "interface/error_dialog_channel.h"
#include "interface/gameshell_background_channel.h"
#include "interface/gameshell_channel.h"
#include "interface/interface.h"
#include "interface/online_menu_channel.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_mp_alpha_legal_warning.h"
#include "interface/screens/screen_multiplayer_start_menu.h"
#include "interface/screens/screen_online_y_menu.h"
#include "interface/screens/screen_pause_game.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/screens/screen_press_start_introduction.h"
#include "interface/screens/screen_xbox_live_main_menu.h"
#include "interface/screens/screen_xbox_live_task_progress_dialog.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_main_menu_music.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_storage.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "saved_games/game_state.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "simulation/simulation.h"
#include "sound/sound_manager.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "toolbox/file_helpers.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\user_interface.cpp"

enum
{
	k_maximum_deferred_screen_disposals = 35,
	k_player_profile_progress_size = 0x40C400,
	k_maximum_clans_per_user = 8,
	k_maximum_members_per_clan = 100,
	k_user_interface_render_fancy_timeout_milliseconds = 200,
	k_maximum_number_of_test_list_items = 16
};

/* ---------- types */

struct s_skill_level_rank_definition
{
	short minimum_skill_level;
	short maximum_skill_level;
};

struct s_user_interface_globals
{
	e_window_index current_rendered_window;
	bool active;
	bool debug_title_safe_bounds;
	bool debug_display_screen_tag_path;
	bool debug_frame_element_bounds;
	bool beta_version;
	e_join_at_next_map_launch join_at_next_map_launch;
	c_enum<e_scenario_type, char, _scenario_type_solo, k_scenario_type_count> loaded_scenario_type;
	real near_clip_plane_distance;
	real projection_plane_distance;
	real far_clip_plane_distance;
	dword milliseconds;
	dword milliseconds_at_last_event;
	dword map_load_milliseconds;
	c_gameshell_background_channel gameshell_background_channel;
	c_gameshell_channel gameshell_channel[k_number_of_render_windows];
	c_user_interface_channel dialog_channel[k_number_of_render_windows];
	c_game_error_dialog_channel game_error_channel[k_number_of_render_windows];
	c_hardware_error_dialog_channel hardware_error_dialog_channel;
	c_online_menu_channel online_menu_channel;
	c_user_interface_channel virtual_keyboard_channel;
	c_screen_widget *screens_pending_disposal[k_maximum_deferred_screen_disposals];
	s_target_online_player target_online_player;
	long clan_search_task;
	long clan_members_enumerate_task;
	s_online_clan target_online_player_clan;
	s_clan_member target_online_player_clan_member;
	s_xuid join_or_leave_clan_xuid;
	_XONLINE_USER driving_online_menu_player;
	long edit_variant_index;
	s_game_variant edit_variant;
	e_controller_index edit_player_controller_index;
	long edit_player_profile_index;
	s_player_profile edit_player_profile;
	bool playlist_set;
	e_network_game_hopper playlist_hopper;
	e_campaign_id selected_campaign_id;
	e_map_id selected_campaign_map_id;
	long selected_campaign_difficulty;
	bool reload_from_persistent_storage;
	bool last_game_was_single_player_campaign;
	_SYSTEMTIME system_time;
	c_user_interface_main_menu_music main_menu_music;
	bool bad_download_flag;
	dword last_fancy_render_milliseconds;
};

#ifndef _XBOX
class c_test_list : public c_list_widget
{
public:
	c_test_list(short controller_mask, c_list_item_widget *list_items, long list_item_count) :
		c_list_widget(controller_mask),
		m_list_items(list_items),
		m_list_item_count(list_item_count)
	{
	}

	virtual void initialize();

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return m_list_item_count;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin)
	{
	}

protected:
	c_list_item_widget *m_list_items;
	long m_list_item_count;
};

/* shows any screen tag, with everything a screen can have */
class c_screen_test : public c_screen_widget
{
public:
	c_screen_test();
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void dispose();

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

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
	c_button_widget m_button32;
	c_button_widget m_button33;
	c_button_widget m_button34;
	c_button_widget m_button35;
	c_button_widget m_button36;
	c_button_widget m_button37;
	c_button_widget m_button38;
	c_button_widget m_button39;
	c_button_widget m_button40;
	c_button_widget m_button41;
	c_button_widget m_button42;
	c_button_widget m_button43;
	c_button_widget m_button44;
	c_button_widget m_button45;
	c_button_widget m_button46;
	c_button_widget m_button47;
	c_button_widget m_button48;
	c_button_widget m_button49;
	c_button_widget m_button50;
	c_button_widget m_button51;
	c_button_widget m_button52;
	c_button_widget m_button53;
	c_button_widget m_button54;
	c_button_widget m_button55;
	c_button_widget m_button56;
	c_button_widget m_button57;
	c_button_widget m_button58;
	c_button_widget m_button59;
	c_button_widget m_button60;
	c_button_widget m_button61;
	c_button_widget m_button62;
	c_button_widget m_button63;
	c_test_list m_list0;
	c_test_list m_list1;
	c_test_list m_list2;
	c_test_list m_list3;
	c_list_item_widget m_list0_items[k_maximum_number_of_test_list_items];
	c_list_item_widget m_list1_items[k_maximum_number_of_test_list_items];
	c_list_item_widget m_list2_items[k_maximum_number_of_test_list_items];
	c_list_item_widget m_list3_items[k_maximum_number_of_test_list_items];
};
#endif

/* ---------- prototypes */

void user_interface_update_tag_globals();
static c_user_interface_channel *user_interface_get_channel(e_user_interface_channel channel_type, e_window_index window_index);
static void check_for_unpause_game();
bool user_interface_is_hopper_ranked(e_network_game_hopper hopper);
bool user_interface_being_driven_by_controller(e_controller_index controller_index);
bool user_interface_active_any_channel_any_window();
static long user_interface_locate_tag_internal(e_screen_id screen_id);
void user_interface_dispose_virtual_keyboard();
bool user_interface_get_last_game_was_single_player_campaign();
static void unhandled_event(s_event_record *event);
static void unhandled_event_solo(s_event_record *event);
static void unhandled_event_multiplayer(s_event_record *event);
static void unhandled_event_mainmenu(s_event_record *event);
static void user_interface_online_processes_update();
static void user_interface_monitor_target_online_player_clan_search_task();
static void user_interface_monitor_target_online_player_clan_list_enumeration_task();
static void user_interface_display_expanded_online_y_menu(e_controller_index controller_index);
static void user_interface_draw_watermarks();
static void user_interface_build_default_variants(s_multiplayer_variant_settings_interface_definition const *multiplayer_variant_settings);
static void join_friend_now_if_nescessary();
static bool is_y_menu_allowed(e_controller_index controller_index);

/* ---------- globals */

real g_ui_time_scale = 1.0f;
static e_screen_id g_last_missing_screen_id = _screen_none;
static bool g_shown_alpha_legal_warning;
static s_user_interface_globals g_user_interface_globals;
#ifndef _XBOX
static s_data_array *g_list_data = NULL;
static char const *g_test_screen_tag_name = "";
#endif

/* ---------- code */

void user_interface_initialize()
{
	user_interface_automation_initialize();
	g_user_interface_globals.current_rendered_window = k_no_window;
	g_user_interface_globals.active = false;
	g_user_interface_globals.debug_title_safe_bounds = false;
	g_user_interface_globals.debug_display_screen_tag_path = false;
	g_user_interface_globals.debug_frame_element_bounds = false;
	g_user_interface_globals.beta_version = false;
	g_user_interface_globals.join_at_next_map_launch = _join_at_next_map_launch_none;
	g_user_interface_globals.loaded_scenario_type = _scenario_type_invalid;
	g_user_interface_globals.near_clip_plane_distance = 0.0f;
	g_user_interface_globals.projection_plane_distance = 0.0f;
	g_user_interface_globals.far_clip_plane_distance = 0.0f;
	g_user_interface_globals.gameshell_background_channel.initialize();

	for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
	{
		g_user_interface_globals.gameshell_channel[window_index].initialize();
		g_user_interface_globals.gameshell_channel[window_index].set_window_index((e_window_index)window_index);
		g_user_interface_globals.dialog_channel[window_index].initialize();
		g_user_interface_globals.dialog_channel[window_index].set_window_index((e_window_index)window_index);
		g_user_interface_globals.game_error_channel[window_index].initialize();
		g_user_interface_globals.game_error_channel[window_index].set_window_index((e_window_index)window_index);

		if (window_index == _console_window)
		{
			g_user_interface_globals.hardware_error_dialog_channel.initialize();
			g_user_interface_globals.hardware_error_dialog_channel.set_window_index(_console_window);
			g_user_interface_globals.online_menu_channel.initialize();
			g_user_interface_globals.online_menu_channel.set_window_index(_console_window);
			g_user_interface_globals.virtual_keyboard_channel.initialize();
			g_user_interface_globals.virtual_keyboard_channel.set_window_index(_console_window);
		}
	}

	user_interface_controller_initialize();
	csmemset(&g_user_interface_globals.target_online_player, 0, sizeof(g_user_interface_globals.target_online_player));
	g_user_interface_globals.clan_search_task = NONE;
	g_user_interface_globals.clan_members_enumerate_task = NONE;
	csmemset(&g_user_interface_globals.target_online_player_clan, 0, sizeof(g_user_interface_globals.target_online_player_clan));
	csmemset(&g_user_interface_globals.target_online_player_clan_member, 0, sizeof(g_user_interface_globals.target_online_player_clan_member));
	csmemset(&g_user_interface_globals.join_or_leave_clan_xuid, 0, sizeof(g_user_interface_globals.join_or_leave_clan_xuid));
	g_user_interface_globals.edit_variant_index = NONE;
	g_user_interface_globals.edit_player_controller_index = k_no_controller;
	g_user_interface_globals.edit_player_profile_index = NONE;
	g_user_interface_globals.playlist_set = false;
	g_user_interface_globals.playlist_hopper = _network_game_hopper_none;
	g_user_interface_globals.selected_campaign_id = _campaign_id_none;
	g_user_interface_globals.selected_campaign_map_id = _map_id_none;
	g_user_interface_globals.selected_campaign_difficulty = NONE;
	g_user_interface_globals.reload_from_persistent_storage = false;
	g_user_interface_globals.last_fancy_render_milliseconds = 0;
	user_interface_networking_initialize();
	g_user_interface_globals.beta_version = false;
	csmemset(&g_user_interface_globals.system_time, 0, sizeof(g_user_interface_globals.system_time));
}

void user_interface_dispose()
{
	user_interface_networking_dispose();
	user_interface_dispose_all_active_ui();
	user_interface_controller_dispose();
	user_interface_memory_dispose();
}

void user_interface_initialize_for_new_map()
{
	scenario *global_scenario = global_scenario_try_and_get();

	if (g_user_interface_globals.join_at_next_map_launch == _join_at_next_map_launch_none)
	{
		user_interface_set_target_player(NULL, _clan_info_task_clear);
	}

	g_user_interface_globals.loaded_scenario_type = global_scenario != NULL ? (e_scenario_type)global_scenario->type : _scenario_type_invalid;
	g_user_interface_globals.map_load_milliseconds = user_interface_milliseconds();
	g_user_interface_globals.gameshell_background_channel.initialize_for_new_map();

	for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
	{
		g_user_interface_globals.gameshell_channel[window_index].initialize_for_new_map();
		g_user_interface_globals.dialog_channel[window_index].initialize_for_new_map();
		g_user_interface_globals.game_error_channel[window_index].initialize_for_new_map();

		if (window_index == _console_window)
		{
			g_user_interface_globals.hardware_error_dialog_channel.initialize_for_new_map();
			g_user_interface_globals.online_menu_channel.initialize_for_new_map();
			g_user_interface_globals.virtual_keyboard_channel.initialize_for_new_map();
		}
	}

	if (g_user_interface_globals.loaded_scenario_type == _scenario_type_main_menu)
	{
		s_user_interface_shared_globals const *ui_shared_globals = user_interface_shared_tag_globals_try_and_get();

		if (ui_shared_globals != NULL)
		{
			saved_game_files_initialize_from_main_menu(ui_shared_globals->global_text_strings.index);
		}

		s_user_interface_tag_globals const *ui_globals = user_interface_tag_globals_try_and_get();

		if (ui_globals != NULL && ui_globals->multiplayer_variant_settings_interface.index != NONE)
		{
			s_multiplayer_variant_settings_interface_definition const *settings =
				(s_multiplayer_variant_settings_interface_definition const *)tag_get(MULTIPLAYER_VARIANT_SETTINGS_INTERFACE_DEFINITION_TAG, ui_globals->multiplayer_variant_settings_interface.index);

			user_interface_build_default_variants(settings);
		}
	}

	user_interface_networking_set_xbox_voluntarily_left_session(false);
	user_interface_networking_set_xbox_booted_from_session(false);
	join_friend_now_if_nescessary();
	g_user_interface_globals.last_fancy_render_milliseconds = 0;
}

void user_interface_dispose_from_old_map()
{
	g_user_interface_globals.gameshell_background_channel.dispose_from_old_map();
	g_user_interface_globals.loaded_scenario_type = _scenario_type_invalid;

	for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
	{
		g_user_interface_globals.gameshell_channel[window_index].dispose_from_old_map();
		g_user_interface_globals.dialog_channel[window_index].dispose_from_old_map();
		g_user_interface_globals.game_error_channel[window_index].dispose_from_old_map();

		if (window_index == _console_window)
		{
			g_user_interface_globals.hardware_error_dialog_channel.dispose_from_old_map();
			g_user_interface_globals.online_menu_channel.dispose_from_old_map();
			g_user_interface_globals.virtual_keyboard_channel.dispose_from_old_map();
		}
	}

	g_user_interface_globals.active = false;
	g_user_interface_globals.edit_variant_index = NONE;
	g_user_interface_globals.edit_player_profile_index = NONE;
	g_user_interface_globals.main_menu_music.reset();
}

void user_interface_update(real shell_seconds_elapsed)
{
	c_profile_attribute_scoped profile_scope(_profile_system_frame, _profile_frame_subsystem_interface);

	shell_seconds_elapsed *= g_ui_time_scale;
	g_user_interface_globals.milliseconds += (dword)(shell_seconds_elapsed * 1000.0f);

	damaged_media_update();
	user_interface_networking_update();
	user_interface_update_tag_globals();
	user_interface_automation_update();
	user_interface_online_processes_update();

	if (!console_is_active())
	{
		user_interface_controller_update();
	}

	for (dword deferred_index = 0; deferred_index < k_maximum_deferred_screen_disposals; deferred_index++)
	{
		if (g_user_interface_globals.screens_pending_disposal[deferred_index] != NULL)
		{
			user_interface_dispose_screen_internal(g_user_interface_globals.screens_pending_disposal[deferred_index]);
		}
	}

	g_user_interface_globals.gameshell_background_channel.update();

	for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
	{
		g_user_interface_globals.gameshell_channel[window_index].update();
		g_user_interface_globals.dialog_channel[window_index].update();
		g_user_interface_globals.game_error_channel[window_index].update();

		if (window_index == _console_window)
		{
			g_user_interface_globals.hardware_error_dialog_channel.update();
			g_user_interface_globals.online_menu_channel.update();
			g_user_interface_globals.virtual_keyboard_channel.update();
		}
	}

	user_interface_select_network_screen();

#ifdef _XBOX
	if (user_interface_get_loaded_scenario_type() == _scenario_type_main_menu &&
		global_scenario_try_and_get() != NULL &&
		!bink_playback_active() &&
		!g_user_interface_globals.gameshell_channel[_console_window].active())
	{
		user_interface_enter_game_shell(_main_menu_entry_point_default);
	}
#endif

	check_for_unpause_game();

	if (attract_mode_should_start())
	{
		attract_mode_start();
	}

	g_user_interface_globals.main_menu_music.update();

	if (game_in_progress() && game_is_ui_shell() && user_interface_should_render_fancy())
	{
		g_user_interface_globals.last_fancy_render_milliseconds = user_interface_milliseconds();
	}
}

void user_interface_render_begin()
{
	g_user_interface_globals.current_rendered_window = k_no_window;
}

void user_interface_render_end()
{
}

void user_interface_render(e_controller_index controller, e_window_index window_index, rectangle2d const *bounds)
{
	damaged_media_render();

	if (window_index == k_no_window && controller != k_no_controller)
	{
		match_assert(THIS_FILE, 543, controller>=0 && controller<k_number_of_controllers);
		window_index = (e_window_index)controller;
	}

	g_user_interface_globals.current_rendered_window = window_index;

	if (!bink_playback_active())
	{
		if (window_index >= _window0 && window_index < k_number_of_render_windows)
		{
			if (game_time_get_paused() && user_interface_is_active())
			{
				user_interface_render_quad_in_viewport(bounds, 0x7f000000);
			}

			if (window_index == _console_window)
			{
				g_user_interface_globals.gameshell_background_channel.render(bounds);
			}

			g_user_interface_globals.gameshell_channel[window_index].render(bounds);

			if (window_index == _console_window)
			{
				g_user_interface_globals.online_menu_channel.render(bounds);
			}

			g_user_interface_globals.dialog_channel[window_index].render(bounds);

			if (window_index == _console_window)
			{
				g_user_interface_globals.virtual_keyboard_channel.render(bounds);
			}

			g_user_interface_globals.game_error_channel[window_index].render(bounds);

			if (window_index == _console_window)
			{
				g_user_interface_globals.hardware_error_dialog_channel.render(bounds);
			}
		}

		if (window_index == _console_window)
		{
			dword const k_fade_delay_milliseconds = 3000;
			dword const k_fade_duration_milliseconds = 1000;
			dword now = user_interface_milliseconds();
			dword elapsed = now - g_user_interface_globals.map_load_milliseconds;
			dword color;

			if (elapsed <= k_fade_delay_milliseconds)
			{
				color = 0xff000000;
			}
			else if (elapsed <= k_fade_delay_milliseconds + k_fade_duration_milliseconds)
			{
				dword fade_milliseconds_elapsed = now - (g_user_interface_globals.map_load_milliseconds + k_fade_delay_milliseconds);
				real alpha_per_millisecond = 1.0f / (real)k_fade_duration_milliseconds;
				fade_milliseconds_elapsed = PIN(fade_milliseconds_elapsed, 0UL, k_fade_duration_milliseconds);
				real alpha = 1.0f - (real)fade_milliseconds_elapsed * alpha_per_millisecond;
				color = (dword)(real_to_long_round(alpha * 255.0f) << 24);
			}
			else
			{
				color = 0;
			}

			if (game_in_progress() && (game_is_campaign() || game_is_multiplayer()))
			{
				color = 0;
			}

			if (color != 0)
			{
				user_interface_render_quad_in_viewport(bounds, color);
			}

			if (g_user_interface_globals.debug_title_safe_bounds)
			{
				short const title_safe_width = 544;
				short const title_safe_height = 408;
				real_argb_color frame_color;
				rectangle2d safe_bounds;

				frame_color.alpha = 1.0f;
				frame_color.red = 0.0f;
				frame_color.green = 1.0f;
				frame_color.blue = 0.0f;
				safe_bounds.x0 = title_safe_width / 2;
				safe_bounds.x1 = -title_safe_width / 2;
				safe_bounds.y0 = title_safe_height / 2;
				safe_bounds.y1 = -title_safe_height / 2;

				frame_rectangle2d(&safe_bounds, 0.0f, &frame_color, bounds);
			}
		}
	}

	if (window_index == _console_window)
	{
		user_interface_draw_watermarks();
	}
}

void user_interface_render_quad_in_window(rectangle2d const *bounds, dword color)
{
	rectangle2d rect = *bounds;
	draw_quad(&rect, color);
}

void user_interface_render_quad_in_viewport(rectangle2d const *viewport_bounds, dword color)
{
	rectangle2d rect = *viewport_bounds;
	offset_rectangle2d(&rect, -rect.x0, -rect.y0);
	draw_quad(&rect, color);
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
		for (long window_index = 0; !active && window_index < k_number_of_render_windows; window_index++)
		{
			active = g_user_interface_globals.gameshell_channel[window_index].active() ||
				g_user_interface_globals.dialog_channel[window_index].active() ||
				g_user_interface_globals.game_error_channel[window_index].active() ||
				g_user_interface_globals.hardware_error_dialog_channel.active() ||
				g_user_interface_globals.online_menu_channel.active() ||
				g_user_interface_globals.virtual_keyboard_channel.active();
		}
	}

	return active;
}

bool user_interface_is_active_for_user(long user_index)
{
	bool active = false;
	e_controller_index controller_index = user_interface_controller_get_controller_for_user(user_index);

	if (controller_index != k_no_controller)
	{
		active = user_interface_being_driven_by_controller(controller_index);
	}

	return active;
}

void user_interface_process_one_event(s_event_record *event)
{
	match_assert(THIS_FILE, 739, event != NULL);

	if (bink_playback_active())
	{
		unhandled_event(event);
	}
	else
	{
		bool handled = false;
		e_window_index window_index = _console_window;

		do
		{
			if (window_index == _console_window && g_user_interface_globals.hardware_error_dialog_channel.active())
			{
				handled = g_user_interface_globals.hardware_error_dialog_channel.process_one_event(event);
			}
			else if (g_user_interface_globals.game_error_channel[window_index].active())
			{
				handled = g_user_interface_globals.game_error_channel[window_index].process_one_event(event);
			}
			else if (window_index == _console_window && g_user_interface_globals.virtual_keyboard_channel.active())
			{
				handled = g_user_interface_globals.virtual_keyboard_channel.process_one_event(event);
			}
			else if (g_user_interface_globals.dialog_channel[window_index].active())
			{
				handled = g_user_interface_globals.dialog_channel[window_index].process_one_event(event);
			}
			else if (window_index == _console_window && g_user_interface_globals.online_menu_channel.active())
			{
				handled = g_user_interface_globals.online_menu_channel.process_one_event(event);
			}
			else if (g_user_interface_globals.gameshell_channel[window_index].active() &&
				!g_user_interface_globals.dialog_channel[window_index].active())
			{
				handled = g_user_interface_globals.gameshell_channel[window_index].process_one_event(event);
			}

			if (!handled && window_index == _console_window)
			{
				window_index = user_interface_controller_get_player_specific_render_window(event->controller);

				if (window_index == k_no_window)
				{
					unhandled_event(event);
					break;
				}
			}
			else if (!handled)
			{
				unhandled_event(event);
				break;
			}
		} while (!handled);
	}

	g_user_interface_globals.milliseconds_at_last_event = user_interface_milliseconds();
}

void user_interface_reclaim_memory()
{
	console_printf("###WARNING: ui low on memory; attempting to reclaim some...");
	g_user_interface_globals.gameshell_background_channel.dispose_outgoing_screens_immediately();

	for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
	{
		g_user_interface_globals.gameshell_channel[window_index].dispose_outgoing_screens_immediately();
		g_user_interface_globals.dialog_channel[window_index].dispose_outgoing_screens_immediately();
		g_user_interface_globals.game_error_channel[window_index].dispose_outgoing_screens_immediately();
	}

	g_user_interface_globals.hardware_error_dialog_channel.dispose_outgoing_screens_immediately();
	g_user_interface_globals.online_menu_channel.dispose_outgoing_screens_immediately();
	g_user_interface_globals.virtual_keyboard_channel.dispose_outgoing_screens_immediately();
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

unsigned long user_interface_milliseconds()
{
	return g_user_interface_globals.milliseconds;
}

void user_interface_update_tag_globals()
{
	s_user_interface_shared_globals const *shared_globals = user_interface_shared_tag_globals_try_and_get();

	if (shared_globals != NULL)
	{
		g_user_interface_globals.near_clip_plane_distance = shared_globals->near_clip_plane_distance;
		g_user_interface_globals.projection_plane_distance = shared_globals->projection_plane_distance;
		g_user_interface_globals.far_clip_plane_distance = shared_globals->far_clip_plane_distance;
	}
}

short user_interface_get_loaded_scenario_type()
{
	return g_user_interface_globals.loaded_scenario_type;
}

e_screen_id user_interface_get_current_driving_screen()
{
	e_screen_id screen_id = _screen_none;
	c_user_interface_widget *focused_widget = NULL;
	c_screen_widget *parent_screen = NULL;

	focused_widget = g_user_interface_globals.gameshell_channel[_console_window].get_focused_widget();

	if (focused_widget != NULL)
	{
		parent_screen = focused_widget->get_parent_screen();
	}

	if (parent_screen != NULL)
	{
		screen_id = parent_screen->get_id();
	}

	return screen_id;
}

e_window_index user_interface_get_current_rendered_window()
{
	return g_user_interface_globals.current_rendered_window;
}

void user_interface_advance_to_screen(c_screen_widget *new_screen, c_screen_widget_setup_parameters *parameters)
{
	match_assert(THIS_FILE, 915, new_screen!=NULL);
	match_assert(THIS_FILE, 916, parameters!=NULL);

	e_window_index window_index = new_screen->get_render_window();
	e_user_interface_channel channel_type = parameters->m_channel;

	match_assert(THIS_FILE, 922, 0<=window_index && window_index<k_number_of_render_windows);
	match_assert(THIS_FILE, 923, 0<=channel_type && channel_type<k_number_of_user_interface_channels);

	c_user_interface_channel *channel;

	switch (channel_type)
	{
	case _user_interface_channel_hardware_error:
		channel = window_index == _console_window ? &g_user_interface_globals.hardware_error_dialog_channel : NULL;
		break;
	case _user_interface_channel_game_error:
		channel = &g_user_interface_globals.game_error_channel[window_index];
		break;
	case _user_interface_channel_gameshell_dialog:
		channel = &g_user_interface_globals.dialog_channel[window_index];
		break;
	case _user_interface_channel_gameshell_screen:
		channel = &g_user_interface_globals.gameshell_channel[window_index];
		break;
	case _user_interface_channel_online_menu:
		channel = window_index == _console_window ? &g_user_interface_globals.online_menu_channel : NULL;
		break;
	case _user_interface_channel_virtual_keyboard:
		channel = window_index == _console_window ? &g_user_interface_globals.virtual_keyboard_channel : NULL;
		break;
	default:
		channel = NULL;
		match_vassert(THIS_FILE, 954, false, "halt()");
		break;
	}

	if (channel != NULL)
	{
		if (!TEST_BIT(parameters->m_flags, _screen_widget_setup_going_backward_bit) && new_screen->get_id() != _screen_press_start_introduction)
		{
			user_interface_play_sound(_user_interface_sound_effect_advancing);
		}

		channel->go_forward(new_screen, parameters);
	}
	else
	{
		match_vwarn(THIS_FILE, 970, false, "no channel found for ui screen!");
		ui_track_delete(new_screen);
	}
}

void user_interface_go_back(e_user_interface_channel channel_type, e_window_index window_index)
{
	match_assert(THIS_FILE, 981, 0<=window_index && window_index<k_number_of_render_windows);

	switch (channel_type)
	{
	case _user_interface_channel_hardware_error:
	case _user_interface_channel_game_error:
		console_printf("cannot back out of error dialogs");
		break;
	case _user_interface_channel_gameshell_dialog:
		g_user_interface_globals.dialog_channel[window_index].go_backward();
		break;
	case _user_interface_channel_gameshell_screen:
		g_user_interface_globals.gameshell_channel[window_index].go_backward();
		break;
	case _user_interface_channel_online_menu:
		console_printf("cannot go back within the online Y-menu channel");
		break;
	case _user_interface_channel_virtual_keyboard:
		g_user_interface_globals.virtual_keyboard_channel.go_backward();
		break;
	default:
		match_unreachable(THIS_FILE, 1018);
	}

	user_interface_play_sound(_user_interface_sound_effect_retreating);
}

void user_interface_go_back_multiple(e_user_interface_channel channel_type, e_window_index window_index, short count)
{
	match_assert(THIS_FILE, 1031, 0<=window_index && window_index<k_number_of_render_windows);

	switch (channel_type)
	{
	case _user_interface_channel_hardware_error:
	case _user_interface_channel_game_error:
		console_printf("cannot back out of error dialogs");
		break;
	case _user_interface_channel_gameshell_dialog:
		g_user_interface_globals.dialog_channel[window_index].go_backward();
		break;
	case _user_interface_channel_gameshell_screen:
		g_user_interface_globals.gameshell_channel[window_index].go_backward_multiple(count);
		break;
	case _user_interface_channel_online_menu:
		console_printf("cannot go back within the online Y-menu channel");
		break;
	case _user_interface_channel_virtual_keyboard:
		g_user_interface_globals.virtual_keyboard_channel.go_backward();
		break;
	default:
		match_unreachable(THIS_FILE, 1068);
	}

	user_interface_play_sound(_user_interface_sound_effect_retreating);
}

bool user_interface_go_back_to_screen(e_user_interface_channel channel_type, e_window_index window_index, e_screen_id screen_id)
{
	bool went_back = false;

	match_assert(THIS_FILE, 1084, 0<=window_index && window_index<k_number_of_render_windows);

	switch (channel_type)
	{
	case _user_interface_channel_hardware_error:
	case _user_interface_channel_game_error:
		console_printf("cannot back out of error dialogs");
		break;
	case _user_interface_channel_gameshell_dialog:
		g_user_interface_globals.dialog_channel[window_index].go_backward();
		break;
	case _user_interface_channel_gameshell_screen:
		{
			short count = g_user_interface_globals.gameshell_channel[window_index].go_backward_to_screen(screen_id);
			went_back = count > 0;
		}
		break;
	case _user_interface_channel_online_menu:
		console_printf("cannot go back within the online Y-menu channel");
		break;
	case _user_interface_channel_virtual_keyboard:
		g_user_interface_globals.virtual_keyboard_channel.go_backward();
		break;
	default:
		match_unreachable(THIS_FILE, 1125);
	}

	if (went_back)
	{
		user_interface_play_sound(_user_interface_sound_effect_retreating);
	}

	return went_back;
}

bool user_interface_tag_exists(e_screen_id screen_id)
{
	bool exists = user_interface_locate_tag_internal(screen_id) != NONE;
	return exists;
}

static long user_interface_locate_tag_internal(e_screen_id screen_id)
{
	s_user_interface_tag_globals const *tag_globals = user_interface_tag_globals_try_and_get();
	long result = NONE;

	if (tag_globals != NULL)
	{
		for (long index = 0; index < tag_globals->screen_widgets.count; index++)
		{
			tag_reference const *reference = &((tag_reference const *)tag_globals->screen_widgets.address)[index];

			if (reference->index != NONE)
			{
				s_user_interface_screen_widget_definition const *definition = user_interface_widget_definition_get(reference->index);

				if (definition->screen_id == screen_id)
				{
					result = reference->index;
					break;
				}
			}
		}
	}

	return result;
}

long user_interface_locate_tag(e_screen_id screen_id)
{
	long tag_index = user_interface_locate_tag_internal(screen_id);

	if (tag_index == NONE && screen_id != g_last_missing_screen_id)
	{
		error(_error_silent, "### UI missing screen tag for screen id #%d", screen_id);
		g_last_missing_screen_id = screen_id;
	}

	return tag_index;
}

void user_interface_dispose_screen(c_screen_widget *screen)
{
	bool already_queued = false;
	dword index;

	for (index = 0; index < k_maximum_deferred_screen_disposals; index++)
	{
		if (g_user_interface_globals.screens_pending_disposal[index] == screen)
		{
			already_queued = true;
			break;
		}
	}

	if (!already_queued)
	{
		for (index = 0; index < k_maximum_deferred_screen_disposals; index++)
		{
			if (g_user_interface_globals.screens_pending_disposal[index] == NULL)
			{
				g_user_interface_globals.screens_pending_disposal[index] = screen;
				break;
			}
		}

		match_vassert(THIS_FILE, 1221, index < k_maximum_deferred_screen_disposals, "trying to delete too many screens, what is up?");
	}
}

void user_interface_dispose_screen_internal(c_screen_widget *screen)
{
	match_assert(THIS_FILE, 1233, screen!=NULL);
	match_assert(THIS_FILE, 1234, screen->get_parent()==NULL);

	e_window_index window_index = screen->get_render_window();
	e_user_interface_channel channel_index = screen->get_channel();
	c_user_interface_channel *channel = NULL;

	match_assert(THIS_FILE, 1240, 0<=window_index && window_index<k_number_of_render_windows);
	match_assert(THIS_FILE, 1241, 0<=channel_index && channel_index<k_number_of_user_interface_channels);

	channel = user_interface_get_channel(channel_index, window_index);
	match_assert(THIS_FILE, 1245, channel!=NULL);

	channel->dispose_screen(screen);

	bool still_active =
		g_user_interface_globals.gameshell_background_channel.active() ||
		g_user_interface_globals.hardware_error_dialog_channel.active() ||
		g_user_interface_globals.online_menu_channel.active() ||
		g_user_interface_globals.virtual_keyboard_channel.active();

	long index;
	for (index = 0; !still_active && index < k_number_of_render_windows; index++)
	{
		still_active =
			g_user_interface_globals.gameshell_channel[index].active() ||
			g_user_interface_globals.dialog_channel[index].active() ||
			g_user_interface_globals.game_error_channel[index].active();
	}

	if (!still_active)
	{
		g_user_interface_globals.active = false;
	}

	for (index = 0; index < NUMBEROF(g_user_interface_globals.screens_pending_disposal); index++)
	{
		if (g_user_interface_globals.screens_pending_disposal[index] == screen)
		{
			g_user_interface_globals.screens_pending_disposal[index] = NULL;
		}
	}
}

bool user_interface_is_screen_active_on_channel(e_user_interface_channel channel_type, e_window_index window_index, e_screen_id screen_id)
{
	c_screen_widget *active_screen = user_interface_get_channel(channel_type, window_index)->get_active_screen();

	return active_screen != NULL && active_screen->get_id() == screen_id;
}

static c_user_interface_channel *user_interface_get_channel(e_user_interface_channel channel_type, e_window_index window_index)
{
	c_user_interface_channel *channel = NULL;

	switch (channel_type)
	{
	case _user_interface_channel_hardware_error:
		channel = window_index == _console_window ? &g_user_interface_globals.hardware_error_dialog_channel : NULL;
		break;
	case _user_interface_channel_game_error:
		channel = &g_user_interface_globals.game_error_channel[window_index];
		break;
	case _user_interface_channel_gameshell_dialog:
		channel = &g_user_interface_globals.dialog_channel[window_index];
		break;
	case _user_interface_channel_gameshell_screen:
		channel = &g_user_interface_globals.gameshell_channel[window_index];
		break;
	case _user_interface_channel_gameshell_background:
		channel = &g_user_interface_globals.gameshell_background_channel;
		break;
	case _user_interface_channel_online_menu:
		channel = window_index == _console_window ? &g_user_interface_globals.online_menu_channel : NULL;
		break;
	case _user_interface_channel_virtual_keyboard:
		channel = window_index == _console_window ? &g_user_interface_globals.virtual_keyboard_channel : NULL;
		break;
	default:
		match_unreachable(THIS_FILE, 1323);
	}

	return channel;
}

static void check_for_unpause_game()
{
	if (game_time_get_paused() && !user_interface_active_any_channel_any_window())
	{
		game_time_set_paused(false);
		sound_pause(_sound_pause_state_resuming);
	}
}

s_user_interface_tag_globals const *user_interface_tag_globals_try_and_get()
{
	s_user_interface_tag_globals const *ui_tag_globals = NULL;
	scenario *current_scenario = global_scenario_try_and_get();

	if (current_scenario != NULL)
	{
		s_game_globals *game_globals = scenario_get_game_globals();

		if (game_globals != NULL)
		{
			s_game_globals_interface_tag_references *interface_tags = game_globals->interface_tag_references.count != 0
				? TAG_BLOCK_GET_ELEMENT(&game_globals->interface_tag_references, 0, s_game_globals_interface_tag_references)
				: NULL;

			if (interface_tags != NULL)
			{
				long tag_index;

				switch ((e_scenario_type)current_scenario->type)
				{
				case _scenario_type_main_menu:
					tag_index = interface_tags->mainmenu_scenario_user_interface_globals.index;
					break;
				case _scenario_type_solo:
					tag_index = interface_tags->singleplayer_scenario_user_interface_globals.index;
					break;
				case _scenario_type_multiplayer:
					tag_index = interface_tags->multiplayer_scenario_user_interface_globals.index;
					break;
				default:
					tag_index = NONE;
					break;
				}

				if (tag_index != NONE)
				{
					ui_tag_globals = user_interface_globals_definition_get(tag_index);
				}
			}
		}
	}

	return ui_tag_globals;
}

s_user_interface_shared_globals const *user_interface_shared_tag_globals_try_and_get()
{
	s_user_interface_shared_globals const *ui_shared_globals = NULL;
	s_user_interface_tag_globals const *ui_tag_globals = user_interface_tag_globals_try_and_get();

	if (ui_tag_globals != NULL && ui_tag_globals->shared_globals.index != NONE)
	{
		ui_shared_globals = user_interface_shared_globals_definition_get(ui_tag_globals->shared_globals.index);
	}

	return ui_shared_globals;
}

s_list_item_skin_definition const *user_interface_get_list_item_skin(short skin_index)
{
	s_list_item_skin_definition const *result = NULL;
	s_user_interface_shared_globals const *shared_globals = user_interface_shared_tag_globals_try_and_get();

	if (shared_globals != NULL && skin_index >= 0 && skin_index < shared_globals->list_item_skins.count)
	{
		tag_reference const *reference = &((tag_reference const *)shared_globals->list_item_skins.address)[skin_index];

		if (reference->index != NONE)
		{
			result = user_interface_list_skin_definition_get(reference->index);
		}
	}

	return result;
}

long user_interface_get_gameshell_channel_console_window_stack_depth()
{
	return g_user_interface_globals.gameshell_channel[_console_window].get_history_stack_depth();
}

void user_interface_enter_game_shell(e_main_menu_entry_point entry_point)
{
	if (g_user_interface_globals.active && entry_point != _main_menu_entry_point_main_menu)
	{
		error(_error_silent, "user_interface_enter_game_shell() - already ui active");
	}

	if (!g_user_interface_globals.active)
	{
		user_interface_controller_synchronize_profile_indices();
		g_user_interface_globals.milliseconds_at_last_event = user_interface_milliseconds();
	}

	g_user_interface_globals.active = true;

	switch (entry_point)
	{
	case _main_menu_entry_point_end_game:
		user_interface_controller_sign_out_all();
		/* fall through */
	case _main_menu_entry_point_default:
	case _main_menu_entry_point_main_menu:
		{
			short signed_in_controller_count = user_interface_controller_get_signed_in_controller_count();
			c_screen_widget_setup_parameters parameters;

			parameters.initialize_with_flags(
				FLAG(_screen_widget_setup_clear_history_bit),
				NONE,
				_user_interface_channel_gameshell_screen,
				_console_window,
				c_screen_press_start_introduction::load);

			if (signed_in_controller_count == 0)
			{
				if (user_interface_beta_version() && !g_shown_alpha_legal_warning)
				{
					parameters.m_load_function = c_screen_mp_alpha_legal_warning::load;
					g_shown_alpha_legal_warning = true;
				}
			}
			else if (online_connection_established() && entry_point != _main_menu_entry_point_main_menu)
			{
				match_assert(THIS_FILE, 1481, user_interface_controller_get_signed_in_live_account_count()>0);
				parameters.m_controller_mask = user_interface_controller_get_signed_in_controllers_mask();

				if (signed_in_controller_count == 1 && user_interface_get_last_game_was_single_player_campaign())
				{
					parameters.m_load_function = c_screen_main_menu::load;
				}
				else
				{
					parameters.m_load_function = c_screen_xbox_live_main_menu::load;
				}
			}
			else if (signed_in_controller_count == 1)
			{
				parameters.m_controller_mask = user_interface_controller_get_signed_in_controllers_mask();
				parameters.m_load_function = c_screen_main_menu::load;
			}

			parameters.load();
		}
		break;
	case _main_menu_entry_point_unused_postgame2:
	case _main_menu_entry_point_unused_postgame4:
	case _main_menu_entry_point_unused_postgame5:
	case _main_menu_entry_point_postgame:
		user_interface_load_postgame_stats();
		break;
	case _main_menu_entry_point_coop_lobby:
		{
			bool local = true;
			bool is_online = online_connection_established();

			if (user_interface_create_new_squad(local, is_online))
			{
				user_interface_reset_game_settings();
				user_interface_set_desired_multiplayer_mode(_desired_multiplayer_mode_coop);
			}
		}
		break;
	default:
		match_unreachable(THIS_FILE, 1527);
	}

	user_interface_launching_single_player_campaign(false);
}

void user_interface_load_postgame_stats()
{
	c_screen_widget_setup_parameters parameters;

	parameters.initialize_with_flags(
		FLAG(_screen_widget_setup_clear_history_bit),
		user_interface_controller_get_signed_in_controllers_mask(),
		_user_interface_channel_gameshell_screen,
		_console_window,
		c_screen_pcr::load);
	parameters.load();
}

void user_interface_dispose_expanded_online_y_menu()
{
	if (g_user_interface_globals.online_menu_channel.active())
	{
		e_ui_error const errors[35] =
		{
			_ui_error_confirm_boot_clan_member,
			_ui_error_confirm_friend_removal,
			_ui_error_confirm_confirm_friend_removal,
			_ui_error_confirm_promotion_to_superuser,
			_ui_error_warn_no_more_clan_superusers,
			_ui_error_confirm_leave_clan,
			_ui_confirm_proceed_to_crossgame_invite,
			_ui_confirm_decline_crossgame_invite,
			_ui_warn_insert_cd_for_crossgame_invite,
			_ui_error_warning_party_closed,
			_ui_error_warning_party_required,
			_ui_error_warning_party_full,
			_ui_error_warning_player_in_mm_game,
			_ui_error_confirm_party_leader_leave_matchmaking,
			_ui_error_confirm_single_box_leave_matchmaking,
			_ui_error_confirm_boot_player,
			_ui_error_confirm_party_member_leave_pcr,
			_ui_error_confirm_exit_game_session_leader,
			_ui_error_message_objectionable_content,
			_ui_error_confirm_enter_downloader,
			_ui_error_confirm_block_user,
			_ui_error_confirm_negative_feedback,
			_ui_error_confirm_change_clan_member_level,
			_ui_error_confirm_end_game_session,
			_ui_error_confirm_exit_game_session_only_player,
			_ui_error_confirm_exit_game_session_xbox_live_guest,
			_ui_error_confirm_exit_game_session_xbox_live_ranked_only_player,
			_ui_error_confirm_exit_game_session_xbox_live_ranked_leader,
			_ui_error_confirm_exit_game_session_xbox_live_ranked,
			_ui_error_confirm_exit_game_session_xbox_live_unranked_only_player,
			_ui_error_confirm_exit_game_session_xbox_live_unranked_leader,
			_ui_error_confirm_exit_game_session_xbox_live_unranked,
			_ui_error_confirm_exit_game_session_xbox_live_leader,
			_ui_error_confirm_exit_game_session_xbox_live_only_player,
			_ui_error_confirm_exit_game_session_xbox_live,
		};

		for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
		{
			bool found_error = false;

			if (g_user_interface_globals.dialog_channel[window_index].active())
			{
				g_user_interface_globals.dialog_channel[window_index].transition_out();
			}

			if (g_user_interface_globals.game_error_channel[window_index].active())
			{
				for (dword i = 0; i < NUMBEROF(errors); i++)
				{
					if (user_interface_dialog_error_active(_user_interface_channel_game_error, (e_window_index)window_index, errors[i]))
					{
						found_error = true;
						break;
					}
				}

				if (found_error)
				{
					g_user_interface_globals.game_error_channel[window_index].transition_out();
				}
			}
		}

		g_user_interface_globals.online_menu_channel.transition_out();
		user_interface_play_sound(_user_interface_sound_effect_retreating);
	}

	user_interface_dispose_virtual_keyboard();
}

void user_interface_try_to_join_target_online_user_at_next_map_load(e_join_at_next_map_launch mode)
{
	g_user_interface_globals.join_at_next_map_launch = mode;
}

void user_interface_handle_online_logon_result(e_online_logon_result result, bool changing_logon_users)
{
	e_ui_error ui_error = _ui_error_none;
	bool (*ok_function)(e_controller_index) = xbox_live_logon_failure_default_callback;
	bool (*cancel_function)(e_controller_index) = xbox_live_logon_failure_default_callback;
	bool (*custom_function)(c_screen_error_dialog *, e_ui_error) = NULL;
	bool show_cancel_button = false;
	short controller_mask = NONE;
	bool leave_squad = false;

	switch (result)
	{
	case _online_logon_pending:
	case _online_logon_connection_established:
		break;
	case _online_logon_update_required:
		ui_error = _ui_error_xblive_title_update_required;
		ok_function = xbox_live_logon_failure_update_required;
		leave_squad = true;
		show_cancel_button = true;
		break;
	case _online_logon_account_requires_management:
		ui_error = _ui_error_xblive_account_management_required;
		ok_function = xbox_live_logon_failure_account_requires_recovery;
		show_cancel_button = true;
		if (changing_logon_users)
		{
			cancel_function = NULL;
		}
		else
		{
			leave_squad = true;
		}
		break;
	case _online_logon_cannot_access_service:
		ui_error = _ui_error_xblive_cannot_access_service;
		ok_function = xbox_live_logon_failure_proceed_to_trouble_shooter;
		show_cancel_button = true;
		leave_squad = true;
		break;
	case _online_logon_connection_lost:
		ui_error = _ui_error_xblive_connection_to_xbox_live_lost;
		ok_function = xbox_live_logon_failure_proceed_to_trouble_shooter;
		show_cancel_button = true;
		leave_squad = true;
		break;
	case _online_logon_invalid_user:
		ui_error = _ui_error_xblive_invalid_user;
		ok_function = xbox_live_logon_failure_account_requires_recovery;
		show_cancel_button = true;
		if (changing_logon_users)
		{
			cancel_function = NULL;
		}
		else
		{
			leave_squad = true;
		}
		break;
	case _online_logon_kicked_by_duplicate_logon:
		ui_error = _ui_error_xblive_duplicate_logon;
		leave_squad = true;
		break;
	case _online_logon_servers_too_busy:
		ui_error = _ui_error_xblive_servers_too_busy;
		leave_squad = true;
		break;
	case _online_logon_no_network_connection:
		ui_error = _ui_error_xblive_connection_to_xbox_live_lost;
		ok_function = xbox_live_logon_failure_proceed_to_trouble_shooter;
		show_cancel_button = true;
		leave_squad = true;
		break;
	default:
		ui_error = _ui_error_xblive_connection_to_xbox_live_lost;
		ok_function = xbox_live_logon_failure_proceed_to_trouble_shooter;
		show_cancel_button = true;
		leave_squad = true;
		break;
	}

	if (ui_error != _ui_error_none)
	{
		bool single_player_campaign = game_in_progress() && game_is_campaign() && !game_is_cooperative();

		if (ui_error == _ui_error_xblive_connection_to_xbox_live_lost && single_player_campaign)
		{
			show_cancel_button = false;
			ui_error = _ui_error_xblive_connection_to_xbox_live_lost_save_and_quit;
			ok_function = xbox_live_logon_failure_save_campaign_game_callback;
		}

		if (!user_interface_dialog_error_active(_user_interface_channel_game_error, _console_window, ui_error))
		{
			if (show_cancel_button)
			{
				display_error_dialog_ok_cancel(
					_user_interface_channel_game_error,
					ui_error,
					_console_window,
					controller_mask,
					ok_function,
					cancel_function,
					custom_function);
			}
			else
			{
				display_error_dialog_ok(
					_user_interface_channel_game_error,
					ui_error,
					_console_window,
					controller_mask,
					ok_function,
					custom_function);
			}
		}
	}

	if (leave_squad)
	{
		bool force_leave = true;
		user_interface_leave_squad(force_leave);
	}
}

void user_interface_display_task_progress_dialog(long task_index, e_controller_index controller_index, c_screen_xbox_live_task_progress_dialog::t_callback update_callback, c_screen_xbox_live_task_progress_dialog::t_callback cancel_callback, void *data)
{
	c_screen_widget_setup_parameters parameters;

	long controller_bitmask;
	if (controller_index < k_number_of_controllers)
	{
		controller_bitmask = FLAG(controller_index);
	}
	else
	{
		controller_bitmask = 0xff;
	}

	parameters.initialize(
		controller_bitmask,
		_user_interface_channel_game_error,
		_console_window,
		c_screen_xbox_live_task_progress_dialog::load);

	c_screen_xbox_live_task_progress_dialog *screen = (c_screen_xbox_live_task_progress_dialog *)parameters.load();

	match_assert(THIS_FILE, 1806, screen!=NULL);
	match_assert(THIS_FILE, 1807, screen->get_id()==_screen_xbox_live_task_progress_dialog);

	screen->set_task(task_index);
	screen->set_update_function(update_callback);
	screen->set_cancel_function(cancel_callback);
	screen->set_data(data);
}

void user_interface_disconnect()
{
	error(_error_silent, "user interface disconnect");
	user_interface_leave_squad(true);

	for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
	{
		c_screen_widget *screens[3];

		screens[0] = g_user_interface_globals.game_error_channel[window_index].get_active_screen();
		screens[1] = g_user_interface_globals.game_error_channel[window_index].get_incoming_screen();
		screens[2] = g_user_interface_globals.game_error_channel[window_index].get_outgoing_screen();

		for (dword i = 0; i < NUMBEROF(screens); i++)
		{
			c_screen_widget *screen = screens[i];

			if (screen != NULL && screen->get_id() == _screen_xbox_live_task_progress_dialog)
			{
				c_screen_xbox_live_task_progress_dialog *dialog = (c_screen_xbox_live_task_progress_dialog *)screen;
				dialog->set_task(NONE);
			}
		}
	}

	online_logout();
}

void user_interface_online_logon_user_alert(e_online_logon_user_result result)
{
	long controller_mask = NONE;

	switch (result)
	{
	case _online_logon_user_has_message:
		display_error_dialog_ok_cancel(
			_user_interface_channel_game_error,
			_ui_error_warning_xblive_recommended_messages_available,
			_console_window,
			(short)controller_mask,
			xbox_live_logon_success_account_has_message,
			NULL,
			NULL);
		break;
	case _online_logon_user_account_requires_management:
		display_error_dialog_ok(
			_user_interface_channel_game_error,
			_ui_error_xblive_account_management_required,
			_console_window,
			(short)controller_mask,
			xbox_live_logon_failure_account_requires_maintainance,
			NULL);
		break;
	default:
		match_vassert(THIS_FILE, 1881, false, "Error code not known.");
		break;
	}
}

void user_interface_get_target_player(s_target_online_player *out_player)
{
	if (out_player != NULL)
	{
		csmemcpy(out_player, &g_user_interface_globals.target_online_player, sizeof(s_target_online_player));
	}
}

void user_interface_set_target_player(s_target_online_player const *player, e_clan_info_task clan_info_task)
{
	if (clan_info_task != _clan_info_task_keep)
	{
		if (g_user_interface_globals.clan_search_task != NONE)
		{
			online_task_dispose(g_user_interface_globals.clan_search_task);
			g_user_interface_globals.clan_search_task = NONE;
		}

		if (g_user_interface_globals.clan_members_enumerate_task != NONE)
		{
			online_task_dispose(g_user_interface_globals.clan_members_enumerate_task);
			g_user_interface_globals.clan_members_enumerate_task = NONE;
		}

		csmemset(&g_user_interface_globals.target_online_player_clan, 0, sizeof(g_user_interface_globals.target_online_player_clan));
		csmemset(&g_user_interface_globals.target_online_player_clan_member, 0, sizeof(g_user_interface_globals.target_online_player_clan_member));
	}

	if (player != NULL)
	{
		csmemcpy(&g_user_interface_globals.target_online_player, player, sizeof(g_user_interface_globals.target_online_player));

		if (clan_info_task == _clan_info_task_search)
		{
			s_xuid const *xuid = user_interface_get_target_player_xuid(&g_user_interface_globals.target_online_player);

			if (xuid != NULL && XUID_VALID(*xuid) && online_xuid_get_guest_account_number(xuid) == 0)
			{
				e_controller_index controller = user_interface_controller_get_first_signed_in_controller(_signed_in_controller_option_non_guest);

				if (controller >= _controller0 && controller < k_number_of_controllers)
				{
					g_user_interface_globals.clan_search_task = online_user_get_clans(controller, xuid);
				}
				else
				{
					error(_error_silent, "user_interface_set_target_player called with no users logged on, maybe a forced shutdown?");
				}
			}
		}
	}
	else
	{
		csmemset(&g_user_interface_globals.target_online_player, 0, sizeof(g_user_interface_globals.target_online_player));
	}
}

void user_interface_set_target_player_joining_game(bool joining_game)
{
	g_user_interface_globals.target_online_player.joining_game = joining_game;
}

bool user_interface_get_target_player_joining_game()
{
	return g_user_interface_globals.target_online_player.joining_game;
}

s_xuid const *user_interface_get_target_player_xuid(s_target_online_player const *online_player)
{
	s_xuid const *result = NULL;

	match_assert(THIS_FILE, 1935, online_player!=NULL);

#ifdef _XBOX
	switch (online_player->type)
	{
	case _target_online_player_type_online_user:
		result = &online_player->online_user.xuid;
		break;
	case _target_online_player_type_online_friend:
		result = &online_player->online_friend.xuid;
		break;
	}
#endif

	return result;
}

char const *user_interface_get_target_player_gamertag(s_target_online_player const *online_player)
{
	char const *result = "";

	match_assert(THIS_FILE, 1953, online_player!=NULL);

#ifdef _XBOX
	switch (online_player->type)
	{
	case _target_online_player_type_online_user:
		result = online_player->online_user.szGamertag;
		break;
	case _target_online_player_type_online_friend:
		result = online_player->online_friend.szGamertag;
		break;
	case _target_online_player_type_gamertag:
		result = online_player->gamertag;
		break;
	}
#endif

	return result;
}

void user_interface_get_target_player_clan(s_online_clan *clan, s_clan_member *clan_member)
{
	match_assert(THIS_FILE, 1970, clan!=NULL);
	match_assert(THIS_FILE, 1971, clan_member!=NULL);

	csmemcpy(clan, &g_user_interface_globals.target_online_player_clan, sizeof(s_online_clan));
	csmemcpy(clan_member, &g_user_interface_globals.target_online_player_clan_member, sizeof(s_clan_member));
}

void user_interface_set_join_or_leave_clan_xuid(s_xuid const *xuid)
{
	g_user_interface_globals.join_or_leave_clan_xuid = *xuid;
}

s_xuid const *user_interface_get_join_or_leave_clan_xuid()
{
	return &g_user_interface_globals.join_or_leave_clan_xuid;
}

void user_interface_set_driving_online_menu_player(_XONLINE_USER *player)
{
	if (player != NULL)
	{
		csmemcpy(&g_user_interface_globals.driving_online_menu_player, player, sizeof(_XONLINE_USER));
	}
	else
	{
		csmemset(&g_user_interface_globals.driving_online_menu_player, 0, sizeof(_XONLINE_USER));
	}
}

_XONLINE_USER const *user_interface_get_driving_online_menu_player()
{
	return &g_user_interface_globals.driving_online_menu_player;
}

long user_interface_get_title_data_block_size()
{
	return 1;
}

void user_interface_create_new_variant(s_game_variant *out_variant, e_saved_game_file_type saved_game_file_type)
{
	match_assert(THIS_FILE, 2024, out_variant);
	match_assert(THIS_FILE, 2025, IN_RANGE(saved_game_file_type, k_first_game_variant_saved_game_file_type, k_last_game_variant_saved_game_file_type));

	e_game_variant_type game_variant_type = game_variant_type_from_file_type(saved_game_file_type);
	build_default_game_variant(out_variant, game_variant_type);

	s_user_interface_tag_globals const *tag_globals = user_interface_tag_globals_try_and_get();

	if (tag_globals->multiplayer_variant_settings_interface.index != NONE)
	{
		s_multiplayer_variant_settings_interface_definition const *multiplayer_variant_settings =
			(s_multiplayer_variant_settings_interface_definition const *)tag_get(MULTIPLAYER_VARIANT_SETTINGS_INTERFACE_DEFINITION_TAG, tag_globals->multiplayer_variant_settings_interface.index);

		s_default_variant_definition const &variant_definition = multiplayer_variant_settings->variant_defaults[saved_game_file_type - k_first_game_variant_saved_game_file_type];

		for (long i = 0; i < variant_definition.parameter_overrides.count; i++)
		{
			s_default_variant_setting const *override =
				TAG_BLOCK_GET_ELEMENT(&variant_definition.parameter_overrides, i, s_default_variant_setting);

			set_variant_parameter_value_from_text_value_pair_value(out_variant, override->parameter, override->value);
		}
	}

	game_engine_variant_validate(out_variant);
}

void user_interface_begin_variant_editing(long index, s_game_variant *variant)
{
	match_assert(THIS_FILE, 2065, variant!=NULL);

	g_user_interface_globals.edit_variant_index = index;
	csmemcpy(&g_user_interface_globals.edit_variant, variant, sizeof(s_game_variant));
}

long user_interface_get_edit_variant_index()
{
	return g_user_interface_globals.edit_variant_index;
}

s_game_variant *user_interface_get_edit_variant()
{
	return &g_user_interface_globals.edit_variant;
}

void user_interface_delete_edit_variant()
{
	if (g_user_interface_globals.edit_variant_index != NONE)
	{
		if (!saved_game_is_default_from_saved_game_file_index(g_user_interface_globals.edit_variant_index))
		{
			user_interface_delete_saved_game_file(g_user_interface_globals.edit_variant_index);
		}
		else
		{
			user_interface_play_sound(_user_interface_sound_effect_error);
		}
	}

	g_user_interface_globals.edit_variant_index = NONE;
}

void user_interface_end_variant_editing()
{
	if (g_user_interface_globals.edit_variant_index != NONE)
	{
		if (!saved_game_is_default_from_saved_game_file_index(g_user_interface_globals.edit_variant_index))
		{
			user_interface_storage_save_game_variant(
				k_no_controller,
				g_user_interface_globals.edit_variant_index,
				&g_user_interface_globals.edit_variant,
				NULL);
		}

		g_user_interface_globals.edit_variant_index = NONE;
	}

	csmemset(&g_user_interface_globals.edit_variant, 0, sizeof(g_user_interface_globals.edit_variant));
}

void user_interface_cancel_variant_editing()
{
	g_user_interface_globals.edit_variant_index = NONE;
	csmemset(&g_user_interface_globals.edit_variant, 0, sizeof(g_user_interface_globals.edit_variant));
}

long user_interface_get_variant_storage_block_size()
{
	return saved_game_files_compute_storage_block_count(_saved_game_file_type_game_variant_slayer);
}

void user_interface_handle_variant_file_error(short controller_mask, e_saved_game_file_error error_code)
{
	switch (error_code)
	{
	case _saved_game_file_error_no_free_slots:
		display_error_dialog_ok_cancel(
			_user_interface_channel_gameshell_dialog,
			_ui_error_no_free_slots_variant,
			_console_window,
			controller_mask,
			launch_dashboard_no_free_saved_game_slots,
			allow_backout_cancel_callback,
			NULL);
		break;
	case _saved_game_file_error_need_more_space:
		display_error_dialog_ok_cancel(
			_user_interface_channel_gameshell_dialog,
			_ui_error_need_more_space_for_variant,
			_console_window,
			controller_mask,
			launch_dashboard_need_variant_space,
			allow_backout_cancel_callback,
			NULL);
		break;
	case _saved_game_file_error_unknown:
		display_error_dialog_ok_cancel(
			_user_interface_channel_gameshell_dialog,
			_ui_error_variant_profile_creation_failed,
			_console_window,
			controller_mask,
			launch_dashboard_need_variant_space,
			allow_backout_cancel_callback,
			NULL);
		break;
	default:
		match_unreachable(THIS_FILE, 2177);
	}
}

void user_interface_begin_player_profile_editing(e_controller_index controller_index, long index, s_player_profile *profile)
{
	match_assert(THIS_FILE, 2190, profile!=NULL);

	g_user_interface_globals.edit_player_controller_index = controller_index;
	g_user_interface_globals.edit_player_profile_index = index;
	csmemcpy(&g_user_interface_globals.edit_player_profile, profile, sizeof(s_player_profile));
}

e_controller_index user_interface_get_edit_player_controller_index()
{
	return g_user_interface_globals.edit_player_controller_index;
}

s_player_profile *user_interface_get_edit_player_profile()
{
	return &g_user_interface_globals.edit_player_profile;
}

long user_interface_get_edit_player_profile_index()
{
	return g_user_interface_globals.edit_player_profile_index;
}

void user_interface_delete_edit_player_profile()
{
	if (g_user_interface_globals.edit_player_profile_index != NONE)
	{
		if (!saved_game_is_default_from_saved_game_file_index(g_user_interface_globals.edit_player_profile_index))
		{
			user_interface_delete_saved_game_file(g_user_interface_globals.edit_player_profile_index);
		}
		else
		{
			user_interface_play_sound(_user_interface_sound_effect_error);
		}
	}

	g_user_interface_globals.edit_player_profile_index = NONE;
}

void user_interface_delete_saved_game_file(long index)
{
	delete_enumerated_saved_game_file(index);

	for (e_controller_index controller = first_controller(); controller != k_no_controller; controller = next_controller(controller))
	{
		s_player_profile profile;
		long profile_index;

		user_interface_controller_get_player_profile(controller, &profile, &profile_index);

		if (profile_index != NONE)
		{
			long new_index = saved_game_file_fixup_index_post_delete(index, profile_index);

			if (new_index != profile_index)
			{
				user_interface_controller_set_player_profile(controller, &profile, new_index);
			}
		}
	}
}

void user_interface_save_edit_player_profile_nonblocking()
{
	if (g_user_interface_globals.edit_player_profile_index != NONE)
	{
		bool needs_save = true;

		if (IN_RANGE(g_user_interface_globals.edit_player_controller_index, _controller0, _controller3))
		{
			s_player_profile profile;
			long profile_index;

			user_interface_controller_get_player_profile(
				g_user_interface_globals.edit_player_controller_index,
				&profile,
				&profile_index);

			if (profile_index == g_user_interface_globals.edit_player_profile_index)
			{
				user_interface_controller_update_and_save_player_profile(
					g_user_interface_globals.edit_player_controller_index,
					&g_user_interface_globals.edit_player_profile,
					profile_index);
				needs_save = false;
			}
		}

		if (needs_save && !saved_game_is_default_from_saved_game_file_index(g_user_interface_globals.edit_player_profile_index))
		{
			user_interface_storage_save_player_profile(
				g_user_interface_globals.edit_player_controller_index,
				g_user_interface_globals.edit_player_profile_index,
				&g_user_interface_globals.edit_player_profile,
				NULL);
		}
	}
}

void user_interface_end_player_profile_editing_nonblocking()
{
	match_assert(THIS_FILE, 2304, g_user_interface_globals.edit_player_profile_index!=NONE);

	user_interface_save_edit_player_profile_nonblocking();
	csmemset(&g_user_interface_globals.edit_player_profile, 0, sizeof(g_user_interface_globals.edit_player_profile));
	g_user_interface_globals.edit_player_controller_index = k_no_controller;
	g_user_interface_globals.edit_player_profile_index = NONE;
}

void user_interface_cancel_player_profile_editing()
{
	csmemset(&g_user_interface_globals.edit_player_profile, 0, sizeof(g_user_interface_globals.edit_player_profile));
	g_user_interface_globals.edit_player_controller_index = k_no_controller;
	g_user_interface_globals.edit_player_profile_index = NONE;
}

bool user_interface_create_new_profile(e_controller_index controller_index, e_virtual_keyboard_context context)
{
	bool success = false;
	wchar_t profile_name[k_saved_game_file_display_name_length];

	saved_game_files_reset_last_error();

	if (saved_game_file_get_useable_untitled_saved_game_file_name(_saved_game_file_type_player_profile, profile_name))
	{
		s_player_profile *profile = user_interface_get_edit_player_profile();
		ustrnzcpy(profile->name, profile_name, k_maximum_player_profile_name_length);
		virtual_keyboard_invoke(controller_index, context, profile->name, k_maximum_player_profile_name_length);
		success = true;
	}
	else
	{
		error(_error_silent, "unable to create a new player profile on disk");
	}

	if (!success)
	{
		user_interface_handle_player_profile_file_error((short)controller_index, saved_game_files_get_last_error());
	}

	return success;
}

long user_interface_get_player_profile_storage_block_size()
{
	return saved_game_files_compute_storage_block_count(_saved_game_file_type_player_profile);
}

long user_interface_get_player_profile_progress_block_size()
{
	return saved_game_files_compute_storage_block_count_direct(k_player_profile_progress_size);
}

void user_interface_handle_player_profile_file_error(short controller_mask, e_saved_game_file_error error_code)
{
	switch (error_code)
	{
	case _saved_game_file_error_no_free_slots:
		display_error_dialog_ok_cancel(
			_user_interface_channel_gameshell_dialog,
			_ui_error_no_free_slots_player_profile,
			_console_window,
			controller_mask,
			launch_dashboard_no_free_saved_game_slots,
			allow_backout_cancel_callback,
			NULL);
		break;
	case _saved_game_file_error_need_more_space:
		display_error_dialog_ok_cancel(
			_user_interface_channel_gameshell_dialog,
			_ui_error_need_more_space_for_player_profile,
			_console_window,
			controller_mask,
			launch_dashboard_need_profile_space,
			allow_backout_cancel_callback,
			NULL);
		break;
	case _saved_game_file_error_unknown:
		display_error_dialog_ok_cancel(
			_user_interface_channel_gameshell_dialog,
			_ui_error_player_profile_creation_failed,
			_console_window,
			controller_mask,
			launch_dashboard_need_profile_space,
			allow_backout_cancel_callback,
			NULL);
		break;
	case _saved_game_file_error_none:
		break;
	default:
		match_unreachable(THIS_FILE, 2414);
	}
}

void user_interface_set_playlist_to_live_hopper(s_game_variant_playlist const *playlist, e_network_game_hopper hopper)
{
	match_assert(THIS_FILE, 2442, playlist!=NULL);
	match_assert(THIS_FILE, 2443, hopper>=0 && hopper<k_network_game_hopper_count);

	g_user_interface_globals.playlist_set = true;
	g_user_interface_globals.playlist_hopper = hopper;
	global_preferences_set_last_used_xbox_live_hopper(hopper);
	console_printf("playlist support removed");
}

void user_interface_clear_playlist()
{
	g_user_interface_globals.playlist_set = false;
	g_user_interface_globals.playlist_hopper = _network_game_hopper_none;
}

long user_interface_get_total_minimal_storage_block_size()
{
	return user_interface_get_title_data_block_size() +
		user_interface_get_player_profile_storage_block_size() +
		user_interface_get_player_profile_progress_block_size() +
		user_interface_get_variant_storage_block_size();
}

bool user_interface_can_play_in_hopper(e_network_game_hopper hopper)
{
	return user_interface_squad_can_play_in_hopper(hopper);
}

long user_interface_can_play_in_hopper_count(bool ranked_only)
{
	long count = 0;

	for (long hopper = 0; hopper < k_network_game_hopper_count; hopper++)
	{
		if ((!ranked_only || user_interface_is_hopper_ranked((e_network_game_hopper)hopper)) &&
			user_interface_can_play_in_hopper((e_network_game_hopper)hopper))
		{
			count++;
		}
	}

	return count;
}

bool user_interface_is_hopper_ranked(e_network_game_hopper hopper)
{
	bool ranked = false;
	c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);

	if (hopper_configuration != NULL)
	{
		ranked = hopper_configuration->is_ranked();
	}

	return ranked;
}

e_network_game_hopper user_interface_get_playlist_hopper()
{
	e_network_game_hopper hopper = _network_game_hopper_none;

	if (g_user_interface_globals.playlist_set)
	{
		hopper = g_user_interface_globals.playlist_hopper;
	}

	return hopper;
}

void user_interface_set_selected_campaign_id(e_campaign_id campaign_id)
{
	g_user_interface_globals.selected_campaign_id = campaign_id;
}

void user_interface_set_selected_campaign_map_id(e_map_id map_id)
{
	g_user_interface_globals.selected_campaign_map_id = map_id;
}

void user_interface_set_selected_campaign_difficulty(long difficulty)
{
	g_user_interface_globals.selected_campaign_difficulty = PIN(difficulty, 0, k_campaign_difficulty_levels_count - 1);
}

void user_interface_set_reload_from_persistent_storage(bool reload)
{
	g_user_interface_globals.reload_from_persistent_storage = reload;
}

e_campaign_id user_interface_get_selected_campaign_id()
{
	return g_user_interface_globals.selected_campaign_id;
}

e_map_id user_interface_get_selected_campaign_map_id()
{
	return g_user_interface_globals.selected_campaign_map_id;
}

s_campaign_runtime_level_definition const *levels_get_selected_campaign_map()
{
	e_campaign_id campaign_id = user_interface_get_selected_campaign_id();
	e_map_id map_id = user_interface_get_selected_campaign_map_id();
	s_campaign_runtime_level_definition const *result = levels_get_runtime_campaign_map(campaign_id, map_id);

	return result;
}

long user_interface_get_selected_campaign_difficulty()
{
	return g_user_interface_globals.selected_campaign_difficulty;
}

bool user_interface_get_reload_from_persistent_storage()
{
	return g_user_interface_globals.reload_from_persistent_storage;
}

char const *user_interface_get_selected_campaign_path()
{
	char const *selected_campaign_path = NULL;
	s_campaign_runtime_level_definition const *level_definition = levels_get_selected_campaign_map();
	char const *path = level_definition->scenario_file;

	if (level_definition != NULL)
	{
		if (path != NULL && path[0] != '\0')
		{
			selected_campaign_path = path;
		}
		else
		{
			error(_error_silent, "### ERROR retrieved single-player level with invalid scenario path");
		}
	}
	else
	{
		error(_error_silent, "### ERROR couldn't retrieve single-player level");
	}

	return selected_campaign_path;
}

void debug_user_interface_load_main_menu()
{
	user_interface_enter_game_shell(_main_menu_entry_point_default);
}

void debug_enable_text_bounds(bool enable)
{
	debug_frame_text_bounds(enable);
}

void debug_render_title_safe_bounds(bool enable)
{
	g_user_interface_globals.debug_title_safe_bounds = enable;
}

void set_debug_frame_element_bounds(bool enable)
{
	g_user_interface_globals.debug_frame_element_bounds = enable;
}

bool get_debug_frame_element_bounds()
{
	return g_user_interface_globals.debug_frame_element_bounds;
}

void user_interface_debug_set_display_screen_tag_path(bool enable)
{
	g_user_interface_globals.debug_display_screen_tag_path = enable;
}

void user_interface_debug_show_current_screen_tag(char const *channel_name)
{
	long const k_max_channel_name_length = 128;
	c_static_string<k_max_channel_name_length> channel_name_string(channel_name);
	e_user_interface_channel channel_type = _user_interface_channel_none;

	if (channel_name_string.is_equal("hardware") || channel_name_string.is_equal("hardware_error") || channel_name_string.is_equal("0"))
	{
		channel_type = _user_interface_channel_hardware_error;
	}
	else if (channel_name_string.is_equal("error") || channel_name_string.is_equal("game_error") || channel_name_string.is_equal("1"))
	{
		channel_type = _user_interface_channel_game_error;
	}
	else if (channel_name_string.is_equal("keyboard") || channel_name_string.is_equal("virtual_keyboard") || channel_name_string.is_equal("2"))
	{
		channel_type = _user_interface_channel_virtual_keyboard;
	}
	else if (channel_name_string.is_equal("dialog") || channel_name_string.is_equal("gameshell_dialog") || channel_name_string.is_equal("3"))
	{
		channel_type = _user_interface_channel_gameshell_dialog;
	}
	else if (channel_name_string.is_equal("online") || channel_name_string.is_equal("online_menu") || channel_name_string.is_equal("4"))
	{
		channel_type = _user_interface_channel_online_menu;
	}
	else if (channel_name_string.is_equal("screen") || channel_name_string.is_equal("gameshell_screen") || channel_name_string.is_equal("5"))
	{
		channel_type = _user_interface_channel_gameshell_screen;
	}
	else if (channel_name_string.is_equal("background") || channel_name_string.is_equal("gameshell_background") || channel_name_string.is_equal("6"))
	{
		channel_type = _user_interface_channel_gameshell_background;
	}

	if (channel_type != _user_interface_channel_none)
	{
		c_user_interface_channel *channel = user_interface_get_channel(channel_type, _console_window);

		if (channel != NULL)
		{
			c_screen_widget *active_screen = channel->get_active_screen();

			if (active_screen != NULL)
			{
				e_screen_id screen_id = active_screen->get_id();

				if (screen_id != _screen_none)
				{
					long tag_index = user_interface_locate_tag(screen_id);

					if (tag_index != NONE)
					{
						console_printf("%d: %s", channel_type, tag_get_name(tag_index));
					}
					else
					{
						console_printf("%d: tag_index: %d", channel_type, tag_index);
					}
				}
				else
				{
					console_printf("%d: current_id: %d", channel_type, screen_id);
				}
			}
			else
			{
				console_printf("%d: no active screen", channel_type);
			}
		}
		else
		{
			console_printf("invalid channel");
		}
	}
}

bool user_interface_debug_display_screen_tag_path()
{
	return g_user_interface_globals.debug_display_screen_tag_path;
}

bool user_interface_beta_version()
{
	return g_user_interface_globals.beta_version;
}

void user_interface_set_beta_version(bool beta_version)
{
	g_user_interface_globals.beta_version = beta_version;
}

#ifndef _XBOX
void c_test_list::initialize()
{
	m_list_data = g_list_data;
	m_owns_list_data = false;
	c_list_widget::initialize();
}

c_screen_widget *c_screen_test::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_test *screen = UI_NEW(THIS_FILE, 3168) c_screen_test();

	match_assert(THIS_FILE, 3169, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_test::c_screen_test() :
	c_screen_widget(_screen_test, _user_interface_channel_gameshell_screen, _console_window, NONE),
	m_tab_view(NONE),
	m_button0(0, NONE),
	m_button1(1, NONE),
	m_button2(2, NONE),
	m_button3(3, NONE),
	m_button4(4, NONE),
	m_button5(5, NONE),
	m_button6(6, NONE),
	m_button7(7, NONE),
	m_button8(8, NONE),
	m_button9(9, NONE),
	m_button10(10, NONE),
	m_button11(11, NONE),
	m_button12(12, NONE),
	m_button13(13, NONE),
	m_button14(14, NONE),
	m_button15(15, NONE),
	m_button16(16, NONE),
	m_button17(17, NONE),
	m_button18(18, NONE),
	m_button19(19, NONE),
	m_button20(20, NONE),
	m_button21(21, NONE),
	m_button22(22, NONE),
	m_button23(23, NONE),
	m_button24(24, NONE),
	m_button25(25, NONE),
	m_button26(26, NONE),
	m_button27(27, NONE),
	m_button28(28, NONE),
	m_button29(29, NONE),
	m_button30(30, NONE),
	m_button31(31, NONE),
	m_button32(0, NONE),
	m_button33(1, NONE),
	m_button34(2, NONE),
	m_button35(3, NONE),
	m_button36(4, NONE),
	m_button37(5, NONE),
	m_button38(6, NONE),
	m_button39(7, NONE),
	m_button40(8, NONE),
	m_button41(9, NONE),
	m_button42(10, NONE),
	m_button43(11, NONE),
	m_button44(12, NONE),
	m_button45(13, NONE),
	m_button46(14, NONE),
	m_button47(15, NONE),
	m_button48(16, NONE),
	m_button49(17, NONE),
	m_button50(18, NONE),
	m_button51(19, NONE),
	m_button52(20, NONE),
	m_button53(21, NONE),
	m_button54(22, NONE),
	m_button55(23, NONE),
	m_button56(24, NONE),
	m_button57(25, NONE),
	m_button58(26, NONE),
	m_button59(27, NONE),
	m_button60(28, NONE),
	m_button61(29, NONE),
	m_button62(30, NONE),
	m_button63(31, NONE),
	m_list0(NONE, m_list0_items, k_maximum_number_of_test_list_items),
	m_list1(NONE, m_list1_items, k_maximum_number_of_test_list_items),
	m_list2(NONE, m_list2_items, k_maximum_number_of_test_list_items),
	m_list3(NONE, m_list3_items, k_maximum_number_of_test_list_items)
{
}

void c_screen_test::initialize(c_screen_widget_setup_parameters *parameters)
{
	if (g_list_data == NULL)
	{
		g_list_data = user_interface_data_new_tracked("text list", k_maximum_number_of_test_list_items, sizeof(s_list_item_datum), THIS_FILE, 3231);
		match_assert(THIS_FILE, 3232, g_list_data!=NULL);
		data_make_valid(g_list_data);

		for (long i = 0; i < k_maximum_number_of_test_list_items; i++)
		{
			datum_new(g_list_data);
		}
	}

	long tag_index = user_interface_widget_definition_loaded(g_test_screen_tag_name);

	if (tag_index != NONE)
	{
		c_button_widget *buttons[] =
		{
			&m_button0,
			&m_button1,
			&m_button2,
			&m_button3,
			&m_button4,
			&m_button5,
			&m_button6,
			&m_button7,
			&m_button8,
			&m_button9,
			&m_button10,
			&m_button11,
			&m_button12,
			&m_button13,
			&m_button14,
			&m_button15,
			&m_button16,
			&m_button17,
			&m_button18,
			&m_button19,
			&m_button20,
			&m_button21,
			&m_button22,
			&m_button23,
			&m_button24,
			&m_button25,
			&m_button26,
			&m_button27,
			&m_button28,
			&m_button29,
			&m_button30,
			&m_button31,
			&m_button32,
			&m_button33,
			&m_button34,
			&m_button35,
			&m_button36,
			&m_button37,
			&m_button38,
			&m_button39,
			&m_button40,
			&m_button41,
			&m_button42,
			&m_button43,
			&m_button44,
			&m_button45,
			&m_button46,
			&m_button47,
			&m_button48,
			&m_button49,
			&m_button50,
			&m_button51,
			&m_button52,
			&m_button53,
			&m_button54,
			&m_button55,
			&m_button56,
			&m_button57,
			&m_button58,
			&m_button59,
			&m_button60,
			&m_button61,
			&m_button62,
			&m_button63
		};
		s_screen_layout_map layout_map =
		{
			&m_tab_view,
			NONE,
			{
				{ NONE, buttons, &m_list0, 0 },
				{ NONE, NULL, &m_list1, 0 },
				{ NONE, NULL, &m_list2, 0 },
				{ NONE, NULL, &m_list3, 0 }
			}
		};
		s_user_interface_screen_widget_definition const *definition = user_interface_widget_definition_get(tag_index);

		match_assert(THIS_FILE, 3324, definition!=NULL);
		m_id = (e_screen_id)definition->screen_id;
		setup_from_tag(tag_index, &layout_map);
	}
	else
	{
		error(_error_silent, "failed to find that user interface screen definition tag");
	}

	c_user_interface_widget::initialize();
}

void c_screen_test::dispose()
{
	if (g_list_data != NULL)
	{
		data_dispose(g_list_data, THIS_FILE, 3349);
		g_list_data = NULL;
		c_user_interface_widget::dispose();
	}
}
#endif

void user_interface_test_screen(char const *screen_name)
{
#ifndef _XBOX
	g_test_screen_tag_name = screen_name;

	if (load_console_screen(NONE, c_screen_test::load) == NULL)
	{
		error(_error_silent, "failed to load screen for testing");
	}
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
	c_user_interface_channel *channel = NULL;

	match_assert(THIS_FILE, 3434, 0<=channel_index && channel_index<k_number_of_user_interface_channels);
	match_assert(THIS_FILE, 3435, 0<=window_index && window_index<k_number_of_render_windows);

	switch (channel_index)
	{
	case _user_interface_channel_hardware_error:
		channel = window_index == _console_window ? &g_user_interface_globals.hardware_error_dialog_channel : NULL;
		break;
	case _user_interface_channel_game_error:
		channel = &g_user_interface_globals.game_error_channel[window_index];
		break;
	case _user_interface_channel_gameshell_dialog:
		channel = &g_user_interface_globals.dialog_channel[window_index];
		break;
	case _user_interface_channel_gameshell_screen:
		channel = &g_user_interface_globals.gameshell_channel[window_index];
		break;
	case _user_interface_channel_gameshell_background:
		channel = &g_user_interface_globals.gameshell_background_channel;
		break;
	case _user_interface_channel_online_menu:
		channel = window_index == _console_window ? &g_user_interface_globals.online_menu_channel : NULL;
		break;
	case _user_interface_channel_virtual_keyboard:
		channel = window_index == _console_window ? &g_user_interface_globals.virtual_keyboard_channel : NULL;
		break;
	default:
		match_unreachable(THIS_FILE, 3446);
	}

	match_assert(THIS_FILE, 3448, channel!=NULL);

	return channel->get_focused_widget();
}

void user_interface_globals_set_focused_widget(e_user_interface_channel channel_index, e_window_index window_index, c_user_interface_widget *widget)
{
	c_user_interface_channel *channel = NULL;

	match_assert(THIS_FILE, 3459, 0<=channel_index && channel_index<k_number_of_user_interface_channels);
	match_assert(THIS_FILE, 3460, 0<=window_index && window_index<k_number_of_render_windows);

	switch (channel_index)
	{
	case _user_interface_channel_hardware_error:
		channel = window_index == _console_window ? &g_user_interface_globals.hardware_error_dialog_channel : NULL;
		break;
	case _user_interface_channel_game_error:
		channel = &g_user_interface_globals.game_error_channel[window_index];
		break;
	case _user_interface_channel_gameshell_dialog:
		channel = &g_user_interface_globals.dialog_channel[window_index];
		break;
	case _user_interface_channel_gameshell_screen:
		channel = &g_user_interface_globals.gameshell_channel[window_index];
		break;
	case _user_interface_channel_gameshell_background:
		channel = &g_user_interface_globals.gameshell_background_channel;
		break;
	case _user_interface_channel_online_menu:
		channel = window_index == _console_window ? &g_user_interface_globals.online_menu_channel : NULL;
		break;
	case _user_interface_channel_virtual_keyboard:
		channel = window_index == _console_window ? &g_user_interface_globals.virtual_keyboard_channel : NULL;
		break;
	default:
		match_unreachable(THIS_FILE, 3471);
	}

	match_assert(THIS_FILE, 3473, channel!=NULL);

	channel->set_focused_widget(widget);
}

bool user_interface_being_driven_by_controller(e_controller_index controller_index)
{
	bool driven = false;
	e_window_index window_index = user_interface_controller_get_player_specific_render_window(controller_index);

	if (window_index == k_no_window)
	{
		window_index = _console_window;
	}

	while (!driven)
	{
		if (window_index == _console_window && g_user_interface_globals.hardware_error_dialog_channel.can_handle_events_right_now())
		{
			driven = g_user_interface_globals.hardware_error_dialog_channel.responding_to_specific_controller(controller_index);
		}
		else if (g_user_interface_globals.game_error_channel[window_index].can_handle_events_right_now())
		{
			driven = g_user_interface_globals.game_error_channel[window_index].responding_to_specific_controller(controller_index);
		}
		else if (window_index == _console_window && g_user_interface_globals.virtual_keyboard_channel.can_handle_events_right_now())
		{
			driven = g_user_interface_globals.virtual_keyboard_channel.responding_to_specific_controller(controller_index);
		}
		else if (g_user_interface_globals.dialog_channel[window_index].can_handle_events_right_now())
		{
			driven = g_user_interface_globals.dialog_channel[window_index].responding_to_specific_controller(controller_index);
		}
		else if (window_index == _console_window && g_user_interface_globals.online_menu_channel.can_handle_events_right_now())
		{
			driven = g_user_interface_globals.online_menu_channel.responding_to_specific_controller(controller_index);
		}
		else if (g_user_interface_globals.gameshell_channel[window_index].can_handle_events_right_now())
		{
			driven = g_user_interface_globals.gameshell_channel[window_index].responding_to_specific_controller(controller_index);
		}

		if (window_index == _console_window)
		{
			break;
		}

		window_index = _console_window;
	}

	return driven;
}

bool user_interface_being_driven_by_specific_controller_not_any_controller(e_controller_index controller_index)
{
	bool driven = false;
	e_window_index window_index = user_interface_controller_get_player_specific_render_window(controller_index);

	if (window_index == k_no_window)
	{
		window_index = _console_window;
	}

	while (!driven)
	{
		if (window_index == _console_window && g_user_interface_globals.hardware_error_dialog_channel.can_handle_events_right_now())
		{
			driven = g_user_interface_globals.hardware_error_dialog_channel.responding_to_specific_controller_and_not_any_controller(controller_index);
		}
		else if (g_user_interface_globals.game_error_channel[window_index].can_handle_events_right_now())
		{
			driven = g_user_interface_globals.game_error_channel[window_index].responding_to_specific_controller_and_not_any_controller(controller_index);
		}
		else if (window_index == _console_window && g_user_interface_globals.virtual_keyboard_channel.can_handle_events_right_now())
		{
			driven = g_user_interface_globals.virtual_keyboard_channel.responding_to_specific_controller_and_not_any_controller(controller_index);
		}
		else if (g_user_interface_globals.dialog_channel[window_index].can_handle_events_right_now())
		{
			driven = g_user_interface_globals.dialog_channel[window_index].responding_to_specific_controller_and_not_any_controller(controller_index);
		}
		else if (window_index == _console_window && g_user_interface_globals.online_menu_channel.can_handle_events_right_now())
		{
			driven = g_user_interface_globals.online_menu_channel.responding_to_specific_controller_and_not_any_controller(controller_index);
		}
		else if (g_user_interface_globals.gameshell_channel[window_index].can_handle_events_right_now())
		{
			driven = g_user_interface_globals.gameshell_channel[window_index].responding_to_specific_controller_and_not_any_controller(controller_index);
		}

		if (window_index == _console_window)
		{
			break;
		}

		window_index = _console_window;
	}

	return driven;
}

bool user_interface_attached_to_controller(e_controller_index controller_index)
{
	bool attached = false;
	e_window_index window_index = user_interface_controller_get_player_specific_render_window(controller_index);

	if (window_index == k_no_window)
	{
		window_index = _console_window;
	}

	while (!attached)
	{
		if (window_index == _console_window && g_user_interface_globals.hardware_error_dialog_channel.active())
		{
			attached = g_user_interface_globals.hardware_error_dialog_channel.responding_to_specific_controller(controller_index);
		}
		else if (g_user_interface_globals.game_error_channel[window_index].active())
		{
			attached = g_user_interface_globals.game_error_channel[window_index].responding_to_specific_controller(controller_index);
		}
		else if (window_index == _console_window && g_user_interface_globals.virtual_keyboard_channel.active())
		{
			attached = g_user_interface_globals.virtual_keyboard_channel.responding_to_specific_controller(controller_index);
		}
		else if (g_user_interface_globals.dialog_channel[window_index].active())
		{
			attached = g_user_interface_globals.dialog_channel[window_index].responding_to_specific_controller(controller_index);
		}
		else if (window_index == _console_window && g_user_interface_globals.online_menu_channel.active())
		{
			attached = g_user_interface_globals.online_menu_channel.responding_to_specific_controller(controller_index);
		}
		else if (g_user_interface_globals.gameshell_channel[window_index].active())
		{
			attached = g_user_interface_globals.gameshell_channel[window_index].responding_to_specific_controller(controller_index);
		}

		if (window_index == _console_window)
		{
			break;
		}

		window_index = _console_window;
	}

	return attached;
}

bool user_interface_active_on_channel_in_window(e_user_interface_channel channel_type, e_window_index window_index)
{
	bool active;

	switch (channel_type)
	{
	case _user_interface_channel_hardware_error:
		active = window_index == _console_window && g_user_interface_globals.hardware_error_dialog_channel.active();
		break;
	case _user_interface_channel_game_error:
		active = g_user_interface_globals.game_error_channel[window_index].active();
		break;
	case _user_interface_channel_gameshell_dialog:
		active = g_user_interface_globals.dialog_channel[window_index].active();
		break;
	case _user_interface_channel_gameshell_screen:
		active = g_user_interface_globals.gameshell_channel[window_index].active();
		break;
	case _user_interface_channel_gameshell_background:
		active = window_index == _console_window && g_user_interface_globals.gameshell_background_channel.active();
		break;
	case _user_interface_channel_online_menu:
		active = window_index == _console_window && g_user_interface_globals.online_menu_channel.active();
		break;
	case _user_interface_channel_virtual_keyboard:
		active = window_index == _console_window && g_user_interface_globals.virtual_keyboard_channel.active();
		break;
	default:
		match_unreachable(THIS_FILE, 3675);
	}

	return active;
}

bool user_interface_active_on_channel_in_any_window(e_user_interface_channel channel_type)
{
	bool active = false;

	for (long window_index = 0; window_index < k_number_of_render_windows && !active; window_index++)
	{
		switch (channel_type)
		{
		case _user_interface_channel_hardware_error:
			active = g_user_interface_globals.hardware_error_dialog_channel.active();
			window_index = k_number_of_render_windows;
			break;
		case _user_interface_channel_game_error:
			active = g_user_interface_globals.game_error_channel[window_index].active();
			break;
		case _user_interface_channel_gameshell_dialog:
			active = g_user_interface_globals.dialog_channel[window_index].active();
			break;
		case _user_interface_channel_gameshell_screen:
			active = g_user_interface_globals.gameshell_channel[window_index].active();
			break;
		case _user_interface_channel_gameshell_background:
			active = g_user_interface_globals.gameshell_background_channel.active();
			window_index = k_number_of_render_windows;
			break;
		case _user_interface_channel_online_menu:
			active = g_user_interface_globals.online_menu_channel.active();
			window_index = k_number_of_render_windows;
			break;
		case _user_interface_channel_virtual_keyboard:
			active = g_user_interface_globals.virtual_keyboard_channel.active();
			window_index = k_number_of_render_windows;
			break;
		}
	}

	return active;
}

bool user_interface_active_any_channel_any_window()
{
	bool active =
		user_interface_active_on_channel_in_any_window(_user_interface_channel_hardware_error) ||
		user_interface_active_on_channel_in_any_window(_user_interface_channel_game_error) ||
		user_interface_active_on_channel_in_any_window(_user_interface_channel_gameshell_dialog) ||
		user_interface_active_on_channel_in_any_window(_user_interface_channel_gameshell_screen) ||
		user_interface_active_on_channel_in_any_window(_user_interface_channel_gameshell_background) ||
		user_interface_active_on_channel_in_any_window(_user_interface_channel_online_menu) ||
		user_interface_active_on_channel_in_any_window(_user_interface_channel_virtual_keyboard);

	return active;
}

static bool user_interface_screen_is_error_dialog(c_screen_widget *screen)
{
	bool result = false;

	if (screen != NULL)
	{
		switch (screen->get_id())
		{
		case _screen_error_dialog_ok_cancel:
		case _screen_error_dialog_ok:
		case _screen_error_dialog_ok_cancel_fullscreen:
			result = true;
			break;
		}
	}

	return result;
}

bool user_interface_dialog_any_error_active_any_window(e_user_interface_channel channel_type)
{
	bool active = false;

	for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
	{
		c_user_interface_channel *channel = user_interface_get_channel(channel_type, (e_window_index)window_index);

		if (channel != NULL)
		{
			if (user_interface_screen_is_error_dialog(channel->get_active_screen()) ||
				user_interface_screen_is_error_dialog(channel->get_incoming_screen()))
			{
				active = true;
				break;
			}
		}
	}

	return active;
}

bool user_interface_dialog_error_active(e_user_interface_channel channel_type, e_window_index window_index, e_ui_error error_code)
{
	bool active = false;

	match_assert(THIS_FILE, 3792, IN_RANGE(window_index, 0, k_number_of_render_windows));

	c_user_interface_channel *channel = user_interface_get_channel(channel_type, window_index);

	if (channel != NULL)
	{
		c_screen_widget *active_screen = channel->get_active_screen();
		c_screen_widget *incoming_screen = channel->get_incoming_screen();

		if (user_interface_screen_is_error_dialog(active_screen) &&
			((c_screen_error_dialog *)active_screen)->get_error() == error_code)
		{
			active = true;
		}

		if (user_interface_screen_is_error_dialog(incoming_screen) &&
			((c_screen_error_dialog *)incoming_screen)->get_error() == error_code)
		{
			active = true;
		}
	}

	return active;
}

bool user_interface_active_map_switch_preventing_dialog()
{
	bool active = false;
	e_ui_error const errors[3] =
	{
		_ui_error_network_link_lost,
		_ui_error_xblive_cannot_access_service,
		_ui_error_xblive_connection_to_xbox_live_lost,
	};

	for (dword i = 0; i < NUMBEROF(errors); i++)
	{
		if (user_interface_dialog_error_active(_user_interface_channel_game_error, _console_window, errors[i]))
		{
			active = true;
		}
	}

	return active;
}

void user_interface_dispose_virtual_keyboard()
{
	g_user_interface_globals.virtual_keyboard_channel.transition_out();
}

void user_interface_launching_single_player_campaign(bool launching)
{
	g_user_interface_globals.last_game_was_single_player_campaign = launching;
}

bool user_interface_get_last_game_was_single_player_campaign()
{
	return g_user_interface_globals.last_game_was_single_player_campaign;
}

static void unhandled_event(s_event_record *event)
{
	switch ((e_scenario_type)g_user_interface_globals.loaded_scenario_type)
	{
	case _scenario_type_solo:
		unhandled_event_solo(event);
		break;
	case _scenario_type_multiplayer:
		unhandled_event_multiplayer(event);
		break;
	case _scenario_type_main_menu:
		unhandled_event_mainmenu(event);
		break;
	}
}

static void unhandled_event_solo(s_event_record *event)
{
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_y:
			if (is_y_menu_allowed(event->controller))
			{
				for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
				{
					g_user_interface_globals.gameshell_channel[window_index].dispose_from_old_map();
				}

				user_interface_display_expanded_online_y_menu(event->controller);
			}
			break;
		case _controller_component_button_start:
			if (user_interface_controller_get_user_index(event->controller) != NONE)
			{
				if (user_interface_is_active())
				{
					user_interface_play_sound(_user_interface_sound_effect_error);
				}
				else if (!cinematic_in_progress())
				{
					load_console_screen((short)FLAG(event->controller), c_screen_pause_game::load);
				}
			}
			break;
		}
	}
}

static void unhandled_event_multiplayer(s_event_record *event)
{
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_y:
			if (is_y_menu_allowed(event->controller))
			{
				for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
				{
					g_user_interface_globals.gameshell_channel[window_index].dispose_from_old_map();
				}

				user_interface_display_expanded_online_y_menu(event->controller);
			}
			break;
		case _controller_component_button_start:
			if (user_interface_controller_get_user_index(event->controller) != NONE)
			{
				if (user_interface_is_active())
				{
					user_interface_play_sound(_user_interface_sound_effect_error);
				}
				else if (!simulation_starting_up())
				{
					e_window_index window_index = user_interface_controller_get_player_specific_render_window(event->controller);

					if (window_index >= _window0 && window_index <= _window3)
					{
						c_screen_widget_setup_parameters parameters;

						parameters.initialize(
							(short)FLAG(event->controller),
							_user_interface_channel_gameshell_screen,
							window_index,
							c_screen_multiplayer_pause_game::load);
						parameters.load();
					}
				}
			}
			break;
		}
	}
}

static void unhandled_event_mainmenu(s_event_record *event)
{
	switch (event->type)
	{
	case _event_type_button_press:
		switch (event->component)
		{
		case _controller_component_button_y:
			{
				bool allowed =
					online_connection_established() &&
					user_interface_controller_xbox_live_account_signed_in(event->controller) &&
					!user_interface_controller_xbox_live_is_guest_account(event->controller) &&
					!user_interface_active_on_channel_in_any_window(_user_interface_channel_online_menu) &&
					!user_interface_active_on_channel_in_any_window(_user_interface_channel_virtual_keyboard) &&
					!user_interface_active_on_channel_in_any_window(_user_interface_channel_hardware_error) &&
					!user_interface_active_on_channel_in_any_window(_user_interface_channel_game_error) &&
					!user_interface_active_on_channel_in_any_window(_user_interface_channel_gameshell_dialog) &&
					user_interface_matchmaking_get_progress() != _matchmaking_progress_configuring_match &&
					user_interface_matchmaking_get_progress() != _matchmaking_progress_post_match &&
					!user_interface_single_player_level_load_render_magic_in_progress();

				if (allowed)
				{
					user_interface_display_expanded_online_y_menu(event->controller);
				}
			}
			break;
		}
		break;
	}
}

static void user_interface_online_processes_update()
{
	e_online_logon_result logon_result;

	if (online_logon_task_in_progress(&logon_result))
	{
		bool online = logon_result == _online_logon_pending || logon_result == _online_logon_connection_established;
		user_interface_handle_online_logon_result(logon_result, false);

		if (online)
		{
			user_interface_monitor_target_online_player_clan_search_task();
			user_interface_monitor_target_online_player_clan_list_enumeration_task();
		}
	}
}

static void user_interface_monitor_target_online_player_clan_search_task()
{
	if (g_user_interface_globals.clan_search_task != NONE)
	{
		e_online_task_status status = online_task_get_status(g_user_interface_globals.clan_search_task);
		bool const done = status != _online_task_in_progress;

		switch (status)
		{
		case _online_task_partial_results_available:
		case _online_task_complete_success:
			{
				e_online_task_type task_type = online_task_get_type(g_user_interface_globals.clan_search_task);
				long number_of_clans = k_maximum_clans_per_user;
				s_xuid clan_xuids[k_maximum_clans_per_user];

				match_assert(THIS_FILE, 4065, task_type==_online_task_clans_enumerate);

				online_clan_enumerate_for_user(g_user_interface_globals.clan_search_task, &number_of_clans, clan_xuids);

				if (number_of_clans > 0)
				{
					e_controller_index controller = user_interface_controller_get_first_signed_in_controller(_signed_in_controller_option_non_guest);

					if (controller >= _controller0 && controller < k_number_of_controllers)
					{
						online_clan_get_details(g_user_interface_globals.clan_search_task, clan_xuids, &g_user_interface_globals.target_online_player_clan);
						console_printf("target online player has a clan");
						g_user_interface_globals.clan_members_enumerate_task = online_clan_members_get(controller, clan_xuids);
					}
					else
					{
						error(_error_silent, "user_interface_online_processes_update called with no users logged on, maye a forced shutdown?");
					}
				}
				else
				{
					console_printf("target online player does not have a clan");
				}
			}
			break;
		}

		if (done)
		{
			online_task_dispose(g_user_interface_globals.clan_search_task);
			g_user_interface_globals.clan_search_task = NONE;
		}
	}
}

static void user_interface_monitor_target_online_player_clan_list_enumeration_task()
{
	if (g_user_interface_globals.clan_members_enumerate_task != NONE)
	{
		e_online_task_status status = online_task_get_status(g_user_interface_globals.clan_members_enumerate_task);
		bool const done = status != _online_task_in_progress && status != _online_task_partial_results_available;

		switch (status)
		{
		case _online_task_complete_success:
			{
				s_xuid const *xuid = user_interface_get_target_player_xuid(&g_user_interface_globals.target_online_player);
				long member_count = k_maximum_members_per_clan;
				s_xuid members[k_maximum_members_per_clan];

				online_clan_members_enumerate(g_user_interface_globals.clan_members_enumerate_task, &member_count, members);
				online_clan_member_get_details(g_user_interface_globals.clan_members_enumerate_task, xuid, &g_user_interface_globals.target_online_player_clan_member);
			}
			break;
		}

		if (done)
		{
			online_task_dispose(g_user_interface_globals.clan_members_enumerate_task);
			g_user_interface_globals.clan_members_enumerate_task = NONE;
		}
	}
}

static void user_interface_display_expanded_online_y_menu(e_controller_index controller_index)
{
	c_screen_widget_setup_parameters parameters;

	parameters.initialize_with_flags(
		FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
		(short)FLAG(controller_index),
		_user_interface_channel_online_menu,
		_console_window,
		c_screen_online_menu_expanded::load);
	parameters.load();
}

void button_key_type_get_string(e_button_key key_type, c_static_wchar_string<256> *out_string)
{
	s_user_interface_shared_globals const *shared_tag_globals = user_interface_shared_tag_globals_try_and_get();

	struct s_button_key_table_entry
	{
		e_button_key key_type;
		string_id string;
	};

	s_button_key_table_entry const table[k_number_of_button_keys] =
	{
		{ _button_key_none, _string_id_empty_string },
		{ _button_key_a_select_b_back, _string_id_a_select_b_back },
		{ _button_key_a_select_b_cancel, _string_id_a_select_b_cancel },
		{ _button_key_a_enter_b_cancel, _string_id_a_enter_b_cancel },
		{ _button_key_y_xbox_live_players, _string_id_y_xbox_live_players },
		{ _button_key_x_friends_options, _string_id_x_friends_options },
		{ _button_key_x_clan_options, _string_id_x_clan_options },
		{ _button_key_x_recent_players_options, _string_id_x_recent_players_options },
		{ _button_key_x_options, _string_id_x_options },
		{ _button_key_a_select, _string_id_a_select },
		{ _button_key_x_settings_a_select_b_back, _string_id_x_settings_a_select_b_back },
		{ _button_key_x_delete_a_select_b_done, _string_id_x_delete_a_select_b_done },
		{ _button_key_a_accept, _string_id_a_accept },
		{ _button_key_b_cancel, _string_id_b_cancel },
		{ _button_key_y_xbox_live_players_a_select_b_back, _string_id_y_xbox_live_players_a_select_b_back },
		{ _button_key_y_xbox_live_players_a_select_b_cancel, _string_id_y_xbox_live_players_a_select_b_cancel },
		{ _button_key_y_xbox_live_players_a_enter_b_cancel, _string_id_y_xbox_live_players_a_enter_b_cancel },
		{ _button_key_y_xbox_live_players_a_select, _string_id_y_xbox_live_players_a_select },
		{ _button_key_y_xbox_live_players_a_select_b_done, _string_id_y_xbox_live_players_a_select_b_done },
		{ _button_key_y_xbox_live_players_a_accept, _string_id_y_xbox_live_players_a_accept },
		{ _button_key_y_xbox_live_players_b_cancel, _string_id_y_xbox_live_players_b_cancel },
		{ _button_key_x_delete_a_select_b_back, _string_id_x_delete_a_select_b_back },
		{ _button_key_a_ok, _string_id_a_ok },
	};

	if (key_type >= 0 && key_type < k_number_of_button_keys)
	{
		string_id id = table[key_type].string;

		match_assert(THIS_FILE, 4219, table[key_type].key_type == key_type);

		if (shared_tag_globals != NULL && shared_tag_globals->button_key_type_strings.index != NONE)
		{
			string_list_get_normal_string(shared_tag_globals->button_key_type_strings.index, id, out_string);
		}
	}
}

void user_interface_prepare_for_tag_reload()
{
	g_user_interface_globals.gameshell_background_channel.prepare_for_tag_reload();

	for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
	{
		g_user_interface_globals.gameshell_channel[window_index].prepare_for_tag_reload();
		g_user_interface_globals.dialog_channel[window_index].prepare_for_tag_reload();
		g_user_interface_globals.game_error_channel[window_index].prepare_for_tag_reload();

		if (window_index == _console_window)
		{
			g_user_interface_globals.hardware_error_dialog_channel.prepare_for_tag_reload();
			g_user_interface_globals.online_menu_channel.prepare_for_tag_reload();
			g_user_interface_globals.virtual_keyboard_channel.prepare_for_tag_reload();
		}
	}
}

void user_interface_recover_from_tag_load()
{
	g_user_interface_globals.gameshell_background_channel.recover_from_tag_load();

	for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
	{
		g_user_interface_globals.gameshell_channel[window_index].recover_from_tag_load();
		g_user_interface_globals.dialog_channel[window_index].recover_from_tag_load();
		g_user_interface_globals.game_error_channel[window_index].recover_from_tag_load();

		if (window_index == _console_window)
		{
			g_user_interface_globals.hardware_error_dialog_channel.recover_from_tag_load();
			g_user_interface_globals.online_menu_channel.recover_from_tag_load();
			g_user_interface_globals.virtual_keyboard_channel.recover_from_tag_load();
		}
	}
}

static void user_interface_draw_watermarks()
{
}

string_id color_index_to_string_id(c_player_color_index color_index)
{
	string_id result = _string_id_invalid;
	string_id const color_index_to_string_id_table[k_player_color_index_count] =
	{
		_string_id_0, _string_id_1, _string_id_2, _string_id_3,
		_string_id_4, _string_id_5, _string_id_6, _string_id_7,
		_string_id_8, _string_id_9, _string_id_10, _string_id_11,
		_string_id_12, _string_id_13, _string_id_14, _string_id_15,
		_string_id_16, _string_id_17,
	};

	if (color_index != _player_color_none && color_index.in_range())
	{
		result = color_index_to_string_id_table[color_index];
	}

	return result;
}

string_id emblem_index_to_string_id(byte emblem_index)
{
	string_id result = _string_id_invalid;
	string_id const emblem_index_to_string_id_table[k_number_of_foreground_emblems] =
	{
		_string_id_0, _string_id_1, _string_id_2, _string_id_3,
		_string_id_4, _string_id_5, _string_id_6, _string_id_7,
		_string_id_8, _string_id_9, _string_id_10, _string_id_11,
		_string_id_12, _string_id_13, _string_id_14, _string_id_15,
		_string_id_16, _string_id_17, _string_id_18, _string_id_19,
		_string_id_20, _string_id_21, _string_id_22, _string_id_23,
		_string_id_24, _string_id_25, _string_id_26, _string_id_27,
		_string_id_28, _string_id_29, _string_id_30, _string_id_31,
		_string_id_32, _string_id_33, _string_id_34, _string_id_35,
		_string_id_36, _string_id_37, _string_id_38, _string_id_39,
		_string_id_40, _string_id_41, _string_id_42, _string_id_43,
		_string_id_44, _string_id_45, _string_id_46, _string_id_47,
		_string_id_48, _string_id_49, _string_id_50, _string_id_51,
		_string_id_52, _string_id_53, _string_id_54, _string_id_55,
		_string_id_56, _string_id_57, _string_id_58, _string_id_59,
		_string_id_60, _string_id_61, _string_id_62, _string_id_63,
	};

	if (IN_RANGE(emblem_index, 0, k_number_of_foreground_emblems - 1))
	{
		result = emblem_index_to_string_id_table[emblem_index];
	}

	return result;
}

string_id foreground_emblem_index_to_string_id(byte foreground_emblem_index)
{
	string_id result = _string_id_invalid;
	string_id const foreground_emblem_index_to_string_id_table[k_number_of_foreground_emblems] =
	{
		_string_id_foreground0, _string_id_foreground1, _string_id_foreground2, _string_id_foreground3,
		_string_id_foreground4, _string_id_foreground5, _string_id_foreground6, _string_id_foreground7,
		_string_id_foreground8, _string_id_foreground9, _string_id_foreground10, _string_id_foreground11,
		_string_id_foreground12, _string_id_foreground13, _string_id_foreground14, _string_id_foreground15,
		_string_id_foreground16, _string_id_foreground17, _string_id_foreground18, _string_id_foreground19,
		_string_id_foreground20, _string_id_foreground21, _string_id_foreground22, _string_id_foreground23,
		_string_id_foreground24, _string_id_foreground25, _string_id_foreground26, _string_id_foreground27,
		_string_id_foreground28, _string_id_foreground29, _string_id_foreground30, _string_id_foreground31,
		_string_id_foreground32, _string_id_foreground33, _string_id_foreground34, _string_id_foreground35,
		_string_id_foreground36, _string_id_foreground37, _string_id_foreground38, _string_id_foreground39,
		_string_id_foreground40, _string_id_foreground41, _string_id_foreground42, _string_id_foreground43,
		_string_id_foreground44, _string_id_foreground45, _string_id_foreground46, _string_id_foreground47,
		_string_id_foreground48, _string_id_foreground49, _string_id_foreground50, _string_id_foreground51,
		_string_id_foreground52, _string_id_foreground53, _string_id_foreground54, _string_id_foreground55,
		_string_id_foreground56, _string_id_foreground57, _string_id_foreground58, _string_id_foreground59,
		_string_id_foreground60, _string_id_foreground61, _string_id_foreground62, _string_id_foreground63,
	};

	if (IN_RANGE(foreground_emblem_index, 0, k_number_of_foreground_emblems - 1))
	{
		result = foreground_emblem_index_to_string_id_table[foreground_emblem_index];
	}

	return result;
}

string_id background_emblem_index_to_string_id(byte background_emblem_index)
{
	string_id result = _string_id_invalid;
	string_id const background_emblem_index_to_string_id_table[k_number_of_background_emblems] =
	{
		_string_id_background0, _string_id_background1, _string_id_background2, _string_id_background3,
		_string_id_background4, _string_id_background5, _string_id_background6, _string_id_background7,
		_string_id_background8, _string_id_background9, _string_id_background10, _string_id_background11,
		_string_id_background12, _string_id_background13, _string_id_background14, _string_id_background15,
		_string_id_background16, _string_id_background17, _string_id_background18, _string_id_background19,
		_string_id_background20, _string_id_background21, _string_id_background22, _string_id_background23,
		_string_id_background24, _string_id_background25, _string_id_background26, _string_id_background27,
		_string_id_background28, _string_id_background29, _string_id_background30, _string_id_background31,
	};

	/* the original compares with the number of foreground emblems */
	if (IN_RANGE(background_emblem_index, 0, k_number_of_foreground_emblems - 1))
	{
		result = background_emblem_index_to_string_id_table[background_emblem_index];
	}

	return result;
}

long player_skill_level_to_rank_index(long skill_level)
{
	long rank_index = NONE;
	s_user_interface_shared_globals const *shared_globals = user_interface_shared_tag_globals_try_and_get();

	if (shared_globals != NULL)
	{
		for (long i = 0, count = shared_globals->skill_level_ranks.count; i < count; i++)
		{
			s_skill_level_rank_definition const *rank =
				TAG_BLOCK_GET_ELEMENT(&shared_globals->skill_level_ranks, i, s_skill_level_rank_definition);

			if (IN_RANGE(skill_level, rank->minimum_skill_level, rank->maximum_skill_level))
			{
				rank_index = i;
				break;
			}
		}
	}

	return rank_index;
}

c_screen_widget_setup_parameters::c_screen_widget_setup_parameters()
{
	m_unknownC = 0;
}

c_screen_widget *load_console_dialog(short controller_mask, c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *))
{
	c_screen_widget_setup_parameters parameters;

	parameters.initialize(controller_mask, _user_interface_channel_gameshell_dialog, _console_window, load_function);
	c_screen_widget *screen = parameters.load();

	return screen;
}

c_screen_widget *load_console_screen(short controller_mask, c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *))
{
	c_screen_widget_setup_parameters parameters;

	parameters.initialize(controller_mask, _user_interface_channel_gameshell_screen, _console_window, load_function);
	c_screen_widget *screen = parameters.load();

	return screen;
}

void c_screen_widget_setup_parameters::initialize(short controller_mask, e_user_interface_channel channel, e_window_index window_index, c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *))
{
	initialize_full(0, controller_mask, channel, window_index, NULL, load_function);
}

void c_screen_widget_setup_parameters::initialize_with_flags(short flags, short controller_mask, e_user_interface_channel channel, e_window_index window_index, c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *))
{
	initialize_full(flags, controller_mask, channel, window_index, NULL, load_function);
}

void c_screen_widget_setup_parameters::initialize_full(short flags, short controller_mask, e_user_interface_channel channel, e_window_index window_index, s_screen_widget_state *state, c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *))
{
	m_flags = flags;
	m_controller_mask = controller_mask;
	m_channel = channel;
	m_window_index = window_index;

	if (state != NULL)
	{
		/* the original has source and destination the wrong way round */
		csmemcpy(state, &m_state, sizeof(m_state));
	}
	else
	{
		csmemset(&m_state, NONE, sizeof(m_state));
	}

	m_load_function = load_function;
}

c_screen_widget *c_screen_widget_setup_parameters::load()
{
	c_screen_widget *screen = m_load_function(this);
	return screen;
}

void user_interface_set_time(_SYSTEMTIME const &time)
{
	g_user_interface_globals.system_time = time;
}

word user_interface_get_hour()
{
	return g_user_interface_globals.system_time.wHour;
}

word user_interface_get_minute()
{
	return g_user_interface_globals.system_time.wMinute;
}

word user_interface_get_day()
{
	return g_user_interface_globals.system_time.wDay;
}

word user_interface_get_month()
{
	return g_user_interface_globals.system_time.wMonth;
}

word user_interface_get_year()
{
	return g_user_interface_globals.system_time.wYear;
}

long controller_mask_from_controller(e_controller_index controller_index)
{
	long controller_mask = NONE;

	if (controller_index >= _controller0 && controller_index <= _controller3)
	{
		controller_mask = FLAG(controller_index);
	}

	return controller_mask;
}

void sign_out_all_controllers_to_play_non_live_game()
{
	online_logout();
}

char const *user_interface_get_error_string(e_ui_error error_code)
{
	char const *result = "";

	struct s_ui_error_table_entry
	{
		e_ui_error error_code;
		char const *string;
	};

	s_ui_error_table_entry const table[k_ui_error_count] =
	{
		{ _ui_error_unknown, "_ui_error_unknown" },
		{ _ui_error_generic, "_ui_error_generic" },
		{ _ui_error_generic_networking, "_ui_error_generic_networking" },
		{ _ui_error_system_link_generic_join_failure, "_ui_error_system_link_generic_join_failure" },
		{ _ui_error_system_link_no_network_connection, "_ui_error_system_link_no_network_connection" },
		{ _ui_error_system_link_connection_lost, "_ui_error_system_link_connection_lost" },
		{ _ui_error_network_game_oos, "_ui_error_network_game_oos" },
		{ _ui_error_xbox_live_sign_out_confirmation, "_ui_error_xbox_live_sign_out_confirmation" },
		{ _ui_error_confirm_revert_to_last_save, "_ui_error_confirm_revert_to_last_save" },
		{ _ui_error_confirm_quit_without_save, "_ui_error_confirm_quit_without_save" },
		{ _ui_error_confirm_delete_player_profile, "_ui_error_confirm_delete_player_profile" },
		{ _ui_error_confirm_delete_variant, "_ui_error_confirm_delete_variant" },
		{ _ui_error_player_profile_creation_failed, "_ui_error_player_profile_creation_failed" },
		{ _ui_error_variant_profile_creation_failed, "_ui_error_variant_profile_creation_failed" },
		{ _ui_error_playlist_creation_failed, "_ui_error_playlist_creation_failed" },
		{ _ui_error_core_file_load_failed, "_ui_error_core_file_load_failed" },
		{ _ui_error_mu_removed_during_player_profile_save, "_ui_error_mu_removed_during_player_profile_save" },
		{ _ui_error_mu_removed_during_variant_save, "_ui_error_mu_removed_during_variant_save" },
		{ _ui_error_mu_removed_during_playlist_save, "_ui_error_mu_removed_during_playlist_save" },
		{ _ui_error_message_saving_to_mu, "_ui_error_message_saving_to_mu" },
		{ _ui_error_message_saving_file, "_ui_error_message_saving_file" },
		{ _ui_error_message_creating_player_profile, "_ui_error_message_creating_player_profile" },
		{ _ui_error_message_creating_variant_profile, "_ui_error_message_creating_variant_profile" },
		{ _ui_error_message_saving_checkpoint, "_ui_error_message_saving_checkpoint" },
		{ _ui_error_failed_to_load_player_profile, "_ui_error_failed_to_load_player_profile" },
		{ _ui_error_failed_to_load_variant, "_ui_error_failed_to_load_variant" },
		{ _ui_error_failed_to_load_playlist, "_ui_error_failed_to_load_playlist" },
		{ _ui_error_failed_to_load_save_game, "_ui_error_failed_to_load_save_game" },
		{ _ui_error_controller1_removed, "_ui_error_controller1_removed" },
		{ _ui_error_controller2_removed, "_ui_error_controller2_removed" },
		{ _ui_error_controller3_removed, "_ui_error_controller3_removed" },
		{ _ui_error_controller4_removed, "_ui_error_controller4_removed" },
		{ _ui_error_need_more_free_blocks_to_save, "_ui_error_need_more_free_blocks_to_save" },
		{ _ui_error_maximum_saved_game_files_already_exist, "_ui_error_maximum_saved_game_files_already_exist" },
		{ _ui_error_dirty_disk, "_ui_error_dirty_disk" },
		{ _ui_error_xblive_cannot_access_service, "_ui_error_xblive_cannot_access_service" },
		{ _ui_error_xblive_title_update_required, "_ui_error_xblive_title_update_required" },
		{ _ui_error_xblive_servers_too_busy, "_ui_error_xblive_servers_too_busy" },
		{ _ui_error_xblive_duplicate_logon, "_ui_error_xblive_duplicate_logon" },
		{ _ui_error_xblive_account_management_required, "_ui_error_xblive_account_management_required" },
		{ _ui_error_warning_xblive_recommended_messages_available, "_ui_error_warning_xblive_recommended_messages_available" },
		{ _ui_error_xblive_invalid_match_session, "_ui_error_xblive_invalid_match_session" },
		{ _ui_error_warning_xblive_poor_network_performance, "_ui_error_warning_xblive_poor_network_performance" },
		{ _ui_error_not_enough_open_slots_to_join_match_session, "_ui_error_not_enough_open_slots_to_join_match_session" },
		{ _ui_error_xblive_corrupt_download_content, "_ui_error_xblive_corrupt_download_content" },
		{ _ui_error_confirm_xblive_corrupt_saved_game_file_removal, "_ui_error_confirm_xblive_corrupt_saved_game_file_removal" },
		{ _ui_error_xblive_invalid_user_account, "_ui_error_xblive_invalid_user_account" },
		{ _ui_error_confirm_boot_clan_member, "_ui_error_confirm_boot_clan_member" },
		{ _ui_error_confirm_controller_sign_out, "_ui_error_confirm_controller_sign_out" },
		{ _ui_error_beta_xblive_service_qos_report, "_ui_error_beta_xblive_service_qos_report" },
		{ _ui_error_beta_feature_disabled, "_ui_error_beta_feature_disabled" },
		{ _ui_error_beta_network_connection_required, "_ui_error_beta_network_connection_required" },
		{ _ui_error_confirm_friend_removal, "_ui_error_confirm_friend_removal" },
		{ _ui_error_confirm_boot_to_dash, "_ui_error_confirm_boot_to_dash" },
		{ _ui_error_confirm_launch_xdemos, "_ui_error_confirm_launch_xdemos" },
		{ _ui_error_confirm_exit_game_session, "_ui_error_confirm_exit_game_session" },
		{ _ui_error_xblive_connection_to_xbox_live_lost, "_ui_error_xblive_connection_to_xbox_live_lost" },
		{ _ui_error_xblive_message_send_failure, "_ui_error_xblive_message_send_failure" },
		{ _ui_error_network_link_lost, "_ui_error_network_link_lost" },
		{ _ui_error_network_link_required, "_ui_error_network_link_required" },
		{ _ui_error_xblive_invalid_passcode, "_ui_error_xblive_invalid_passcode" },
		{ _ui_error_join_aborted, "_ui_error_join_aborted" },
		{ _ui_error_join_session_not_found, "_ui_error_join_session_not_found" },
		{ _ui_error_join_qos_failure, "_ui_error_join_qos_failure" },
		{ _ui_error_join_data_decode_failure, "_ui_error_join_data_decode_failure" },
		{ _ui_error_join_game_full, "_ui_error_join_game_full" },
		{ _ui_error_join_game_closed, "_ui_error_join_game_closed" },
		{ _ui_error_join_version_mismatch, "_ui_error_join_version_mismatch" },
		{ _ui_error_join_failed_unknown_reason, "_ui_error_join_failed_unknown_reason" },
		{ _ui_error_join_failed_friend_in_matchmade_game, "_ui_error_join_failed_friend_in_matchmade_game" },
		{ _ui_error_player_profile_name_must_be_unique, "_ui_error_player_profile_name_must_be_unique" },
		{ _ui_error_variant_name_must_be_unique, "_ui_error_variant_name_must_be_unique" },
		{ _ui_error_playlist_name_must_be_unique, "_ui_error_playlist_name_must_be_unique" },
		{ _ui_error_saved_film_name_must_be_unique, "_ui_error_saved_film_name_must_be_unique" },
		{ _ui_error_no_free_slots_player_profile, "_ui_error_no_free_slots_player_profile" },
		{ _ui_error_no_free_slots_variant, "_ui_error_no_free_slots_variant" },
		{ _ui_error_no_free_slots_playlist, "_ui_error_no_free_slots_playlist" },
		{ _ui_error_no_free_slots_saved_film, "_ui_error_no_free_slots_saved_film" },
		{ _ui_error_need_more_space_for_player_profile, "_ui_error_need_more_space_for_player_profile" },
		{ _ui_error_need_more_space_for_variant, "_ui_error_need_more_space_for_variant" },
		{ _ui_error_need_more_space_for_playlist, "_ui_error_need_more_space_for_playlist" },
		{ _ui_error_need_more_space_for_saved_film, "_ui_error_need_more_space_for_saved_film" },
		{ _ui_error_cannot_set_privileges_on_member_whose_data_not_known, "_ui_error_cannot_set_privileges_on_member_whose_data_not_known" },
		{ _ui_error_cant_delete_default_profile, "_ui_error_cant_delete_default_profile" },
		{ _ui_error_cant_delete_default_variant, "_ui_error_cant_delete_default_variant" },
		{ _ui_error_cant_delete_default_playlist, "_ui_error_cant_delete_default_playlist" },
		{ _ui_error_cant_delete_default_saved_film, "_ui_error_cant_delete_default_saved_film" },
		{ _ui_error_cant_delete_profile_in_use, "_ui_error_cant_delete_profile_in_use" },
		{ _ui_error_player_profile_name_must_have_alphanumeric_characters, "_ui_error_player_profile_name_must_have_alphanumeric_characters" },
		{ _ui_error_variant_name_must_have_alphanumeric_characters, "_ui_error_variant_name_must_have_alphanumeric_characters" },
		{ _ui_error_playlist_name_must_have_alphanumeric_characters, "_ui_error_playlist_name_must_have_alphanumeric_characters" },
		{ _ui_error_saved_film_name_must_have_alphanumeric_characters, "_ui_error_saved_film_name_must_have_alphanumeric_characters" },
		{ _ui_error_teams_not_a_member, "_ui_error_teams_not_a_member" },
		{ _ui_error_teams_insufficient_privileges, "_ui_error_teams_insufficient_privileges" },
		{ _ui_error_teams_server_busy, "_ui_error_teams_server_busy" },
		{ _ui_error_teams_team_full, "_ui_error_teams_team_full" },
		{ _ui_error_teams_member_pending, "_ui_error_teams_member_pending" },
		{ _ui_error_teams_too_many_requests, "_ui_error_teams_too_many_requests" },
		{ _ui_error_teams_user_already_exists, "_ui_error_teams_user_already_exists" },
		{ _ui_error_teams_user_not_found, "_ui_error_teams_user_not_found" },
		{ _ui_error_teams_user_teams_full, "_ui_error_teams_user_teams_full" },
		{ _ui_error_teams_no_task, "_ui_error_teams_no_task" },
		{ _ui_error_teams_too_many_teams, "_ui_error_teams_too_many_teams" },
		{ _ui_error_teams_team_already_exists, "_ui_error_teams_team_already_exists" },
		{ _ui_error_teams_team_not_found, "_ui_error_teams_team_not_found" },
		{ _ui_error_teams_name_contains_bad_words, "_ui_error_teams_name_contains_bad_words" },
		{ _ui_error_teams_description_contains_bad_words, "_ui_error_teams_description_contains_bad_words" },
		{ _ui_error_teams_motto_contains_bad_words, "_ui_error_teams_motto_contains_bad_words" },
		{ _ui_error_teams_url_contains_bad_words, "_ui_error_teams_url_contains_bad_words" },
		{ _ui_error_teams_no_admin, "_ui_error_teams_no_admin" },
		{ _ui_error_teams_cannot_set_privileges_on_member_whose_data_not_known, "_ui_error_teams_cannot_set_privileges_on_member_whose_data_not_known" },
		{ _ui_error_live_unknown, "_ui_error_live_unknown" },
		{ _ui_error_confirm_delete_profile, "_ui_error_confirm_delete_profile" },
		{ _ui_error_confirm_delete_playlist, "_ui_error_confirm_delete_playlist" },
		{ _ui_error_confirm_delete_saved_film, "_ui_error_confirm_delete_saved_film" },
		{ _ui_error_confirm_live_sign_out, "_ui_error_confirm_live_sign_out" },
		{ _ui_error_confirm_confirm_friend_removal, "_ui_error_confirm_confirm_friend_removal" },
		{ _ui_error_confirm_promotion_to_superuser, "_ui_error_confirm_promotion_to_superuser" },
		{ _ui_error_warn_no_more_clan_superusers, "_ui_error_warn_no_more_clan_superusers" },
		{ _ui_error_confirm_corrupt_profile, "_ui_error_confirm_corrupt_profile" },
		{ _ui_error_confirm_xbox_live_sign_out, "_ui_error_confirm_xbox_live_sign_out" },
		{ _ui_error_confirm_corrupt_game_variant, "_ui_error_confirm_corrupt_game_variant" },
		{ _ui_error_confirm_leave_clan, "_ui_error_confirm_leave_clan" },
		{ _ui_error_confirm_corrupt_playlist, "_ui_error_confirm_corrupt_playlist" },
		{ _ui_error_cant_join_gameinvite_without_signon, "_ui_error_cant_join_gameinvite_without_signon" },
		{ _ui_confirm_proceed_to_crossgame_invite, "_ui_confirm_proceed_to_crossgame_invite" },
		{ _ui_confirm_decline_crossgame_invite, "_ui_confirm_decline_crossgame_invite" },
		{ _ui_warn_insert_cd_for_crossgame_invite, "_ui_warn_insert_cd_for_crossgame_invite" },
		{ _ui_error_need_more_space_for_saved_game, "_ui_error_need_more_space_for_saved_game" },
		{ _ui_error_saved_game_cannot_be_loaded, "_ui_error_saved_game_cannot_be_loaded" },
		{ _ui_error_confirm_controller_signout_with_guests, "_ui_error_confirm_controller_signout_with_guests" },
		{ _ui_error_warning_party_closed, "_ui_error_warning_party_closed" },
		{ _ui_error_warning_party_required, "_ui_error_warning_party_required" },
		{ _ui_error_warning_party_full, "_ui_error_warning_party_full" },
		{ _ui_error_warning_player_in_mm_game, "_ui_error_warning_player_in_mm_game" },
		{ _ui_error_xblive_failed_to_sign_in, "_ui_error_xblive_failed_to_sign_in" },
		{ _ui_error_cant_sign_out_master_with_guests, "_ui_error_cant_sign_out_master_with_guests" },
		{ _ui_error_this_dot_command_is_obsolete, "_ui_error_this_dot_command_is_obsolete" },
		{ _ui_error_this_has_not_been_unlocked, "_ui_error_this_has_not_been_unlocked" },
		{ _ui_error_confirm_leave_lobby, "_ui_error_confirm_leave_lobby" },
		{ _ui_error_confirm_party_leader_leave_matchmaking, "_ui_error_confirm_party_leader_leave_matchmaking" },
		{ _ui_error_confirm_single_box_leave_matchmaking, "_ui_error_confirm_single_box_leave_matchmaking" },
		{ _ui_error_clan_name_not_valid, "_ui_error_clan_name_not_valid" },
		{ _ui_error_player_list_full, "_ui_error_player_list_full" },
		{ _ui_error_recipient_has_blocked_you, "_ui_error_recipient_has_blocked_you" },
		{ _ui_error_friend_pending, "_ui_error_friend_pending" },
		{ _ui_error_too_many_requests, "_ui_error_too_many_requests" },
		{ _ui_error_player_already_in_list, "_ui_error_player_already_in_list" },
		{ _ui_error_gamertag_not_found, "_ui_error_gamertag_not_found" },
		{ _ui_error_cannot_message_self, "_ui_error_cannot_message_self" },
		{ _ui_error_warning_last_overlord_cant_leave_clan, "_ui_error_warning_last_overlord_cant_leave_clan" },
		{ _ui_error_confirm_boot_player, "_ui_error_confirm_boot_player" },
		{ _ui_error_confirm_party_member_leave_pcr, "_ui_error_confirm_party_member_leave_pcr" },
		{ _ui_error_cannot_sign_in_during_countdown, "_ui_error_cannot_sign_in_during_countdown" },
		{ _ui_error_xblive_invalid_user, "_ui_error_xblive_invalid_user" },
		{ _ui_error_xblive_user_not_authorized, "_ui_error_xblive_user_not_authorized" },
		{ _ui_error_OBSOLETE, "_ui_error_OBSOLETE" },
		{ _ui_error_OBSOLETE2, "_ui_error_OBSOLETE2" },
		{ _ui_error_xblive_banned_xbox, "_ui_error_xblive_banned_xbox" },
		{ _ui_error_xblive_banned_user, "_ui_error_xblive_banned_user" },
		{ _ui_error_xblive_banned_title, "_ui_error_xblive_banned_title" },
		{ _ui_error_confirm_exit_game_session_leader, "_ui_error_confirm_exit_game_session_leader" },
		{ _ui_error_message_objectionable_content, "_ui_error_message_objectionable_content" },
		{ _ui_error_confirm_enter_downloader, "_ui_error_confirm_enter_downloader" },
		{ _ui_error_confirm_block_user, "_ui_error_confirm_block_user" },
		{ _ui_error_confirm_negative_feedback, "_ui_error_confirm_negative_feedback" },
		{ _ui_error_confirm_change_clan_member_level, "_ui_error_confirm_change_clan_member_level" },
		{ _ui_error_blank_gamertag, "_ui_error_blank_gamertag" },
		{ _ui_error_confirm_save_and_exit_campaign, "_ui_error_confirm_save_and_exit_campaign" },
		{ _ui_error_cant_join_during_matchmaking, "_ui_error_cant_join_during_matchmaking" },
		{ _ui_error_confirm_restart_level, "_ui_error_confirm_restart_level" },
		{ _ui_error_matchmaking_failure_generic, "_ui_error_matchmaking_failure_generic" },
		{ _ui_error_matchmaking_failure_missing_content, "_ui_error_matchmaking_failure_missing_content" },
		{ _ui_error_matchmaking_failure_aborted, "_ui_error_matchmaking_failure_aborted" },
		{ _ui_error_matchmaking_failure_membership_changed, "_ui_error_matchmaking_failure_membership_changed" },
		{ _ui_error_confirm_end_game_session, "_ui_error_confirm_end_game_session" },
		{ _ui_error_confirm_exit_game_session_only_player, "_ui_error_confirm_exit_game_session_only_player" },
		{ _ui_error_confirm_exit_game_session_xbox_live_ranked_leader, "_ui_error_confirm_exit_game_session_xbox_live_ranked_leader" },
		{ _ui_error_confirm_exit_game_session_xbox_live_ranked, "_ui_error_confirm_exit_game_session_xbox_live_ranked" },
		{ _ui_error_confirm_exit_game_session_xbox_live_leader, "_ui_error_confirm_exit_game_session_xbox_live_leader" },
		{ _ui_error_confirm_exit_game_session_xbox_live_only_player, "_ui_error_confirm_exit_game_session_xbox_live_only_player" },
		{ _ui_error_confirm_exit_game_session_xbox_live, "_ui_error_confirm_exit_game_session_xbox_live" },
		{ _ui_error_recipient_list_full, "_ui_error_recipient_list_full" },
		{ _ui_error_confirm_exit_campaign, "_ui_error_confirm_exit_campaign" },
		{ _ui_error_xblive_connection_to_xbox_live_lost_save_and_quit, "_ui_error_xblive_connection_to_xbox_live_lost_save_and_quit" },
		{ _ui_error_booted_from_session, "_ui_error_booted_from_session" },
		{ _ui_error_confirm_exit_game_session_xbox_live_guest, "_ui_error_confirm_exit_game_session_xbox_live_guest" },
		{ _ui_error_confirm_exit_game_session_xbox_live_ranked_only_player, "_ui_error_confirm_exit_game_session_xbox_live_ranked_only_player" },
		{ _ui_error_confirm_exit_game_session_xbox_live_unranked_only_player, "_ui_error_confirm_exit_game_session_xbox_live_unranked_only_player" },
		{ _ui_error_confirm_exit_game_session_xbox_live_unranked_leader, "_ui_error_confirm_exit_game_session_xbox_live_unranked_leader" },
		{ _ui_error_confirm_exit_game_session_xbox_live_unranked, "_ui_error_confirm_exit_game_session_xbox_live_unranked" },
		{ _ui_error_cant_join_friend_while_in_matchmade_game, "_ui_error_cant_join_friend_while_in_matchmade_game" },
	};

	if (error_code >= 0 && error_code < k_ui_error_count)
	{
		match_assert(THIS_FILE, 5197, table[error_code].error_code == error_code);
		result = table[error_code].string;
	}

	return result;
}

static void user_interface_build_default_variants(s_multiplayer_variant_settings_interface_definition const *multiplayer_variant_settings)
{
	match_assert(THIS_FILE, 5208, multiplayer_variant_settings);

	for (long i = 0; i < multiplayer_variant_settings->default_variants.count; i++)
	{
		s_default_variant_definition const *variant_definition =
			TAG_BLOCK_GET_ELEMENT(&multiplayer_variant_settings->default_variants, i, s_default_variant_definition);

		if (variant_definition->variant_type.in_range())
		{
			s_game_variant default_variant;

			user_interface_create_new_variant(&default_variant, saved_game_file_type_from_game_variant_type(variant_definition->variant_type));

			c_static_wchar_string<256> variant_name;
			string_list_get_normal_string(multiplayer_variant_settings->default_variant_strings.index, variant_definition->name, &variant_name);
			ustrnzcpy(default_variant.name, variant_name, k_game_variant_name_length);

			if (IN_RANGE(variant_definition->description_index, 0, 100))
			{
				default_variant.description_index = variant_definition->description_index;
			}

			for (long j = 0; j < variant_definition->parameter_overrides.count; j++)
			{
				s_default_variant_setting const *override =
					TAG_BLOCK_GET_ELEMENT(&variant_definition->parameter_overrides, j, s_default_variant_setting);

				set_variant_parameter_value_from_text_value_pair_value(&default_variant, override->parameter, override->value);
			}

			if (game_engine_variant_validate(&default_variant))
			{
				saved_game_files_add_default_game_variant(&default_variant);
			}
		}
	}

	{
		s_file_reference variants_directory;
		c_file_finder variant_finder(0, file_reference_create_from_path(&variants_directory, "test\\variants", true));
		s_file_reference file;

		while (variant_finder.next(&file, NULL))
		{
			s_game_variant variant;

			if (file_read_into_buffer(&file, &variant, sizeof(variant)) && game_engine_variant_validate(&variant))
			{
				saved_game_files_add_default_game_variant(&variant);
			}
		}
	}
}

void user_interface_save_pending_changes_blocking()
{
	user_interface_controller_save_pending_player_profile_changes_blocking();
}

void user_interface_save_progress()
{
	c_user_interface_storage_work_pool *work_pool = user_interface_storage_work_pool_create();
	match_assert(THIS_FILE, 5278, work_pool);

	if (game_state_can_save_to_persistent_storage())
	{
		s_saved_game_io_completion *persistent_storage_completion = user_interface_storage_allocate_io_completion(work_pool);
		match_assert(THIS_FILE, 5284, persistent_storage_completion);

		game_state_save_to_persistent_storage_nonblocking(persistent_storage_completion);
	}

	user_interface_controller_save_pending_player_profile_changes_nonblocking(work_pool);
	user_interface_storage_block_input_on_work_pool_completion(work_pool, true);
}

unsigned long user_interface_milliseconds_at_last_event()
{
	return g_user_interface_globals.milliseconds_at_last_event;
}

long user_interface_get_main_menu_music_fade_time_milliseconds()
{
	return g_user_interface_globals.main_menu_music.get_music_fade_time_milliseconds();
}

static void join_friend_now_if_nescessary()
{
	e_join_at_next_map_launch mode = g_user_interface_globals.join_at_next_map_launch;

	if (mode != _join_at_next_map_launch_none)
	{
		if (online_connection_established())
		{
			e_controller_index controller = user_interface_controller_get_first_signed_in_controller(_signed_in_controller_option_any);

			if (controller != k_no_controller)
			{
				if (mode == _join_at_next_map_launch_ask)
				{
					join_squad_of_target_online_user(controller);
				}
				else if (mode == _join_at_next_map_launch_bring_squad)
				{
					join_squad_of_target_online_user_from_state(controller, _join_friend_game_session_state_bring_party);
				}
				else
				{
					join_squad_of_target_online_user_from_state(controller, _join_friend_game_session_state_delegate_then_join);
				}
			}
			else
			{
				error(_error_silent, "joining friend's squad failed, because no controllers are signed in");
			}
		}
		else
		{
			error(_error_silent, "joining friend's squad failed, because there is no online connection");
		}

		g_user_interface_globals.join_at_next_map_launch = _join_at_next_map_launch_none;
	}
}

static bool is_y_menu_allowed(e_controller_index controller_index)
{
	bool allowed = true;

	allowed = allowed && online_connection_established();
	allowed = allowed && user_interface_controller_xbox_live_account_signed_in(controller_index);
	allowed = allowed && !user_interface_controller_xbox_live_is_guest_account(controller_index);
	allowed = allowed && !user_interface_active_on_channel_in_any_window(_user_interface_channel_online_menu);
	allowed = allowed && !user_interface_active_on_channel_in_any_window(_user_interface_channel_virtual_keyboard);
	allowed = allowed && !user_interface_active_on_channel_in_any_window(_user_interface_channel_hardware_error);
	allowed = allowed && !user_interface_active_on_channel_in_any_window(_user_interface_channel_game_error);
	allowed = allowed && !user_interface_active_on_channel_in_any_window(_user_interface_channel_gameshell_dialog);
	allowed = allowed && user_interface_active_on_channel_in_any_window(_user_interface_channel_gameshell_screen);
	allowed = allowed && user_interface_being_driven_by_controller(controller_index);

	return allowed;
}

void user_interface_dispose_screen_on_channel(e_user_interface_channel channel_type, e_window_index window_index, e_screen_id screen_id)
{
	c_user_interface_channel *channel = user_interface_get_channel(channel_type, window_index);

	if (channel != NULL)
	{
		c_screen_widget *screen = channel->get_active_screen();

		if (screen != NULL && screen->get_id() == screen_id)
		{
			channel->transition_out();
		}
	}
}

void user_interface_dispose_all_active_ui()
{
	g_user_interface_globals.gameshell_background_channel.dispose();

	for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
	{
		g_user_interface_globals.gameshell_channel[window_index].dispose();
		g_user_interface_globals.dialog_channel[window_index].dispose();
		g_user_interface_globals.game_error_channel[window_index].dispose();

		if (window_index == _console_window)
		{
			g_user_interface_globals.hardware_error_dialog_channel.dispose();
			g_user_interface_globals.online_menu_channel.dispose();
			g_user_interface_globals.virtual_keyboard_channel.dispose();
		}
	}
}

void user_interface_dispose_all_active_ui_except_gameshell_and_game_error()
{
	g_user_interface_globals.gameshell_background_channel.dispose();

	for (long window_index = 0; window_index < k_number_of_render_windows; window_index++)
	{
		g_user_interface_globals.dialog_channel[window_index].dispose();

		if (window_index == _console_window)
		{
			g_user_interface_globals.hardware_error_dialog_channel.dispose();
			g_user_interface_globals.online_menu_channel.dispose();
			g_user_interface_globals.virtual_keyboard_channel.dispose();
		}
	}
}

void user_interface_set_bad_download_flag(bool bad_download)
{
	g_user_interface_globals.bad_download_flag = bad_download;
}

bool user_interface_get_bad_download_flag()
{
	return g_user_interface_globals.bad_download_flag;
}

bool user_interface_main_menu_music_done_fading_out()
{
	return g_user_interface_globals.main_menu_music.music_done_fading_out();
}

real user_interface_main_menu_music_fade_out_progress()
{
	real progress = g_user_interface_globals.main_menu_music.fade_out_progress();
	return progress;
}

bool user_interface_should_render_fancy()
{
	bool render_fancy = false;

	if (game_in_progress() && game_is_ui_shell())
	{
		e_screen_id screen_id = user_interface_get_current_driving_screen();
		render_fancy = screen_id == _screen_main_menu || screen_id == _screen_press_start_introduction;
	}

	return render_fancy;
}

bool user_interface_should_render_at_origin()
{
	return !user_interface_should_render_fancy() &&
		user_interface_milliseconds() - g_user_interface_globals.last_fancy_render_milliseconds >= k_user_interface_render_fancy_timeout_milliseconds;
}
