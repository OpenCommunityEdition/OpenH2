#ifndef __GPU_SDL_H__
#define __GPU_SDL_H__
#pragma once

/* ---------- headers */

#include "interface/controllers.h"
#include <SDL3/SDL.h>

/* ---------- types */

struct s_input_pad
{
	SDL_Gamepad *handle;
	SDL_JoystickID identifier;
	bool buttons[SDL_GAMEPAD_BUTTON_COUNT];
	short axes[SDL_GAMEPAD_AXIS_COUNT];
};

struct s_input_state
{
	bool focused;
	bool keys[SDL_SCANCODE_COUNT];
	float mouse_x;
	float mouse_y;
	Uint32 mouse_buttons;
	s_input_pad pads[k_number_of_controllers];
};

/* ---------- prototypes */

bool window_open(bool hidden, bool use_vulkan);
void window_close(void);
bool window_update(void);
SDL_Window *window_handle(void);

s_input_pad const *gpu_input_open_gamepads(void);
void input_event(SDL_Event const &event);
void gpu_input_dispose(void);
void input_update(s_input_state *state);

bool vulkan_initialize(SDL_Window *window);
void vulkan_dispose(void);
bool vulkan_present(SDL_Window *window, float red, float green, float blue, bool *presented);
void vulkan_resize(void);
void vulkan_size(int *width, int *height);

#endif
