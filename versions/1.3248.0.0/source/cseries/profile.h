#pragma once

class c_stop_watch
{
public:
	c_stop_watch();
	c_stop_watch(bool start_paused);

	__int64 start();
	__int64 hold();
	__int64 reset();
	__int64 stop();

	static __int64 cycles_per_second();
	static float cycles_to_seconds(__int64 cycles);

	__int64 total_elapsed_time_in_cycles() const;
	float total_elapsed_time_in_seconds() const;

private:
	__int64 get_current_delta() const;
	static __int64 get_absolute_time();

	__int64 m_total_time;
	__int64 m_start_time;
	bool m_paused;
};

void profile_initialize(void);
void profile_enter(wchar_t const *name);
void profile_exit(void);
__int64 profile_get_time(void);
__int64 profile_get_timer_frequency(void);
float profile_time_to_msec(__int64 start_time, __int64 end_time);
