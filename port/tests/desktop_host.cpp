/* ---------- headers */

#include "gpu/gpu_sdl.h"
#include "audio/audio_output.h"
#include "cache/retail.h"
#include "files/dvd.h"
#include "online/local_users.h"
#include "offline.h"

#include <SDL3/SDL_main.h>
#include <stdio.h>

/* ---------- globals */

static SDL_AtomicInt captured;

/* ---------- private code */

static void SDLCALL capture(void *, SDL_AudioSpec const *format, float *samples, int bytes)
{
	if (format->channels < 2)
		return;
	for (int i = 0; i + 1 < bytes / (int)sizeof(float); i += format->channels)
	{
		if (samples[i] > 0.001f && SDL_fabsf(samples[i] + 2.0f * samples[i + 1]) < 0.0001f)
		{
			SDL_SetAtomicInt(&captured, 1);
			return;
		}
	}
}

static bool test_audio(void)
{
	float samples[k_output_channels * k_output_frames] = {};
	for (int i = 120; i < 180; i++)
	{
		samples[i * 2] = 0.02f;
		samples[i * 2 + 1] = -0.01f;
	}
	SDL_SetAtomicInt(&captured, 0);
	if (!SDL_SetAudioPostmixCallback(audio_output_device(), capture, NULL))
		return false;

	if (!audio_output_play(samples, k_output_frames))
		return false;
	Uint64 start = SDL_GetTicks();
	while (!SDL_GetAtomicInt(&captured) && SDL_GetTicks() - start < 3000)
		SDL_Delay(5);

	if (!SDL_SetAudioPostmixCallback(audio_output_device(), NULL, NULL))
		return false;
	if (!SDL_GetAtomicInt(&captured))
		return SDL_SetError("Stereo marker missing from SDL postmix");

	audio_output_stop();
	if (audio_output_play(samples, k_output_frames))
		return SDL_SetError("Closed audio device accepted a block");
	SDL_ClearError();
	if (!audio_output_start())
		return false;
	printf("Captured stereo postmix and reopened audio output (%s)\n", SDL_GetCurrentAudioDriver());
	return true;
}

static bool push_event(Uint32 type)
{
	SDL_Event event = {};
	event.type = type;
	return SDL_PushEvent(&event);
}

static bool test_input(void)
{
	s_input_state state;
	SDL_Event key = {}, mouse = {};
	key.type = SDL_EVENT_KEY_DOWN;
	key.key.scancode = SDL_SCANCODE_W;
	key.key.down = true;
	mouse.type = SDL_EVENT_MOUSE_MOTION;
	mouse.motion.xrel = 7;
	mouse.motion.yrel = -4;

	if (!window_update() || !push_event(SDL_EVENT_WINDOW_FOCUS_GAINED) ||
		!SDL_PushEvent(&key) || !SDL_PushEvent(&mouse) || !window_update())
		return false;
	input_update(&state);
	if (!state.keys[SDL_SCANCODE_W] || state.mouse_x != 7 || state.mouse_y != -4)
		return SDL_SetError("Keyboard or mouse event missing");
	input_update(&state);
	if (!state.keys[SDL_SCANCODE_W] || state.mouse_x || state.mouse_y)
		return SDL_SetError("Mouse motion repeated or held key lost");

	SDL_VirtualJoystickDesc desc;
	SDL_INIT_INTERFACE(&desc);
	desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
	desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
	desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
	SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
	if (!id || !window_update())
		return false;
	input_update(&state);
	int port = 0;
	while (port < k_number_of_controllers && state.pads[port].identifier != id)
		port++;
	if (port == k_number_of_controllers)
		return SDL_SetError("Virtual gamepad did not connect");
	SDL_Joystick *joystick = SDL_GetGamepadJoystick(state.pads[port].handle);
	if (!SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true) ||
		!SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 12345))
		return false;
	SDL_UpdateJoysticks();
	if (!window_update())
		return false;
	input_update(&state);
	if (!state.pads[port].buttons[SDL_GAMEPAD_BUTTON_SOUTH] ||
		state.pads[port].axes[SDL_GAMEPAD_AXIS_LEFTX] != 12345)
		return SDL_SetError("Virtual button or axis missing");

	if (!push_event(SDL_EVENT_WINDOW_FOCUS_LOST) || !SDL_PushEvent(&mouse) || !window_update())
		return false;
	input_update(&state);
	if (state.keys[SDL_SCANCODE_W] || state.mouse_x || state.pads[port].buttons[SDL_GAMEPAD_BUTTON_SOUTH])
		return SDL_SetError("Stale input after focus loss");
	if (!SDL_DetachVirtualJoystick(id) || !window_update())
		return false;
	input_update(&state);
	if (state.pads[port].handle)
		return SDL_SetError("Virtual gamepad did not disconnect");
	puts("Verified keyboard, mouse, virtual gamepad and focus loss");
	return true;
}

