/* Plays the movies of the game with Media Foundation, in place of bink_playback.cpp of 2004, whose interface it keeps. */

/* ---------- headers */

#include "bink/mf_player.h"

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/game_time.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/attract_mode.h"
#include "interface/user_interface_controller.h"
#include "main/loading.h"
#include "main/main_game.h"
#include "main/main_time.h"
#include "memory/static_arrays.h"
#include "rasterizer/dx9/rasterizer_dx9_main.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_settings.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"

/* ---------- constants */

#define THIS_FILE "..\\bink\\wmv_playback.cpp"

enum
{
	/* a smaller window shows no movie */
	k_minimum_movie_window_size = 10,

	/* In kilobytes. */
	k_wmv_stolen_memory_tolerance = 32
};

/* ---------- types */

struct _wmv_globals
{
	bool initialized;
	bool temporary_throttle_set;
	bool restore_display_mode;
	bool restore_display_settings;
	bool map_load_complete;
	bool movie_finished;
	unsigned long playback_flags;
	mf_player *player;
};

/* ---------- prototypes */

void rasterizer_blackness_window_initialize(void);
bool rasterizer_restore_display_settings(DWORD flags);
void user_interface_controller_event_manager_suppress(bool suppress);

static void wmv_playback_update_internal(void);
static void wmv_playback_terminate(void);
static void wmv_playback_reset(void);
static void wmv_get_memory_available(bool reset);
static bool wmv_query_buttons_and_keys(void);

/* ---------- globals */

/* In kilobytes. */
static long wmv_memory_available = NONE;

static _wmv_globals wmv_globals;

/* ---------- code */

static __forceinline void wmv_release_player(void)
{
	if (wmv_globals.player)
	{
		wmv_globals.player->ShutDown();
		if (wmv_globals.player)
		{
			wmv_globals.player->Release();
		}
		wmv_globals.player = NULL;
	}
}

/* Nobody calls it: the game's table of systems has the empty bink_playback_initialize. The name is ours. */
void wmv_playback_initialize(void)
{
	csmemset(&wmv_globals, 0, sizeof(wmv_globals));
	wmv_globals.initialized = true;
	wmv_playback_reset();
	wmv_globals.initialized = true;
}

static void wmv_playback_reset(void)
{
	if (wmv_globals.initialized)
	{
		bink_playback_stop();
		wmv_release_player();
	}

	wmv_globals.initialized = false;
}

void bink_playback_prepare_for_game_state_load(long game_state_flags)
{
	wmv_playback_terminate();
}

bool bink_playback_active(void)
{
	return wmv_globals.player != NULL;
}

bool bink_playback_ui_rendering_inhibited(void)
{
	return wmv_globals.initialized && TEST_FLAG(wmv_globals.playback_flags, _bink_playback_dont_render_ui_bit);
}

void bink_playback_update(void)
{
	wmv_playback_update_internal();
}

static void wmv_playback_update_internal(void)
{
	if (wmv_globals.initialized && wmv_globals.player)
	{
		bool stop_playback = false;

		if (TEST_FLAG(wmv_globals.playback_flags, _bink_playback_button_click_stops_movie_bit))
		{
			if (!TEST_FLAG(wmv_globals.playback_flags, _bink_playback_mask_loading_times_bit) || wmv_globals.map_load_complete)
			{
				stop_playback = wmv_query_buttons_and_keys();
			}
		}

		if (stop_playback || wmv_globals.movie_finished)
		{
			bink_playback_stop();
		}
	}
}

void bink_playback_render(void)
{
	if (wmv_globals.initialized && wmv_globals.player)
	{
		if (wmv_globals.player->GetState() == mf_player::OpenComplete)
		{
			HRESULT result = wmv_globals.player->Play();

			if (SUCCEEDED(result))
			{
				match_assert(THIS_FILE, 172, wmv_globals.player->GetState() != mf_player::OpenComplete);
				result = wmv_globals.player->ResizeVideo((WORD)rasterizer_settings_get_screen_width(), (WORD)rasterizer_settings_get_screen_height());
			}

			if (FAILED(result))
			{
				bink_playback_stop();
				return;
			}
		}
		else if (wmv_globals.player->GetState() == mf_player::Ready)
		{
			bink_playback_stop();
			return;
		}

		wmv_playback_update_internal();
	}
}

void bink_notify_load_masking_complete(void)
{
	input_abstraction_reset_controller_detection_timer();
	input_update();
	wmv_globals.map_load_complete = true;
}

