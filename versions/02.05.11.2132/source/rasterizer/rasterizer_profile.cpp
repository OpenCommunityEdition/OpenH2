/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "math/color_math.h"
#include "rasterizer/rasterizer_profile.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include "cseries/cseries_platform.h"
#ifdef _XBOX
#include <d3d8perf.h>
#endif
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_profile.cpp"

enum
{
	k_rasterizer_profile_maximum_concurrent_frames = 16,
	k_rasterizer_profile_maximum_markers = 4096,
	k_rasterizer_profile_maximum_shaders = 4096,
	k_rasterizer_profile_maximum_visibility_tests = 2048,
	k_rasterizer_profile_maximum_stalls = 128,
	k_rasterizer_profile_maximum_pushbuffer_leak = 512,
	k_rasterizer_profile_shader_sort_period = 30
};

enum
{
	_rasterizer_profile_marker_gpu_time = 0,
	_rasterizer_profile_marker_gpu_shader_time,
	_rasterizer_profile_marker_wait = 4
};

enum
{
	_rasterizer_profile_error_invalid_context_bit = 0,
	_rasterizer_profile_error_invalid_function_bit,
	_rasterizer_profile_error_begin_out_of_synch_bit,
	_rasterizer_profile_error_end_out_of_synch_bit,
	_rasterizer_profile_error_pending_underflow_bit,
	_rasterizer_profile_error_invalid_lock_bit,
	_rasterizer_profile_error_missing_lock_bit,
	_rasterizer_profile_error_unknown_event_bit
};

/* ---------- macros */

#define RASTERIZER_PROFILE_MARKER(index, frame) (((index) & 0x7fff) | (((frame) << 15) & 0x7fff8000))
#define RASTERIZER_PROFILE_MARKER_INDEX(marker) ((marker) & 0x7fff)
#define RASTERIZER_PROFILE_MARKER_FRAME(marker) (((marker) & 0x7fff8000UL) >> 15)
#define RASTERIZER_PROFILE_MARKER_BEGIN 0x80000000

/* ---------- types */

struct s_rasterizer_profile_stalls
{
	long count;
	long stall_types[k_rasterizer_profile_maximum_stalls];
	__int64 stall_cycles[k_rasterizer_profile_maximum_stalls];
};

/* what rasterizer_profile_sort_shaders sorts by */
struct s_rasterizer_profile_shader_sort_entry
{
	long shader_index;
	real milliseconds;
};

/* the volatile members are written by the callbacks of the push buffer, in an interrupt */
struct s_rasterizer_profile_globals
{
	long mode;
	long disable_count;
	long frame_index;
	long query_frame_index;
	real cycles_to_milliseconds;
	volatile long error_flags;
	volatile long error_marker;
	volatile long error_marker_type;
	volatile long error_maximum_index;
	bool visibility_test_markers;
	long visibility_test_marker[k_rasterizer_profile_maximum_visibility_tests];
	char visibility_test_marker_type[k_rasterizer_profile_maximum_visibility_tests];
	long visibility_test_read_index;
	long visibility_test_write_index;
	long visibility_test_pending[BIT_VECTOR_SIZE_IN_LONGS(k_rasterizer_profile_maximum_visibility_tests)];
	long profile;
	long profile_exclusion_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_rasterizer_profile_count_old)];
	volatile __int64 marker_begin_cycles[k_rasterizer_profile_maximum_concurrent_frames][k_rasterizer_profile_maximum_markers];
	volatile __int64 marker_total_cycles[k_rasterizer_profile_maximum_concurrent_frames][k_rasterizer_profile_maximum_markers];
	volatile long marker_count[k_rasterizer_profile_maximum_concurrent_frames][k_rasterizer_profile_maximum_markers];
	volatile long marker_pending[k_rasterizer_profile_maximum_concurrent_frames][k_rasterizer_profile_maximum_markers];
	bool shaders_dirty;
	long current_shader;
	long shader_count;
	long shader_tag_indices[k_rasterizer_profile_maximum_shaders];
	s_rasterizer_profile_shader_sort_entry shader_sort_entries[k_rasterizer_profile_maximum_shaders];
	long shader_sort_entry_count;
	long shader_sort_countdown;
	__int64 pushbuffer_usage[k_rasterizer_profile_maximum_concurrent_frames][k_rasterizer_profile_count_old];
	__int64 pushbuffer_begin[k_rasterizer_profile_maximum_concurrent_frames][k_rasterizer_profile_count_old];
	__int64 pushbuffer_last;
	long lock_type;
	rasterizer_vertex_buffer const *lock_vertex_buffer;
	long lock_offset;
	long lock_size;
	void const *lock_hardware_address;
	long stall_threshold;
	bool stall_exists[k_rasterizer_profile_stall_count];
	s_rasterizer_profile_stalls stalls[k_rasterizer_profile_maximum_concurrent_frames];
	volatile bool wait_in_progress;
	volatile __int64 wait_begin_cycles;
	volatile unsigned long wait_flags;
};

struct s_rasterizer_profile_stall_spin_globals
{
	byte unknown0[0x68]; /* 0x00 */
	long stall_type;
	__int64 begin_cycles;
};

struct s_rasterizer_profile_shader_globals
{
	long unknown0[0x4101]; /* 0x00, cleared but never read */
};

/* ---------- prototypes */

static long rasterizer_profile_shader_index_from_tag_index(long shader_tag_index);
static bool rasterizer_profile_compare_shader_tag_indices_by_reverse_duration(void const *a, void const *b, void const *data);
static long rasterizer_profile_get_index_from_name(char const *profile_name);
static void rasterizer_profile_warning(bool condition, long marker, char const *message);
static bool rasterizer_profile_enabled(void);
static bool rasterizer_profile_compare_shader_sort_entries(void const *a, void const *b, void const *data);
static void rasterizer_profile_record_stall(long stall_type, __int64 cycles);
static __int64 rasterizer_profile_get_time_in_cycles(void);
static void rasterizer_profile_time_marker_execute(long marker, long marker_type, __int64 timer);
static void __cdecl rasterizer_profile_callback_function_gpu_time(unsigned long context);
static void __cdecl rasterizer_profile_callback_function_gpu_shader_time(unsigned long context);

/* ---------- globals */

static char const *rasterizer_profile_descriptions[k_rasterizer_profile_count_old] =
{
	"frame",
	"bumpaccum",
	"texaccum",
	"lightmap",
	"selfillum",
	"envmap",
	"stencil",
	"lightutil",
	"lightaccum",
	"transparent",
	"fog",
	"sky",
	"lens-flare-submit",
	"lens-flare-query",
	"lens-flare",
	"interface",
	"error",
	"debug",
	"interface-overlay",
	"clear",
	"model sky",
	"models",
	"env lightmaps",
	"env shadows",
	"env lights",
	"env decals light",
	"env decals alpha-tested",
	"env textures",
	"env decals primary",
	"env decals secondary",
	"env lights specular",
	"env lightmaps specular",
	"env lightmaps ref.mask",
	"env reflection mirrors",
	"env reflections",
	"env transparent",
	"env fog",
	"env fog screen",
	"water",
	"env decals water",
	"detail objects",
	"queued transparents",
	"screen effect",
	"HUD",
	"screen flash",
	"ui"
};

