#ifndef __PROFILE_RENDER_H__
#define __PROFILE_RENDER_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"

/* ---------- constants */

/* How profile_render_submit_value shows a value. */
enum
{
	_profile_display_type_time = 0,
	_profile_display_type_count
};

/* ---------- forward declarations */

union real_rgb_color;

/* ---------- prototypes */

void profile_render_reset(void);
void profile_render_submit_begin(char const *mode_name, long display_count, long interval_index, real timestamp);
void profile_render_submit_value(unsigned long identifier, char const *name, long display_type, real_rgb_color const *color, unsigned long cumulative_identifier, real current_value, long current_occurrence, real value_scale);
void profile_render_submit_perf_counters(unsigned long identifier, __int64 cycles_elapsed, __int64 perf_counter0, __int64 perf_counter1);
void profile_render_submit_legend(char const *name, real_rgb_color const *color, real value, real value_scale);
void profile_render_submit_end(void);
bool compare_profile_render_globals_values(long value_index0, long value_index1, void const *compare_data);
void profile_render_dump_current_frame_info(real frame_msec);
void profile_render(void);

/* ---------- globals */

extern bool profile_global_dont_render;
extern bool profile_graph;
extern real profile_graph_speed;
extern real profile_graph_zoom;
extern bool profile_list;
extern long profile_list_default_count;

#endif // __PROFILE_RENDER_H__
