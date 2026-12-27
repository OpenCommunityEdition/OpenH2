/* ---------- headers */

#include "input/input.h"
#include "input/input_xbox.h"
#include "gpu/gpu_sdl.h"

#include <stdio.h>

/* ---------- constants */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "input line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- globals */

static SDL_Window *focused_window;
static SDL_JoystickID identifiers[k_number_of_controllers];
static bool fail_enumeration;

/* ---------- prototypes */

decltype(input_initialize) host_input_initialize;
decltype(input_dispose) host_input_dispose;

/* ---------- code */

extern "C" Uint64 SDLCALL host_SDL_GetTicks(void)
{
	return 101;
}

extern "C" SDL_Window *SDLCALL host_SDL_GetKeyboardFocus(void)
{
	return focused_window;
}

extern "C" SDL_JoystickID *SDLCALL host_SDL_GetGamepads(int *count)
{
	CHECK(SDL_WasInit(SDL_INIT_GAMEPAD));
	if (fail_enumeration)
	{
		SDL_SetError("Failed to enumerate test gamepads");
		return NULL;
	}

	/* Keep the test independent of physical controllers on the host. */
	SDL_JoystickID *pads = SDL_GetGamepads(count);
	CHECK(pads);
	int found = 0;
	for (int i = 0; i < *count; i++)
		if (SDL_IsJoystickVirtual(pads[i]))
			pads[found++] = pads[i];
	pads[found] = 0;
	*count = found;
	return pads;
}

static void attach_gamepads(void)
{
	/* Hold a separate reference across input_dispose to catch leaked handles. */
	CHECK(SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"));
	CHECK(SDL_InitSubSystem(SDL_INIT_GAMEPAD));
	SDL_VirtualJoystickDesc desc;
	SDL_INIT_INTERFACE(&desc);
	desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
	desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
	desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
	for (short i = 0; i < k_number_of_controllers; i++)
	{
		identifiers[i] = SDL_AttachVirtualJoystick(&desc);
		CHECK(SDL_OpenJoystick(identifiers[i]));
	}
}

static void sample_gamepads(void)
{
	/* The virtual driver needs a new axis report when SDL reopens the pads. */
	for (short i = 0; i < k_number_of_controllers; i++)
	{
		CHECK(!SDL_GetGamepadFromID(identifiers[i]));
		SDL_Joystick *joystick = SDL_GetJoystickFromID(identifiers[i]);
		CHECK(joystick);
		CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true));
		CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_START, true));
		CHECK(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 9000 + i * 1000));
		CHECK(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTY, SHORT_MIN));
		CHECK(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SHORT_MAX));
	}
}

static void check_gamepads(void)
{
	static short const expected_x[] = { 0, 1378, 2757, 4136 };
	char drive;
	CHECK(input_gamepad_has_memory_unit(_memory_unit_hard_drive, &drive) && drive == 'u');
	CHECK(!input_gamepad_has_memory_unit(_memory_unit_controller0_top, &drive) && !drive);
	CHECK(!input_get_memory_units_last_change_time());
	for (short i = 0; i < k_number_of_controllers; i++)
	{
		gamepad_state const *pad = input_get_gamepad_state(i);
		CHECK(input_has_gamepad(i) == (pad != NULL));
		CHECK(input_get_gamepad_type(i) == _gamepad_type_unknown);
		if (focused_window)
		{
			gamepad_state expected = {};
			expected.analog_buttons[_gamepad_analog_button_a] = 255;
			expected.analog_buttons[_gamepad_analog_button_right_trigger] = 255;
			expected.button_frames[_gamepad_binary_button_start] = 1;
			expected.button_msec[_gamepad_binary_button_start] = 100;
			expected.sticks[_gamepad_stick_left].x = expected_x[i];
			expected.sticks[_gamepad_stick_left].y = SHORT_MAX;
			CHECK(pad && !memcmp(pad, &expected, sizeof(expected)));
		}
		else
			CHECK(!pad);
	}
	CHECK(input_any_controller_button_down(_gamepad_binary_button_start) == (focused_window != NULL));
}

void check_input_initialize(SDL_Window *window, bool fail)
{
	CHECK(!SDL_WasInit(SDL_INIT_GAMEPAD) && SDL_WasInit(SDL_INIT_VIDEO));
	fail_enumeration = fail;
	if (SDL_getenv("OPENH2_TEST_GAMEPADS"))
	{
		focused_window = window;
		attach_gamepads();
		sample_gamepads();
		/* Shipping clears suppression before the first sample. */
		input_suppress();
	}
	CHECK(host_input_initialize() && host_input_initialize());
	CHECK(!fail && SDL_WasInit(SDL_INIT_GAMEPAD) && !SDL_WasInit(SDL_INIT_AUDIO));
	check_gamepads();
}

void check_input_dispose(void)
{
	if (focused_window)
	{
		CHECK(input_any_controller_button_down(_gamepad_binary_button_start));
		input_suppress();
		CHECK(!input_any_controller_button_down(_gamepad_binary_button_start));
	}
	host_input_dispose();
	if (focused_window)
	{
		sample_gamepads();
		CHECK(host_input_initialize());
		check_gamepads();
		host_input_dispose();
	}
	host_input_dispose();
	for (short i = 0; i < k_number_of_controllers; i++)
	{
		CHECK(!input_has_gamepad(i) && !input_get_gamepad_state(i));
		if (identifiers[i])
		{
			CHECK(!SDL_GetGamepadFromID(identifiers[i]));
			SDL_CloseJoystick(SDL_GetJoystickFromID(identifiers[i]));
			CHECK(SDL_DetachVirtualJoystick(identifiers[i]));
			identifiers[i] = 0;
		}
	}
	if (focused_window)
	{
		focused_window = NULL;
		SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
	}
	CHECK(!SDL_WasInit(SDL_INIT_GAMEPAD));
	if (fail_enumeration || SDL_getenv("OPENH2_TEST_GAMEPADS"))
	{
		fail_enumeration = false;
		CHECK(host_input_initialize() && !input_any_controller_button_down(_gamepad_binary_button_start));
		host_input_dispose();
		CHECK(!SDL_WasInit(SDL_INIT_GAMEPAD));
	}
}