static char const *rasterizer_profile_stall_descriptions[k_rasterizer_profile_stall_count] =
{
	"unknown",
	"obj-unknown",
	"obj-texture",
	"obj-vert-buffer",
	"obj-detail",
	"obj-decal-updt",
	"obj-decal-vert",
	"obj-bink",
	"obj-ui",
	"obj-cinema",
	"obj-koth",
	"obj-hud",
	"obj-flag",
	"obj-lightn",
	"obj-debug",
	"obj-text",
	"obj-contrail",
	"obj-sprite",
	"obj-bsp",
	"PUSHBUFFER",
	"PERSENT",
	"BLOCKIDLE",
	"BLOCKVBLANK",
	"BLOCKONFENCE",
	"CPU",
	"OCCLUSIONTEST"
};

static s_rasterizer_profile_shader_globals rasterizer_profile_shader_globals;
static s_rasterizer_profile_stall_spin_globals rasterizer_profile_stall_spin_globals;
static s_rasterizer_profile_globals rasterizer_profile_globals;
static long rasterizer_profile_warning_count;

/* ---------- code */

void rasterizer_profile_enable(bool enable)
{
	if (enable)
	{
		rasterizer_profile_warning(rasterizer_profile_globals.disable_count > 0, NONE, "rasterizer profile recursive enable error");
		rasterizer_profile_globals.disable_count--;
	}
	else
	{
		long const k_maximum_disable_count = 32;

		rasterizer_profile_warning(rasterizer_profile_globals.disable_count < k_maximum_disable_count, NONE, "rasterizer profile recursive enable error");
		rasterizer_profile_globals.disable_count++;
	}
}

void rasterizer_profile_set_mode(long mode)
{
	match_assert(THIS_FILE, 595, mode>=0 && mode<k_rasterizer_profile_mode_count);

	rasterizer_profile_globals.mode = mode;
}

bool rasterizer_profile_initialize(void)
{
#ifdef _XBOX
	__int64 cycles_per_second;
#endif

	csmemset(&rasterizer_profile_globals, 0, sizeof(rasterizer_profile_globals));
	csmemset(&rasterizer_profile_stall_spin_globals, 0, sizeof(rasterizer_profile_stall_spin_globals));
	csmemset(&rasterizer_profile_shader_globals, 0, sizeof(rasterizer_profile_shader_globals));

	rasterizer_profile_globals.error_marker = NONE;
	rasterizer_profile_globals.error_marker_type = NONE;
	rasterizer_profile_globals.error_maximum_index = NONE;
	rasterizer_profile_globals.mode = _rasterizer_profile_mode_none;
	rasterizer_profile_globals.profile = NONE;
	rasterizer_profile_globals.current_shader = NONE;
	rasterizer_profile_globals.shaders_dirty = true;

#ifdef _XBOX
	cycles_per_second = 733333333;
	rasterizer_profile_globals.cycles_to_milliseconds = 1000.0f / cycles_per_second;
#endif

	return true;
}

void rasterizer_profile_dispose(void)
{
}

void rasterizer_profile_frame_begin(void)
{
#ifdef _XBOX
	D3DPUSHBUFFERINFO pushbuffer_info;
#endif

	if (rasterizer_profile_globals.mode != _rasterizer_profile_mode_none && rasterizer_profile_globals.disable_count == 0)
	{
		rasterizer_profile_warning(rasterizer_profile_globals.profile == NONE, NONE, "rasterizer profile error");
		rasterizer_profile_warning(!TEST_BIT(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_invalid_context_bit), rasterizer_profile_globals.error_marker, "profile callback recieved invalid context");
		rasterizer_profile_warning(!TEST_BIT(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_invalid_function_bit), rasterizer_profile_globals.error_marker, "profile callback recieved invalid func-id");
		rasterizer_profile_warning(!TEST_BIT(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_begin_out_of_synch_bit), rasterizer_profile_globals.error_marker, "profile callback begin out-of-synch");
		rasterizer_profile_warning(!TEST_BIT(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_end_out_of_synch_bit), rasterizer_profile_globals.error_marker, "profile callback end out-of-synch");
		rasterizer_profile_warning(!TEST_BIT(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_pending_underflow_bit), rasterizer_profile_globals.error_marker, "profile callback pending underflow");
		rasterizer_profile_warning(!TEST_BIT(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_invalid_lock_bit), rasterizer_profile_globals.error_marker, "profile callback encountered invalid lock");
		rasterizer_profile_warning(!TEST_BIT(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_missing_lock_bit), rasterizer_profile_globals.error_marker, "profile callback expected lock but none present");
		rasterizer_profile_warning(!TEST_BIT(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_unknown_event_bit), rasterizer_profile_globals.error_marker, "unknown perf event passed by D3D");

		rasterizer_profile_globals.error_flags = 0;
		rasterizer_profile_globals.error_marker = NONE;
		rasterizer_profile_globals.error_marker_type = NONE;
		rasterizer_profile_globals.error_maximum_index = NONE;

		rasterizer_profile_globals.frame_index++;
		if (rasterizer_profile_globals.frame_index >= k_rasterizer_profile_maximum_concurrent_frames)
		{
			rasterizer_profile_globals.frame_index = 0;
		}
		rasterizer_profile_globals.query_frame_index = (rasterizer_profile_globals.frame_index + k_rasterizer_profile_maximum_concurrent_frames - 2) % k_rasterizer_profile_maximum_concurrent_frames;

#ifdef _XBOX
		if (rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer || rasterizer_profile_globals.mode == _rasterizer_profile_mode_overview)
		{
			D3DDevice_KickPushBuffer();
			D3DPERF_GetPushBufferInfo(&pushbuffer_info);
			rasterizer_profile_globals.pushbuffer_begin[rasterizer_profile_globals.frame_index][_rasterizer_profile_all] = pushbuffer_info.PushBufferBytesWritten;
			if (rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer)
			{
				rasterizer_profile_globals.pushbuffer_last = pushbuffer_info.PushBufferBytesWritten;
			}
		}
#endif

		csmemset(&rasterizer_profile_globals.stalls[rasterizer_profile_globals.frame_index], 0, sizeof(rasterizer_profile_globals.stalls[0]));
		csmemset((void *)rasterizer_profile_globals.marker_total_cycles[rasterizer_profile_globals.frame_index], 0, sizeof(rasterizer_profile_globals.marker_total_cycles[0]));
		csmemset((void *)rasterizer_profile_globals.marker_count[rasterizer_profile_globals.frame_index], 0, sizeof(rasterizer_profile_globals.marker_count[0]));
		csmemset(rasterizer_profile_globals.pushbuffer_usage[rasterizer_profile_globals.frame_index], 0, sizeof(rasterizer_profile_globals.pushbuffer_usage[0]));

		if (rasterizer_profile_globals.shaders_dirty)
		{
			tag_iterator iterator;
			long shader_tag_index;

			tag_iterator_new(&iterator, SHADER_DEFINITION_TAG);
			rasterizer_profile_globals.shader_count = 0;
			while ((shader_tag_index = tag_iterator_next(&iterator)) != NONE)
			{
				s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_tag_index);

				match_assert(THIS_FILE, 739, rasterizer_profile_globals.shader_count<k_rasterizer_profile_maximum_shaders);
				shader->runtime_profile_taco = rasterizer_profile_globals.shader_count;
				rasterizer_profile_globals.shader_count++;
				rasterizer_profile_globals.shader_tag_indices[shader->runtime_profile_taco] = shader_tag_index;
			}

			match_assert(THIS_FILE, 745, rasterizer_profile_globals.shader_count<k_rasterizer_profile_maximum_shaders);
			rasterizer_profile_globals.shader_tag_indices[rasterizer_profile_globals.shader_count] = NONE;
			rasterizer_profile_globals.shader_count++;
			rasterizer_profile_globals.shaders_dirty = false;
		}

		rasterizer_profile_sort_shaders();
		rasterizer_profile_process_time_markers();
		rasterizer_profile_submit_time_marker(_rasterizer_profile_all, true, _rasterizer_profile_marker_gpu_time);
	}
}

