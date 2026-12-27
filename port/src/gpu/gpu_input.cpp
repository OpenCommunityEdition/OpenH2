/* ---------- headers */

#include "gpu_sdl.h"

/* ---------- globals */

static s_input_state input;

/* ---------- private code */

static s_input_pad *input_pad(SDL_JoystickID identifier)
{
	for (s_input_pad &pad : input.pads)
	{
		if (pad.identifier == identifier)
			return &pad;
	}
	return NULL;
}

static void input_read_pad(s_input_pad &pad)
{
	/* Held controls need not send another event when focus returns. */
	for (long i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++)
		pad.buttons[i] = SDL_GetGamepadButton(pad.handle, SDL_GamepadButton(i));
	for (long i = 0; i < SDL_GAMEPAD_AXIS_COUNT; i++)
		pad.axes[i] = SDL_GetGamepadAxis(pad.handle, SDL_GamepadAxis(i));
}

static void input_clear(void)
{
	SDL_zeroa(input.keys);
	input.mouse_x = input.mouse_y = 0.0f;
	input.mouse_buttons = 0;
	for (s_input_pad &pad : input.pads)
	{
		SDL_zeroa(pad.buttons);
		SDL_zeroa(pad.axes);
	}
}

static void input_focus(void)
{
	input.focused = true;
	for (s_input_pad &pad : input.pads)
		if (pad.handle)
			input_read_pad(pad);
}

static void input_open_pad(SDL_JoystickID identifier)
{
	s_input_pad *pad = input_pad(0);
	if (!pad || input_pad(identifier))
		return;

	pad->handle = SDL_OpenGamepad(identifier);
	if (pad->handle)
	{
		pad->identifier = identifier;
		if (input.focused)
			input_read_pad(*pad);
	}
	else
		SDL_Log("SDL_OpenGamepad failed: %s", SDL_GetError());
}

/* ---------- public code */

s_input_pad const *gpu_input_open_gamepads(void)
{
	/* Sample connected pads without consuming queued window, keyboard or mouse events. */
	int count;
	SDL_JoystickID *identifiers = SDL_GetGamepads(&count);
	if (!identifiers)
		return NULL;
	for (int i = 0; i < count; i++)
		input_open_pad(identifiers[i]);
	SDL_free(identifiers);
	/* Opening a gamepad sets its trigger zero points. Poll after all opens. */
	SDL_UpdateGamepads();
	if (SDL_GetKeyboardFocus())
		input_focus();
	return input.pads;
}

void input_event(SDL_Event const &event)
{
	s_input_pad *pad;
	switch (event.type)
	{
	case SDL_EVENT_WINDOW_FOCUS_LOST:
		input.focused = false;
		input_clear();
		return;

	case SDL_EVENT_WINDOW_FOCUS_GAINED:
		input_focus();
		return;

	case SDL_EVENT_GAMEPAD_ADDED:
		input_open_pad(event.gdevice.which);
		return;

	case SDL_EVENT_GAMEPAD_REMOVED:
		pad = input_pad(event.gdevice.which);
		if (pad && pad->handle)
		{
			SDL_CloseGamepad(pad->handle);
			*pad = {};
		}
		return;
	}

	if (!input.focused)
		return;

	switch (event.type)
	{
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP:
		if ((unsigned)event.key.scancode < SDL_SCANCODE_COUNT)
			input.keys[event.key.scancode] = event.key.down;
		break;

	case SDL_EVENT_MOUSE_MOTION:
		input.mouse_x += event.motion.xrel;
		input.mouse_y += event.motion.yrel;
		break;

	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		if (event.button.button >= SDL_BUTTON_LEFT && event.button.button <= SDL_BUTTON_X2)
		{
			Uint32 mask = SDL_BUTTON_MASK(event.button.button);
			if (event.button.down)
				input.mouse_buttons |= mask;
			else
				input.mouse_buttons &= ~mask;
		}
		break;

	case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
	case SDL_EVENT_GAMEPAD_BUTTON_UP:
		pad = input_pad(event.gbutton.which);
		if (pad && pad->handle && event.gbutton.button < SDL_GAMEPAD_BUTTON_COUNT)
			pad->buttons[event.gbutton.button] = event.gbutton.down;
		break;

	case SDL_EVENT_GAMEPAD_AXIS_MOTION:
		pad = input_pad(event.gaxis.which);
		if (pad && pad->handle && event.gaxis.axis < SDL_GAMEPAD_AXIS_COUNT)
			pad->axes[event.gaxis.axis] = event.gaxis.value;
		break;
	}
}

void input_update(s_input_state *state)
{
	*state = input;
	input.mouse_x = input.mouse_y = 0.0f;
}

void gpu_input_dispose(void)
{
	for (s_input_pad &pad : input.pads)
	{
		if (pad.handle)
			SDL_CloseGamepad(pad.handle);
	}
	input = {};
}