/* a function of its own, as each of its failures leaves bink_playback_start by itself; the name is ours */
static __forceinline bool wmv_playback_open(char const *full_pathname, unsigned long flags)
{
	wchar_t wide_pathname[MAX_PATH];

	if (!MultiByteToWideChar(CP_UTF8, 0, full_pathname, -1, wide_pathname, NUMBEROF(wide_pathname)))
	{
		error(_error_delayed, "WMV: failed to convert path to wide char: '%s'", full_pathname);
		wmv_playback_reset();
		return false;
	}

	match_vassert(THIS_FILE, 235, !wmv_globals.player, "there is already a wmv movie being played");

	wmv_globals.movie_finished = false;
	wmv_globals.map_load_complete = TEST_FLAG(flags, _bink_playback_starting_before_a_map_load_bit) ? false : main_loading_is_idle();

	match_assert(THIS_FILE, 241, window_globals.hWnd);

	if (SUCCEEDED(mf_player::Create(window_globals.hWnd, window_globals.hWnd, &wmv_globals.player)) && wmv_globals.player)
	{
		if (FAILED(wmv_globals.player->OpenURL(wide_pathname)))
		{
			error(_error_delayed, "WMV: failed to open wmv file '%s'", full_pathname);
			wmv_playback_reset();
			return false;
		}

		wmv_globals.playback_flags = flags;
		wmv_globals.temporary_throttle_set = true;
		main_time_set_temporary_throttle(false);
	}
	else
	{
		error(_error_delayed, "WMV: failed to create wmv player while attempting to play file '%s'", full_pathname);
		wmv_playback_reset();
		return false;
	}

	return true;
}

void bink_playback_start(char const *full_pathname, unsigned long flags)
{
	wmv_get_memory_available(true);
	wmv_playback_initialize();
	wmv_globals.restore_display_mode = true;

	if (main_loading_is_idle() || TEST_FLAG(flags, _bink_playback_mask_loading_times_bit))
	{
		if (!wmv_playback_open(full_pathname, flags))
		{
			return;
		}
	}

	if (TEST_FLAG(wmv_globals.playback_flags, _bink_playback_prevent_events_to_ui_bit))
	{
		user_interface_controller_event_manager_suppress(true);
	}

	if (TEST_FLAG(wmv_globals.playback_flags, _bink_playback_unknown7_bit))
	{
		game_time_set_paused(true);
	}
}

bool bink_playback_in_progress(void)
{
	return wmv_globals.player != NULL;
}

/* for the script function bink_done */
bool bink_playback_done(void)
{
	return wmv_globals.player == NULL;
}

/* the flag of the command line has no option in this program; the name is ours */
bool wmv_playback_disabled(void)
{
	return shell_command_line_flag_is_set((e_shell_command_line_flag)7);
}

/* Nobody calls the next two, and nothing shows their names. */
bool wmv_playback_has_player(void)
{
	return wmv_globals.player != NULL;
}

void wmv_playback_unused(void)
{
	match_assert(THIS_FILE, 338, 0);
}

static void wmv_playback_terminate(void)
{
	if (wmv_globals.initialized)
	{
		if (TEST_FLAG(wmv_globals.playback_flags, _bink_playback_prevent_events_to_ui_bit))
		{
			user_interface_controller_event_manager_suppress(false);
		}

		wmv_release_player();

		if (wmv_globals.temporary_throttle_set)
		{
			wmv_globals.temporary_throttle_set = false;
			main_time_remove_temporary_throttle();
		}

		if (wmv_globals.restore_display_mode)
		{
			wmv_playback_skipped();
		}

		if (wmv_globals.restore_display_settings)
		{
			wmv_globals.restore_display_settings = false;
			rasterizer_restore_display_settings(CDS_UPDATEREGISTRY);
		}
	}
}

void bink_playback_stop(void)
{
	if (wmv_globals.initialized)
	{
		wmv_playback_terminate();

		if (TEST_FLAG(wmv_globals.playback_flags, _bink_playback_return_to_main_menu_when_finished_bit))
		{
			main_menu_launch_from_startup();
		}

		if (TEST_FLAG(wmv_globals.playback_flags, _bink_playback_unknown7_bit))
		{
			game_time_set_paused(false);
		}

		wmv_globals.playback_flags = 0;
		attract_mode_reset_timer();
	}
}

void bink_playback_stop_due_to_input_device_change(void)
{
	if (wmv_globals.initialized &&
		!TEST_FLAG(wmv_globals.playback_flags, _bink_playback_mask_loading_times_bit) &&
		!TEST_FLAG(wmv_globals.playback_flags, _bink_playback_outro_bit))
	{
		bink_playback_stop();
	}
}

void bink_playback_resize(word width, word height)
{
	if (wmv_globals.initialized && wmv_globals.player)
	{
		if (width < k_minimum_movie_window_size ||
			height < k_minimum_movie_window_size ||
			FAILED(wmv_globals.player->ResizeVideo(width, height)))
		{
			bink_playback_stop();
		}
	}
}