void rasterizer_profile_frame_end(void)
{
#ifdef _XBOX
	D3DPUSHBUFFERINFO pushbuffer_info;
	__int64 pushbuffer_leak;

	if (rasterizer_profile_globals.mode != _rasterizer_profile_mode_none && rasterizer_profile_globals.disable_count == 0)
	{
		if (rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer || rasterizer_profile_globals.mode == _rasterizer_profile_mode_overview)
		{
			D3DPERF_GetPushBufferInfo(&pushbuffer_info);
			rasterizer_profile_globals.pushbuffer_usage[rasterizer_profile_globals.frame_index][_rasterizer_profile_all] = pushbuffer_info.PushBufferBytesWritten - rasterizer_profile_globals.pushbuffer_begin[rasterizer_profile_globals.frame_index][_rasterizer_profile_all];
			if (rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer)
			{
				pushbuffer_leak = pushbuffer_info.PushBufferBytesWritten - rasterizer_profile_globals.pushbuffer_last;
				rasterizer_profile_warning(pushbuffer_leak < k_rasterizer_profile_maximum_pushbuffer_leak, NONE, "rasterizer profile pushbuffer leak");
				rasterizer_profile_globals.pushbuffer_last = pushbuffer_info.PushBufferBytesWritten;
			}
		}

		rasterizer_profile_submit_time_marker(_rasterizer_profile_all, false, _rasterizer_profile_marker_gpu_time);
	}
#endif
}

void rasterizer_profile_begin(long profile)
{
#ifdef _XBOX
	D3DPUSHBUFFERINFO pushbuffer_info;
	__int64 pushbuffer_leak;
#endif

	match_assert(THIS_FILE, 801, profile>=0 && profile<k_rasterizer_profile_count_old);
	match_assert(THIS_FILE, 802, profile!=_rasterizer_profile_all);

	rasterizer_profile_warning(rasterizer_profile_globals.profile == NONE, NONE, "rasterizer profile error");
	rasterizer_profile_globals.profile = profile;

#ifdef _XBOX
	if (rasterizer_profile_enabled())
	{
		if (rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer)
		{
			D3DPERF_GetPushBufferInfo(&pushbuffer_info);
			rasterizer_profile_globals.pushbuffer_begin[rasterizer_profile_globals.frame_index][profile] = pushbuffer_info.PushBufferBytesWritten;
			if (rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer)
			{
				pushbuffer_leak = pushbuffer_info.PushBufferBytesWritten - rasterizer_profile_globals.pushbuffer_last;
				rasterizer_profile_warning(pushbuffer_leak < k_rasterizer_profile_maximum_pushbuffer_leak, NONE, "rasterizer profile pushbuffer leak");
				rasterizer_profile_globals.pushbuffer_last = pushbuffer_info.PushBufferBytesWritten;
			}
		}
		rasterizer_profile_submit_time_marker(profile, true, _rasterizer_profile_marker_gpu_time);
	}
#endif
}

void rasterizer_profile_end(long profile)
{
#ifdef _XBOX
	D3DPUSHBUFFERINFO pushbuffer_info;
#endif

	match_assert(THIS_FILE, 842, profile>=0 && profile<k_rasterizer_profile_count_old);
	match_assert(THIS_FILE, 843, profile!=_rasterizer_profile_all);

	rasterizer_profile_warning(rasterizer_profile_globals.profile == profile, NONE, "rasterizer profile error");

#ifdef _XBOX
	if (rasterizer_profile_enabled())
	{
		if (rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer)
		{
			D3DPERF_GetPushBufferInfo(&pushbuffer_info);
			rasterizer_profile_globals.pushbuffer_usage[rasterizer_profile_globals.frame_index][profile] += pushbuffer_info.PushBufferBytesWritten - rasterizer_profile_globals.pushbuffer_begin[rasterizer_profile_globals.frame_index][profile];
			if (rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer)
			{
				rasterizer_profile_globals.pushbuffer_last = pushbuffer_info.PushBufferBytesWritten;
			}
		}
		rasterizer_profile_submit_time_marker(profile, false, _rasterizer_profile_marker_gpu_time);
	}
#endif

	rasterizer_profile_globals.profile = NONE;
}

void rasterizer_profile_pushbuffer_check(void)
{
#ifdef _XBOX
	D3DPUSHBUFFERINFO pushbuffer_info;
	__int64 pushbuffer_leak;
#endif

	rasterizer_profile_warning(rasterizer_profile_globals.profile == NONE, NONE, "rasterizer profile error");

#ifdef _XBOX
	if (rasterizer_profile_enabled() && rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer)
	{
		D3DPERF_GetPushBufferInfo(&pushbuffer_info);
		if (rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer)
		{
			pushbuffer_leak = pushbuffer_info.PushBufferBytesWritten - rasterizer_profile_globals.pushbuffer_last;
			rasterizer_profile_warning(pushbuffer_leak < k_rasterizer_profile_maximum_pushbuffer_leak, NONE, "rasterizer profile pushbuffer leak");
			rasterizer_profile_globals.pushbuffer_last = pushbuffer_info.PushBufferBytesWritten;
		}
	}
#endif
}

