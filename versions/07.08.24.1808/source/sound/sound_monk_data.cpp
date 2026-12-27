/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>
#include <math.h>
#ifdef TAG_BUILD
#include <new>
#endif

/* The singing that the maps' loading screen plays: four copies of one voice, each at a pitch and a rhythm of its own, that fade in one after the other.
	Only monk_data_decompressed_size_in_bytes, monk_event and the names of the locals and structure members in assertions and in the tables of the locals are
	from the programs. All other names are ours. */

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_monk_data.cpp"

enum
{
	k_monk_data_size = 18396,
	k_monk_count = 4
};

/* of shell.h; what the flag is called is a guess */
enum e_shell_command_line_flag
{
	_shell_command_line_flag_no_sound = 2
};

/* ---------- prototypes */

/* sound_dsound_pc.cpp has it at about this place; the names of the function and of its parameters are guesses */
long xbox_adpcm_decompress(void const *compressed_data, long compressed_size, void *samples, long *samples_size, long channel_count);
bool shell_command_line_flag_is_set(e_shell_command_line_flag flag);

void monks_start(void);
void monks_stop(void);
void monks_set_volume(real volume);
static long monk_data_decompressed_size_in_bytes(void);
static void monks_update(real seconds);
static DWORD WINAPI monk_thread(void *parameter);

/* ---------- types */

struct monk_fade
{
	real lower;
	real upper;
};

/* the beginning of the real one */
struct window_data
{
	HINSTANCE hInstance;
	HWND hWnd;
};

/* ---------- globals */

extern window_data window_globals;

/* Xbox ADPCM, one channel. The sound itself is not part of this source. */
static byte const monk_data[k_monk_data_size] = { 0 };

static long monk_volumes[k_monk_count];
static IDirectSoundBuffer *monk_buffers[k_monk_count];
static IDirectSound8 *monk_direct_sound;
static long monk_master_volume;
static long monk_maximum_volume = DSBVOLUME_MAX;
static HANDLE monk_event;
static HANDLE monk_thread_handle;

static unsigned long monk_frequencies[k_monk_count] = { 21738, 16290, 29008, 10876 };
static long monk_minimum_volume = -9600;
static long monk_initial_volume = DSBVOLUME_MIN;
static real monk_volume_ranges[k_monk_count] = { 3500.0f, 4500.0f, 3500.0f, 4500.0f };

/* in seconds */
static monk_fade monk_fade_bounds[k_monk_count] =
{
	{ 0.0f, 20.0f },
	{ 2.0f, 20.0f },
	{ 3.5f, 20.0f },
	{ 5.5f, 20.0f }
};

static unsigned long monk_update_interval = 100;

/* ---------- inline code */

template<typename t_interface>
inline void release_interface(t_interface **object)
{
	if (*object)
	{
		(*object)->Release();
		*object = NULL;
	}
}

/* ---------- public code */

static long monk_data_decompressed_size_in_bytes(void)
{
	long audio_samples_size;

	xbox_adpcm_decompress(monk_data, k_monk_data_size, NULL, &audio_samples_size, 1);

	return audio_samples_size;
}

