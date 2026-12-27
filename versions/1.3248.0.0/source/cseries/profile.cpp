#include "cseries/cseries.h"
#include "cseries/profile.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\profile.cpp"

typedef int BOOL;
extern "C" __declspec(dllimport) BOOL QueryPerformanceCounter(__int64 *);
extern "C" __declspec(dllimport) BOOL QueryPerformanceFrequency(__int64 *);
extern "C" __declspec(dllimport) unsigned long GetTickCount();

static __int64 timer_frequency;
static bool calibrated;

void profile_initialize(void)
{
	QueryPerformanceFrequency(&timer_frequency);
	calibrated = true;
}

void profile_enter(wchar_t const *name)
{
}

void profile_exit(void)
{
}

__int64 profile_get_time(void)
{
	__int64 time;

	QueryPerformanceCounter(&time);

	return time;
}

__int64 profile_get_timer_frequency(void)
{
	if (!calibrated)
	{
		profile_initialize();
	}

	return timer_frequency;
}

float profile_time_to_msec(__int64 start_time, __int64 end_time)
{
	return (float)((end_time - start_time) * 1000 / (double)profile_get_timer_frequency());
}

c_stop_watch::c_stop_watch()
{
	m_total_time = 0;
	m_start_time = get_absolute_time();
	m_paused = false;
}

c_stop_watch::c_stop_watch(bool start_paused)
{
	m_total_time = 0;
	m_start_time = get_absolute_time();
	m_paused = start_paused;
}

__int64 c_stop_watch::start()
{
	__int64 result = total_elapsed_time_in_cycles();

	if (m_paused)
	{
		m_paused = false;
		m_start_time = get_absolute_time();
	}

	return result;
}

__int64 c_stop_watch::hold()
{
	if (!m_paused)
	{
		m_total_time += get_current_delta();
		m_paused = true;
	}

	return m_total_time;
}

__int64 c_stop_watch::reset()
{
	__int64 result = stop();

	start();

	return result;
}

__int64 c_stop_watch::stop()
{
	__int64 result = hold();

	m_total_time = 0;

	return result;
}

__int64 c_stop_watch::get_current_delta() const
{
	__int64 result = 0;

	match_assert(THIS_FILE, 2678, !m_paused);

	result = get_absolute_time() - m_start_time;

	if (result < 0)
	{
		result = 0;
	}

	return result;
}

__int64 c_stop_watch::get_absolute_time()
{
	__int64 result = 0;

	__int64 time;
	BOOL success = QueryPerformanceCounter(&time);

	match_assert(THIS_FILE, 2698, success);

	if (success)
	{
		result = time;
	}
	else
	{
		result = GetTickCount();
	}

	return result;
}

__int64 c_stop_watch::cycles_per_second()
{
	__int64 result = 1000;

	__int64 frequency;
	BOOL success = QueryPerformanceFrequency(&frequency);

	match_assert(THIS_FILE, 2719, success);

	if (success)
	{
		result = frequency;
	}

	return result;
}

float c_stop_watch::cycles_to_seconds(__int64 cycles)
{
	__int64 cycles_per_second = c_stop_watch::cycles_per_second();
	__int64 seconds = cycles / cycles_per_second;
	__int64 remainder = cycles - seconds * cycles_per_second;
	float result = (float)remainder / (float)cycles_per_second;

	result += (float)seconds;

	return result;
}

__int64 c_stop_watch::total_elapsed_time_in_cycles() const
{
	__int64 result = m_total_time;

	if (!m_paused)
	{
		result += get_current_delta();
	}

	return result;
}

float c_stop_watch::total_elapsed_time_in_seconds() const
{
	__int64 cycles = total_elapsed_time_in_cycles();
	float time_in_seconds = cycles_to_seconds(cycles);

	return time_in_seconds;
}

void (*g_profile_render_enter)(wchar_t const *name);
void (*g_profile_render_exit)(void);

void profile_render_enter(wchar_t const *name)
{
	if (g_profile_render_enter)
	{
		g_profile_render_enter(name);
	}
}

void profile_render_exit(void)
{
	if (g_profile_render_exit)
	{
		g_profile_render_exit();
	}
}

extern "C" unsigned __int64 *__local_stdio_printf_options(void);
extern "C" __declspec(dllimport) int __stdio_common_vsprintf(unsigned __int64 options, char *buffer, size_t size, char const *format, void *locale, va_list args);
void ascii_string_to_wchar_string(char const *src, wchar_t *dest, long count);

void (*g_profile_render_marker)(wchar_t const *name);

static inline int _vsnprintf(char *buffer, size_t capacity, char const *format, va_list arguments)
{
	int result = __stdio_common_vsprintf(*__local_stdio_printf_options() | 1, buffer, capacity, format, NULL, arguments);
	return result < 0 ? -1 : result;
}

void profile_render_marker(char const *format, ...)
{
	if (g_profile_render_marker && format)
	{
		char name[256];
		wchar_t wide_name[256];
		va_list arguments;
		va_start(arguments, format);
		_vsnprintf(name, sizeof(name) - 1, format, arguments);
		va_end(arguments);
		name[sizeof(name) - 1] = 0;
		ascii_string_to_wchar_string(name, wide_name, 256);
		g_profile_render_marker(wide_name);
	}
}