real rasterizer_profile_query_gpu_time(long profile, long *occurrence)
{
	real milliseconds = 0.0f;

	match_assert(THIS_FILE, 913, occurrence);

	if (rasterizer_profile_enabled() &&
		(rasterizer_profile_globals.mode == _rasterizer_profile_mode_gpu_time ||
		rasterizer_profile_globals.mode == _rasterizer_profile_mode_overview && profile == _rasterizer_profile_all))
	{
		match_assert(THIS_FILE, 919, profile>=0 && profile<k_rasterizer_profile_count_old);

		rasterizer_profile_warning(rasterizer_profile_globals.marker_pending[rasterizer_profile_globals.query_frame_index][profile] == 0, RASTERIZER_PROFILE_MARKER(rasterizer_profile_globals.query_frame_index, profile), "profile query happened before completion");
		milliseconds = rasterizer_profile_globals.marker_total_cycles[rasterizer_profile_globals.query_frame_index][profile] * rasterizer_profile_globals.cycles_to_milliseconds;
		*occurrence = rasterizer_profile_globals.marker_count[rasterizer_profile_globals.query_frame_index][profile];
	}
	else
	{
		*occurrence = 0;
	}

	rasterizer_profile_warning(milliseconds >= 0.0f, NONE, "rasterizer profile query returned negative result");

	return MAX(0.0f, milliseconds);
}

long rasterizer_profile_query_pushbuffer(long profile)
{
	long result = 0;

	if (rasterizer_profile_enabled() &&
		(rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer ||
		rasterizer_profile_globals.mode == _rasterizer_profile_mode_overview && profile == _rasterizer_profile_all))
	{
		if (profile == _rasterizer_profile_all)
		{
			result = (long)rasterizer_profile_globals.pushbuffer_usage[rasterizer_profile_globals.query_frame_index][profile];
			for (long profile_index = 1; profile_index < k_rasterizer_profile_count; profile_index++)
			{
				result -= rasterizer_profile_globals.pushbuffer_usage[rasterizer_profile_globals.query_frame_index][profile_index];
			}
		}
		else
		{
			match_assert(THIS_FILE, 958, profile>=0 && profile<k_rasterizer_profile_count_old);

			rasterizer_profile_warning(rasterizer_profile_globals.marker_pending[rasterizer_profile_globals.query_frame_index][profile] == 0, RASTERIZER_PROFILE_MARKER(rasterizer_profile_globals.query_frame_index, profile), "profile query happened before completion");
			result = (long)rasterizer_profile_globals.pushbuffer_usage[rasterizer_profile_globals.query_frame_index][profile];
		}
	}

	rasterizer_profile_warning(result >= 0, NONE, "rasterizer profile query returned negative result");

	return FLOOR(result, 0);
}

char const *rasterizer_profile_get_description(long profile)
{
	char const *description = NULL;

	match_assert(THIS_FILE, 978, profile>=0 && profile<k_rasterizer_profile_count);
	description = rasterizer_profile_descriptions[profile];

	return description;
}

static long rasterizer_profile_shader_index_from_tag_index(long shader_tag_index)
{
	long shader_index;

	if (shader_tag_index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_tag_index);

		match_assert(THIS_FILE, 993, shader->runtime_profile_taco>=0 && shader->runtime_profile_taco<(rasterizer_profile_globals.shader_count - 1));
		shader_index = shader->runtime_profile_taco;
	}
	else
	{
		shader_index = rasterizer_profile_globals.shader_count - 1;
	}

	return shader_index;
}

void rasterizer_profile_begin_shader(long shader_tag_index)
{
	if (rasterizer_profile_enabled() && rasterizer_profile_globals.mode == _rasterizer_profile_mode_gpu_shader_time)
	{
		long shader_index = rasterizer_profile_shader_index_from_tag_index(shader_tag_index);

		match_assert(THIS_FILE, 1012, rasterizer_profile_globals.profile==NONE || (rasterizer_profile_globals.profile>=0 && rasterizer_profile_globals.profile<k_rasterizer_profile_count_old));
		match_assert(THIS_FILE, 1013, shader_index>=0 && shader_index<rasterizer_profile_globals.shader_count);

		rasterizer_profile_warning(rasterizer_profile_globals.current_shader == NONE, NONE, "rasterizer profile error");
		rasterizer_profile_globals.current_shader = shader_index;
		rasterizer_profile_submit_time_marker(shader_index, true, _rasterizer_profile_marker_gpu_shader_time);
	}
}

void rasterizer_profile_end_shader(long shader_tag_index)
{
	if (rasterizer_profile_enabled() && rasterizer_profile_globals.mode == _rasterizer_profile_mode_gpu_shader_time)
	{
		long shader_index = rasterizer_profile_shader_index_from_tag_index(shader_tag_index);

		match_assert(THIS_FILE, 1035, rasterizer_profile_globals.profile==NONE || (rasterizer_profile_globals.profile>=0 && rasterizer_profile_globals.profile<k_rasterizer_profile_count_old));
		match_assert(THIS_FILE, 1036, shader_index>=0 && shader_index<rasterizer_profile_globals.shader_count);

		rasterizer_profile_warning(rasterizer_profile_globals.current_shader == shader_index, NONE, "rasterizer profile error");
		rasterizer_profile_globals.current_shader = NONE;
		rasterizer_profile_submit_time_marker(shader_index, false, _rasterizer_profile_marker_gpu_shader_time);
	}
}

real rasterizer_profile_query_gpu_shader_time(long shader_tag_index)
{
	real milliseconds = 0.0f;

	if (rasterizer_profile_enabled() && rasterizer_profile_globals.mode == _rasterizer_profile_mode_gpu_shader_time)
	{
		long shader_index = rasterizer_profile_shader_index_from_tag_index(shader_tag_index);

		match_assert(THIS_FILE, 1060, shader_index>=0 && shader_index<rasterizer_profile_globals.shader_count);

		rasterizer_profile_warning(rasterizer_profile_globals.marker_pending[rasterizer_profile_globals.query_frame_index][shader_index] == 0, NONE, "profile query happened before completion");
		milliseconds = rasterizer_profile_globals.marker_total_cycles[rasterizer_profile_globals.query_frame_index][shader_index] * rasterizer_profile_globals.cycles_to_milliseconds;
	}

	rasterizer_profile_warning(milliseconds >= 0.0f, NONE, "rasterizer profile query returned negative result");

	return MAX(0.0f, milliseconds);
}

static bool rasterizer_profile_compare_shader_tag_indices_by_reverse_duration(void const *a, void const *b, void const *data)
{
	__int64 first_cycles = 0;
	__int64 second_cycles = 0;
	long first_index = *(long const *)a;
	long second_index = *(long const *)b;

	if (first_index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, first_index);

		match_assert(THIS_FILE, 1085, shader->runtime_profile_taco>=0 && shader->runtime_profile_taco<(rasterizer_profile_globals.shader_count - 1));
		first_cycles = rasterizer_profile_globals.marker_total_cycles[rasterizer_profile_globals.query_frame_index][shader->runtime_profile_taco];
	}
	else
	{
		first_cycles = rasterizer_profile_globals.marker_total_cycles[rasterizer_profile_globals.query_frame_index][rasterizer_profile_globals.shader_count - 1];
	}

	if (second_index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, second_index);

		match_assert(THIS_FILE, 1097, shader->runtime_profile_taco>=0 && shader->runtime_profile_taco<(rasterizer_profile_globals.shader_count - 1));
		second_cycles = rasterizer_profile_globals.marker_total_cycles[rasterizer_profile_globals.query_frame_index][shader->runtime_profile_taco];
	}
	else
	{
		second_cycles = rasterizer_profile_globals.marker_total_cycles[rasterizer_profile_globals.query_frame_index][rasterizer_profile_globals.shader_count - 1];
	}

	return first_cycles < second_cycles;
}

