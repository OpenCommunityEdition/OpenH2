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
	_profile_mode_gpu,
	_profile_mode_gpu_shader,
	_profile_mode_pushbuffer,
	_profile_mode_d3d_stalls,
	k_profile_mode_count,
	_profile_mode_none = NONE
};

enum
{
	_profile_sort_name = 0,
	_profile_sort_average_time,
	_profile_sort_total_time,
	NUMBER_OF_PROFILE_SORT_MODES
};

enum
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
	_profile_frame_subsystem_throttle,
	_profile_frame_subsystem_io,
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
	_profile_game_subsystem_objects,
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

/* for a whole function: what is between the two is a scope with a section of its own */
#define profile_function_enter(name) \
	{ \
		static profile_section profile_section_##name = { #name, NONE, true }; \
		profile_enter(profile_section_##name)

#define profile_function_exit(name) \
		profile_exit(profile_section_##name) \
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
	long duration_total_calls;
	__int64 duration_total_time;
	long duration_calls[k_profile_history_count];
	__int64 duration_time[k_profile_history_count];
	long interval_count;
	long interval_calls;
	__int64 interval_time;
	long total_calls;
	__int64 total_time;
	long peak_interval_calls;
	__int64 peak_interval_time;
};

/* ---------- prototypes */

void profile_initialize(void);
void profile_dispose(void);
bool profile_active(void);
void profile_set_mode_by_name(char const *name);
void profile_summary_cycle(void);
void profile_mode_cycle(long step);
void profile_reset(void);
void profile_freeze_toggle(void);
__int64 profile_get_time(void);
real profile_time_to_msec(__int64 start_time, __int64 end_time);
void profile_frame_start(void);
void profile_frame_end(void);
void profile_render_start(void);
void profile_render_end(void);
void profile_game_tick_start(void);
void profile_game_tick_end(void);
void profile_attribute_enter_private(long system, long subsystem);
void profile_attribute_exit_private(long system, long subsystem);
void profile_attribute_direct(long system, long subsystem, real subsystem_msec);
void profile_dump(char const *name, short sort_mode, short format_mode, short maximum_section_count, char *buffer, short *section_indices, bool active_only);
void profile_sections_activate(char const *name);
void profile_sections_deactivate(char const *name);
void profile_enter_private(profile_section *section);
void profile_exit_private(profile_section *section);

/* ---------- globals */

extern bool profile_summary_enabled;
extern bool profile_summary_objects_enabled;
extern bool profile_summary_graphics_enabled;
extern bool profile_summary_ai_enabled;
extern bool profile_global_enable;
extern bool profile_rasterizer_enabled;

/* ---------- inline code */

inline __declspec(noinline) __int64 RDTSC(void)
{
	__asm rdtsc
}

#endif // __PROFILE_H__
