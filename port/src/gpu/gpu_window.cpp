/* ---------- headers */

#include "gpu_sdl.h"
#include "audio/audio_output.h"
#include <SDL3/SDL_vulkan.h>

/* ---------- globals */

static SDL_Window *window;
static bool vulkan_loaded;

/* ---------- private code */

static bool window_initialize(bool hidden, bool use_vulkan)
{
	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO))
		return false;

	SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
	if (hidden)
		flags |= SDL_WINDOW_HIDDEN;
	if (use_vulkan)
	{
		if (!SDL_Vulkan_LoadLibrary(NULL))
			return false;
		vulkan_loaded = true;
		flags |= SDL_WINDOW_VULKAN;
	}

	window = SDL_CreateWindow("OpenH2", 1280, 960, flags);
	if (!window)
		return false;
	if (use_vulkan && !vulkan_initialize(window))
		return false;

	return audio_output_start();
}

/* ---------- public code */

bool window_open(bool hidden, bool use_vulkan)
{
	if (window)
		return SDL_SetError("Window already open");
	if (!window_initialize(hidden, use_vulkan))
	{
		char error[1024];
		SDL_strlcpy(error, SDL_GetError(), sizeof(error));
		window_close();
		return SDL_SetError("%s", error);
	}
	return true;
}

SDL_Window *window_handle(void)
{
	return window;
}

bool window_update(void)
{
	SDL_Event event;
	while (SDL_PollEvent(&event))
	{
		switch (event.type)
		{
		case SDL_EVENT_QUIT:
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			return false;

		case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
		case SDL_EVENT_WINDOW_MINIMIZED:
		case SDL_EVENT_WINDOW_RESTORED:
			vulkan_resize();
			break;

		case SDL_EVENT_AUDIO_DEVICE_ADDED:
		case SDL_EVENT_AUDIO_DEVICE_REMOVED:
			audio_output_event(event.adevice);
			break;

		default:
			input_event(event);
			break;
		}
	}
	return true;
}

void window_close(void)
{
	audio_output_stop();
	gpu_input_dispose();
	vulkan_dispose();
	if (window)
		SDL_DestroyWindow(window);
	window = NULL;
	if (vulkan_loaded)
		SDL_Vulkan_UnloadLibrary();
	vulkan_loaded = false;
	SDL_Quit();
}