long rasterizer_profile_query_gpu_shader_times(long max_count, long *shader_tag_indices, real *shader_gpu_times, long *occurrences, bool sort)
{
	long count = 0;

	match_assert(THIS_FILE, 1119, max_count>=0);
	match_assert(THIS_FILE, 1120, shader_tag_indices);
	match_assert(THIS_FILE, 1121, shader_gpu_times);
	match_assert(THIS_FILE, 1122, occurrences);

	if (rasterizer_profile_enabled() && max_count > 0 && rasterizer_profile_globals.mode == _rasterizer_profile_mode_gpu_shader_time)
	{
		long tag_indices[k_rasterizer_profile_maximum_shaders];
		long index;

		if (sort)
		{
			match_assert(THIS_FILE, 1133, rasterizer_profile_globals.shader_sort_entry_count<=rasterizer_profile_globals.shader_count);
			max_count = MIN(rasterizer_profile_globals.shader_sort_entry_count, max_count);
			for (index = 0; index < max_count; index++)
			{
				s_rasterizer_profile_shader_sort_entry const *entry = &rasterizer_profile_globals.shader_sort_entries[index];

				tag_indices[index] = rasterizer_profile_globals.shader_tag_indices[entry->shader_index];
			}
		}
		else
		{
			csmemcpy(tag_indices, rasterizer_profile_globals.shader_tag_indices, rasterizer_profile_globals.shader_count * sizeof(long));
			qsort_elements(tag_indices, rasterizer_profile_globals.shader_count, sizeof(long), rasterizer_profile_compare_shader_tag_indices_by_reverse_duration, NULL);
		}

		for (index = 0; index < rasterizer_profile_globals.shader_count; index++)
		{
			if (count < max_count)
			{
				__int64 cycles = 0;
				long occurrence = 0;

				if (tag_indices[index] != NONE)
				{
					s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, tag_indices[index]);

					match_assert(THIS_FILE, 1166, shader->runtime_profile_taco>=0 && shader->runtime_profile_taco<(rasterizer_profile_globals.shader_count - 1));
					cycles = rasterizer_profile_globals.marker_total_cycles[rasterizer_profile_globals.query_frame_index][shader->runtime_profile_taco];
					occurrence = rasterizer_profile_globals.marker_count[rasterizer_profile_globals.query_frame_index][shader->runtime_profile_taco];
				}
				else
				{
					cycles = rasterizer_profile_globals.marker_total_cycles[rasterizer_profile_globals.query_frame_index][rasterizer_profile_globals.shader_count - 1];
				}

				if (occurrence > 0 || tag_indices[index] == NONE || sort)
				{
					shader_tag_indices[count] = tag_indices[index];
					shader_gpu_times[count] = cycles * rasterizer_profile_globals.cycles_to_milliseconds;
					occurrences[count] = occurrence;
					count++;
				}
			}
			else
			{
				break;
			}
		}
	}

	return count;
}

void rasterizer_profile_set_shader_dirty_flag(void)
{
	rasterizer_profile_globals.shaders_dirty = true;
}

static long rasterizer_profile_get_index_from_name(char const *profile_name)
{
	long result = NONE;
	long profile_index;

	match_assert(THIS_FILE, 1209, profile_name);

	for (profile_index = 0; profile_index < k_rasterizer_profile_count; profile_index++)
	{
		if (strcmp(profile_name, rasterizer_profile_descriptions[profile_index]) == 0)
		{
			result = profile_index;
			break;
		}
	}

	if (result == NONE)
	{
		error(_error_silent, "### WARNING unknown profile '%s'", profile_name);
	}

	return result;
}

void rasterizer_profile_shaders_include(char const *name)
{
	long profile_index = rasterizer_profile_get_index_from_name(name);

	if (profile_index != NONE)
	{
		match_assert(THIS_FILE, 1235, profile_index>=0 && profile_index<k_rasterizer_profile_count);
		BIT_VECTOR_SET_FLAG(rasterizer_profile_globals.profile_exclusion_bitvector, profile_index, false);
	}
}

void rasterizer_profile_shaders_include_all(void)
{
	csmemset(rasterizer_profile_globals.profile_exclusion_bitvector, 0, sizeof(rasterizer_profile_globals.profile_exclusion_bitvector));
}

void rasterizer_profile_shaders_include_all_except(char const *name)
{
	rasterizer_profile_shaders_exclude_all();
	rasterizer_profile_shaders_include(name);
}

void rasterizer_profile_shaders_exclude(char const *name)
{
	long profile_index = rasterizer_profile_get_index_from_name(name);

	if (profile_index != NONE)
	{
		match_assert(THIS_FILE, 1266, profile_index>=0 && profile_index<k_rasterizer_profile_count);
		BIT_VECTOR_SET_FLAG(rasterizer_profile_globals.profile_exclusion_bitvector, profile_index, true);
	}
}

void rasterizer_profile_shaders_exclude_all(void)
{
	csmemset(rasterizer_profile_globals.profile_exclusion_bitvector, 0xff, sizeof(rasterizer_profile_globals.profile_exclusion_bitvector));
}

void rasterizer_profile_shaders_exclude_all_except(char const *name)
{
	rasterizer_profile_shaders_exclude_all();
	rasterizer_profile_shaders_include(name);
}

void rasterizer_profile_lock_begin(long lock_type)
{
	rasterizer_profile_warning(rasterizer_profile_globals.lock_type == _rasterizer_lock_unknown, NONE, "rasterizer profile lock error");
	rasterizer_profile_globals.lock_type = lock_type;
}

void rasterizer_profile_lock_end(void)
{
	rasterizer_profile_warning(rasterizer_profile_globals.lock_type != _rasterizer_lock_unknown, NONE, "rasterizer profile lock error");
	rasterizer_profile_globals.lock_type = _rasterizer_lock_unknown;
}

void rasterizer_profile_vertex_buffer_lock_begin(rasterizer_vertex_buffer const *vertex_buffer, long offset, long size)
{
	rasterizer_profile_lock_begin(_rasterizer_lock_vertex_buffer);
	rasterizer_profile_globals.lock_vertex_buffer = vertex_buffer;
	rasterizer_profile_globals.lock_offset = offset;
	rasterizer_profile_globals.lock_size = size;
	rasterizer_profile_globals.lock_hardware_address = NULL;
}

