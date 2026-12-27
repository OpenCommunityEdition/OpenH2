#include "mcc/vista.h"

/*
USER_INTERFACE.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cache/tnp_cache_engine.h"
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
#include "input/input_xbox.h"
#include "interface/attract_mode.h"
#include "interface/damaged_media.h"
#include "interface/error_dialog_channel.h"
#include "interface/gameshell_background_channel.h"
#include "interface/gameshell_channel.h"
#include "interface/interface.h"
#include "interface/screens/screen_bungie_news.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_esrb_warning.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_mp_alpha_legal_warning.h"
#include "interface/screens/screen_multiplayer_start_menu.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_pause_game.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/screens/screen_press_start_introduction.h"
#include "interface/screens/screen_xbox_live_task_progress_dialog.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_guide.h"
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
#include "interface/user_interface_text_chat_receiver.h"
#include "interface/user_interface_text_chat_sender.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/main_game.h"
#include "main/main.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_favorites.h"
#include "saved_games/game_state.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "shell/halo_guid.h"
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
#include "ime/ime_interface.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface.cpp"

enum
{
	k_maximum_deferred_screen_disposals = 35,

};

/* ---------- types */

struct s_skill_level_rank_definition
{
	short minimum_skill_level;
	short maximum_skill_level;
};

class c_dialog_channel : public c_channel_with_history
{
public:
	c_dialog_channel()
	{
		m_transition_out_when_empty = true;
	}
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
	c_dialog_channel dialog_history_channel[k_number_of_render_windows];
	c_hardware_error_dialog_channel hardware_error_dialog_channel;
	byte unknown948[8];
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
	s_halo_guid selected_campaign_id;
	s_halo_guid selected_campaign_map_id;
	long selected_campaign_difficulty;
	bool reload_from_persistent_storage;
	bool bungie_news_active;
	SYSTEMTIME system_time;
	c_user_interface_main_menu_music main_menu_music;
	dword last_fancy_render_milliseconds;
	bool xbox_live_lobby;
	c_user_interface_text_chat_sender text_chat_sender;
	c_user_interface_text_chat_receiver text_chat_receiver;
};

/* ---------- prototypes */

e_campaign_id campaign_id_from_guid(s_halo_guid const &campaign);
long legacy_map_id_from_guid(s_halo_guid const &map);

bool user_interface_update_mouse_focus(void);
c_user_interface_channel *user_interface_get_channel(e_user_interface_channel channel_type, e_window_index window_index);
c_user_interface_channel *user_interface_get_event_channel(long preferred_window);
long user_interface_locate_tag_internal(e_screen_id screen_id);
void user_interface_dispose_virtual_keyboard();

/* ---------- globals */

static e_screen_id g_last_missing_screen_id = _screen_none;
static c_user_interface_guide g_user_interface_guide;
static s_user_interface_globals g_user_interface_globals;
static unsigned __int64 g_changed_favorite; /* the name is ours */
/* ---------- code */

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

bool user_interface_process_one_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 806, event != NULL);

	if (bink_playback_active())
	{
		unhandled_event(event);
	}
	else
	{
		e_window_index window_index = _console_window;

		while (true)
		{
			c_user_interface_channel *channel = user_interface_get_event_channel(window_index);

			if (channel != NULL)
			{
				handled = channel->process_one_event(event);
			}

			if (handled)
			{
				break;
			}

			if (window_index == _console_window)
			{
				window_index = user_interface_controller_get_player_specific_render_window(event->controller);

				if (window_index != k_no_window)
				{
					continue;
				}
			}

			unhandled_event(event);
			break;
		}
	}

	g_user_interface_globals.milliseconds_at_last_event = user_interface_milliseconds();

	return handled;
}

void user_interface_get_mouse_focus_state(bool *has_focused_widget, bool *cursor_on_focused_widget)
{
	c_user_interface_channel *channel = user_interface_get_event_channel(_console_window);

	if (channel == NULL)
	{
		e_window_index window_index = user_interface_controller_get_player_specific_render_window(_controller0);

		if (window_index != k_no_window)
		{
			channel = user_interface_get_event_channel(window_index);
		}
	}

	if (channel != NULL)
	{
		c_user_interface_widget *widget = channel->get_focused_widget(_user_interface_focus_mouse);

		if (widget != NULL)
		{
			point2d cursor_position;

			user_interface_get_cursor_position(&cursor_position);
			*has_focused_widget = true;
			*cursor_on_focused_widget = widget->mouse_can_focus_at_point(&cursor_position);
		}
		else
		{
			*has_focused_widget = false;
			*cursor_on_focused_widget = false;
		}
	}
	else
	{
		*has_focused_widget = false;
		*cursor_on_focused_widget = true;
	}
}

