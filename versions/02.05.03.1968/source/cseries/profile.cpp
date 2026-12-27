/* ---------- headers */

#include "cseries/cseries_platform.h"

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "cseries/profile_render.h"
#include "main/console.h"
#include "math/color_math.h"
#include "objects/object_types.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "cache/cache_files.h"
#include "tag_files/tag_files.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

enum
{
	k_profile_history_seconds = k_profile_history_count / 30
};

enum
{
	MAXIMUM_PROFILE_SECTIONS = 256,

	k_profile_attribution_maximum_stack_depth = 16,
	k_profile_attribution_maximum_subsystem_count = 12,
	k_profile_attribution_maximum_legend_count = 4,

	k_profile_color_count = 11
};

static long const k_pushbuffer_size = 2 * 1024 * 1024;

/* What a value measures, which decides the scale of its graph. */
enum
{
	_profile_value_cpu = 0,
	_profile_value_gpu,
	_profile_value_pushbuffer,
	k_profile_value_type_count
};

enum e_profile_summary_mode
{
	_profile_summary_all = 0,
	_profile_summary_objects,
	_profile_summary_graphics,
	_profile_summary_ai,
	_profile_summary_game_state,
	k_profile_summary_mode_count
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\cseries\\profile.cpp"

#define CPU_CYCLES_PER_SECOND 733333333
#define PUSHBUFFER_SIZE ((real)k_pushbuffer_size)
#define VBLANK_RATE 60.0f

/* ---------- types */

struct profile_timesection
{
	__int64 start_time;
	real elapsed_msec;
	long count;
};

struct s_profile_attribution_value
{
	char const *name;
	long display_type;
	real_rgb_color const *color;
	long parent_subsystem;
	long value_type;
};

struct s_profile_attribution_legend
{
	char const *name;
	real_rgb_color const *color;
	real value;
	long value_type;
};

struct s_profile_attribution_definition
{
	long value_count;
	s_profile_attribution_value values[k_profile_attribution_maximum_subsystem_count];
	long legend_count;
	s_profile_attribution_legend legends[k_profile_attribution_maximum_legend_count];
};

struct s_profile_globals
{
	__int64 timer_frequency;
	bool calibrated;

	/* requests, which take effect at the start of the next frame */
	e_profile_mode mode_change_pending;
	bool reset_pending;
	bool activation_change_pending;
	bool activation_change_active;
	bool freeze_toggle_pending;
	char const *activation_change_name;

	short section_count;
	profile_section *sections[MAXIMUM_PROFILE_SECTIONS];

	bool enabled;
	e_profile_mode current_profile_mode;
	long interval_type;
	bool profile_interval_active;
	long interval_index;
	bool frozen;

	bool cpu_profile_enabled;
	bool cpu_profile_active;
	short cpu_profile_stack_depth;

	long attribution_system;
	bool attribution_active;
	long attribution_stack_depth;
	long attribution_stack[k_profile_attribution_maximum_stack_depth];
	long attribution_subsystem_count;
	profile_timesection attribution_timesections[k_profile_attribution_maximum_subsystem_count];