void rasterizer_profile_vertex_buffer_locked_hardware_address(rasterizer_vertex_buffer const *vertex_buffer, void const *hardware_address)
{
	rasterizer_profile_warning(rasterizer_profile_globals.lock_type == _rasterizer_lock_vertex_buffer, NONE, "rasterizer profile error");
	rasterizer_profile_warning(rasterizer_profile_globals.lock_vertex_buffer == vertex_buffer, NONE, "rasterizer profile error");
	rasterizer_profile_globals.lock_hardware_address = hardware_address;
}

void rasterizer_profile_vertex_buffer_lock_end(rasterizer_vertex_buffer const *vertex_buffer)
{
	rasterizer_profile_warning(rasterizer_profile_globals.lock_type == _rasterizer_lock_vertex_buffer, NONE, "rasterizer profile error");
	rasterizer_profile_warning(rasterizer_profile_globals.lock_vertex_buffer == vertex_buffer, NONE, "rasterizer profile error");
	rasterizer_profile_lock_end();
	rasterizer_profile_globals.lock_vertex_buffer = NULL;
	rasterizer_profile_globals.lock_offset = 0;
	rasterizer_profile_globals.lock_size = 0;
	rasterizer_profile_globals.lock_hardware_address = NULL;
}

void rasterizer_profile_wait_begin(unsigned long flags)
{
	match_assert(THIS_FILE, 1362, !rasterizer_profile_globals.wait_in_progress);

	rasterizer_profile_globals.wait_in_progress = true;
	rasterizer_profile_globals.wait_begin_cycles = rasterizer_profile_get_time_in_cycles();
	rasterizer_profile_globals.wait_flags = flags;
}

void rasterizer_profile_wait_end(void)
{
	__int64 wait_cycles = rasterizer_profile_get_time_in_cycles() - rasterizer_profile_globals.wait_begin_cycles;

	match_assert(THIS_FILE, 1375, rasterizer_profile_globals.wait_in_progress);

	if (wait_cycles > rasterizer_profile_globals.stall_threshold && rasterizer_profile_globals.error_flags == 0)
	{
		long stall_type = _rasterizer_profile_stall_unknown;

#ifdef _XBOX
		if (rasterizer_profile_globals.wait_flags & D3DWAIT_PRESENT)
		{
			stall_type = _rasterizer_profile_stall_present;
		}
		else if (rasterizer_profile_globals.wait_flags & D3DWAIT_BLOCKUNTILIDLE)
		{
			stall_type = _rasterizer_profile_stall_block_until_idle;
		}
		else if (rasterizer_profile_globals.wait_flags & D3DWAIT_BLOCKONFENCE)
		{
			stall_type = _rasterizer_profile_stall_block_on_fence;
		}
		else if (rasterizer_profile_globals.wait_flags & D3DWAIT_PUSHBUFFER)
		{
			stall_type = _rasterizer_profile_stall_pushbuffer;
		}
		else if (rasterizer_profile_globals.wait_flags & D3DWAIT_OBJECTLOCK)
		{
			stall_type = rasterizer_profile_globals.lock_type + 1;
			if (rasterizer_profile_globals.lock_type > _rasterizer_lock_unknown && rasterizer_profile_globals.lock_type < k_rasterizer_lock_count)
			{
			}
			else if (rasterizer_profile_globals.lock_type == _rasterizer_lock_unknown)
			{
				SET_FLAG(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_missing_lock_bit, true);
			}
			else
			{
				SET_FLAG(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_invalid_lock_bit, true);
			}
		}
		else
		{
			SET_FLAG(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_unknown_event_bit, true);
		}
#endif

		rasterizer_profile_record_stall(stall_type, wait_cycles);

		if (rasterizer_profile_globals.error_flags != 0)
		{
			rasterizer_profile_globals.error_marker = NONE;
			rasterizer_profile_globals.error_marker_type = _rasterizer_profile_marker_wait;
		}
	}

	rasterizer_profile_globals.wait_in_progress = false;
}

void rasterizer_profile_stall_spin_begin(long stall_type)
{
	rasterizer_profile_stall_spin_globals.stall_type = stall_type;
	rasterizer_profile_stall_spin_globals.begin_cycles = rasterizer_profile_get_time_in_cycles();
}

void rasterizer_profile_stall_spin_end(void)
{
	__int64 spin_cycles = rasterizer_profile_get_time_in_cycles() - rasterizer_profile_stall_spin_globals.begin_cycles;

	if (spin_cycles > rasterizer_profile_globals.stall_threshold)
	{
		rasterizer_profile_record_stall(rasterizer_profile_stall_spin_globals.stall_type, spin_cycles);
	}
}

bool rasterizer_profile_query_stall_exists(long stall_type)
{
	match_assert(THIS_FILE, 1467, stall_type>=0 && stall_type<k_rasterizer_profile_stall_count);

	return rasterizer_profile_globals.stall_exists[stall_type];
}

real rasterizer_profile_query_stall_total(long stall_type, long *occurrence)
{
	s_rasterizer_profile_stalls *stall_info = &rasterizer_profile_globals.stalls[rasterizer_profile_globals.query_frame_index];
	__int64 total_cycles = 0;
	long stall_index;

	match_assert(THIS_FILE, 1479, occurrence);

	*occurrence = 0;
	for (stall_index = 0; stall_index < stall_info->count; stall_index++)
	{
		if (stall_type == NONE || stall_info->stall_types[stall_index] == stall_type)
		{
			total_cycles += stall_info->stall_cycles[stall_index];
			(*occurrence)++;
		}
	}

	return total_cycles * rasterizer_profile_globals.cycles_to_milliseconds;
}

real rasterizer_profile_query_stall_max(long stall_type, long *occurrence)
{
	s_rasterizer_profile_stalls *stall_info = &rasterizer_profile_globals.stalls[rasterizer_profile_globals.query_frame_index];
	__int64 largest_cycles = 0;
	long stall_index;

	match_assert(THIS_FILE, 1503, occurrence);

	*occurrence = 0;
	for (stall_index = 0; stall_index < stall_info->count; stall_index++)
	{
		if (stall_type == NONE || stall_info->stall_types[stall_index] == stall_type)
		{
			largest_cycles = MAX(stall_info->stall_cycles[stall_index], largest_cycles);
			(*occurrence)++;
		}
	}

	return largest_cycles * rasterizer_profile_globals.cycles_to_milliseconds;
}

char const *rasterizer_profile_get_stall_description(long stall_type)
{
	char const *description = NULL;

	match_assert(THIS_FILE, 1524, stall_type>=0 && stall_type<k_rasterizer_profile_stall_count);
	description = rasterizer_profile_stall_descriptions[stall_type];

	return description;
}