/* the credits take the whole screen, in its own resolution */
void play_credits_movie(void)
{
	c_static_string<256> fullpath;

	if (attract_mode_get_built_in_movie_path(_bink_outro_movie, &fullpath))
	{
		bool display_settings_changed = false;

		if (rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_fullscreen)
		{
			DEVMODEA display_settings;
			short width;
			short height;
			long result;

			rasterizer_blackness_window_initialize();
			wmv_globals.restore_display_mode = false;
			width = rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
			height = rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;

			csmemset(&display_settings, 0, sizeof(display_settings));
			display_settings.dmSize = sizeof(display_settings);
			display_settings.dmDriverExtra = 0;
			display_settings.dmBitsPerPel = 32;
			display_settings.dmPelsWidth = width;
			display_settings.dmPelsHeight = height;
			display_settings.dmDisplayFrequency = rasterizer_settings_get_refresh_rate();
			display_settings.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY;
			display_settings_changed = true;

			result = ChangeDisplaySettingsA(&display_settings, CDS_UPDATEREGISTRY | CDS_RESET);
			if (result != DISP_CHANGE_SUCCESSFUL)
			{
				error(_error_silent, "ChangeDisplaySettings failed: 0x%8x", result);
				rasterizer_globals.display_mode = _rasterizer_display_mode_windowed;
			}

			long display_mode = _rasterizer_settings_display_mode_funky_full_screen;

			rasterizer_settings_set_display_mode(&display_mode);
			rasterizer_globals.device_lost = true;
			rasterizer_settings_apply(true, false);
		}

		/* the text is that of the program; our header has not got these names */
		match_vassert(THIS_FILE, 432, rasterizer_globals.display_mode != _rasterizer_display_mode_fullscreen,
			"rasterizer_globals.display_parameters.window_mode != _rasterizer_window_mode_real_fullscreen");

		bink_playback_start(fullpath, FLAG(_bink_playback_prevent_events_to_ui_bit) | FLAG(_bink_playback_dont_render_ui_bit) | FLAG(_bink_playback_outro_bit));
		wmv_globals.restore_display_settings = display_settings_changed;
		wmv_globals.restore_display_mode = true;
	}
}

void play_bink_movie(char const *name)
{
	c_static_string<256> fullpath;

	if (attract_mode_get_movie_path(name, &fullpath))
	{
		bink_playback_start(fullpath, FLAG(_bink_playback_button_click_stops_movie_bit) | FLAG(_bink_playback_prevent_events_to_ui_bit) | FLAG(_bink_playback_dont_render_ui_bit));
	}
}

/* back from the window without a frame, which the movies are shown in, to the real full screen; the name is main.cpp's */
void wmv_playback_skipped(void)
{
	wmv_globals.restore_display_mode = false;

	if (rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_funky_full_screen)
	{
		long display_mode = _rasterizer_settings_display_mode_fullscreen;

		rasterizer_settings_set_display_mode(&display_mode);
		rasterizer_globals.device_lost = true;
		rasterizer_settings_apply(true, true);
	}

	match_vassert(THIS_FILE, 482, rasterizer_globals.display_mode != _rasterizer_display_mode_borderless,
		"rasterizer_globals.display_parameters.window_mode != _rasterizer_window_mode_funky_fullscreen");

	if (rasterizer_globals.display_mode == _rasterizer_display_mode_borderless)
	{
		rasterizer_globals.display_mode = _rasterizer_display_mode_fullscreen;
		rasterizer_globals.device_lost = true;
		rasterizer_recreate_device(false);
	}
}

static bool wmv_query_buttons_and_keys(void)
{
	bool button_down = false;
	e_gamepad_button buttons[] =
	{
		_gamepad_analog_button_a,
		_gamepad_analog_button_b,
		_gamepad_analog_button_x,
		_gamepad_analog_button_y,
		_gamepad_analog_button_black,
		_gamepad_analog_button_left_trigger,
		_gamepad_analog_button_right_trigger,
		_gamepad_binary_button_start,
		_gamepad_binary_button_back
	};

	for (long button_index = 0; button_index < NUMBEROF(buttons); button_index++)
	{
		if (input_any_controller_button_down(buttons[button_index]))
		{
			button_down = true;
			break;
		}
	}

	short keys[] = { VK_RETURN, 'A', VK_SPACE };

	for (short key_index = 0; key_index < NUMBEROF(keys); key_index++)
	{
		if (input_key_frames_down(keys[key_index]) > 0)
		{
			button_down = true;
			break;
		}
	}

	return button_down;
}

static void wmv_get_memory_available(bool reset)
{
	MEMORYSTATUS status;

	csmemset(&status, 0, sizeof(status));
	status.dwLength = sizeof(status);
	GlobalMemoryStatus(&status);

	if (reset)
	{
		wmv_memory_available = status.dwAvailPhys >> 10;
	}

	if (wmv_memory_available - (long)status.dwAvailPhys / 1024 > k_wmv_stolen_memory_tolerance)
	{
		match_vwarn(THIS_FILE, 642, (long)status.dwAvailPhys / 1024 == wmv_memory_available,
			csnzprintf(temporary, sizeof(temporary), "### wmv just stole %dkb", wmv_memory_available - (long)status.dwAvailPhys / 1024));
	}

	wmv_memory_available = status.dwAvailPhys >> 10;
}
