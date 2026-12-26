/* ---------- headers */

#include "input/input.h"
#include "input/input_xbox.h"
#include "gpu/gpu_sdl.h"

#include <stdexcept>

/* ---------- globals */

/* A nonzero slot identifies a connected pad. SDL handles stay in gpu_input. */
typedef unsigned long HANDLE;
#include "input_startup.inc"

static_assert(sizeof(gamepad_state) == 72);
static_assert(__builtin_offsetof(gamepad_state, button_frames) == 16);
static_assert(__builtin_offsetof(gamepad_state, button_msec) == 32);
static_assert(__builtin_offsetof(gamepad_state, sticks) == 64);
static_assert(sizeof(s_input_globals) == 0x1B0);
static_assert(__builtin_offsetof(s_input_globals, gamepad_handles) == 0x14);
static_assert(__builtin_offsetof(s_input_globals, gamepad_states) == 0x24);
static_assert(__builtin_offsetof(s_input_globals, suppressed_gamepad_state) == 0x154);

/* ---------- private code */

static short input_vertical_axis(short value)
{
	/* SDL is positive down. Saturate the negative endpoint before narrowing. */
	return value == SHORT_MIN ? SHORT_MAX : (short)-value;
}

static void input_read_gamepad(gamepad_state *gamepad, s_input_pad const &pad, long elapsed_msec)
{
	static SDL_GamepadButton const analog_buttons[] =
	{
		SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
		SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER
	};
	static SDL_GamepadButton const binary_buttons[] =
	{
		SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
		SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK
	};
	static_assert(NUMBEROF(analog_buttons) == _gamepad_analog_button_left_trigger);
	static_assert(NUMBEROF(binary_buttons) == NUMBER_OF_GAMEPAD_BINARY_BUTTONS);

	for (short i = 0; i < NUMBER_OF_GAMEPAD_ANALOG_BUTTONS; i++)
	{
		/* sep27 tests the previous pressure before storing the new sample. */
		bool down = gamepad->analog_buttons[i] > gamepad->analog_button_thresholds[i];
		if (i < _gamepad_analog_button_left_trigger)
			gamepad->analog_buttons[i] = pad.buttons[analog_buttons[i]] ? 255 : 0;
		else
		{
			short value = pad.axes[i == _gamepad_analog_button_left_trigger ?
				SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER];
			gamepad->analog_buttons[i] = (byte)(MAX(0, value) * 255 / SHORT_MAX);
		}
		update_button(&gamepad->button_frames[i], &gamepad->button_msec[i], down, elapsed_msec);
		update_threshold(&gamepad->analog_button_thresholds[i], down, gamepad->analog_buttons[i]);
	}
	for (short i = 0; i < NUMBER_OF_GAMEPAD_BINARY_BUTTONS; i++)
	{
		short button = FIRST_GAMEPAD_BINARY_BUTTON + i;
		update_button(&gamepad->button_frames[button], &gamepad->button_msec[button],
			pad.buttons[binary_buttons[i]], elapsed_msec);
	}
	gamepad->sticks[_gamepad_stick_left].x = fix_dead_zone(pad.axes[SDL_GAMEPAD_AXIS_LEFTX], GAMEPAD_STICK_DEAD_ZONE);
	gamepad->sticks[_gamepad_stick_left].y = fix_dead_zone(input_vertical_axis(pad.axes[SDL_GAMEPAD_AXIS_LEFTY]), GAMEPAD_STICK_DEAD_ZONE);
	gamepad->sticks[_gamepad_stick_right].x = fix_dead_zone(pad.axes[SDL_GAMEPAD_AXIS_RIGHTX], GAMEPAD_STICK_DEAD_ZONE);
	gamepad->sticks[_gamepad_stick_right].y = fix_dead_zone(input_vertical_axis(pad.axes[SDL_GAMEPAD_AXIS_RIGHTY]), GAMEPAD_STICK_DEAD_ZONE);
}

/* ---------- public code */

bool input_initialize(void)
{
	if (input_globals.initialized)
		return true;

	input_globals = {};

	/* The shell ignores the return value. Report a failed service through
	   its fault boundary, while zero connected controllers is valid. */
	if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
		throw std::runtime_error(SDL_GetError());
	long milliseconds = (long)SDL_GetTicks();
	s_input_pad const *pads = gpu_input_open_gamepads();
	if (!pads)
	{
		std::runtime_error failure(SDL_GetError());
		SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
		throw failure;
	}

	SET_FLAG(input_globals.memory_unit_flags, _memory_unit_hard_drive, true);
	input_globals.initialized = true;
	input_globals.last_milliseconds = milliseconds;
	long elapsed_msec = PIN(milliseconds, 0, MAXIMUM_ELAPSED_MSEC);
	for (short i = 0; i < k_number_of_controllers; i++)
	{
		if (pads[i].handle)
		{
			input_globals.gamepad_handles[i] = i + 1;
			input_read_gamepad(&input_globals.gamepad_states[i], pads[i], elapsed_msec);
		}
	}
	return true;
}

void input_dispose(void)
{
	if (input_globals.initialized)
	{
		gpu_input_dispose();
		SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
		input_globals = {};
	}
}