bool user_interface_update_mouse_focus(void)
{
	c_user_interface_channel *channel = user_interface_get_event_channel(_console_window);

	if (channel == NULL)
	{
		e_window_index window_index = user_interface_controller_get_player_specific_render_window(_controller0);

		if (window_index != k_no_window)
		{
			channel = user_interface_get_event_channel(window_index);
		}
	}

	bool updated = false;

	if (channel != NULL)
	{
		updated = channel->update_mouse_focus();
	}

	return updated;
}

unsigned long user_interface_milliseconds()
{
	return g_user_interface_globals.milliseconds;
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

	focused_widget = g_user_interface_globals.gameshell_channel[_console_window].get_focused_widget(_user_interface_focus_controller);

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

c_user_interface_guide *user_interface_guide_get(void)
{
	return &g_user_interface_guide;
}

c_panorama_friends *user_interface_friends_get(void)
{
	return panorama_friends_get();
}

bool user_interface_change_favorite(unsigned __int64 const *favorite)
{
	match_assert(THIS_FILE, 5177, favorite);

	c_panorama_favorites *favorites = panorama_favorites_get();

	g_changed_favorite = *favorite;

	bool (*ok_callback)(e_controller_index);
	e_ui_error ui_error;

	if (favorites->is_favorite(favorite))
	{
		ok_callback = confirmed_remove_favorite;
		ui_error = _ui_error_remove_from_favorites;
	}
	else
	{
		ok_callback = confirmed_add_favorite;
		ui_error = _ui_error_add_to_favorites;
	}

	display_error_dialog_ok_cancel(_user_interface_channel_game_error, ui_error, _console_window, NONE, ok_callback, declined_favorite_change, NULL);

	return true;
}

c_panorama_favorites *user_interface_favorites_get(void)
{
	return panorama_favorites_get();
}

unsigned __int64 const *user_interface_get_changed_favorite(void)
{
	return &g_changed_favorite;
}

c_panorama_user_history *user_interface_controller_get_user_history(void)
{
	return panorama_user_history_get();
}

long user_interface_locate_tag_internal(e_screen_id screen_id)
{
	s_user_interface_tag_globals const *tag_globals = user_interface_tag_globals_try_and_get();
	long result = NONE;

	if (tag_globals != NULL)
	{
		for (long index = 0; index < tag_globals->screen_widgets.count; index++)
		{
			tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&tag_globals->screen_widgets, index, tag_reference);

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

bool user_interface_window_is_topmost(e_user_interface_channel channel_type, e_window_index window_index)
{
	return user_interface_get_channel(channel_type, window_index) == user_interface_get_event_channel(window_index);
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
			s_game_globals_interface_tag_references *interface_tags =
				GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, interface_tag_references, 0, s_game_globals_interface_tag_references);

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

s_xuid const *user_interface_get_target_player_xuid(s_target_online_player const *online_player)
{
	s_xuid const *result = NULL;

	match_assert(THIS_FILE, 2085, online_player!=NULL);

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

	match_assert(THIS_FILE, 2103, online_player!=NULL);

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

void user_interface_create_new_variant(s_game_variant *out_variant, e_saved_game_file_type saved_game_file_type)
{
	match_assert(THIS_FILE, 2174, out_variant);
	match_assert(THIS_FILE, 2175, IN_RANGE(saved_game_file_type, k_first_game_variant_saved_game_file_type, k_last_game_variant_saved_game_file_type));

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

long user_interface_get_edit_variant_index()
{
	return g_user_interface_globals.edit_variant_index;
}

s_game_variant *user_interface_get_edit_variant()
{
	return &g_user_interface_globals.edit_variant;
}

long user_interface_get_variant_storage_block_size()
{
	return saved_game_files_compute_storage_block_count(_saved_game_file_type_game_variant_slayer);
}

s_player_profile *user_interface_get_edit_player_profile()
{
	return &g_user_interface_globals.edit_player_profile;
}

long user_interface_get_edit_player_profile_index()
{
	return g_user_interface_globals.edit_player_profile_index;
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
				user_interface_controller_set_player_profile(controller, &profile, new_index, false);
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

long user_interface_get_player_profile_storage_block_size()
{
	return saved_game_files_compute_storage_block_count(_saved_game_file_type_player_profile);
}

void user_interface_set_selected_campaign_id(s_halo_guid const &campaign_id)
{
	g_user_interface_globals.selected_campaign_id = campaign_id;
}

void user_interface_set_selected_campaign_map_id(s_halo_guid const &map_id)
{
	g_user_interface_globals.selected_campaign_map_id = map_id;
}

s_halo_guid user_interface_get_selected_campaign_guid()
{
	return g_user_interface_globals.selected_campaign_id;
}

s_halo_guid user_interface_get_selected_campaign_map_guid()
{
	return g_user_interface_globals.selected_campaign_map_id;
}

s_campaign_runtime_level_definition const *levels_get_selected_campaign_map()
{
	s_halo_guid mcc_campaign_id = user_interface_get_selected_campaign_guid();
	s_halo_guid mcc_map_id = user_interface_get_selected_campaign_map_guid();

	match_vassert(THIS_FILE, 2644,
		(mcc_map_id.data3 == 0x8888 && !mcc_map_id.tail()) ||
		(!mcc_map_id.data1 && !mcc_map_id.data2 && !mcc_map_id.data3 && !mcc_map_id.tail()),
		"!mcc_map_id.IsMapGuid()");

	e_campaign_id campaign_id = campaign_id_from_guid(mcc_campaign_id);
	e_map_id map_id = (e_map_id)legacy_map_id_from_guid(mcc_map_id);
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

void user_interface_set_selected_campaign_difficulty(long difficulty)
{
	g_user_interface_globals.selected_campaign_difficulty = PIN(difficulty, 0, k_campaign_difficulty_levels_count - 1);
}

void user_interface_set_reload_from_persistent_storage(bool reload)
{
	g_user_interface_globals.reload_from_persistent_storage = reload;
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

bool user_interface_beta_version()
{
	return g_user_interface_globals.beta_version;
}

void user_interface_set_beta_version(bool beta_version)
{
	g_user_interface_globals.beta_version = beta_version;
}

void user_interface_test_screen(char const *screen_name)
{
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

void user_interface_dispose_virtual_keyboard()
{
	g_user_interface_globals.virtual_keyboard_channel.transition_out();
}

void user_interface_set_bungie_news_active(bool active)
{
	g_user_interface_globals.bungie_news_active = active;

	if (active && g_user_interface_guide.signin_state != _xlive_signin_state_signed_in_to_live)
	{
		network_life_cycle_end();
		main_menu_launch();
	}
}

void unhandled_event(s_event_record *event);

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

word user_interface_get_hour()
{
	return g_user_interface_globals.system_time.wHour;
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
		{ _ui_error_map_load_failure, "_ui_error_map_load_failure" },
		{ _ui_error_confirm_campaign_without_achievements, "_ui_error_confirm_campaign_without_achievements" },
		{ _ui_error_no_live_menu_branch_without_signin, "_ui_error_no_live_menu_branch_without_signin" },
		{ _ui_error_map_out_of_hard_disk_space, "_ui_error_map_out_of_hard_disk_space" },
		{ _ui_error_device_not_supported, "_ui_error_device_not_supported" },
		{ _ui_error_achievements_interrupted, "_ui_error_achievements_interrupted" },
		{ _confirm_lose_progress, "_confirm_lose_progress" },
		{ _ui_error_beta_achievements_disabled, "_ui_error_beta_achievements_disabled" },
		{ _ui_error_cannot_connect_versions_wrong, "_ui_error_cannot_connect_versions_wrong" },
		{ _ui_error_confirm_booted_from_session, "_ui_error_confirm_booted_from_session" },
		{ _ui_error_confirm_boot_player_from_squad, "_ui_error_confirm_boot_player_from_squad" },
		{ _ui_error_confirm_leave_system_link_lobby, "_ui_error_confirm_leave_system_link_lobby" },
		{ _ui_error_confirm_party_member_leave_matchmaking, "_ui_error_confirm_party_member_leave_matchmaking" },
		{ _ui_error_confirm_quit_single_player, "_ui_error_confirm_quit_single_player" },
		{ _ui_error_controller_removed, "_ui_error_controller_removed" },
		{ _ui_error_download_in_progress, "_ui_error_download_in_progress" },
		{ _ui_error_download_fail, "_ui_error_download_fail" },
		{ _ui_error_failed_to_load_map, "_ui_error_failed_to_load_map" },
		{ _ui_error_feature_requires_gold, "_ui_error_feature_requires_gold" },
		{ _ui_error_keyboard_mapping, "_ui_error_keyboard_mapping" },
		{ _ui_error_keyboard_removed, "_ui_error_keyboard_removed" },
		{ _ui_error_live_game_unavailable, "_ui_error_live_game_unavailable" },
		{ _ui_error_map_missing, "_ui_error_map_missing" },
		{ _ui_error_matchmaking_failed_generic, "_ui_error_matchmaking_failed_generic" },
		{ _ui_error_matchmaking_failed_missing_content, "_ui_error_matchmaking_failed_missing_content" },
		{ _ui_error_mouse_removed, "_ui_error_mouse_removed" },
		{ _ui_error_party_not_all_on_live, "_ui_error_party_not_all_on_live" },
		{ _ui_error_party_subnet_not_shared, "_ui_error_party_subnet_not_shared" },
		{ _ui_error_required_game_update, "_ui_error_required_game_update" },
		{ _ui_error_saved_game_cannot_be_saved, "_ui_error_saved_game_cannot_be_saved" },
		{ _ui_error_sound_microphone_not_supported, "_ui_error_sound_microphone_not_supported" },
		{ _ui_error_system_link_direct_IP, "_ui_error_system_link_direct_IP" },
		{ _ui_error_text_chat_muted, "_ui_error_text_chat_muted" },
		{ _ui_error_text_chat_parental_controls, "_ui_error_text_chat_parental_controls" },
		{ _ui_error_update_start, "_ui_error_update_start" },
		{ _ui_error_update_fail, "_ui_error_update_fail" },
		{ _ui_error_update_fail_blocks, "_ui_error_update_fail_blocks" },
		{ _ui_error_update_exists, "_ui_error_update_exists" },
		{ _ui_error_insert_original, "_ui_error_insert_original" },
		{ _ui_error_update_fail_network_lost, "_ui_error_update_fail_network_lost" },
		{ _ui_error_update_mp_out_of_sync, "_ui_error_update_mp_out_of_sync" },
		{ _ui_error_update_must_upgrade, "_ui_error_update_must_upgrade" },
		{ _ui_error_voice_gold_required, "_ui_error_voice_gold_required" },
		{ _ui_error_voice_parental_controls, "_ui_error_voice_parental_controls" },
		{ _ui_error_warning_xblive_poor_network_perofrmance, "_ui_error_warning_xblive_poor_network_perofrmance" },
		{ _ui_error_you_missing_map, "_ui_error_you_missing_map" },
		{ _ui_error_someone_missing_map, "_ui_error_someone_missing_map" },
		{ _ui_error_tnp_no_source, "_ui_error_tnp_no_source" },
		{ _ui_error_tnp_disk_read, "_ui_error_tnp_disk_read" },
		{ _ui_error_tnp_no_engine_running, "_ui_error_tnp_no_engine_running" },
		{ _ui_error_tnp_signature_verification, "_ui_error_tnp_signature_verification" },
		{ _ui_error_tnp_drive_removed, "_ui_error_tnp_drive_removed" },
		{ _ui_error_tnp_disk_full, "_ui_error_tnp_disk_full" },
		{ _ui_error_tnp_permissions, "_ui_error_tnp_permissions" },
		{ _ui_error_tnp_unknown, "_ui_error_tnp_unknown" },
		{ _ui_error_continue_install, "_ui_error_continue_install" },
		{ _ui_error_cancel_install, "_ui_error_cancel_install" },
		{ _ui_error_confirm_upsell_gold, "_ui_error_confirm_upsell_gold" },
		{ _ui_error_add_to_favorites, "_ui_error_add_to_favorites" },
		{ _ui_error_remove_from_favorites, "_ui_error_remove_from_favorites" },
		{ _ui_error_updating_favorites, "_ui_error_updating_favorites" },
		{ _ui_error_choose_exisiting_checkpoint_location, "_ui_error_choose_exisiting_checkpoint_location" },
		{ _ui_error_choose_new_checkpoint_location_checkpoints_exist_on_live_and_locally, "_ui_error_choose_new_checkpoint_location_checkpoints_exist_on_live_and_locally" },
		{ _ui_error_choose_new_checkpoint_location_checkpoints_exist_on_live, "_ui_error_choose_new_checkpoint_location_checkpoints_exist_on_live" },
		{ _ui_error_choose_new_checkpoint_location_checkpoints_exist_locally, "_ui_error_choose_new_checkpoint_location_checkpoints_exist_locally" },
		{ _ui_error_download_map, "_ui_error_download_map" },
		{ _ui_error_want_to_download_map, "_ui_error_want_to_download_map" },
		{ _ui_error_ok_download_map, "_ui_error_ok_download_map" },
		{ _ui_error_cancel_download_map, "_ui_error_cancel_download_map" },
		{ _ui_error_not_gold_no_map_download, "_ui_error_not_gold_no_map_download" },
		{ _ui_error_map_download_connection_lost, "_ui_error_map_download_connection_lost" },
		{ _ui_error_map_download_collision, "_ui_error_map_download_collision" },
		{ _ui_error_map_download_disk_write_error, "_ui_error_map_download_disk_write_error" },
		{ _ui_error_matchmaking_failed_no_games, "_ui_error_matchmaking_failed_no_games" },
		{ _ui_error_matchmaking_failed_timeout, "_ui_error_matchmaking_failed_timeout" },
		{ _ui_error_live_checkpoint_connection_dropped, "_ui_error_live_checkpoint_connection_dropped" },
		{ _ui_error_live_checkpoint_hash_mismatch, "_ui_error_live_checkpoint_hash_mismatch" },
		{ _ui_error_join_gold_game_not_allowed, "_ui_error_join_gold_game_not_allowed" },
		{ _ui_error_join_locked_game_not_allowed, "_ui_error_join_locked_game_not_allowed" },
		{ _ui_error_system_link_port_in_use, "_ui_error_system_link_port_in_use" },
		{ _ui_error_invite_requires_signin, "_ui_error_invite_requires_signin" },
		{ _ui_error_overwrite_custom_keyboard_mappings, "_ui_error_overwrite_custom_keyboard_mappings" },
		{ _ui_error_profile_version_mismatch, "_ui_error_profile_version_mismatch" },
		{ _ui_error_profane_map_name, "_ui_error_profane_map_name" },
		{ _ui_error_profane_variant_name, "_ui_error_profane_variant_name" },
		{ _ui_error_demo_version_no_more_for_you, "_ui_error_demo_version_no_more_for_you" },
		{ _ui_error_no_fullscreen_res, "_ui_error_no_fullscreen_res" },
		{ _ui_error_install_not_complete, "_ui_error_install_not_complete" },
		{ _ui_error_lan_fail_download_map, "_ui_error_lan_fail_download_map" },
		{ _ui_error_locater_service_failed, "_ui_error_locater_service_failed" },
		{ _ui_error_double_mapping_actions, "_ui_error_double_mapping_actions" },
		{ _ui_error_no_multiplayer_achievements_for_silver, "_ui_error_no_multiplayer_achievements_for_silver" },
		{ _ui_error_map_download_in_game, "_ui_error_map_download_in_game" },
		{ _ui_error_locator_service_timed_out, "_ui_error_locator_service_timed_out" },
		{ _ui_error_connection_to_host_lost, "_ui_error_connection_to_host_lost" },
		{ _ui_error_map_download_profane_name, "_ui_error_map_download_profane_name" },
	};

	if (error_code >= 0 && error_code < k_ui_error_count)
	{
		match_assert(THIS_FILE, 4853, table[error_code].error_code == error_code);
		result = table[error_code].string;
	}

	return result;
}

unsigned long user_interface_milliseconds_at_last_event()
{
	return g_user_interface_globals.milliseconds_at_last_event;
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

c_user_interface_text_chat_receiver *user_interface_get_text_chat_receiver(void)
{
	return &g_user_interface_globals.text_chat_receiver;
}

c_screen_widget_setup_parameters::c_screen_widget_setup_parameters()
{
	m_unknownC = 0;
}

void user_interface_render_begin()
{
	g_user_interface_globals.current_rendered_window = k_no_window;
}

void user_interface_render_end()
{
}

bool user_interface_tag_exists(e_screen_id screen_id)
{
	bool exists = user_interface_locate_tag_internal(screen_id) != NONE;
	return exists;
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

static bool g_user_interface_initialized;

e_scenario_type user_interface_try_and_get_loaded_scenario_type(void)
{
	return g_user_interface_initialized ? (e_scenario_type)g_user_interface_globals.loaded_scenario_type : _scenario_type_invalid;
}

bool user_interface_debug_display_screen_tag_path()
{
	return g_user_interface_globals.debug_display_screen_tag_path;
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

long user_interface_get_gameshell_channel_console_window_stack_depth()
{
	return g_user_interface_globals.gameshell_channel[_console_window].get_history_stack_depth();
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