real_rgb_color const *rasterizer_profile_get_stall_color(long stall_type)
{
	real_rgb_color const *color = NULL;

	switch (stall_type)
	{
	case _rasterizer_profile_stall_unknown:
	case _rasterizer_profile_stall_object_unknown:
	case _rasterizer_profile_stall_texture:
	case _rasterizer_profile_stall_vertex_buffer:
	case _rasterizer_profile_stall_detail_object:
	case _rasterizer_profile_stall_decal_update:
	case _rasterizer_profile_stall_decal_vertices:
	case _rasterizer_profile_stall_bink:
	case _rasterizer_profile_stall_ui:
	case _rasterizer_profile_stall_cinema:
	case _rasterizer_profile_stall_koth:
	case _rasterizer_profile_stall_hud:
	case _rasterizer_profile_stall_flag:
	case _rasterizer_profile_stall_lightning:
	case _rasterizer_profile_stall_debug:
	case _rasterizer_profile_stall_text:
	case _rasterizer_profile_stall_contrail:
	case _rasterizer_profile_stall_sprite:
		color = &global_real_argb_yellow->rgb;
		break;
	case _rasterizer_profile_stall_pushbuffer:
		color = &global_real_argb_blue->rgb;
		break;
	case _rasterizer_profile_stall_present:
		color = &global_real_argb_green->rgb;
		break;
	case _rasterizer_profile_stall_occlusion_test:
		color = &global_real_argb_pink->rgb;
		break;
	default:
		color = &global_real_argb_white->rgb;
		break;
	}

	return color;
}

static void rasterizer_profile_warning(bool condition, long marker, char const *message)
{
	match_assert(THIS_FILE, 1731, message);

	if (!condition)
	{
		long const k_maximum_warning_count = 3;

		if (rasterizer_profile_warning_count < k_maximum_warning_count)
		{
			char warning[256];

			if (marker != NONE)
			{
				long index = RASTERIZER_PROFILE_MARKER_INDEX(marker);
				long frame = RASTERIZER_PROFILE_MARKER_FRAME(marker);

				_snprintf(warning, sizeof(warning), "%s (index=%d, frame=%d)", message, index, frame);
			}
			else
			{
				csstrnzcpy(warning, message, sizeof(warning));
			}

			match_vwarn(THIS_FILE, 1757, false, warning);
			rasterizer_profile_warning_count++;
		}
	}
}

static bool rasterizer_profile_enabled(void)
{
	bool enabled = false;

	if (rasterizer_profile_globals.mode != _rasterizer_profile_mode_none && rasterizer_profile_globals.disable_count == 0)
	{
		if (rasterizer_profile_globals.profile == NONE || !BIT_VECTOR_TEST_FLAG(rasterizer_profile_globals.profile_exclusion_bitvector, rasterizer_profile_globals.profile))
		{
			enabled = true;
		}
	}

	return enabled;
}

#ifdef _XBOX
static bool rasterizer_profile_compare_shader_sort_entries(void const *a, void const *b, void const *data)
{
	s_rasterizer_profile_shader_sort_entry const *a_entry = (s_rasterizer_profile_shader_sort_entry const *)a;
	s_rasterizer_profile_shader_sort_entry const *b_entry = (s_rasterizer_profile_shader_sort_entry const *)b;

	return a_entry->milliseconds < b_entry->milliseconds;
}
#endif // _XBOX

void rasterizer_profile_sort_shaders(void)
{
#ifdef _XBOX
	if (rasterizer_profile_globals.mode == _rasterizer_profile_mode_gpu_shader_time)
	{
		if (--rasterizer_profile_globals.shader_sort_countdown < 0)
		{
			long shader_index;

			rasterizer_profile_globals.shader_sort_entry_count = 0;
			for (shader_index = 0; shader_index < rasterizer_profile_globals.shader_count; shader_index++)
			{
				long frame_offset;

				rasterizer_profile_globals.shader_sort_entries[shader_index].shader_index = shader_index;
				rasterizer_profile_globals.shader_sort_entries[shader_index].milliseconds = 0.0f;
				for (frame_offset = 0; frame_offset < k_rasterizer_profile_maximum_concurrent_frames - 2; frame_offset++)
				{
					long frame_index = (rasterizer_profile_globals.frame_index + frame_offset + k_rasterizer_profile_maximum_concurrent_frames - 2) % k_rasterizer_profile_maximum_concurrent_frames;

					rasterizer_profile_globals.shader_sort_entries[shader_index].milliseconds += rasterizer_profile_globals.marker_total_cycles[frame_index][shader_index] * rasterizer_profile_globals.cycles_to_milliseconds;
				}
			}

			qsort_elements(rasterizer_profile_globals.shader_sort_entries, rasterizer_profile_globals.shader_count, sizeof(s_rasterizer_profile_shader_sort_entry), rasterizer_profile_compare_shader_sort_entries, NULL);

			for (shader_index = 0; shader_index < rasterizer_profile_globals.shader_count; shader_index++)
			{
				if (rasterizer_profile_globals.shader_sort_entries[shader_index].milliseconds > 0.0f)
				{
					rasterizer_profile_globals.shader_sort_entry_count++;
				}
				else
				{
					break;
				}
			}

			rasterizer_profile_globals.shader_sort_countdown = k_rasterizer_profile_shader_sort_period;
		}
	}
#endif
}

void rasterizer_profile_process_time_markers(void)
{
#ifdef _XBOX
	if (rasterizer_profile_globals.visibility_test_markers && rasterizer_profile_globals.mode != _rasterizer_profile_mode_gpu_shader_time)
	{
		while (rasterizer_profile_globals.visibility_test_read_index != rasterizer_profile_globals.visibility_test_write_index)
		{
			bool done = true;

			if (BIT_VECTOR_TEST_FLAG(rasterizer_profile_globals.visibility_test_pending, rasterizer_profile_globals.visibility_test_read_index))
			{
				HRESULT result;
				UINT pixel_count = 0;
				unsigned __int64 time_stamp = 0;

				result = D3DDevice_GetVisibilityTestResult(rasterizer_profile_globals.visibility_test_read_index, &pixel_count, &time_stamp);
				if (result != D3DERR_TESTINCOMPLETE)
				{
					long time_marker = rasterizer_profile_globals.visibility_test_marker[rasterizer_profile_globals.visibility_test_read_index];
					long marker_type = rasterizer_profile_globals.visibility_test_marker_type[rasterizer_profile_globals.visibility_test_read_index];

					rasterizer_profile_time_marker_execute(time_marker, marker_type, time_stamp);
					BIT_VECTOR_SET_FLAG(rasterizer_profile_globals.visibility_test_pending, rasterizer_profile_globals.visibility_test_read_index, false);

					rasterizer_profile_globals.visibility_test_read_index++;
					if (rasterizer_profile_globals.visibility_test_read_index >= NUMBEROF(rasterizer_profile_globals.visibility_test_marker))
					{
						rasterizer_profile_globals.visibility_test_read_index = 0;
					}

					done = false;
				}
			}

			if (done)
			{
				break;
			}
		}
	}
#endif
}

