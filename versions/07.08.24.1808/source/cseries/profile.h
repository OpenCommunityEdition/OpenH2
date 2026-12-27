#ifndef __PROFILE_H__
#define __PROFILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_profile_history_count = 120
};

enum e_profile_mode
{
	_profile_mode_cpu = 0,
	_profile_mode_cpu_render,
	_profile_mode_cpu_game,
	_profile_mode_overview,
	_profile_mode_render,
	_profile_mode_game,
	_profile_mode_object_types,
	_profile_mode_object_definitions,
	_profile_mode_collision,
	_profile_mode_collision_vector,
	_profile_mode_gpu,
	_profile_mode_pushbuffer,
	_profile_mode_d3d_stalls,
	_profile_mode_io,
	_profile_mode_fastcap,
	_profile_mode_fastcap_render,
	_profile_mode_fastcap_game,
	k_profile_mode_count,
	_profile_mode_none = NONE
};

enum e_profile_sort_mode
{
	_profile_sort_name = 0,
	_profile_sort_average_time,
	_profile_sort_total_time,
	k_profile_sort_mode_count
};

enum e_profile_dump_format
{
	_profile_dump_format_text = 0,
	_profile_dump_format_table,
	NUMBER_OF_PROFILE_DUMP_FORMAT_MODES
};

/* What one interval of the profiler covers. */
enum
{
	_profile_interval_frame = 0,
	_profile_interval_render,
	_profile_interval_game_tick,
	k_profile_interval_count
};

/* Time is attributed to the subsystems of one of these systems, depending on the mode. */
enum
{
	_profile_system_frame = 0,
	_profile_system_render,
	_profile_system_game,
	_profile_system_object_types,
	k_profile_system_count
};

enum
{
	_profile_frame_subsystem_frame = 0,
	_profile_frame_subsystem_game0,
	_profile_frame_subsystem_game1,
	_profile_frame_subsystem_game2,
	_profile_frame_subsystem_game3,
	_profile_frame_subsystem_game_frame,
	_profile_frame_subsystem_render,
	_profile_frame_subsystem_render_debug,
	_profile_frame_subsystem_networking,
	_profile_frame_subsystem_interface,
	_profile_frame_subsystem_sound,
	_profile_frame_subsystem_io,
	_profile_frame_subsystem_throttle,
	_profile_frame_subsystem_blocking_io,
	_profile_frame_subsystem_gpu,
	_profile_frame_subsystem_stall,
	_profile_frame_subsystem_pushbuffer,
	k_profile_frame_subsystem_count
};

enum
{
	_profile_render_subsystem_render = 0,
	_profile_render_subsystem_visibility,
	_profile_render_subsystem_lod,
	_profile_render_subsystem_submit,
	_profile_render_subsystem_rasterizer,
	_profile_render_subsystem_skinning,
	_profile_render_subsystem_shadow,
	_profile_render_subsystem_debug,
	_profile_render_subsystem_old_particles,
	_profile_render_subsystem_particles,
	k_profile_render_subsystem_count
};

enum
{
	_profile_game_subsystem_game = 0,
	_profile_game_subsystem_script,
	_profile_game_subsystem_ai,
	_profile_game_subsystem_object_update,
	_profile_game_subsystem_object_move,
	_profile_game_subsystem_object_postupdate,
	_profile_game_subsystem_havok,
	_profile_game_subsystem_impacts,
	_profile_game_subsystem_players,
	_profile_game_subsystem_simulation,
	_profile_game_subsystem_effects,
	_profile_game_subsystem_lights,
	_profile_game_subsystem_game_engine,
	_profile_game_subsystem_interface,
	k_profile_game_subsystem_count
};

/* ---------- macros */

#define profile_enter(section) \
	if (profile_global_enable) \
	{ \
		profile_enter_private(&section); \
	}

#define profile_exit(section) \
	if (profile_global_enable) \
	{ \
		profile_exit_private(&section); \
	}

/* ---------- types */

