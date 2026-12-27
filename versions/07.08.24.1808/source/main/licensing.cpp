/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "main/licensing.h"
#include "sound/miles_sound_system.h"
#include "sound/sound_manager.h"

/* ---------- constants */

#define THIS_FILE "..\\main\\licensing.cpp"

enum
{
	k_licensing_sound_interval_milliseconds = 50,
	k_licensing_thread_timeout_milliseconds = 1000,

	/* AIL_get_preference: from its use the length of the mix ahead; the name is ours */
	_miles_preference_mix_fragment_count = 42
};

/* ---------- globals */

/* two names come from assertions, the others are ours */

XLIVE_PROTECTED_BUFFER *g_licsec;

static bool g_licensing_systems_initialized;
static HANDLE g_licensing_thread_event;
static HANDLE g_licensing_thread_handle;
static long g_licensing_mix_fragment_count;

/* ---------- code */

void licensing_systems_dispose(void)
{
	if (g_licensing_thread_event)
	{
		CloseHandle(g_licensing_thread_event);
		g_licensing_thread_event = NULL;
	}

	g_licensing_systems_initialized = false;
}

void licensing_systems_initialize(void)
{
	g_licensing_systems_initialized = true;
	g_licensing_thread_event = CreateEventA(NULL, FALSE, FALSE, NULL);

	if (!g_licensing_systems_initialized)
	{
		licensing_systems_dispose();
	}
}

static void licensing_serve_sound(void)
{
	sound_render();
	AIL_serve();
}

static DWORD WINAPI licensing_sound_thread(void *parameter)
{
	DWORD wait_result;

	while ((wait_result = WaitForSingleObject(g_licensing_thread_event, k_licensing_sound_interval_milliseconds)) == WAIT_TIMEOUT)
	{
		licensing_serve_sound();
	}

	match_assert(THIS_FILE, 144, wait_result==WAIT_OBJECT_0);

	return 0;
}

/* The check of the license takes long: meanwhile a thread keeps the sound going, and the mixer works further ahead. */
void licensing_start_sound_thread(void)
{
	match_assert(THIS_FILE, 69, g_licensing_systems_initialized);

	if (g_licensing_systems_initialized && !sound_is_disabled())
	{
		match_assert(THIS_FILE, 78, g_licensing_thread_handle==NULL);

		if (g_licensing_thread_handle == NULL)
		{
			g_licensing_mix_fragment_count = AIL_get_preference(_miles_preference_mix_fragment_count);
			AIL_set_preference(_miles_preference_mix_fragment_count, 2 * g_licensing_mix_fragment_count);
			licensing_serve_sound();

			g_licensing_thread_handle = CreateThread(NULL, 0, licensing_sound_thread, NULL, 0, NULL);
			SetThreadPriority(g_licensing_thread_handle, THREAD_PRIORITY_ABOVE_NORMAL);
		}
	}
}

void licensing_stop_sound_thread(void)
{
	match_assert(THIS_FILE, 98, g_licensing_systems_initialized);

	if (g_licensing_systems_initialized && g_licensing_thread_handle)
	{
		SetEvent(g_licensing_thread_event);

		DWORD wait_result = WaitForSingleObject(g_licensing_thread_handle, k_licensing_thread_timeout_milliseconds);
		match_assert(THIS_FILE, 115, wait_result!=WAIT_TIMEOUT);

		CloseHandle(g_licensing_thread_handle);
		g_licensing_thread_handle = NULL;

		licensing_serve_sound();
		AIL_set_preference(_miles_preference_mix_fragment_count, g_licensing_mix_fragment_count);
	}
}
