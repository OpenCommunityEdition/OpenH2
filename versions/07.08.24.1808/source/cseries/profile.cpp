/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/profile.h"
#include "cseries/profile_fastcap.h"
#include "cseries/profile_render.h"
#ifdef TAG_BUILD
#include "cseries/sort.h"
#endif
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_internal.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "main/console.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "memory/memory_pool.h"
#include "objects/object_types.h"
#include "objects/objects_profile.h"
#include "physics/collision_usage.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "toolbox/misc_helpers.h"

#ifndef _XBOX
#include "cseries/cseries_platform.h"
#include "visibility/visibility_collection.h"
#endif

#include <stdlib.h>

/* ---------- constants */

enum
{
	k_profile_history_seconds = k_profile_history_count / 30
};

enum
{
	MAXIMUM_PROFILE_SECTIONS = 2048,

	k_profile_cpu_maximum_stack_depth = 128,

	k_profile_attribution_maximum_stack_depth = 16,
	k_profile_attribution_maximum_subsystem_count = 32,
	k_profile_attribution_maximum_legend_count = 4,

	k_profile_color_count = 11
};

static long const k_pushbuffer_size = 1024 * 1024;

/* The time of a subsystem without that of the subsystems it enters, or with it. */
enum
{
	_profile_attribution_exclusive = 0,
	_profile_attribution_inclusive,
	k_profile_attribution_count
};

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

#define THIS_FILE "..\\cseries\\profile.cpp"

#define CPU_CYCLES_PER_SECOND 733333333
#define PUSHBUFFER_SIZE ((real)k_pushbuffer_size)

/* ---------- types */

struct profile_timesection
{
	__int64 start_time;
	real elapsed_msec;
	long count;
};

struct s_profile_attribution_value
{
	long subsystem;
	char const *name;
	long display_type;
	long attribution_type;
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
	__int64 interval_start_time;
	__int64 last_dump_time;

	bool cpu_profile_enabled;
	bool cpu_profile_active;
	short cpu_profile_stack_depth;
	profile_section *cpu_profile_stack[k_profile_cpu_maximum_stack_depth];

	bool fastcap_enabled;
	bool fastcap_active;

	real interval_msec[k_profile_interval_count];

	long attribution_system;
	bool attribution_active;
	long attribution_stack_depth;
	long attribution_stack[k_profile_attribution_maximum_stack_depth];
	long attribution_subsystem_count;
	profile_timesection attribution_inclusive[k_profile_attribution_maximum_subsystem_count];
	profile_timesection attribution_exclusive[k_profile_attribution_maximum_subsystem_count];
};

/* ---------- prototypes */

static void profile_timesection_begin(profile_timesection *timesection, __int64 time);
static void profile_timesection_end(profile_timesection *timesection, __int64 time, bool count);
static int __cdecl compare_profile_sections(void const *a, void const *b);
static void profile_reset_immediate(void);
static void profile_set_mode_immediate(e_profile_mode mode);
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
bool profile_dump_one_frame = false;

char const *k_profile_mode_names[k_profile_mode_count] =
{
	"cpu",
	"cpu-render",
	"cpu-game",
	"overview",
	"render",
	"game",
	"object-types",
	"object-definitions",
	"collision",
	"collision-vector",
	"gpu",
	"pushbuffer",
	"d3d-stalls",
	"io",
	"fastcap",
	"fastcap-render",
	"fastcap-game"
};

char const *k_profile_summary_names[k_profile_summary_mode_count] =
{
	"all",
	"objects",
	"graphics",
	"ai",
	"game-state"
};

char const *profile_dump_directory = "profiling";
bool g_default_activation = true;
bool profile_summary_objects_enabled = true;
bool profile_summary_graphics_enabled = true;
bool profile_summary_ai_enabled = true;
bool profile_rasterizer_enabled = true;
bool profile_interval_dump_enable = true;
real profile_interval_dump_threshold = 30.0f;
real profile_interval_dump_suppression_timeout = 15.0f;
long profile_fastcap_profile_buffer_size_bytes = 20 * 1024 * 1024;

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
static e_profile_sort_mode g_profile_sort_mode;
static long g_profile_summary_mode;

/* How many values each mode shows, or NONE when that varies. */
static long const k_profile_mode_display_counts[k_profile_mode_count] =
{
	NONE,
	NONE,
	NONE,
	k_profile_frame_subsystem_count,
	k_profile_render_subsystem_count,
	k_profile_game_subsystem_count,
	NUMBER_OF_OBJECT_TYPES,
	NONE,
	NUMBER_OF_COLLISION_FUNCTION_TYPES,
	NUMBER_OF_COLLISION_USER_TYPES,
	k_rasterizer_profile_count,
	k_rasterizer_profile_count,
	k_rasterizer_profile_stall_count,
	k_async_category_count,
	NONE,
	NONE,
	NONE
};

static real const k_profile_cpu_scale_msec = 100.0f;
static real const k_profile_gpu_scale_msec = 100.0f;
static real const k_profile_30fps_msec = 1000.0f / 30.0f;

static real_rgb_color const k_profile_colors[k_profile_color_count] =
{
	{1.0f, 1.0f, 1.0f},
	{0.6f, 0.6f, 0.6f},
	{1.0f, 0.3f, 0.3f},
	{0.0f, 1.0f, 0.0f},
	{0.3f, 0.3f, 1.0f},
	{1.0f, 0.0f, 1.0f},
	{0.4f, 0.6f, 1.0f},
	{1.0f, 0.5f, 0.0f},
	{0.6f, 0.1f, 0.5f},
	{0.0f, 0.6f, 0.0f},
	{0.8f, 0.1f, 0.6f}
};