struct profile_section
{
	char const *name;
	long cookie;
	bool active;
	short stack_depth;
	short recursion_count;
	__int64 start_time;
	__int64 start_perf_count[2];
	long duration_total_calls;
	__int64 duration_total_time;
	long duration_calls[k_profile_history_count];
	__int64 duration_time[k_profile_history_count];
	long interval_count;
	long interval_calls;
	__int64 interval_time;
	__int64 inclusive_perf_count[2];
	long total_calls;
	__int64 total_time;
	long peak_interval_calls;
	__int64 peak_interval_time;
};

/* ---------- forward declarations */

struct s_file_reference;

/* ---------- prototypes */

void profile_initialize(void);
void profile_dispose(void);
bool profile_active(void);
void profile_set_mode_by_name(char const *name);
void profile_summary_cycle(void);
void profile_mode_cycle(long step);
void profile_reset(void);
void profile_dump_frame(void);
void profile_freeze_toggle(void);
__int64 profile_get_time(void);
__int64 profile_get_timer_frequency(void);
real profile_time_to_msec(__int64 start_time, __int64 end_time);
void profile_frame_start(void);
void profile_frame_end(void);
void profile_render_start(void);
void profile_render_end(void);
void profile_game_tick_start(void);
void profile_game_tick_end(void);
real profile_get_interval_count(long interval_index);
bool profile_object_definition_time_enabled(void);
void profile_attribute_enter_private(long system, long subsystem);
void profile_attribute_exit_private(long system, long subsystem);
void profile_attribute_direct(long system, long subsystem, real subsystem_msec);
void profile_generate_dump_file_reference(s_file_reference *reference, char const *suffix);
void profile_dump(char const *name, e_profile_sort_mode sort_mode, e_profile_dump_format format_mode, long maximum_section_count, char *buffer, long buffer_size, short *section_indices, bool active_only);
void profile_sections_activate(char const *name);
void profile_sections_deactivate(char const *name);
void profile_enable_artist_profiling(long artist_mode);
void profile_enter_private(profile_section *section);
void profile_exit_private(profile_section *section);

/* ---------- globals */

extern bool profile_summary_enabled;
extern bool profile_summary_objects_enabled;
extern bool profile_summary_graphics_enabled;
extern bool profile_summary_ai_enabled;
extern bool profile_global_enable;
extern bool profile_rasterizer_enabled;
extern bool profile_dump_one_frame;
extern bool profile_interval_dump_enable;
extern real profile_interval_dump_threshold;
extern real profile_interval_dump_suppression_timeout;
extern long profile_fastcap_profile_buffer_size_bytes;
extern char const *profile_dump_directory;

/* ---------- classes */

/* Enters a section and leaves it at the end of the scope. */
class c_profile_section_scoped
{
public:
	c_profile_section_scoped(profile_section *section) :
		m_section(section)
	{
		if (profile_global_enable)
		{
			profile_enter_private(m_section);
		}
	}

	~c_profile_section_scoped()
	{
		if (profile_global_enable)
		{
			profile_exit_private(m_section);
		}
	}

private:
	profile_section *m_section;
};

/* Attributes the time until the end of the scope to a subsystem. */
class c_profile_attribute_scoped
{
public:
	c_profile_attribute_scoped(long system, long subsystem) :
		m_system(system),
		m_subsystem(subsystem)
	{
		profile_attribute_enter_private(m_system, m_subsystem);
	}

	~c_profile_attribute_scoped()
	{
		profile_attribute_exit_private(m_system, m_subsystem);
	}

private:
	long m_system;
	long m_subsystem;
};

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
	static real cycles_to_seconds(__int64 cycles);

	__int64 total_elapsed_time_in_cycles() const;
	real total_elapsed_time_in_seconds() const;

private:
	__int64 get_current_delta() const;
	static __int64 get_absolute_time();

	__int64 m_total_time;
	__int64 m_start_time;
	bool m_paused;
};

/* ---------- inline code */

inline ENUM_POSTFIX_INCREMENT(e_profile_mode)

#ifdef _XBOX
inline __int64 RDTSC(void)
#else
inline __declspec(naked) __int64 RDTSC(void)
#endif
{
	__asm rdtsc
#ifndef _XBOX
	__asm ret
#endif
}

#endif // __PROFILE_H__