	short sort_mode;
	long summary_mode;
};

/* ---------- prototypes */

static void profile_timesection_begin(profile_timesection *timesection, __int64 time);
static void profile_timesection_end(profile_timesection *timesection, __int64 time, bool count);
static int __cdecl compare_profile_sections(void const *a, void const *b);
static void profile_reset_immediate(void);
static void profile_set_mode_immediate(long mode);
static void profile_calibrate(void);
static void profile_interval_begin(void);
static void profile_interval_end(void);
static void profile_section_register(profile_section *section);
static void profile_timesection_accrue(profile_timesection *timesection, real msec);
static void profile_sections_change_activation(char const *name, bool active);
static bool string_has_prefix(char const *string, char const *prefix);
static real profile_get_value_scale(long value_type);

/* ---------- globals */

bool profile_summary_enabled = false;
bool profile_global_enable = false;

char const *k_profile_mode_names[k_profile_mode_count] =
{
	"cpu",
	"cpu-render",
	"cpu-game",
	"overview",
	"render",
	"game",
	"object-types",
	"gpu",
	"gpu-shader",
	"pushbuffer",
	"d3d-stalls"
};

char const *k_profile_summary_names[k_profile_summary_mode_count] =
{
	"all",
	"objects",
	"graphics",
	"ai",
	"game-state"
};

bool profile_summary_objects_enabled = true;
bool profile_summary_graphics_enabled = true;
bool profile_summary_ai_enabled = true;
bool profile_rasterizer_enabled = true;

char const *header_strings[NUMBER_OF_PROFILE_DUMP_FORMAT_MODES] =
{
	"section\t                                     total calls / time           av. calls / time      peak calls / time\r\n",
	"|t|rthis frame|taverage|tpeak|n"
};

char const *format_strings[NUMBER_OF_PROFILE_DUMP_FORMAT_MODES] =
{
	"%-50s%6ld / %7.3f            %5.2f / %7.3f            %ld / %7.3f\r\n",
	"|l%s|t|r% 3.2f/% 4ld|t% 3.2f/% 4ld|t% 3.2f/% 4ld|n"
};

static s_profile_globals profile_globals;

static real const k_profile_cpu_scale_msec = 100.0f;
static real const k_profile_gpu_scale_msec = 100.0f;
static real const k_profile_30fps_msec = 1000.0f / 30.0f;

real_rgb_color const *k_profile_random_colors[k_profile_color_count] =
{
	global_real_rgb_white,
	global_real_rgb_grey,
	global_real_rgb_red,
	global_real_rgb_green,
	global_real_rgb_blue,
	global_real_rgb_magenta,
	global_real_rgb_lightblue,
	global_real_rgb_orange,
	global_real_rgb_purple,
	global_real_rgb_darkgreen,
	global_real_rgb_violet
};

static s_profile_attribution_definition g_profile_attribution_definitions[k_profile_system_count] =
{
	{
		k_profile_frame_subsystem_count,
		{
			{"main", _profile_display_type_time, global_real_rgb_white, _profile_frame_subsystem_throttle, _profile_value_cpu},
			{"game0", _profile_display_type_time, global_real_rgb_yellow, NONE, _profile_value_cpu},
			{"game1", _profile_display_type_time, global_real_rgb_yellow, _profile_frame_subsystem_game0, _profile_value_cpu},
			{"game2", _profile_display_type_time, global_real_rgb_yellow, _profile_frame_subsystem_game1, _profile_value_cpu},
			{"game3", _profile_display_type_time, global_real_rgb_yellow, _profile_frame_subsystem_game2, _profile_value_cpu},
			{"game-frame", _profile_display_type_time, global_real_rgb_orange, _profile_frame_subsystem_game3, _profile_value_cpu},
			{"render", _profile_display_type_time, global_real_rgb_lightblue, _profile_frame_subsystem_game_frame, _profile_value_cpu},
			{"throttle", _profile_display_type_time, global_real_rgb_grey, _profile_frame_subsystem_render, _profile_value_cpu},
			{"i/o", _profile_display_type_time, global_real_rgb_red, NONE, _profile_value_cpu},
			{"gpu", _profile_display_type_time, global_real_rgb_green, NONE, _profile_value_gpu},
			{"stall", _profile_display_type_time, global_real_rgb_pink, NONE, _profile_value_gpu},
			{"push", _profile_display_type_count, global_real_rgb_magenta, NONE, _profile_value_pushbuffer}
		},
		2,
		{
			{"30fps", global_real_rgb_white, k_profile_30fps_msec, _profile_value_cpu},
			{"push", global_real_rgb_magenta, PUSHBUFFER_SIZE, _profile_value_pushbuffer}
		}
	},
	{
		k_profile_render_subsystem_count,
		{
			{"render", _profile_display_type_time, global_real_rgb_white, _profile_render_subsystem_debug, _profile_value_cpu},
			{"visibility", _profile_display_type_time, global_real_rgb_pink, NONE, _profile_value_cpu},
			{"lod", _profile_display_type_time, global_real_rgb_lightblue, _profile_render_subsystem_visibility, _profile_value_cpu},
			{"submit", _profile_display_type_time, global_real_rgb_yellow, _profile_render_subsystem_lod, _profile_value_cpu},
			{"rasterizer", _profile_display_type_time, global_real_rgb_green, _profile_render_subsystem_submit, _profile_value_cpu},
			{"skinning", _profile_display_type_time, global_real_rgb_red, _profile_render_subsystem_rasterizer, _profile_value_cpu},
			{"shadow", _profile_display_type_time, global_real_rgb_violet, _profile_render_subsystem_skinning, _profile_value_cpu},
			{"debug", _profile_display_type_time, global_real_rgb_purple, _profile_render_subsystem_shadow, _profile_value_cpu},
			{"old particles", _profile_display_type_time, global_real_rgb_cyan, _profile_render_subsystem_debug, _profile_value_cpu},
			{"particles", _profile_display_type_time, global_real_rgb_salmon, _profile_render_subsystem_old_particles, _profile_value_cpu}
		},
		1,
		{
			{"30fps", global_real_rgb_white, k_profile_30fps_msec, _profile_value_cpu}
		}
	},
	{
		k_profile_game_subsystem_count,
		{
			{"game", _profile_display_type_time, global_real_rgb_white, _profile_game_subsystem_objects, _profile_value_cpu},
			{"script", _profile_display_type_time, global_real_rgb_lightblue, NONE, _profile_value_cpu},
			{"ai", _profile_display_type_time, global_real_rgb_green, _profile_game_subsystem_script, _profile_value_cpu},
			{"objects", _profile_display_type_time, global_real_rgb_yellow, _profile_game_subsystem_ai, _profile_value_cpu}
		},
		1,
		{
			{"30fps", global_real_rgb_white, k_profile_30fps_msec, _profile_value_cpu}
		}
	},
	{
		NUMBER_OF_OBJECT_TYPES,
		{
			{"bipeds", _profile_display_type_time, global_real_rgb_red, NONE, _profile_value_cpu},
			{"vehicles", _profile_display_type_time, global_real_rgb_green, _object_type_biped, _profile_value_cpu},
			{"weapons", _profile_display_type_time, global_real_rgb_orange, _object_type_vehicle, _profile_value_cpu},
			{"equipment", _profile_display_type_time, global_real_rgb_blue, _object_type_weapon, _profile_value_cpu},
			{"garbage", _profile_display_type_time, global_real_rgb_cyan, _object_type_equipment, _profile_value_cpu},
			{"projectiles", _profile_display_type_time, global_real_rgb_yellow, _object_type_garbage, _profile_value_cpu},
			{"scenery", _profile_display_type_time, global_real_rgb_pink, _object_type_projectile, _profile_value_cpu},
			{"machines", _profile_display_type_time, global_real_rgb_purple, _object_type_scenery, _profile_value_cpu},
			{"controls", _profile_display_type_time, global_real_rgb_salmon, _object_type_machine, _profile_value_cpu},
			{"fixtures", _profile_display_type_time, global_real_rgb_darkgreen, _object_type_control, _profile_value_cpu},
			{"sound_scenery", _profile_display_type_time, global_real_rgb_aqua, _object_type_light_fixture, _profile_value_cpu}
		},
		1,
		{
			{"30fps", global_real_rgb_white, k_profile_30fps_msec, _profile_value_cpu}
		}
	}
};

/* ---------- code */

void profile_initialize(void)
{
	profile_calibrate();
	profile_set_mode_immediate(_profile_mode_none);
}

void profile_dispose(void)
{
}

bool profile_active(void)
{
	return profile_globals.enabled && profile_globals.current_profile_mode != _profile_mode_none;
}

void profile_set_mode_by_name(char const *name)
{
	e_profile_mode mode = _profile_mode_none;
	long profile_index;

	for (profile_index = _profile_mode_cpu; profile_index < k_profile_mode_count; profile_index++)
	{
		if (strcmp(name, k_profile_mode_names[profile_index]) == 0)
		{
			mode = (e_profile_mode)profile_index;
			break;
		}
	}

	if (mode == _profile_mode_none)
	{
		console_printf("unknown profile mode '%s', valid modes are:", name);

		for (profile_index = _profile_mode_cpu; profile_index < k_profile_mode_count; profile_index++)
		{
			console_printf("    %s", k_profile_mode_names[profile_index]);
		}
	}

	if (mode != _profile_mode_none)
	{
		profile_globals.mode_change_pending = mode;
		profile_global_enable = true;
	}
}

void profile_summary_cycle(void)
{
	if (!profile_summary_enabled)
	{
		profile_summary_enabled = true;
		profile_globals.summary_mode = _profile_summary_all;
	}
	else
	{
		profile_globals.summary_mode++;
	}

	switch (profile_globals.summary_mode)
	{
	case _profile_summary_all:
		profile_summary_objects_enabled = true;
		profile_summary_graphics_enabled = true;
		profile_summary_ai_enabled = true;
		break;

	case _profile_summary_objects:
		profile_summary_objects_enabled = true;
		profile_summary_graphics_enabled = false;
		profile_summary_ai_enabled = false;
		break;

	case _profile_summary_graphics:
		profile_summary_objects_enabled = false;
		profile_summary_graphics_enabled = true;
		profile_summary_ai_enabled = false;
		break;

	case _profile_summary_ai:
		profile_summary_objects_enabled = false;
		profile_summary_graphics_enabled = false;
		profile_summary_ai_enabled = true;
		break;

	case _profile_summary_game_state:
		profile_summary_objects_enabled = true;
		profile_summary_graphics_enabled = false;
		profile_summary_ai_enabled = true;
		break;

	default:
		profile_summary_enabled = false;
		break;
	}

	console_printf("summary: %s", profile_summary_enabled ? k_profile_summary_names[profile_globals.summary_mode] : "disabled");
}

void profile_mode_cycle(long step)
{
	match_assert(THIS_FILE, 447, step==-1 || step==1);

	if (step == 1)
	{
		if (!profile_global_enable)
		{
			profile_globals.mode_change_pending = _profile_mode_cpu;
			profile_global_enable = true;
		}
		else if (profile_globals.current_profile_mode < k_profile_mode_count - 1)
		{
			profile_globals.mode_change_pending = (e_profile_mode)(profile_globals.current_profile_mode + 1);
		}
		else
		{
			profile_global_enable = false;
		}
	}
	else
	{
		if (!profile_global_enable)
		{
			profile_globals.mode_change_pending = (e_profile_mode)(k_profile_mode_count - 1);
			profile_global_enable = true;
		}
		else if (profile_globals.current_profile_mode > 0)
		{
			profile_globals.mode_change_pending = (e_profile_mode)(profile_globals.current_profile_mode - 1);
		}
		else
		{
			profile_global_enable = false;
		}
	}

	console_printf("profiling: %s", profile_global_enable ? k_profile_mode_names[profile_globals.mode_change_pending] : "disabled");
}

void profile_reset(void)
{
	profile_globals.reset_pending = true;
	profile_global_enable = true;
}

void profile_freeze_toggle(void)
{
	profile_globals.freeze_toggle_pending = true;

	console_printf("profiling %s", profile_globals.frozen ? "unfrozen" : "frozen");
}

__int64 profile_get_time(void)
{
	__int64 time = RDTSC();

	return time;
}

real profile_time_to_msec(__int64 start_time, __int64 end_time)
{
	if (!profile_globals.calibrated)
	{
		profile_calibrate();
	}

	return (end_time - start_time) * 1000 / (double)profile_globals.timer_frequency;
}

void profile_frame_start(void)
{
	match_assert(THIS_FILE, 538, !profile_globals.cpu_profile_active);
	match_assert(THIS_FILE, 539, profile_globals.cpu_profile_stack_depth==0);
	match_assert(THIS_FILE, 540, !profile_globals.attribution_active);

	if (profile_global_enable != profile_globals.enabled)
	{
		profile_globals.enabled = profile_global_enable;
	}

	if (profile_globals.enabled)
	{
		if (profile_globals.mode_change_pending != _profile_mode_none)
		{
			if (profile_globals.mode_change_pending != profile_globals.current_profile_mode)
			{
				profile_set_mode_immediate(profile_globals.mode_change_pending);
			}

			profile_globals.mode_change_pending = _profile_mode_none;
		}

		if (profile_globals.reset_pending)
		{
			profile_reset_immediate();
			profile_globals.reset_pending = false;
		}

		if (profile_globals.activation_change_pending)
		{
			profile_sections_change_activation(profile_globals.activation_change_name, profile_globals.activation_change_active);
			profile_globals.activation_change_pending = false;
		}

		if (profile_globals.freeze_toggle_pending)
		{
			profile_globals.frozen = !profile_globals.frozen;
			profile_globals.freeze_toggle_pending = false;
		}

		if (profile_globals.interval_type == _profile_interval_frame && !profile_globals.frozen)
		{
			profile_interval_begin();
		}
	}
}

void profile_frame_end(void)
{
	if (profile_globals.enabled && profile_globals.interval_type == _profile_interval_frame && !profile_globals.frozen)
	{
		profile_interval_end();
	}
}

void profile_render_start(void)
{
	if (profile_globals.enabled && profile_globals.interval_type == _profile_interval_render && !profile_globals.frozen)
	{
		profile_interval_begin();
	}
}

void profile_render_end(void)
{
	if (profile_globals.enabled && profile_globals.interval_type == _profile_interval_render && !profile_globals.frozen)
	{
		profile_interval_end();
	}
}

void profile_game_tick_start(void)
{
	if (profile_globals.enabled && profile_globals.interval_type == _profile_interval_game_tick && !profile_globals.frozen)
	{
		profile_interval_begin();
	}
}

void profile_game_tick_end(void)
{
	if (profile_globals.enabled && profile_globals.interval_type == _profile_interval_game_tick && !profile_globals.frozen)
	{
		profile_interval_end();
	}
}

void profile_attribute_enter_private(long system, long subsystem)
{
	if (profile_globals.enabled && profile_globals.attribution_active && system == profile_globals.attribution_system)
	{
		__int64 time = profile_get_time();

		match_assert(THIS_FILE, 667, subsystem>=0 && subsystem<k_profile_attribution_maximum_subsystem_count);
		match_vassert(THIS_FILE, 669, profile_globals.attribution_stack_depth < k_profile_attribution_maximum_stack_depth,
			"someone is using profile_attribute_enter without profile_attribute_exit and overflowed the stack");

		if (profile_globals.attribution_stack_depth > 0)
		{
			long previous_subsystem = profile_globals.attribution_stack[profile_globals.attribution_stack_depth - 1];

			match_assert(THIS_FILE, 676, previous_subsystem>=0 && previous_subsystem<k_profile_attribution_maximum_subsystem_count);
			profile_timesection_end(&profile_globals.attribution_timesections[previous_subsystem], time, false);
		}

		profile_globals.attribution_stack[profile_globals.attribution_stack_depth] = subsystem;
		profile_globals.attribution_stack_depth++;
		profile_timesection_begin(&profile_globals.attribution_timesections[subsystem], time);
	}
}

void profile_attribute_exit_private(long system, long subsystem)
{
	if (profile_globals.enabled && profile_globals.attribution_active && system == profile_globals.attribution_system)
	{
		__int64 time = profile_get_time();

		match_assert(THIS_FILE, 698, profile_globals.attribution_stack_depth>0 && profile_globals.attribution_stack_depth<=k_profile_attribution_maximum_stack_depth);
		match_assert(THIS_FILE, 699, subsystem==profile_globals.attribution_stack[profile_globals.attribution_stack_depth-1]);
		match_assert(THIS_FILE, 701, subsystem>=0 && subsystem<profile_globals.attribution_subsystem_count);

		profile_timesection_end(&profile_globals.attribution_timesections[subsystem], time, true);
		profile_globals.attribution_stack_depth--;

		if (profile_globals.attribution_stack_depth > 0)
		{
			long previous_subsystem = profile_globals.attribution_stack[profile_globals.attribution_stack_depth - 1];

			match_assert(THIS_FILE, 711, previous_subsystem>=0 && previous_subsystem<k_profile_attribution_maximum_subsystem_count);
			profile_timesection_begin(&profile_globals.attribution_timesections[previous_subsystem], time);
		}
	}
}

void profile_attribute_direct(long system, long subsystem, real subsystem_msec)
{
	if (profile_globals.enabled && profile_globals.attribution_active && system == profile_globals.attribution_system)
	{
		match_assert(THIS_FILE, 728, profile_globals.attribution_stack_depth<k_profile_attribution_maximum_stack_depth);
		match_assert(THIS_FILE, 729, subsystem>=0 && subsystem<profile_globals.attribution_subsystem_count);
		match_assert(THIS_FILE, 730, subsystem_msec>=0.0f);

		profile_timesection_accrue(&profile_globals.attribution_timesections[subsystem], subsystem_msec);
	}
}

void profile_enter_private(profile_section *section)
{
	profile_section_register(section);

	if (section->recursion_count > 0)
	{
		/* only the outermost call is timed */
	}
	else
	{
		match_vassert(THIS_FILE, 750, section->stack_depth == NONE, "unmatched call to profile_enter/profile_exit");

		if (section->active && profile_globals.cpu_profile_active)
		{
			profile_globals.cpu_profile_stack_depth += 1;
			section->stack_depth = profile_globals.cpu_profile_stack_depth;
			section->start_time = profile_get_time();
		}
	}

	section->interval_calls++;
	section->recursion_count++;
}

void profile_exit_private(profile_section *section)
{
	profile_section_register(section);

	section->recursion_count--;
	match_assert(THIS_FILE, 772, section->recursion_count >= 0);

	if (section->recursion_count == 0)
	{
		if (section->active && profile_globals.cpu_profile_active)
		{
			match_vassert(THIS_FILE, 778, section->stack_depth == profile_globals.cpu_profile_stack_depth, "unmatched call to profile_enter/profile_exit");
			section->interval_time += profile_get_time() - section->start_time;
			section->stack_depth = NONE;
			profile_globals.cpu_profile_stack_depth -= 1;
		}
		else
		{
			match_vassert(THIS_FILE, 786, section->stack_depth == NONE, "unmatched call to profile_enter/profile_exit");
		}
	}
}

static void profile_timesection_begin(profile_timesection *timesection, __int64 time)
{
	timesection->start_time = time;
}

static void profile_timesection_end(profile_timesection *timesection, __int64 time, bool count)
{
	real msec = ((real)(time - timesection->start_time) * 1000.0f) / (real)profile_globals.timer_frequency;

	timesection->elapsed_msec += msec;

	if (count)
	{
		timesection->count++;
	}
}

void profile_dump(char const *name, short sort_mode, short format_mode, short maximum_section_count, char *buffer, short *section_indices, bool active_only)
{
	profile_section *sections[MAXIMUM_PROFILE_SECTIONS];
	short section_index;
	short section_count = 0;
	short sorted_count = 0;

	match_assert(THIS_FILE, 1035, sort_mode>=0 && sort_mode<NUMBER_OF_PROFILE_SORT_MODES);
	match_assert(THIS_FILE, 1036, format_mode>=0 && format_mode<NUMBER_OF_PROFILE_DUMP_FORMAT_MODES);
	match_assert(THIS_FILE, 1037, maximum_section_count>0);
	match_assert(THIS_FILE, 1038, buffer);

	profile_globals.sort_mode = sort_mode;

	if (active_only)
	{
		for (section_index = 0; section_index < profile_globals.section_count; section_index++)
		{
			if (profile_globals.sections[section_index]->active)
			{
				sections[sorted_count] = profile_globals.sections[section_index];
				sorted_count++;
			}
		}
	}
	else
	{
		csmemcpy(sections, profile_globals.sections, profile_globals.section_count * sizeof(*sections));
		sorted_count = profile_globals.section_count;
	}

	qsort(sections, sorted_count, sizeof(*sections), compare_profile_sections);

	if (section_indices)
	{
		for (short index = 0; index < sorted_count; index++)
		{
			section_indices[index] = (short)sections[index]->cookie;
		}
	}

	if (sorted_count == 0)
	{
		return;
	}

	sprintf(buffer, header_strings[format_mode]);

	for (section_index = 0; section_index < sorted_count && section_count < maximum_section_count; section_index++)
	{
		profile_section *first_section = sections[section_index];
		long total_calls = 0;
		real total_time = 0.0f;
		real average_calls = 0.0f;
		real average_time_ms = 0.0f;
		long peak_calls = 0;
		real peak_time_ms = 0.0f;
		long calls_per_second = 0;
		real time_fraction = 0.0f;
		long interval_calls = 0;
		real interval_time_ms = 0.0f;

		if (first_section->active && (!name || strstr(first_section->name, name)))
		{
			do
			{
				profile_section *section = sections[section_index];

				total_calls += section->total_calls;
				total_time += (double)section->total_time / profile_globals.timer_frequency;
				average_calls += section->interval_count > 0 ? (real)section->total_calls / section->interval_count : 0.0f;
				average_time_ms += 1000.0 * (!section->interval_count ? 0.0 : (double)section->total_time / section->interval_count) / profile_globals.timer_frequency;
				peak_calls += section->peak_interval_calls;
				peak_time_ms += (double)(section->peak_interval_time * 1000) / profile_globals.timer_frequency;
				interval_calls += section->interval_calls;
				interval_time_ms += (double)(section->interval_time * 1000) / profile_globals.timer_frequency;
				calls_per_second += section->duration_total_calls;
				time_fraction += (double)section->duration_total_time / profile_globals.timer_frequency;
				section_index++;
			} while (section_index < sorted_count && !strcmp(sections[section_index]->name, first_section->name));

			calls_per_second /= k_profile_history_seconds;
			time_fraction /= k_profile_history_seconds;

			switch (format_mode)
			{
			case _profile_dump_format_text:
				sprintf(buffer + strlen(buffer), format_strings[format_mode], first_section->name, total_calls, total_time, average_calls, average_time_ms, peak_calls, peak_time_ms);
				break;
			case _profile_dump_format_table:
				sprintf(buffer + strlen(buffer), format_strings[format_mode], first_section->name, interval_time_ms, interval_calls, average_time_ms, (long)(average_calls + 0.5f), peak_time_ms, peak_calls, total_time, total_calls);
				break;
			}

			section_index--;
			section_count++;
		}
	}
}

static int __cdecl compare_profile_sections(void const *a, void const *b)
{
	profile_section *const *section0 = (profile_section *const *)a;
	profile_section *const *section1 = (profile_section *const *)b;
	int result;

	if ((*section0)->active && !(*section1)->active)
	{
		result = -1;
	}
	else if ((*section1)->active && !(*section0)->active)
	{
		result = 1;
	}
	else
	{
		switch (profile_globals.sort_mode)
		{
		case _profile_sort_name:
			result = strcmp((*section0)->name, (*section1)->name);
			break;
		case _profile_sort_average_time:
		{
			double average0 = !(*section0)->interval_count ? 0.0 : (double)(*section0)->total_time / (*section0)->interval_count;
			double average1 = !(*section1)->interval_count ? 0.0 : (double)(*section1)->total_time / (*section1)->interval_count;

			if (average0 > average1)
			{
				result = -1;
			}
			else if (average0 < average1)
			{
				result = 1;
			}
			else
			{
				result = 0;
			}
			break;
		}
		case _profile_sort_total_time:
			if ((*section0)->duration_total_time > (*section1)->duration_total_time)
			{
				result = -1;
			}
			else if ((*section0)->duration_total_time < (*section1)->duration_total_time)
			{
				result = 1;
			}
			else
			{
				result = 0;
			}
			break;
		default:
			match_unreachable(THIS_FILE, 998);
		}
	}

	return result;
}

void profile_sections_activate(char const *name)
{
	profile_globals.activation_change_pending = true;
	profile_globals.activation_change_name = name;
	profile_globals.activation_change_active = true;
	profile_global_enable = true;
}

void profile_sections_deactivate(char const *name)
{
	profile_globals.activation_change_pending = true;
	profile_globals.activation_change_name = name;
	profile_globals.activation_change_active = false;
	profile_global_enable = true;
}

static void profile_reset_immediate(void)
{
	for (short section_index = 0; section_index < profile_globals.section_count; section_index++)
	{
		profile_section *section = profile_globals.sections[section_index];

		match_assert(THIS_FILE, 1180, section);
		section->cookie = NONE;
	}

	profile_globals.section_count = 0;
	profile_globals.frozen = false;
	profile_globals.freeze_toggle_pending = false;
	profile_globals.profile_interval_active = false;
	profile_globals.interval_index = 0;
	profile_globals.cpu_profile_active = false;
	profile_globals.cpu_profile_stack_depth = 0;
	profile_globals.attribution_active = false;
	profile_globals.attribution_stack_depth = 0;
	csmemset(profile_globals.attribution_stack, NONE, sizeof(profile_globals.attribution_stack));
	csmemset(profile_globals.attribution_timesections, 0, sizeof(profile_globals.attribution_timesections));
	profile_render_reset();
	profile_globals.enabled = true;
}

static void profile_set_mode_immediate(long mode)
{
	if (mode >= 0 && mode < k_profile_mode_count)
	{
		profile_globals.current_profile_mode = (e_profile_mode)mode;
		profile_globals.cpu_profile_enabled = false;
		profile_globals.attribution_system = NONE;
		profile_globals.attribution_subsystem_count = 0;

		switch (profile_globals.current_profile_mode)
		{
		case _profile_mode_cpu:
			profile_globals.interval_type = _profile_interval_frame;
			profile_globals.cpu_profile_enabled = true;
			break;
		case _profile_mode_cpu_render:
			profile_globals.interval_type = _profile_interval_render;
			profile_globals.cpu_profile_enabled = true;
			break;
		case _profile_mode_cpu_game:
			profile_globals.interval_type = _profile_interval_game_tick;
			profile_globals.cpu_profile_enabled = true;
			break;
		case _profile_mode_overview:
			profile_globals.interval_type = _profile_interval_frame;
			profile_globals.attribution_system = _profile_system_frame;
			profile_globals.attribution_subsystem_count = k_profile_frame_subsystem_count;
			break;
		case _profile_mode_render:
			profile_globals.interval_type = _profile_interval_render;
			profile_globals.attribution_system = _profile_system_render;
			profile_globals.attribution_subsystem_count = k_profile_render_subsystem_count;
			break;
		case _profile_mode_game:
			profile_globals.interval_type = _profile_interval_game_tick;
			profile_globals.attribution_system = _profile_system_game;
			profile_globals.attribution_subsystem_count = k_profile_game_subsystem_count;
			break;
		case _profile_mode_object_types:
			profile_globals.interval_type = _profile_interval_game_tick;
			profile_globals.attribution_system = _profile_system_object_types;
			profile_globals.attribution_subsystem_count = NUMBER_OF_OBJECT_TYPES;
			break;
		case _profile_mode_gpu:
		case _profile_mode_gpu_shader:
		case _profile_mode_pushbuffer:
		case _profile_mode_d3d_stalls:
			profile_globals.interval_type = _profile_interval_render;
			break;
		default:
			match_unreachable(THIS_FILE, 1272);
		}

		profile_reset_immediate();
	}
	else
	{
		profile_globals.current_profile_mode = _profile_mode_none;
		profile_globals.enabled = false;
	}
}

static void profile_calibrate(void)
{
#ifdef _XBOX
	profile_globals.timer_frequency = CPU_CYCLES_PER_SECOND;
#else
	LARGE_INTEGER start_counter;
	LARGE_INTEGER end_time;
	LARGE_INTEGER frequency;
	__int64 start_time = profile_get_time();

	QueryPerformanceCounter(&start_counter);
	QueryPerformanceFrequency(&frequency);

	do
	{
		QueryPerformanceCounter(&end_time);
	} while (end_time.QuadPart < start_counter.QuadPart + frequency.QuadPart / 100);

	profile_globals.timer_frequency = (profile_get_time() - start_time) * frequency.QuadPart / (end_time.QuadPart - start_counter.QuadPart);
#endif
	profile_globals.calibrated = true;
}

static void profile_interval_begin(void)
{
	match_assert(THIS_FILE, 1335, profile_globals.enabled);
	match_assert(THIS_FILE, 1336, !profile_globals.profile_interval_active);

	for (long section_index = 0; section_index < profile_globals.section_count; section_index++)
	{
		profile_section *section = profile_globals.sections[section_index];

		if (section->active)
		{
			section->interval_time = 0;
			section->interval_calls = 0;
			section->interval_count++;
		}
	}

	if (profile_globals.cpu_profile_enabled)
	{
		match_assert(THIS_FILE, 1353, !profile_globals.cpu_profile_active);
		match_assert(THIS_FILE, 1354, profile_globals.cpu_profile_stack_depth==0);
		profile_globals.cpu_profile_active = true;
	}

	if (profile_globals.attribution_system != NONE)
	{
		match_assert(THIS_FILE, 1362, !profile_globals.attribution_active);
		profile_globals.attribution_stack_depth = 0;
		csmemset(profile_globals.attribution_timesections, 0, sizeof(profile_globals.attribution_timesections));
		profile_globals.attribution_active = true;
	}

	profile_globals.profile_interval_active = true;

	if (profile_rasterizer_enabled)
	{
		switch (profile_globals.current_profile_mode)
		{
		case _profile_mode_overview:
			rasterizer_profile_set_mode(_rasterizer_profile_mode_overview);
			break;
		case _profile_mode_gpu:
			rasterizer_profile_set_mode(_rasterizer_profile_mode_gpu_time);
			break;
		case _profile_mode_gpu_shader:
			rasterizer_profile_set_mode(_rasterizer_profile_mode_gpu_shader_time);
			break;
		case _profile_mode_pushbuffer:
			rasterizer_profile_set_mode(_rasterizer_profile_mode_pushbuffer);
			break;
		case _profile_mode_d3d_stalls:
			rasterizer_profile_set_mode(_rasterizer_profile_mode_d3d_stalls);
			break;
		default:
			rasterizer_profile_set_mode(_rasterizer_profile_mode_none);
			break;
		}
	}
	else
	{
		rasterizer_profile_set_mode(_rasterizer_profile_mode_none);
	}
}

static void profile_interval_end(void)
{
	long index;

	match_assert(THIS_FILE, 1408, profile_globals.enabled);
	match_assert(THIS_FILE, 1409, profile_globals.profile_interval_active);

	if (profile_globals.attribution_system == _profile_system_frame)
	{
		long gpu_samples;
		long stall_occurence;
		real gpu_msec = rasterizer_profile_query_gpu_time(_rasterizer_profile_all, &gpu_samples);
		real stall_msec = rasterizer_profile_query_stall_total(NONE, &stall_occurence);
		long pushbuffer = rasterizer_profile_query_pushbuffer(_rasterizer_profile_all);

		profile_attribute_direct(profile_globals.attribution_system, _profile_frame_subsystem_gpu, gpu_msec);
		profile_attribute_direct(profile_globals.attribution_system, _profile_frame_subsystem_stall, stall_msec);
		profile_attribute_direct(profile_globals.attribution_system, _profile_frame_subsystem_pushbuffer, (real)pushbuffer);
	}

	if (profile_globals.attribution_system != NONE)
	{
		match_assert(THIS_FILE, 1427, profile_globals.attribution_active);
		match_assert(THIS_FILE, 1428, profile_globals.attribution_stack_depth==0);
		profile_globals.attribution_active = false;
	}

	if (profile_globals.cpu_profile_enabled)
	{
		match_assert(THIS_FILE, 1434, profile_globals.cpu_profile_active);
		match_assert(THIS_FILE, 1435, profile_globals.cpu_profile_stack_depth==0);

		for (index = 0; index < profile_globals.section_count; index++)
		{
			profile_section *section = profile_globals.sections[index];

			if (section->active)
			{
				long history_index = profile_globals.interval_index % k_profile_history_count;

				section->duration_total_time -= section->duration_time[history_index];
				section->duration_total_calls -= section->duration_calls[history_index];
				section->duration_time[history_index] = section->interval_time;
				section->duration_calls[history_index] = section->interval_calls;
				section->duration_total_time += section->interval_time;
				section->duration_total_calls += section->interval_calls;

				if (section->interval_time > section->peak_interval_time)
				{
					section->peak_interval_time = section->interval_time;
					section->peak_interval_calls = section->interval_calls;
				}

				section->total_time += section->interval_time;
				section->total_calls += section->interval_calls;
			}
		}
	}

	match_assert(THIS_FILE, 1472, profile_globals.current_profile_mode>=0 && profile_globals.current_profile_mode<k_profile_mode_count);
	profile_render_submit_begin(k_profile_mode_names[profile_globals.current_profile_mode], profile_globals.interval_index, (real)rasterizer_get_vblank_index() / VBLANK_RATE);

	if (profile_globals.cpu_profile_enabled)
	{
		profile_section *available_sections[MAXIMUM_PROFILE_SECTIONS];
		short active_section_count = 0;
		short sorted_section_index;

		for (sorted_section_index = 0; sorted_section_index < profile_globals.section_count; sorted_section_index++)
		{
			profile_section *section = profile_globals.sections[sorted_section_index];

			if (section->active && section->total_calls > 0)
			{
				available_sections[active_section_count] = profile_globals.sections[sorted_section_index];
				active_section_count++;
			}
		}

		profile_globals.sort_mode = _profile_sort_total_time;
		qsort(available_sections, active_section_count, sizeof(*available_sections), compare_profile_sections);

		for (sorted_section_index = 0; sorted_section_index < active_section_count; sorted_section_index++)
		{
			profile_section *section = available_sections[sorted_section_index];
			real_rgb_color const *color = k_profile_random_colors[section->cookie % k_profile_color_count];
			real time_scale = k_profile_cpu_scale_msec;
			real current_value = (real)((double)(section->interval_time * 1000) / profile_globals.timer_frequency);
			long calls = section->interval_calls;

			profile_render_submit_value(section->cookie, section->name, _profile_display_type_time, color, NONE, current_value, calls, time_scale);
		}

		profile_render_submit_legend("30fps", global_real_rgb_white, k_profile_30fps_msec, k_profile_cpu_scale_msec);
	}
	else if (profile_globals.current_profile_mode == _profile_mode_gpu)
	{
		real time_scale = profile_get_value_scale(_profile_value_gpu);
		long previous_index = NONE;

		for (index = 0; index < k_rasterizer_profile_count; index++)
		{
			long occurrence = 0;
			real gpu_msec = rasterizer_profile_query_gpu_time(index, &occurrence);

			if (gpu_msec >= 0.001f)
			{
				profile_render_submit_value(index, rasterizer_profile_get_description(index), _profile_display_type_time, k_profile_random_colors[index % k_profile_color_count], index != 0 ? previous_index : NONE, gpu_msec, occurrence, time_scale);

				if (index != 0)
				{
					previous_index = index;
				}
			}
		}

		profile_render_submit_legend("30fps", global_real_rgb_white, k_profile_30fps_msec, time_scale);
	}
	else if (profile_globals.current_profile_mode == _profile_mode_gpu_shader)
	{
		real time_scale = profile_get_value_scale(_profile_value_gpu);
		long const k_maximum_count = 10;
		long tag_indices[k_maximum_count];
		real object_cpu_times[k_maximum_count];
		long occurrences[k_maximum_count];
		long count = rasterizer_profile_query_gpu_shader_times(k_maximum_count, tag_indices, object_cpu_times, occurrences, true);

		for (index = 0; index < count; index++)
		{
			char const *display_name = NULL;

			if (tag_indices[index] != NONE)
			{
				display_name = tag_name_strip_path(tag_get_name(tag_indices[index]));
			}
			else
			{
				display_name = "<NONE>";
			}

			profile_render_submit_value(tag_indices[index], display_name, _profile_display_type_time, k_profile_random_colors[((byte)tag_indices[index] + 1) % k_profile_color_count], NONE, object_cpu_times[index], occurrences[index], time_scale);
		}
	}
	else if (profile_globals.current_profile_mode == _profile_mode_pushbuffer)
	{
		real size_scale = profile_get_value_scale(_profile_value_pushbuffer);
		long previous_index = NONE;

		for (index = 0; index < k_rasterizer_profile_count; index++)
		{
			real size = (real)rasterizer_profile_query_pushbuffer(index);

			profile_render_submit_value(index, rasterizer_profile_get_description(index), _profile_display_type_count, k_profile_random_colors[index % k_profile_color_count], index != 0 ? previous_index : NONE, size, 0, size_scale);

			if (index != 0)
			{
				previous_index = index;
			}
		}

		profile_render_submit_legend("push", global_real_rgb_white, PUSHBUFFER_SIZE, size_scale);
	}
	else if (profile_globals.current_profile_mode == _profile_mode_d3d_stalls)
	{
		real time_scale = profile_get_value_scale(_profile_value_gpu);

		for (index = 0; index < k_rasterizer_profile_stall_count; index++)
		{
			if (rasterizer_profile_query_stall_exists(index))
			{
				long occurrence;
				real stall_msec = rasterizer_profile_query_stall_total(index, &occurrence);

				profile_render_submit_value(index, rasterizer_profile_get_stall_description(index), _profile_display_type_time, k_profile_random_colors[index % k_profile_color_count], NONE, stall_msec, 0, time_scale);
			}
		}

		profile_render_submit_legend("30fps", global_real_rgb_white, k_profile_30fps_msec, time_scale);
	}
	else if (profile_globals.attribution_system >= 0 && profile_globals.attribution_system < k_profile_system_count)
	{
		long subsystem_index;
		long legend_index;

		for (subsystem_index = 0; subsystem_index < g_profile_attribution_definitions[profile_globals.attribution_system].value_count; subsystem_index++)
		{
			s_profile_attribution_value const *definition = &g_profile_attribution_definitions[profile_globals.attribution_system].values[subsystem_index];
			profile_timesection *timesection = &profile_globals.attribution_timesections[subsystem_index];
			real subsystem_msec = timesection->elapsed_msec;
			long current_occurrence = timesection->count;
			real time_scale = profile_get_value_scale(definition->value_type);

			match_assert(THIS_FILE, 1656, definition->name!=NULL);
			profile_render_submit_value(subsystem_index, definition->name, definition->display_type, definition->color, definition->parent_subsystem, subsystem_msec, current_occurrence, time_scale);
		}

		for (legend_index = 0; legend_index < g_profile_attribution_definitions[profile_globals.attribution_system].legend_count; legend_index++)
		{
			s_profile_attribution_legend const *legend = &g_profile_attribution_definitions[profile_globals.attribution_system].legends[legend_index];
			real legend_scale = profile_get_value_scale(legend->value_type);

			match_assert(THIS_FILE, 1666, legend->name!=NULL);
			profile_render_submit_legend(legend->name, legend->color, legend->value, legend_scale);
		}
	}

	profile_render_submit_end();

	if (profile_globals.cpu_profile_enabled)
	{
		profile_globals.cpu_profile_active = false;
	}

	profile_globals.profile_interval_active = false;
	profile_globals.interval_index++;
}

static void profile_section_register(profile_section *section)
{
	match_assert(THIS_FILE, 1690, section);

	if (section->cookie != NONE)
	{
		match_vassert(THIS_FILE, 1697, section->cookie >= 0 && section->cookie < profile_globals.section_count && profile_globals.sections[section->cookie] == section, "profiling internal data structures are corrupt");
	}
	else
	{
		char const *old_name = section->name;
		bool old_active = section->active;

		csmemset(section, 0, sizeof(*section));

		match_assert(THIS_FILE, 1709, profile_globals.section_count<MAXIMUM_PROFILE_SECTIONS);
		section->cookie = profile_globals.section_count++;
		profile_globals.sections[section->cookie] = section;
		section->name = old_name;
		section->active = old_active;
		section->stack_depth = NONE;
	}
}

static void profile_timesection_accrue(profile_timesection *timesection, real msec)
{
	match_assert(THIS_FILE, 1726, timesection);
	match_assert(THIS_FILE, 1727, msec>=0.0f);

	timesection->elapsed_msec += msec;
	timesection->count++;
}

static void profile_sections_change_activation(char const *name, bool active)
{
	bool match_all = 0 == strcmp(name, "*");
	bool match_prefix = *name == '_';
	short section_index;

	for (section_index = 0; section_index < profile_globals.section_count; section_index++)
	{
		profile_section *section = profile_globals.sections[section_index];

		if (!name || match_all || (match_prefix && string_has_prefix(section->name, name + 1)) || (!match_prefix && strstr(section->name, name)))
		{
			match_assert(THIS_FILE, 1774, section->stack_depth==NONE);
			section->active = active;
		}
	}
}

static bool string_has_prefix(char const *string, char const *prefix)
{
	bool result = true;

	while (*prefix)
	{
		if (*prefix != *string)
		{
			result = false;
			break;
		}

		prefix++;
		string++;
	}

	return result;
}

static real profile_get_value_scale(long value_type)
{
	real value_scale;

	switch (value_type)
	{
	case _profile_value_cpu:
		value_scale = k_profile_cpu_scale_msec;
		break;

	case _profile_value_gpu:
		value_scale = k_profile_gpu_scale_msec;
		break;

	case _profile_value_pushbuffer:
		value_scale = 0.5f * PUSHBUFFER_SIZE * k_profile_cpu_scale_msec / k_profile_30fps_msec;
		break;

	default:
		match_unreachable(THIS_FILE, 1805);
		break;
	}

	return value_scale;
}