void monks_start(void)
{
	if (monk_thread_handle)
	{
		return;
	}

	long monk_index;
	bool success = window_globals.hWnd != NULL;
	DSBUFFERDESC dsb;
	WAVEFORMATEX wfex;

	wfex.wFormatTag = WAVE_FORMAT_PCM;
	wfex.wBitsPerSample = 16;
	wfex.nChannels = 1;
	wfex.nBlockAlign = 2;
	wfex.nSamplesPerSec = 22050;
	wfex.nAvgBytesPerSec = 44100;
	wfex.cbSize = 0;

	if (shell_command_line_flag_is_set(_shell_command_line_flag_no_sound))
	{
		success = false;
	}

	success = success && SUCCEEDED(DirectSoundCreate8(NULL, &monk_direct_sound, NULL));
	success = success && SUCCEEDED(monk_direct_sound->SetCooperativeLevel(window_globals.hWnd, DSSCL_PRIORITY));

	byte *samples = NULL;

	if (success)
	{
		samples = new byte[monk_data_decompressed_size_in_bytes()];
		success = samples != NULL;
	}

	long decoded = 0;

	if (success)
	{
		xbox_adpcm_decompress(monk_data, k_monk_data_size, samples, &decoded, 1);
		match_assert(THIS_FILE, 586, decoded == monk_data_decompressed_size_in_bytes());
	}

	csmemset(&dsb, 0, sizeof(dsb));
	dsb.dwSize = sizeof(dsb);
	dsb.dwFlags = DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLVOLUME | DSBCAPS_GLOBALFOCUS | DSBCAPS_LOCDEFER;
	dsb.dwBufferBytes = decoded;
	dsb.lpwfxFormat = &wfex;

	for (monk_index = 0; success && monk_index < k_monk_count; monk_index++)
	{
		void *pv1;
		void *pv2;
		DWORD cb1;
		DWORD cb2;

		success = success && SUCCEEDED(monk_direct_sound->CreateSoundBuffer(&dsb, &monk_buffers[monk_index], NULL));
		success = success && SUCCEEDED(monk_buffers[monk_index]->Lock(0, 0, &pv1, &cb1, &pv2, &cb2, DSBLOCK_ENTIREBUFFER));
		match_assert(THIS_FILE, 602, pv2 == 0);
		match_assert(THIS_FILE, 603, cb1 == dsb.dwBufferBytes);

		if (success)
		{
			csmemcpy(pv1, samples, decoded);
		}

		success = success && SUCCEEDED(monk_buffers[monk_index]->Unlock(pv1, cb1, pv2, cb2));
		success = success && SUCCEEDED(monk_buffers[monk_index]->SetFrequency(monk_frequencies[monk_index]));
		monk_volumes[monk_index] = monk_initial_volume;
	}

	if (success && !monk_event)
	{
#ifdef TAG_BUILD
		monk_event = CreateEventW(NULL, FALSE, FALSE, NULL);
#else
		monk_event = CreateEventA(NULL, FALSE, FALSE, NULL);
#endif
		success = monk_event != NULL;
	}

	if (success)
	{
		monks_set_volume(1.0f);
		monk_thread_handle = CreateThread(NULL, 0, monk_thread, NULL, 0, NULL);
	}

	delete[] samples;
}

static void monks_update(real seconds)
{
	for (long monk_index = 0; monk_index < k_monk_count; monk_index++)
	{
		real scale;

		if (seconds < monk_fade_bounds[monk_index].lower)
		{
			scale = 0.0f;
		}
		else if (seconds > monk_fade_bounds[monk_index].upper)
		{
			scale = 1.0f;
		}
		else
		{
			scale = (seconds - monk_fade_bounds[monk_index].lower) / (monk_fade_bounds[monk_index].upper - monk_fade_bounds[monk_index].lower);
		}

		scale = pow((real)sin(scale * 3.1415), 0.3f);

		if (monk_buffers[monk_index])
		{
			long volume = (long)((real)(monk_master_volume - 5000) + monk_volume_ranges[monk_index] * scale);

			volume = PIN(volume, monk_minimum_volume, monk_maximum_volume);

			if (volume != monk_volumes[monk_index])
			{
				monk_buffers[monk_index]->SetVolume(volume);
				monk_volumes[monk_index] = volume;
			}
		}
	}
}

void monks_set_volume(real volume)
{
	long const minimum_volume = -5000;
	long master_volume = (long)((1.0f - volume) * minimum_volume);

	master_volume = PIN(master_volume, minimum_volume, 0);
	monk_master_volume = master_volume;
}

void monks_stop(void)
{
	if (monk_thread_handle)
	{
		SetEvent(monk_event);
		WaitForSingleObject(monk_thread_handle, INFINITE);
		CloseHandle(monk_thread_handle);
		monk_thread_handle = NULL;
	}

	for (long monk_index = 0; monk_index < k_monk_count; monk_index++)
	{
		if (monk_buffers[monk_index])
		{
			monk_buffers[monk_index]->Stop();
			release_interface(&monk_buffers[monk_index]);
		}
	}

	release_interface(&monk_direct_sound);
}

static DWORD WINAPI monk_thread(void *parameter)
{
	match_assert(THIS_FILE, 720, monk_event);
	monks_update(0.0f);

	for (long monk_index = 0; monk_index < k_monk_count; monk_index++)
	{
		monk_buffers[monk_index]->Play(0, 0xFFFFFFFF, DSBPLAY_LOOPING);
	}

	unsigned long start_ticks = GetTickCount();

	for (;;)
	{
		if (WaitForSingleObject(monk_event, monk_update_interval) == WAIT_OBJECT_0)
		{
			break;
		}

		real seconds = (GetTickCount() - start_ticks) / 1000.0f;

		monks_update(seconds);
	}

	return 0;
}