static bool test_present(int width, int height)
{
	SDL_Window *window = window_handle();
	if (!SDL_SetWindowSize(window, width, height) || !SDL_SyncWindow(window))
		return false;
	Uint64 start = SDL_GetTicks();
	do
	{
		bool presented;
		int x, y, w, h;
		if (!window_update() || !vulkan_present(window, 0.04f, 0.12f, 0.20f, &presented))
			return false;
		vulkan_size(&x, &y);
		if (!SDL_GetWindowSizeInPixels(window, &w, &h))
			return false;
		if (presented && x == w && y == h && w && h)
		{
			printf("Presented %d x %d via %s\n", w, h, SDL_GetCurrentVideoDriver());
			return true;
		}
		SDL_Delay(10);
	}
	while (SDL_GetTicks() - start < 3000);
	return SDL_SetError("No presentation at the current pixel extent");
}

static bool test_host(bool use_vulkan)
{
	if (!test_input() || !test_audio())
		return false;
	if (use_vulkan)
	{
		if (!test_present(640, 480))
			return false;
		int w, h, resized_width, resized_height;
		vulkan_size(&w, &h);
		if (!test_present(800, 600))
			return false;
		vulkan_size(&resized_width, &resized_height);
		if (resized_width == w && resized_height == h)
			return SDL_SetError("Swapchain extent did not change");
	}
	return push_event(SDL_EVENT_WINDOW_CLOSE_REQUESTED) && !window_update();
}

static bool test_failed_start(void)
{
	if (!SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "openh2_missing_driver", SDL_HINT_OVERRIDE))
		return false;
	bool opened = window_open(true, false);
	SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
	if (opened || SDL_WasInit(0) || window_handle() || audio_output_device())
	{
		window_close();
		return SDL_SetError("Failed startup retained device state");
	}
	SDL_ClearError();
	return true;
}

static bool run_host(void)
{
	while (window_update())
	{
		s_input_state input;
		input_update(&input);
		if (input.keys[SDL_SCANCODE_ESCAPE])
			break;
		bool presented;
		float red = input.keys[SDL_SCANCODE_W] ? 0.5f : 0.03f;
		float green = input.mouse_buttons ? 0.5f : 0.1f;
		float blue = input.pads[0].buttons[SDL_GAMEPAD_BUTTON_SOUTH] ? 0.8f : 0.18f;
		if (!vulkan_present(window_handle(), red, green, blue, &presented))
			return false;
		if (!presented)
			SDL_Delay(20);
	}
	return true;
}

static bool start_offline(char const *image, bool test, bool devices, bool check_disc)
{
	if (image)
	{
		long caches, references;
		if (!dvd_open(image) || !retail_verify(&caches, &references))
			return false;
		printf("Read-only DVD: %ld files, %ld caches, %ld shared references\n",
			dvd_file_count(), caches, references);
		if (test && !test_dvd())
			return false;
	}

	Uint8 unique_id[6] = { 0x54, 0x76, 0x98, 0xBA, 0xDC, 0xFE };
	if (!test)
	{
		/* No transport yet. Keep this temporary machine identifier local to this run. */
		Uint64 seed = SDL_GetPerformanceCounter();
		for (Uint8 &value : unique_id)
			value = Uint8(SDL_rand_bits_r(&seed));
	}
	c_local_users users(unique_id);
	if (test && !test_local_users(users))
		return false;
	if (check_disc)
		return true;
	if (test)
		SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	if (!window_open(test, !devices))
		return false;
	return test ? test_host(!devices) : run_host();
}

/* ---------- public code */

int main(int argc, char **argv)
{
	static_assert(sizeof(void *) == 4 && sizeof(long) == 4);
	bool devices = argc > 1 && !SDL_strcmp(argv[1], "--devices");
	bool check_disc = argc > 1 && !SDL_strcmp(argv[1], "--check-disc");
	bool test = devices || check_disc || (argc > 1 && !SDL_strcmp(argv[1], "--test"));
	int arg = test ? 2 : 1;
	char const *image = NULL;
	if (check_disc && argc == 3)
		image = argv[2];
	else if (!check_disc && argc == arg + 2 && !SDL_strcmp(argv[arg], "--image"))
		image = argv[arg + 1];
	else if (check_disc || argc != arg)
	{
		fprintf(stderr, "Usage: desktop_host [--test|--devices] [--image PATH] | --check-disc PATH\n");
		return 2;
	}
	if (test && !check_disc && !test_failed_start())
	{
		fprintf(stderr, "Failure recovery check failed: %s\n", SDL_GetError());
		return 1;
	}
	for (int i = 0; i < (test ? 2 : 1); i++)
	{
		bool success = start_offline(image, test, devices, check_disc);
		if (!success)
			fprintf(stderr, "Desktop host failed: %s\n", SDL_GetError());
		dvd_close();
		window_close();
		if (!success || dvd_file_count() || SDL_WasInit(0) || window_handle() || audio_output_device())
			return 1;
	}
	if (test)
		puts("Verified shutdown and restart");
	return 0;
}
