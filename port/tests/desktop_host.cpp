/* ---------- headers */

#include "gpu/gpu_sdl.h"
#include "rasterizer/rasterizer_preinitialize.h"
#include "audio/audio_output.h"
#include "cache/retail.h"
#include "files/dvd.h"
#include "online/local_users.h"
#include "offline.h"

#include <SDL3/SDL_main.h>
#include <stdio.h>

/* ---------- constants */

enum
{
	k_postmix_frames = 64
};

/* ---------- globals */

static SDL_AtomicInt captured_frames;
static float postmix[k_postmix_frames][k_output_channels];

/* ---------- private code */

static void SDLCALL capture(void *, SDL_AudioSpec const *format, float *samples, int bytes)
{
	if (format->channels < k_output_channels)
		return;
	int count = SDL_GetAtomicInt(&captured_frames);
	int length = bytes / sizeof(float);
	for (int i = 0; count < k_postmix_frames && i + 1 < length; i += format->channels)
	{
		if (!count && samples[i] == 0 && samples[i + 1] == 0)
			continue;
		postmix[count][0] = samples[i];
		postmix[count][1] = samples[i + 1];
		count++;
	}
	SDL_SetAtomicInt(&captured_frames, count);
}

static bool test_postmix(void)
{
	float samples[k_output_channels * k_output_frames] = {};
	for (int i = 120; i < 180; i++)
	{
		samples[i * 2] = 0.02f;
		samples[i * 2 + 1] = -0.01f;
	}
	SDL_SetAtomicInt(&captured_frames, 0);
	if (!SDL_SetAudioPostmixCallback(audio_output_device(), capture, NULL))
		return false;

	bool queued = audio_output_play(samples, k_output_frames);
	Uint64 start = SDL_GetTicks();
	while (queued && SDL_GetAtomicInt(&captured_frames) < k_postmix_frames && SDL_GetTicks() - start < 3000)
		SDL_Delay(5);

	if (!SDL_SetAudioPostmixCallback(audio_output_device(), NULL, NULL) || !queued)
		return false;
	if (SDL_GetAtomicInt(&captured_frames) != k_postmix_frames)
		return SDL_SetError("Incomplete SDL postmix capture");
	if (SDL_getenv("OPENH2_TEST_POSTMIX") && !SDL_strcmp(SDL_GetCurrentAudioDriver(), "dummy"))
	{
		SDL_AudioSpec format;
		if (!SDL_GetAudioDeviceFormat(audio_output_device(), &format, NULL) ||
			format.freq != k_output_rate || format.channels != k_output_channels)
			return SDL_SetError("Expected stereo dummy output at 48 kHz");
		printf("Postmix PCM");
		for (auto const &frame : postmix)
			printf(" %d %d", int(SDL_roundf(frame[0] * 32768)), int(SDL_roundf(frame[1] * 32768)));
		putchar('\n');
	}
	for (auto const &frame : postmix)
		if (frame[0] > 0.001f && SDL_fabsf(frame[0] + 2.0f * frame[1]) < 0.0001f)
			return true;
	return SDL_SetError("Stereo marker missing from SDL postmix");
}

static bool test_audio(void)
{
	if (!test_postmix())
		return false;
	audio_output_stop();
	if (!audio_output_start())
		return false;
	SDL_AudioDeviceID device = audio_output_device();
	if (!SDL_PauseAudioDevice(device))
		return false;

	float samples[k_output_channels * k_output_frames] = {};
	for (long i = 0; i < 4; i++)
		if (!audio_output_play(samples, k_output_frames))
			return false;
	if (audio_output_play(samples, 1))
		return SDL_SetError("Paused audio device accepted more than four blocks");
	SDL_ClearError();

	SDL_Event event = {};
	event.type = SDL_EVENT_AUDIO_DEVICE_REMOVED;
	event.adevice.which = device;
	event.adevice.recording = true;
	if (!SDL_PushEvent(&event) || !window_update() || audio_output_device() != device)
		return SDL_SetError("Recording event interrupted playback");
	event.adevice.recording = false;
	if (!SDL_PushEvent(&event) || !window_update())
		return false;
	if (audio_output_device() || audio_output_play(samples, k_output_frames))
		return SDL_SetError("Removed audio device retained a playback stream");
	SDL_ClearError();

	event.type = SDL_EVENT_AUDIO_DEVICE_ADDED;
	int count;
	SDL_AudioDeviceID *devices = SDL_GetAudioPlaybackDevices(&count);
	if (!devices || !count)
	{
		SDL_free(devices);
		return SDL_SetError("No playback device to reopen");
	}
	event.adevice.which = devices[0];
	SDL_free(devices);
	if (!SDL_PushEvent(&event) || !window_update() || !audio_output_device())
		return SDL_SetError("Playback device did not reopen");
	event.type = SDL_EVENT_AUDIO_DEVICE_REMOVED;
	event.adevice.which = device;
	if (!SDL_PushEvent(&event) || !window_update() || !test_postmix())
		return false;
	printf("Captured stereo postmix before and after playback device events (%s)\n", SDL_GetCurrentAudioDriver());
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
	if (state.focused || state.keys[SDL_SCANCODE_W] || state.mouse_x ||
		state.pads[port].buttons[SDL_GAMEPAD_BUTTON_SOUTH] || state.pads[port].axes[SDL_GAMEPAD_AXIS_LEFTX])
		return SDL_SetError("Stale input after focus loss");
	if (!SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, -15000))
		return false;
	SDL_UpdateJoysticks();
	if (!window_update() || !push_event(SDL_EVENT_WINDOW_FOCUS_GAINED) || !window_update())
		return false;
	input_update(&state);
	if (!state.focused || !state.pads[port].buttons[SDL_GAMEPAD_BUTTON_SOUTH] ||
		state.pads[port].axes[SDL_GAMEPAD_AXIS_LEFTX] != -15000 || state.mouse_x)
		return SDL_SetError("Gamepad state lost across focus change");
	if (!SDL_DetachVirtualJoystick(id) || !window_update())
		return false;
	input_update(&state);
	if (state.pads[port].handle)
		return SDL_SetError("Virtual gamepad did not disconnect");
	SDL_JoystickID replacement = SDL_AttachVirtualJoystick(&desc);
	if (!replacement || !window_update())
		return false;
	SDL_Event stale = {};
	stale.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
	stale.gbutton.which = id;
	stale.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
	stale.gbutton.down = true;
	if (!SDL_PushEvent(&stale) || !window_update())
		return false;
	input_update(&state);
	if (state.pads[port].identifier != replacement || state.pads[port].buttons[SDL_GAMEPAD_BUTTON_SOUTH] ||
		state.pads[port].axes[SDL_GAMEPAD_AXIS_LEFTX])
		return SDL_SetError("Reconnected gamepad inherited stale input");
	if (!SDL_DetachVirtualJoystick(replacement) || !window_update())
		return false;
	puts("Verified keyboard, mouse, gamepad focus recovery and reconnect");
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
		bool presented;
		if (vulkan_preinitialize(640, 480, &presented) || presented)
			return SDL_SetError("Preinitialisation replaced an active device");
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
