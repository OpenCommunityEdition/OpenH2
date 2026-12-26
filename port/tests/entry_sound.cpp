/* ---------- headers */

#include "entry_sound.inc"
#include "audio/audio_output.h"
#include "audio/sound_startup.h"

#include <stdexcept>

/* ---------- constants */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "sound line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- prototypes */

decltype(sound_initialize) host_sound_initialize;
decltype(sound_dispose) host_sound_dispose;
void check_sound_cache(s_data_array *sounds, s_lruv_cache *cache);

/* ---------- code */

static void check_array(s_data_array *data, long count, long size)
{
	CHECK(data && data->valid && data->maximum_count == count && data->size == size);
	CHECK(!data->actual_count && data->allocation == g_no_allocation);
}

/* Only the entry check supplies the missing DirectSound boundary.
   Exercise both manager branches with the host PCM device, without mixing. */
bool platform_sound_initialize(s_sound_preferences const *preferences)
{
	CHECK(SDL_WasInit(SDL_INIT_GAMEPAD) && !SDL_WasInit(SDL_INIT_AUDIO));
	CHECK(preferences->physical_source_counts[0] == 40 && preferences->physical_source_counts[1] == 41);
	CHECK(preferences->physical_source_counts[2] == 1 && preferences->physical_3d_voice_count == 51);
	CHECK(g_sound_manager_globals->active && !g_sound_manager_globals->fully_initialized);
	check_array(g_sound_data, 384, 0xBC);
	check_array(g_sound_playback_controller_data, 64, 0x1C);
	CHECK(g_default_playback_controller);
	/* The seed varies. Shipping starts with both synchronization bits set. */
	byte const *controller = (byte const *)g_default_playback_controller;
	CHECK(controller[2] == 0x80 && controller[3] == 0x80);
	check_array(g_looping_sound_data, 128, 0xD4);
	check_array(g_sound_effect_data, 16, 0x14);
	check_array(g_voice_data, 51, 0x6C);
	if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
	{
		fprintf(stderr, "Sound output unavailable: %s\n", SDL_GetError());
		return false;
	}
	CHECK(audio_output_start() && audio_output_device());
	if (SDL_getenv("OPENH2_TEST_SOUND_PLATFORM_FAULT"))
		throw std::runtime_error("Test fault after opening sound output");
	return true;
}

void platform_sound_dispose(void)
{
	CHECK(SDL_WasInit(SDL_INIT_GAMEPAD) && !xbox_sound_cache_globals.cache);
	CHECK(g_sound_manager_globals && g_voice_data && g_sound_effect_data && g_looping_sound_data);
	CHECK(g_sound_playback_controller_data && g_default_playback_controller);
	audio_output_stop();
	if (SDL_WasInit(SDL_INIT_AUDIO))
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

void check_sound_initialize(void)
{
	long remaining = physical_memory_get_remaining();
	if (SDL_getenv("OPENH2_TEST_SOUND_MEMORY"))
	{
		long pressure = remaining - k_sound_cache_size + k_physical_memory_page_size;
		void *base = _physical_memory_malloc(_memory_stage_game_initialize, "test", pressure, 0, __FILE__, __LINE__);
		CHECK(base);
		physical_memory_free(base);
		CHECK(physical_memory_get_remaining() == k_sound_cache_size - k_physical_memory_page_size);
	}
	host_sound_initialize();
	s_sound_manager_globals *globals = g_sound_manager_globals;
	CHECK(globals && globals->active && !sound_is_active());
	CHECK(globals->active_reverbs[0].sound_environment_index == NONE);
	CHECK(globals->active_reverbs[0].azimuth_image.end_angle == 2.0f * _pi);
	CHECK(globals->active_reverbs[1].sound_environment_index == NONE);
	CHECK(!globals->active_reverbs[1].azimuth_image.end_angle);

	s_xbox_sound_cache_globals &cache = xbox_sound_cache_globals;
	check_sound_cache(cache.cache_sounds, cache.cache);
	CHECK(remaining - physical_memory_get_remaining() == 0x300000);
	CHECK(cache.base_address && physical_memory_range_writable(cache.base_address, 0x300000));

	/* The second reference neither allocates again nor closes the first device. */
	SDL_AudioDeviceID device = audio_output_device();
	CHECK((device != 0) == !strcmp(SDL_getenv("SDL_AUDIO_DRIVER"), "dummy"));
	host_sound_initialize();
	if (SDL_getenv("OPENH2_TEST_SOUND_SHARED_FAULT"))
		throw std::runtime_error("Test fault with two sound references");
	host_sound_dispose();
	CHECK(globals == g_sound_manager_globals && audio_output_device() == device);
	CHECK(globals->fully_initialized == (device != 0));
	CHECK(globals->channel_count == (device ? 73 : 0) && globals->voice_count == (device ? 51 : 0));
	for (short i = 0; i < MAXIMUM_SOUND_SOURCES; i++)
	{
		sound_channel_datum expected = {};
		if (i < globals->channel_count)
		{
			expected.sound_index = expected.managed_voice_index = NONE;
			expected.hardware_source_index = expected.hardware_voice_index = NONE;
			expected.type_index = i < 36 ? _sound_channel_source_mono :
				i < 72 ? _sound_channel_source_stereo : _sound_channel_source_codec;
		}
		CHECK(!memcmp(&g_sound_channels[i], &expected, sizeof(expected)));
	}
}

void check_sound_disposed(void)
{
	CHECK(!audio_output_device() && !SDL_WasInit(SDL_INIT_AUDIO));
	CHECK(!g_sound_manager_globals && !g_sound_channels && !g_sound_data);
	CHECK(!g_sound_playback_controller_data && !g_default_playback_controller);
	CHECK(!g_voice_data && !g_sound_effect_data && !g_looping_sound_data);
	CHECK(!xbox_sound_cache_globals.cache && !xbox_sound_cache_globals.cache_sounds);
	CHECK(!xbox_sound_cache_globals.base_address);
}