static void rasterizer_profile_record_stall(long stall_type, __int64 cycles)
{
	s_rasterizer_profile_stalls *stalls = &rasterizer_profile_globals.stalls[rasterizer_profile_globals.frame_index];

	if (stalls->count < k_rasterizer_profile_maximum_stalls)
	{
		stalls->stall_types[stalls->count] = stall_type;
		stalls->stall_cycles[stalls->count] = cycles;
		stalls->count++;
	}

	rasterizer_profile_globals.stall_exists[stall_type] = true;
}

void rasterizer_profile_submit_time_marker(long profile, bool begin, long marker_type)
{
#ifdef _XBOX
	bool submit = false;

	if (marker_type == _rasterizer_profile_marker_gpu_time)
	{
		submit = rasterizer_profile_globals.mode == _rasterizer_profile_mode_gpu_time ||
			rasterizer_profile_globals.mode == _rasterizer_profile_mode_overview && profile == _rasterizer_profile_all;
	}
	else if (marker_type == _rasterizer_profile_marker_gpu_shader_time)
	{
		submit = rasterizer_profile_globals.mode == _rasterizer_profile_mode_gpu_shader_time;
	}

	if (submit)
	{
		long marker = RASTERIZER_PROFILE_MARKER(profile, rasterizer_profile_globals.frame_index) | (begin ? RASTERIZER_PROFILE_MARKER_BEGIN : 0);

		if (begin)
		{
			rasterizer_profile_globals.marker_pending[rasterizer_profile_globals.frame_index][profile]++;
		}

		if (rasterizer_profile_globals.visibility_test_markers && rasterizer_profile_globals.mode != _rasterizer_profile_mode_gpu_shader_time)
		{
			rasterizer_profile_warning(!(rasterizer_profile_globals.visibility_test_pending[rasterizer_profile_globals.visibility_test_write_index >> LONG_BITS_BITS] & FLAG(rasterizer_profile_globals.visibility_test_write_index & (LONG_BITS - 1))), marker, "rasterizer profile visibility test collision");

			D3DDevice_BeginVisibilityTest();
			D3DDevice_EndVisibilityTest(rasterizer_profile_globals.visibility_test_write_index);
			rasterizer_profile_globals.visibility_test_marker[rasterizer_profile_globals.visibility_test_write_index] = marker;
			rasterizer_profile_globals.visibility_test_marker_type[rasterizer_profile_globals.visibility_test_write_index] = (char)marker_type;
			BIT_VECTOR_SET_FLAG(rasterizer_profile_globals.visibility_test_pending, rasterizer_profile_globals.visibility_test_write_index, true);

			rasterizer_profile_globals.visibility_test_write_index++;
			if (rasterizer_profile_globals.visibility_test_write_index >= NUMBEROF(rasterizer_profile_globals.visibility_test_marker))
			{
				rasterizer_profile_globals.visibility_test_write_index = 0;
			}
			match_vassert(THIS_FILE, 1970, rasterizer_profile_globals.visibility_test_write_index != rasterizer_profile_globals.visibility_test_read_index, "fuckasaurus just ate a bagel salad dog");
		}
		else
		{
			switch (marker_type)
			{
			case _rasterizer_profile_marker_gpu_time:
				D3DDevice_InsertCallback(begin ? D3DCALLBACK_READ : D3DCALLBACK_WRITE, rasterizer_profile_callback_function_gpu_time, marker);
				break;
			case _rasterizer_profile_marker_gpu_shader_time:
				D3DDevice_InsertCallback(begin ? D3DCALLBACK_READ : D3DCALLBACK_WRITE, rasterizer_profile_callback_function_gpu_shader_time, marker);
				break;
			default:
				match_unreachable(THIS_FILE, 1989);
			}
		}
	}
#endif
}

static __int64 rasterizer_profile_get_time_in_cycles(void)
{
	__int64 cycles = 0;

#ifdef _XBOX
	cycles = RDTSC();
#endif

	return cycles;
}

#ifdef _XBOX
static void rasterizer_profile_time_marker_execute(long marker, long marker_type, __int64 timer)
{
	if (rasterizer_profile_globals.error_flags == 0)
	{
		long frame = RASTERIZER_PROFILE_MARKER_FRAME(marker);
		long index = RASTERIZER_PROFILE_MARKER_INDEX(marker);
		long maximum_index = NONE;

		switch (marker_type)
		{
		case _rasterizer_profile_marker_gpu_time:
			maximum_index = k_rasterizer_profile_count_old - 1;
			break;
		case _rasterizer_profile_marker_gpu_shader_time:
			maximum_index = rasterizer_profile_globals.shader_count - 1;
			break;
		}

		if (index >= 0 && index <= maximum_index && frame >= 0 && frame < k_rasterizer_profile_maximum_concurrent_frames)
		{
			if (marker & RASTERIZER_PROFILE_MARKER_BEGIN)
			{
				if (rasterizer_profile_globals.marker_begin_cycles[frame][index] != 0)
				{
					SET_FLAG(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_begin_out_of_synch_bit, true);
				}

				match_assert(THIS_FILE, 2049, timer>0);
				rasterizer_profile_globals.marker_begin_cycles[frame][index] = timer;
				rasterizer_profile_globals.marker_count[frame][index]++;
			}
			else
			{
				if (rasterizer_profile_globals.marker_begin_cycles[frame][index] != 0)
				{
					rasterizer_profile_globals.marker_total_cycles[frame][index] += timer - rasterizer_profile_globals.marker_begin_cycles[frame][index];
					rasterizer_profile_globals.marker_begin_cycles[frame][index] = 0;
					rasterizer_profile_globals.marker_pending[frame][index]--;
					if (rasterizer_profile_globals.marker_pending[frame][index] < 0)
					{
						SET_FLAG(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_pending_underflow_bit, true);
					}
				}
				else
				{
					SET_FLAG(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_end_out_of_synch_bit, true);
				}
			}
		}
		else
		{
			SET_FLAG(rasterizer_profile_globals.error_flags, _rasterizer_profile_error_invalid_context_bit, true);
			rasterizer_profile_globals.error_maximum_index = maximum_index;
		}
	}

	if (rasterizer_profile_globals.error_flags != 0)
	{
		rasterizer_profile_globals.error_marker = marker;
		rasterizer_profile_globals.error_marker_type = marker_type;
	}
}

static void __cdecl rasterizer_profile_callback_function_gpu_time(unsigned long context)
{
	long const marker_type = _rasterizer_profile_marker_gpu_time;
	__int64 timestamp = rasterizer_profile_get_time_in_cycles();

	rasterizer_profile_time_marker_execute(context, marker_type, timestamp);
}

static void __cdecl rasterizer_profile_callback_function_gpu_shader_time(unsigned long context)
{
	long const marker_type = _rasterizer_profile_marker_gpu_shader_time;
	__int64 timestamp = rasterizer_profile_get_time_in_cycles();

	rasterizer_profile_time_marker_execute(context, marker_type, timestamp);
}
#endif // _XBOX