static s_profile_attribution_definition g_profile_attribution_definitions[k_profile_system_count] =
{
	{
		18,
		{
			{_profile_frame_subsystem_frame, "frame", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_white, NONE, _profile_value_cpu},
			{_profile_frame_subsystem_frame, "mystery", _profile_display_type_time, _profile_attribution_exclusive, global_real_rgb_grey, _profile_frame_subsystem_blocking_io, _profile_value_cpu},
			{_profile_frame_subsystem_game0, "game0", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_yellow, NONE, _profile_value_cpu},
			{_profile_frame_subsystem_game1, "game1", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_yellow, _profile_frame_subsystem_game0, _profile_value_cpu},
			{_profile_frame_subsystem_game2, "game2", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_yellow, _profile_frame_subsystem_game1, _profile_value_cpu},
			{_profile_frame_subsystem_game3, "game3", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_yellow, _profile_frame_subsystem_game2, _profile_value_cpu},
			{_profile_frame_subsystem_game_frame, "game-frame", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_orange, _profile_frame_subsystem_game3, _profile_value_cpu},
			{_profile_frame_subsystem_render, "render", _profile_display_type_time, _profile_attribution_exclusive, global_real_rgb_lightblue, _profile_frame_subsystem_game_frame, _profile_value_cpu},
			{_profile_frame_subsystem_render_debug, "render-debug", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_lightblue, _profile_frame_subsystem_render, _profile_value_cpu},
			{_profile_frame_subsystem_networking, "networking", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_cyan, _profile_frame_subsystem_render_debug, _profile_value_cpu},
			{_profile_frame_subsystem_interface, "interface", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_cyan, _profile_frame_subsystem_networking, _profile_value_cpu},
			{_profile_frame_subsystem_sound, "sound", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_cyan, _profile_frame_subsystem_interface, _profile_value_cpu},
			{_profile_frame_subsystem_io, "i/o", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_cyan, _profile_frame_subsystem_sound, _profile_value_cpu},
			{_profile_frame_subsystem_throttle, "throttle", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_grey, _profile_frame_subsystem_io, _profile_value_cpu},
			{_profile_frame_subsystem_blocking_io, "blocking i/o", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_red, _profile_frame_subsystem_throttle, _profile_value_cpu},
			{_profile_frame_subsystem_gpu, "gpu", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_green, NONE, _profile_value_gpu},
			{_profile_frame_subsystem_stall, "stall", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_pink, NONE, _profile_value_gpu},
			{_profile_frame_subsystem_pushbuffer, "push", _profile_display_type_count, _profile_attribution_inclusive, global_real_rgb_magenta, NONE, _profile_value_pushbuffer}
		},
		2,
		{
			{"30fps", global_real_rgb_white, k_profile_30fps_msec, _profile_value_cpu},
			{"push", global_real_rgb_magenta, PUSHBUFFER_SIZE, _profile_value_pushbuffer}
		}
	},
	{
		11,
		{
			{_profile_render_subsystem_render, "render", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_white, NONE, _profile_value_cpu},
			{_profile_render_subsystem_render, "mystery", _profile_display_type_time, _profile_attribution_exclusive, global_real_rgb_grey, _profile_render_subsystem_old_particles, _profile_value_cpu},
			{_profile_render_subsystem_visibility, "visibility", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_pink, NONE, _profile_value_cpu},
			{_profile_render_subsystem_lod, "lod", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_lightblue, _profile_render_subsystem_visibility, _profile_value_cpu},
			{_profile_render_subsystem_submit, "submit", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_yellow, _profile_render_subsystem_lod, _profile_value_cpu},
			{_profile_render_subsystem_rasterizer, "rasterizer", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_green, _profile_render_subsystem_submit, _profile_value_cpu},
			{_profile_render_subsystem_skinning, "skinning", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_red, _profile_render_subsystem_rasterizer, _profile_value_cpu},
			{_profile_render_subsystem_shadow, "shadow", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_violet, _profile_render_subsystem_skinning, _profile_value_cpu},
			{_profile_render_subsystem_debug, "debug", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_purple, _profile_render_subsystem_shadow, _profile_value_cpu},
			{_profile_render_subsystem_old_particles, "old particles", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_cyan, _profile_render_subsystem_debug, _profile_value_cpu},
			{_profile_render_subsystem_particles, "particles", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_salmon, _profile_render_subsystem_old_particles, _profile_value_cpu}
		},
		1,
		{
			{"30fps", global_real_rgb_white, k_profile_30fps_msec, _profile_value_cpu}
		}
	},
	{
		15,
		{
			{_profile_game_subsystem_game, "game", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_white, NONE, _profile_value_cpu},
			{_profile_game_subsystem_game, "mystery", _profile_display_type_time, _profile_attribution_exclusive, global_real_rgb_grey, _profile_game_subsystem_impacts, _profile_value_cpu},
			{_profile_game_subsystem_script, "script", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_lightblue, NONE, _profile_value_cpu},
			{_profile_game_subsystem_ai, "ai", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_green, _profile_game_subsystem_script, _profile_value_cpu},
			{_profile_game_subsystem_object_update, "object-update", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_yellow, _profile_game_subsystem_ai, _profile_value_cpu},
			{_profile_game_subsystem_object_move, "object-move", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_orange, _profile_game_subsystem_object_update, _profile_value_cpu},
			{_profile_game_subsystem_object_postupdate, "object-postupdate", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_red, _profile_game_subsystem_object_move, _profile_value_cpu},
			{_profile_game_subsystem_havok, "havok", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_pink, _profile_game_subsystem_object_postupdate, _profile_value_cpu},
			{_profile_game_subsystem_impacts, "impacts", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_violet, _profile_game_subsystem_havok, _profile_value_cpu},
			{_profile_game_subsystem_players, "players", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_magenta, _profile_game_subsystem_impacts, _profile_value_cpu},
			{_profile_game_subsystem_simulation, "simulation", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_salmon, _profile_game_subsystem_players, _profile_value_cpu},
			{_profile_game_subsystem_effects, "effects", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_cyan, _profile_game_subsystem_simulation, _profile_value_cpu},
			{_profile_game_subsystem_lights, "lights", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_aqua, _profile_game_subsystem_effects, _profile_value_cpu},
			{_profile_game_subsystem_game_engine, "game-engine", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_red, _profile_game_subsystem_lights, _profile_value_cpu},
			{_profile_game_subsystem_interface, "interface", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_darkgreen, _profile_game_subsystem_game_engine, _profile_value_cpu}
		},
		1,
		{
			{"30fps", global_real_rgb_white, k_profile_30fps_msec, _profile_value_cpu}
		}
	},
	{
		13,
		{
			{_object_type_biped, "bipeds", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_red, NONE, _profile_value_cpu},
			{_object_type_vehicle, "vehicles", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_green, _object_type_biped, _profile_value_cpu},
			{_object_type_weapon, "weapons", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_orange, _object_type_vehicle, _profile_value_cpu},
			{_object_type_equipment, "equipment", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_blue, _object_type_weapon, _profile_value_cpu},
			{_object_type_garbage, "garbage", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_cyan, _object_type_equipment, _profile_value_cpu},
			{_object_type_projectile, "projectiles", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_yellow, _object_type_garbage, _profile_value_cpu},
			{_object_type_scenery, "scenery", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_pink, _object_type_projectile, _profile_value_cpu},
			{_object_type_machine, "machines", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_purple, _object_type_scenery, _profile_value_cpu},
			{_object_type_control, "controls", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_salmon, _object_type_machine, _profile_value_cpu},
			{_object_type_light_fixture, "fixtures", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_darkgreen, _object_type_control, _profile_value_cpu},
			{_object_type_sound_scenery, "sound_scenery", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_aqua, _object_type_light_fixture, _profile_value_cpu},
			{_object_type_crate, "crates", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_violet, _object_type_sound_scenery, _profile_value_cpu},
			{_object_type_creature, "creatures", _profile_display_type_time, _profile_attribution_inclusive, global_real_rgb_lightblue, _object_type_crate, _profile_value_cpu}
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
	e_profile_mode profile_index;

	for (profile_index = _profile_mode_cpu; profile_index < k_profile_mode_count; profile_index++)
	{
		if (strcmp(name, k_profile_mode_names[profile_index]) == 0)
		{
			mode = profile_index;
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
		g_profile_summary_mode = _profile_summary_all;
	}
	else
	{
		g_profile_summary_mode++;
	}

	switch (g_profile_summary_mode)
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

	console_printf("summary: %s", profile_summary_enabled ? k_profile_summary_names[g_profile_summary_mode] : "disabled");
}

void profile_mode_cycle(long step)
{
	match_assert(THIS_FILE, 543, step==-1 || step==1);

	if (step == 1)
	{
		if (!profile_global_enable)
		{
			profile_globals.mode_change_pending = _profile_mode_cpu;
			profile_global_enable = true;
		}
		else if (profile_globals.current_profile_mode < k_profile_mode_count - 1)
		{
			profile_globals.mode_change_pending = profile_globals.current_profile_mode;
			profile_globals.mode_change_pending++;

			if (profile_globals.mode_change_pending == _profile_mode_fastcap && !profile_fastcap_instrumented())
			{
				profile_globals.mode_change_pending = _profile_mode_none;
				profile_global_enable = false;
			}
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

			match_assert(THIS_FILE, 579, profile_globals.mode_change_pending==_profile_mode_fastcap_game);

			if (!profile_fastcap_instrumented())
			{
				profile_globals.mode_change_pending = _profile_mode_io;
			}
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

void profile_dump_frame(void)
{
	profile_dump_one_frame = true;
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

__int64 profile_get_timer_frequency(void)
{
	if (!profile_globals.calibrated)
	{
		profile_calibrate();
	}

	return profile_globals.timer_frequency;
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
	match_assert(THIS_FILE, 667, !profile_globals.cpu_profile_active);
	match_assert(THIS_FILE, 668, profile_globals.cpu_profile_stack_depth==0);
	match_assert(THIS_FILE, 669, !profile_globals.attribution_active);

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

real profile_get_interval_count(long interval_index)
{
	match_assert(THIS_FILE, 789, interval_index>=0 && interval_index<k_profile_interval_count);

	return profile_globals.interval_msec[interval_index];
}

bool profile_object_definition_time_enabled(void)
{
	return profile_globals.enabled && profile_globals.current_profile_mode == _profile_mode_object_definitions;
}

void profile_attribute_enter_private(long system, long subsystem)
{
	if (profile_globals.enabled && profile_globals.attribution_active && system == profile_globals.attribution_system)
	{
		__int64 time = profile_get_time();
		bool recursive = false;

		match_assert(THIS_FILE, 811, subsystem>=0 && subsystem<k_profile_attribution_maximum_subsystem_count);
		match_vassert(THIS_FILE, 813, profile_globals.attribution_stack_depth < k_profile_attribution_maximum_stack_depth,
			"someone is using profile_attribute_enter without profile_attribute_exit and overflowed the stack");

		if (profile_globals.attribution_stack_depth > 0)
		{
			long previous_subsystem = profile_globals.attribution_stack[profile_globals.attribution_stack_depth - 1];
			long stack_index;

			for (stack_index = 0; stack_index < profile_globals.attribution_stack_depth; stack_index++)
			{
				if (profile_globals.attribution_stack[stack_index] == subsystem)
				{
					recursive = true;
					break;
				}
			}

			match_assert(THIS_FILE, 832, previous_subsystem>=0 && previous_subsystem<k_profile_attribution_maximum_subsystem_count);
			profile_timesection_end(&profile_globals.attribution_exclusive[previous_subsystem], time, false);
		}

		profile_globals.attribution_stack[profile_globals.attribution_stack_depth] = subsystem;
		profile_globals.attribution_stack_depth++;
		profile_timesection_begin(&profile_globals.attribution_exclusive[subsystem], time);

		if (!recursive)
		{
			profile_timesection_begin(&profile_globals.attribution_inclusive[subsystem], time);
		}
	}
}

void profile_attribute_exit_private(long system, long subsystem)
{
	if (profile_globals.enabled && profile_globals.attribution_active && system == profile_globals.attribution_system)
	{
		__int64 time = profile_get_time();
		bool recursive = false;

		match_assert(THIS_FILE, 860, profile_globals.attribution_stack_depth>0 && profile_globals.attribution_stack_depth<=k_profile_attribution_maximum_stack_depth);
		match_assert(THIS_FILE, 861, subsystem>=0 && subsystem<profile_globals.attribution_subsystem_count);
		match_assert(THIS_FILE, 863, subsystem==profile_globals.attribution_stack[profile_globals.attribution_stack_depth-1]);

		profile_globals.attribution_stack_depth--;

		if (profile_globals.attribution_stack_depth > 0)
		{
			long previous_subsystem = profile_globals.attribution_stack[profile_globals.attribution_stack_depth - 1];
			long stack_index;

			match_assert(THIS_FILE, 872, previous_subsystem>=0 && previous_subsystem<k_profile_attribution_maximum_subsystem_count);
			profile_timesection_begin(&profile_globals.attribution_exclusive[previous_subsystem], time);

			for (stack_index = 0; stack_index < profile_globals.attribution_stack_depth; stack_index++)
			{
				if (profile_globals.attribution_stack[stack_index] == subsystem)
				{
					recursive = true;
					break;
				}
			}
		}

		profile_timesection_end(&profile_globals.attribution_exclusive[subsystem], time, true);

		if (!recursive)
		{
			profile_timesection_end(&profile_globals.attribution_inclusive[subsystem], time, true);
		}
	}
}

void profile_attribute_direct(long system, long subsystem, real subsystem_msec)
{
	if (profile_globals.enabled && profile_globals.attribution_active && system == profile_globals.attribution_system)
	{
		match_assert(THIS_FILE, 906, profile_globals.attribution_stack_depth<k_profile_attribution_maximum_stack_depth);
		match_assert(THIS_FILE, 907, subsystem>=0 && subsystem<profile_globals.attribution_subsystem_count);
		match_assert(THIS_FILE, 908, subsystem_msec>=0.0f);

		profile_timesection_accrue(&profile_globals.attribution_exclusive[subsystem], subsystem_msec);
		profile_timesection_accrue(&profile_globals.attribution_inclusive[subsystem], subsystem_msec);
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
		match_vassert(THIS_FILE, 928, section->stack_depth == NONE, "unmatched call to profile_enter/profile_exit");

		if (section->active && profile_globals.cpu_profile_active)
		{
			match_assert(THIS_FILE, 932, profile_globals.cpu_profile_stack_depth<k_profile_cpu_maximum_stack_depth);

			profile_globals.cpu_profile_stack[profile_globals.cpu_profile_stack_depth] = section;
			profile_globals.cpu_profile_stack_depth++;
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
	match_assert(THIS_FILE, 956, section->recursion_count >= 0);

	if (section->recursion_count == 0)
	{
		if (section->active && profile_globals.cpu_profile_active)
		{
			match_vassert(THIS_FILE, 962, section->stack_depth == profile_globals.cpu_profile_stack_depth, "unmatched call to profile_enter/profile_exit");
			match_assert(THIS_FILE, 964, profile_globals.cpu_profile_stack_depth>0);

			profile_globals.cpu_profile_stack_depth -= 1;
			match_assert(THIS_FILE, 967, profile_globals.cpu_profile_stack[profile_globals.cpu_profile_stack_depth]==section);
			profile_globals.cpu_profile_stack[profile_globals.cpu_profile_stack_depth] = NULL;

			section->interval_time += profile_get_time() - section->start_time;
			section->stack_depth = NONE;
		}
		else
		{
			match_vassert(THIS_FILE, 979, section->stack_depth == NONE, "unmatched call to profile_enter/profile_exit");
		}
	}
}

static void profile_timesection_begin(profile_timesection *timesection, __int64 time)
{
	match_assert(THIS_FILE, 1106, timesection->start_time==0);
	match_assert(THIS_FILE, 1107, time>0);

	timesection->start_time = time;
}

static void profile_timesection_end(profile_timesection *timesection, __int64 time, bool count)
{
	real msec;

	match_assert(THIS_FILE, 1121, timesection->start_time>0);

	msec = ((real)(time - timesection->start_time) * 1000.0f) / (real)profile_globals.timer_frequency;
	timesection->elapsed_msec += msec;

	if (count)
	{
		timesection->count++;
	}

	timesection->start_time = 0;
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
		switch (g_profile_sort_mode)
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
			match_unreachable(THIS_FILE, 1197);
		}
	}

	return result;
}

void profile_generate_dump_file_reference(s_file_reference *reference, char const *suffix)
{
	static unsigned long dump_index;

	file_reference_create_from_path(reference, profile_dump_directory, true);
	if (!file_exists(reference))
	{
		file_create(reference);
	}

	match_assert(THIS_FILE, 1233, profile_globals.current_profile_mode>=0 && profile_globals.current_profile_mode<k_profile_mode_count);

	do
	{
		char dump_name[256];
		char *dash;

		csnzprintf(dump_name, sizeof(dump_name), "%s_%08x%s", k_profile_mode_names[profile_globals.current_profile_mode], dump_index, suffix == NULL ? "" : suffix);
		dump_index++;

		while ((dash = strchr(dump_name, '-')) != NULL)
		{
			*dash = '_';
		}

		file_reference_set_name(reference, dump_name);
	} while (file_exists(reference));
}

void profile_dump(char const *name, e_profile_sort_mode sort_mode, e_profile_dump_format format_mode, long maximum_section_count, char *buffer, long buffer_size, short *section_indices, bool active_only)
{
	profile_section *sections[MAXIMUM_PROFILE_SECTIONS];
	short section_index;
	short section_count = 0;
	short sorted_count = 0;

	match_assert(THIS_FILE, 1270, sort_mode>=0 && sort_mode<k_profile_sort_mode_count);
	match_assert(THIS_FILE, 1271, format_mode>=0 && format_mode<NUMBER_OF_PROFILE_DUMP_FORMAT_MODES);
	match_assert(THIS_FILE, 1272, maximum_section_count>0);
	match_assert(THIS_FILE, 1273, buffer);

	g_profile_sort_mode = sort_mode;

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
		match_vassert(THIS_FILE, 1289, profile_globals.section_count < SHORT_MAX / sizeof(*sections), "arithmetic overflow");
		match_assert(THIS_FILE, 1290, profile_globals.section_count < _countof(sections));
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

	csnzprintf(buffer, buffer_size, "%s\n", k_profile_mode_names[profile_globals.current_profile_mode]);
	csnzappendf(buffer, buffer_size, "%s", header_strings[format_mode]);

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

			if (total_calls > 0)
			{
				switch (format_mode)
				{
				case _profile_dump_format_text:
					csnzappendf(buffer, buffer_size, format_strings[format_mode], first_section->name, total_calls, total_time, average_calls, average_time_ms, peak_calls, peak_time_ms);
					break;
				case _profile_dump_format_table:
					csnzappendf(buffer, buffer_size, format_strings[format_mode], first_section->name, interval_time_ms, interval_calls, average_time_ms, (long)(average_calls + 0.5f), peak_time_ms, peak_calls, total_time, total_calls);
					break;
				}
			}

			section_index--;
			section_count++;
		}
	}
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

void profile_enable_artist_profiling(long artist_mode)
{
	bool enable = artist_mode != 0;

	profile_global_enable = enable;
	profile_global_dont_render = enable;

	switch (artist_mode)
	{
	case 1:
		profile_globals.mode_change_pending = _profile_mode_gpu;
		break;

	case 2:
		profile_globals.mode_change_pending = _profile_mode_cpu_render;
		break;

	default:
		profile_globals.mode_change_pending = _profile_mode_none;
		break;
	}
}

static void profile_reset_immediate(void)
{
	for (long section_index = 0; section_index < profile_globals.section_count; section_index++)
	{
		profile_section *section = profile_globals.sections[section_index];

		match_assert(THIS_FILE, 1444, section);
		section->cookie = NONE;
	}

	profile_globals.section_count = 0;
	profile_globals.frozen = false;
	profile_globals.freeze_toggle_pending = false;
	profile_globals.profile_interval_active = false;
	profile_globals.interval_index = 0;
	profile_globals.cpu_profile_active = false;
	profile_globals.cpu_profile_stack_depth = 0;
	csmemset(profile_globals.cpu_profile_stack, 0, sizeof(profile_globals.cpu_profile_stack));
	profile_globals.attribution_active = false;
	profile_globals.attribution_stack_depth = 0;
	csmemset(profile_globals.attribution_stack, NONE, sizeof(profile_globals.attribution_stack));
	csmemset(profile_globals.attribution_exclusive, 0, sizeof(profile_globals.attribution_exclusive));
	csmemset(profile_globals.attribution_inclusive, 0, sizeof(profile_globals.attribution_inclusive));
	profile_render_reset();
	profile_fastcap_reset();
	profile_globals.enabled = true;
}

static void profile_set_mode_immediate(e_profile_mode mode)
{
	bool disable = true;

	if (mode >= 0 && mode < k_profile_mode_count)
	{
		disable = false;
		profile_globals.current_profile_mode = mode;
		profile_globals.cpu_profile_enabled = false;
		profile_globals.attribution_system = NONE;
		profile_globals.attribution_subsystem_count = 0;
		g_profile_sort_mode = _profile_sort_total_time;
		profile_globals.fastcap_enabled = false;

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
		case _profile_mode_object_definitions:
			profile_globals.interval_type = _profile_interval_game_tick;
			g_profile_sort_mode = _profile_sort_average_time;
			break;
		case _profile_mode_collision:
		case _profile_mode_collision_vector:
			profile_globals.interval_type = _profile_interval_frame;
			collision_log_enable(true);
			break;
		case _profile_mode_gpu:
		case _profile_mode_pushbuffer:
		case _profile_mode_d3d_stalls:
			profile_globals.interval_type = _profile_interval_render;
			break;
		case _profile_mode_io:
			profile_globals.interval_type = _profile_interval_frame;
			break;
		case _profile_mode_fastcap:
			profile_globals.interval_type = _profile_interval_frame;
			profile_globals.fastcap_enabled = true;
			break;
		case _profile_mode_fastcap_render:
			profile_globals.interval_type = _profile_interval_render;
			profile_globals.fastcap_enabled = true;
			break;
		case _profile_mode_fastcap_game:
			profile_globals.interval_type = _profile_interval_game_tick;
			profile_globals.fastcap_enabled = true;
			break;
		default:
			match_unreachable(THIS_FILE, 1574);
		}

		profile_reset_immediate();
	}

	if (profile_globals.fastcap_enabled && !profile_fastcap_instrumented())
	{
		profile_globals.fastcap_enabled = false;
		disable = true;
	}

	if (disable)
	{
		profile_globals.current_profile_mode = _profile_mode_none;
		profile_globals.enabled = false;
		profile_globals.last_dump_time = 0;
	}
}

static void profile_calibrate(void)
{
#ifdef _XBOX
	profile_globals.timer_frequency = CPU_CYCLES_PER_SECOND;
#else
	LARGE_INTEGER begin_time;
	LARGE_INTEGER end_time;
	LARGE_INTEGER frequency;
	__int64 start_cycles = RDTSC();
	__int64 end_cycles;

	QueryPerformanceCounter(&begin_time);
	QueryPerformanceFrequency(&frequency);

	do
	{
		QueryPerformanceCounter(&end_time);
	} while (end_time.QuadPart < begin_time.QuadPart + frequency.QuadPart / 100);

	end_cycles = RDTSC();
	profile_globals.timer_frequency = (end_cycles - start_cycles) * frequency.QuadPart / (end_time.QuadPart - begin_time.QuadPart);
#endif
	profile_globals.calibrated = true;
}

static void profile_interval_begin(void)
{
	match_assert(THIS_FILE, 1648, profile_globals.enabled);
	match_assert(THIS_FILE, 1649, !profile_globals.profile_interval_active);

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
		match_assert(THIS_FILE, 1666, !profile_globals.cpu_profile_active);
		match_assert(THIS_FILE, 1667, profile_globals.cpu_profile_stack_depth==0);
		profile_globals.cpu_profile_active = true;
	}

	if (profile_globals.attribution_system != NONE)
	{
		match_assert(THIS_FILE, 1675, !profile_globals.attribution_active);
		profile_globals.attribution_stack_depth = 0;
		csmemset(profile_globals.attribution_exclusive, 0, sizeof(profile_globals.attribution_exclusive));
		csmemset(profile_globals.attribution_inclusive, 0, sizeof(profile_globals.attribution_inclusive));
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

	if (profile_globals.fastcap_enabled)
	{
		char profile_file_name[k_maximum_filename_length];
		s_file_reference dump_file;

		profile_generate_dump_file_reference(&dump_file, NULL);
		file_reference_get_fullpath(&dump_file, profile_file_name);
		profile_fastcap_start_profiling(profile_file_name, profile_fastcap_profile_buffer_size_bytes);
		profile_globals.fastcap_active = true;
	}

	profile_globals.interval_start_time = profile_get_time();
}

static void profile_interval_end(void)
{
	long index;
	__int64 end_time;
	real interval_duration;
	real dump_threshold;

	match_assert(THIS_FILE, 1736, profile_globals.enabled);
	match_assert(THIS_FILE, 1737, profile_globals.profile_interval_active);

	end_time = profile_get_time();
	interval_duration = profile_time_to_msec(profile_globals.interval_start_time, end_time);

	if (profile_interval_dump_threshold > 0.0f)
	{
		dump_threshold = profile_interval_dump_threshold;
	}
	else
	{
		switch (profile_globals.interval_type)
		{
		case _profile_interval_frame:
			dump_threshold = 40.0f;
			break;
		case _profile_interval_render:
			dump_threshold = 30.0f;
			break;
		case _profile_interval_game_tick:
			dump_threshold = 15.0f;
			break;
		default:
			dump_threshold = 40.0f;
			break;
		}
	}

	profile_globals.interval_msec[profile_globals.interval_type] = interval_duration;

	if (profile_globals.attribution_system == _profile_system_frame)
	{
		long stall_occurence;
		long gpu_occurrence;
		real gpu_msec = rasterizer_profile_query_gpu_time(_rasterizer_profile_all, &gpu_occurrence);
		real stall_msec = rasterizer_profile_query_stall_total(NONE, &stall_occurence);
		long pushbuffer = rasterizer_profile_query_pushbuffer(_rasterizer_profile_all);

		profile_attribute_direct(profile_globals.attribution_system, _profile_frame_subsystem_gpu, gpu_msec);
		profile_attribute_direct(profile_globals.attribution_system, _profile_frame_subsystem_stall, stall_msec);
		profile_attribute_direct(profile_globals.attribution_system, _profile_frame_subsystem_pushbuffer, (real)pushbuffer);
	}

	if (profile_globals.attribution_system != NONE)
	{
		match_assert(THIS_FILE, 1786, profile_globals.attribution_active);
		match_assert(THIS_FILE, 1787, profile_globals.attribution_stack_depth==0);
		profile_globals.attribution_active = false;
	}

	if (profile_globals.cpu_profile_enabled)
	{
		match_assert(THIS_FILE, 1793, profile_globals.cpu_profile_active);
		match_assert(THIS_FILE, 1794, profile_globals.cpu_profile_stack_depth==0);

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

	match_assert(THIS_FILE, 1831, profile_globals.current_profile_mode>=0 && profile_globals.current_profile_mode<k_profile_mode_count);
	profile_render_submit_begin(k_profile_mode_names[profile_globals.current_profile_mode], k_profile_mode_display_counts[profile_globals.current_profile_mode], profile_globals.interval_index, (real)rasterizer_get_vblank_index() / main_time_get_vblank_rate());

	if (profile_globals.fastcap_enabled)
	{
		profile_render_submit_value(0, "interval time", _profile_display_type_time, &k_profile_colors[0], NONE, interval_duration, 0, k_profile_cpu_scale_msec);
		profile_render_submit_legend("threshold", global_real_rgb_red, dump_threshold, k_profile_cpu_scale_msec);
		profile_render_submit_legend("30fps", global_real_rgb_blue, k_profile_30fps_msec, k_profile_cpu_scale_msec);
	}
	else if (profile_globals.cpu_profile_enabled)
	{
		real time_scale = k_profile_cpu_scale_msec;
		profile_section *available_sections[MAXIMUM_PROFILE_SECTIONS];
		short active_section_count = 0;

		for (index = 0; index < profile_globals.section_count; index++)
		{
			profile_section *section = profile_globals.sections[index];

			if (section->active && section->total_calls > 0)
			{
				available_sections[active_section_count] = profile_globals.sections[index];
				active_section_count++;
			}
		}

		qsort(available_sections, active_section_count, sizeof(*available_sections), compare_profile_sections);

		for (index = 0; index < active_section_count; index++)
		{
			profile_section *section = available_sections[index];
			real_rgb_color const *color = &k_profile_colors[section->cookie % k_profile_color_count];
			real current_value = (real)((double)(section->interval_time * 1000) / profile_globals.timer_frequency);
			long calls = section->interval_calls;

			profile_render_submit_value(section->cookie, section->name, _profile_display_type_time, color, NONE, current_value, calls, time_scale);
			profile_render_submit_perf_counters(section->cookie, section->interval_time, section->inclusive_perf_count[0], section->inclusive_perf_count[1]);
		}

		profile_render_submit_legend("30fps", global_real_rgb_white, k_profile_30fps_msec, time_scale);
	}
	else if (profile_globals.current_profile_mode == _profile_mode_object_definitions)
	{
		real time_scale = k_profile_cpu_scale_msec;
		long const k_maximum_count = 100;
		long object_tag_indices[k_maximum_count];
		real object_cpu_times[k_maximum_count];
		long occurrences[k_maximum_count];
		long count = object_profile_query_object_definition_cpu_times(k_maximum_count, object_tag_indices, object_cpu_times, occurrences);

		for (index = 0; index < count; index++)
		{
			char const *display_name = NULL;

			if (object_tag_indices[index] != NONE)
			{
				char const *definition_name = tag_get_name(object_tag_indices[index]);
				char const *stripped_name = tag_name_strip_path(definition_name);

				display_name = path_add_parent_directory(definition_name, stripped_name);
			}
			else
			{
				display_name = "<NONE>";
			}

			profile_render_submit_value(object_tag_indices[index], display_name, _profile_display_type_time, &k_profile_colors[((byte)object_tag_indices[index] + 1) % k_profile_color_count], NONE, object_cpu_times[index], occurrences[index], time_scale);
		}

		profile_render_submit_legend("30fps", global_real_rgb_white, k_profile_30fps_msec, time_scale);
	}
	else if (profile_globals.current_profile_mode == _profile_mode_collision)
	{
		real cpu_times[NUMBER_OF_COLLISION_FUNCTION_TYPES];
		long calls[NUMBER_OF_COLLISION_FUNCTION_TYPES];
		char const **names;

		if (collision_log_query_functions(&names, cpu_times, calls))
		{
			for (index = 0; index < NUMBER_OF_COLLISION_FUNCTION_TYPES; index++)
			{
				profile_render_submit_value(index, names[index], _profile_display_type_time, &k_profile_colors[index % k_profile_color_count], NONE, cpu_times[index], calls[index], k_profile_cpu_scale_msec);
			}
		}
	}
	else if (profile_globals.current_profile_mode == _profile_mode_collision_vector)
	{
		real cpu_times[NUMBER_OF_COLLISION_USER_TYPES];
		long calls[NUMBER_OF_COLLISION_USER_TYPES];
		char const **names;

		if (collision_log_query_users(0, &names, cpu_times, calls))
		{
			for (index = 0; index < NUMBER_OF_COLLISION_USER_TYPES; index++)
			{
				profile_render_submit_value(index, names[index], _profile_display_type_time, &k_profile_colors[index % k_profile_color_count], NONE, cpu_times[index], calls[index], k_profile_cpu_scale_msec);
			}
		}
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
				profile_render_submit_value(index, rasterizer_profile_get_description(index), _profile_display_type_time, &k_profile_colors[index % k_profile_color_count], index != 0 ? previous_index : NONE, gpu_msec, occurrence, time_scale);

				if (index != 0)
				{
					previous_index = index;
				}
			}
		}

		profile_render_submit_legend("30fps", global_real_rgb_white, k_profile_30fps_msec, time_scale);
	}
	else if (profile_globals.current_profile_mode == _profile_mode_pushbuffer)
	{
		real size_scale = profile_get_value_scale(_profile_value_pushbuffer);
		long previous_index = NONE;

		for (index = 0; index < k_rasterizer_profile_count; index++)
		{
			real size = (real)rasterizer_profile_query_pushbuffer(index);

			profile_render_submit_value(index, rasterizer_profile_get_description(index), _profile_display_type_count, &k_profile_colors[index % k_profile_color_count], index != 0 ? previous_index : NONE, size, 0, size_scale);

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

				profile_render_submit_value(index, rasterizer_profile_get_stall_description(index), _profile_display_type_time, &k_profile_colors[index % k_profile_color_count], NONE, stall_msec, 0, time_scale);
			}
		}

		profile_render_submit_legend("30fps", global_real_rgb_white, k_profile_30fps_msec, time_scale);
	}
	else if (profile_globals.current_profile_mode == _profile_mode_io)
	{
		real value_scale = 100.0f;
		c_static_array<long, k_async_category_count> requested_io;

		async_categories_update_requested();
		async_categories_get_requested(&requested_io);

		for (e_async_category category = _async_category_none; category < k_async_category_count; category++)
		{
			profile_render_submit_value(category, async_category_get_name(category), _profile_display_type_time, &k_profile_colors[category % k_profile_color_count], NONE, (real)requested_io[category], 0, value_scale);
		}

		/* an original bug: the line is drawn at 33.3 instead of 100 */
		profile_render_submit_legend("100 io requests/second", global_real_rgb_white, k_profile_30fps_msec, 100.0f);
	}
	else if (profile_globals.attribution_system >= 0 && profile_globals.attribution_system < k_profile_system_count)
	{
		long value_index;
		long legend_index;

		for (value_index = 0; value_index < g_profile_attribution_definitions[profile_globals.attribution_system].value_count; value_index++)
		{
			s_profile_attribution_value const *definition = &g_profile_attribution_definitions[profile_globals.attribution_system].values[value_index];
			long subsystem_index = definition->subsystem;
			long cumulative_index = NONE;
			real time_scale = profile_get_value_scale(definition->value_type);

			match_assert(THIS_FILE, 2160, definition->attribution_type>=0 && definition->attribution_type<k_profile_attribution_count);

			real subsystem_msec;
			long current_occurrence;
			profile_timesection const *time_section = definition->attribution_type == _profile_attribution_exclusive ? &profile_globals.attribution_exclusive[subsystem_index] : &profile_globals.attribution_inclusive[subsystem_index];

			subsystem_msec = time_section->elapsed_msec;
			current_occurrence = time_section->count;

			for (long other_index = 0; other_index < g_profile_attribution_definitions[profile_globals.attribution_system].value_count; other_index++)
			{
				if (other_index != value_index && g_profile_attribution_definitions[profile_globals.attribution_system].values[other_index].subsystem == definition->parent_subsystem)
				{
					cumulative_index = other_index;
					break;
				}
			}

			match_assert(THIS_FILE, 2185, definition->name!=NULL);
			profile_render_submit_value(value_index, definition->name, definition->display_type, definition->color, cumulative_index, subsystem_msec, current_occurrence, time_scale);
		}

		for (legend_index = 0; legend_index < g_profile_attribution_definitions[profile_globals.attribution_system].legend_count; legend_index++)
		{
			s_profile_attribution_legend const *legend = &g_profile_attribution_definitions[profile_globals.attribution_system].legends[legend_index];
			real legend_scale = profile_get_value_scale(legend->value_type);

			match_assert(THIS_FILE, 2203, legend->name!=NULL);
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

	if (profile_interval_dump_enable || profile_dump_one_frame || profile_globals.fastcap_enabled)
	{
		bool dump_interval = false;
		bool dump_allowed = true;
		scenario *global_scenario = global_scenario_try_and_get();

		if (!global_scenario || global_scenario->type == _scenario_type_main_menu)
		{
			dump_allowed = true;
		}
		else if (!game_in_progress())
		{
			dump_allowed = false;
		}
		else if (game_time_get() < 200)
		{
			dump_allowed = false;
		}
		else if (game_engine_globals->current_state == _game_engine_state_post_round)
		{
			dump_allowed = false;
		}

		if (dump_allowed && profile_time_to_msec(profile_globals.last_dump_time, end_time) >= profile_interval_dump_suppression_timeout * 1000.0f && interval_duration > dump_threshold)
		{
			dump_interval = true;
		}

		if (profile_dump_one_frame)
		{
			dump_interval = true;
			profile_dump_one_frame = false;
		}

		if (dump_interval)
		{
			profile_globals.last_dump_time = profile_get_time();

			if (profile_globals.fastcap_enabled)
			{
				if (profile_globals.fastcap_active)
				{
					profile_fastcap_stop_profiling(true);
					profile_globals.fastcap_active = false;
				}
			}
			else
			{
				profile_render_dump_current_frame_info(interval_duration);
			}
		}
	}

	if (profile_globals.fastcap_enabled && profile_globals.fastcap_active)
	{
		profile_globals.fastcap_active = false;
		profile_fastcap_stop_profiling(false);
	}
}

static void profile_section_register(profile_section *section)
{
	match_assert(THIS_FILE, 2292, section);

	if (section->cookie != NONE)
	{
		match_vassert(THIS_FILE, 2299, section->cookie >= 0 && section->cookie < profile_globals.section_count && profile_globals.sections[section->cookie] == section, "profiling internal data structures are corrupt");
	}
	else
	{
		char const *old_name = section->name;
		bool old_active = section->active;

		csmemset(section, 0, sizeof(*section));

		match_assert(THIS_FILE, 2311, profile_globals.section_count<MAXIMUM_PROFILE_SECTIONS);
		if (profile_globals.section_count < MAXIMUM_PROFILE_SECTIONS)
		{
			section->cookie = profile_globals.section_count++;
			profile_globals.sections[section->cookie] = section;
		}

		section->name = old_name;
		section->active = old_active;
		section->stack_depth = NONE;
		section->active = g_default_activation;
	}
}

static void profile_timesection_accrue(profile_timesection *timesection, real msec)
{
	match_assert(THIS_FILE, 2333, timesection);
	match_assert(THIS_FILE, 2334, msec>=0.0f);

	timesection->elapsed_msec += msec;
	timesection->count++;
}

static void profile_sections_change_activation(char const *name, bool active)
{
	bool match_all = 0 == strcmp(name, "*");
	bool match_prefix = *name == '_';
	short section_index;

	if (match_all)
	{
		g_default_activation = active;
	}

	for (section_index = 0; section_index < profile_globals.section_count; section_index++)
	{
		profile_section *section = profile_globals.sections[section_index];

		if (!name || match_all || (match_prefix && string_has_prefix(section->name, name + 1)) || (!match_prefix && strstr(section->name, name)))
		{
			match_assert(THIS_FILE, 2386, section->stack_depth==NONE);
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
	real value_scale = 0.0f;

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
		match_unreachable(THIS_FILE, 2417);
		break;
	}

	return value_scale;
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

	match_assert(THIS_FILE, 2496, !m_paused);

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

#ifdef _XBOX
	result = RDTSC();
#else
	LARGE_INTEGER time;
	BOOL success = QueryPerformanceCounter(&time);

	match_assert(THIS_FILE, 2519, success);

	if (success)
	{
		result = time.QuadPart;
	}
	else
	{
		result = GetTickCount();
	}
#endif

	return result;
}

__int64 c_stop_watch::cycles_per_second()
{
	__int64 result = 1000;

#ifdef _XBOX
	result = CPU_CYCLES_PER_SECOND;
#else
	LARGE_INTEGER frequency;
	BOOL success = QueryPerformanceFrequency(&frequency);

	match_assert(THIS_FILE, 2544, success);

	if (success)
	{
		result = frequency.QuadPart;
	}
#endif

	return result;
}

real c_stop_watch::cycles_to_seconds(__int64 cycles)
{
	__int64 cycles_per_second = c_stop_watch::cycles_per_second();
	__int64 seconds = cycles / cycles_per_second;
	__int64 remainder = cycles - seconds * cycles_per_second;
	real result = (real)remainder / (real)cycles_per_second;

	result += (real)seconds;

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

real c_stop_watch::total_elapsed_time_in_seconds() const
{
	__int64 cycles = total_elapsed_time_in_cycles();
	real time_in_seconds = cycles_to_seconds(cycles);

	return time_in_seconds;
}
