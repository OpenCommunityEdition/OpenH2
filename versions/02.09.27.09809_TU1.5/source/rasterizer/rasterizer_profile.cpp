/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "render/render_submit.h"
#include "visibility/visibility_collection.h"

#include <xtl.h>
#include <d3d8perf.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\rasterizer_profile.cpp"

enum
{
	k_rasterizer_profile_count_old = 60,
	k_rasterizer_profile_maximum_concurrent_frames = 4,
	k_rasterizer_profile_meter_count = 20,
	k_rasterizer_profile_meter_element_count = 4,
	k_rasterizer_profile_maximum_markers = 4096,
	k_rasterizer_profile_maximum_visibility_tests = 2048,
	k_rasterizer_profile_maximum_stalls = 128,
	k_rasterizer_profile_maximum_pushbuffer_leak = 512
};

enum
{
	_rasterizer_profile_artist_mode_none = 0,
	_rasterizer_profile_artist_mode_gpu,
	_rasterizer_profile_artist_mode_cpu,
	k_rasterizer_profile_artist_mode_count
};

enum
{
	_rasterizer_profile_marker_gpu_time = 0,
	_rasterizer_profile_marker_gpu_shader_time,
	_rasterizer_profile_marker_wait = 4
};

/* The order of rasterizer_profile_stall_descriptions. An object lock stalls as its e_rasterizer_lock plus one. */
enum
{
	_rasterizer_profile_stall_unknown = 0,
	_rasterizer_profile_stall_object_unknown,
	_rasterizer_profile_stall_texture,
	_rasterizer_profile_stall_vertex_buffer,
	_rasterizer_profile_stall_detail_object,
	_rasterizer_profile_stall_decal_update,
	_rasterizer_profile_stall_decal_vertices,
	_rasterizer_profile_stall_bink,
	_rasterizer_profile_stall_ui,
	_rasterizer_profile_stall_cinema,
	_rasterizer_profile_stall_koth,
	_rasterizer_profile_stall_hud,
	_rasterizer_profile_stall_flag,
	_rasterizer_profile_stall_lightning,
	_rasterizer_profile_stall_debug,
	_rasterizer_profile_stall_text,
	_rasterizer_profile_stall_contrail,
	_rasterizer_profile_stall_sprite,
	_rasterizer_profile_stall_bsp,
	_rasterizer_profile_stall_pushbuffer,
	_rasterizer_profile_stall_present,
	_rasterizer_profile_stall_block_until_idle,
	_rasterizer_profile_stall_block_until_vertical_blank,
	_rasterizer_profile_stall_block_on_fence,
	_rasterizer_profile_stall_cpu,
	_rasterizer_profile_stall_occlusion_test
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

#define RASTERIZER_PROFILE_VISIBILITY_TEST_MARKERS true

/* ---------- types */

struct s_rasterizer_profile_meter
{
	char const *name;
	real warning_value;
	real maximum_value;
	long element_count;
	long elements[k_rasterizer_profile_meter_element_count];
	real (*value_function)(void);
	long artist_mode_flags;
};

struct s_rasterizer_profile_stalls
{
	long count;
	long stall_types[k_rasterizer_profile_maximum_stalls];
	__int64 stall_cycles[k_rasterizer_profile_maximum_stalls];
};

/* the volatile members are written by the callbacks of the push buffer, in an interrupt */
struct s_rasterizer_profile_globals
{
	long mode;
	long artist_mode;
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
	long current_profile;
	long profile_depth;
	long profile_exclusion_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_rasterizer_profile_count)];
	volatile __int64 marker_begin_cycles[k_rasterizer_profile_maximum_concurrent_frames][k_rasterizer_profile_maximum_markers];
	volatile __int64 marker_total_cycles[k_rasterizer_profile_maximum_concurrent_frames][k_rasterizer_profile_maximum_markers];
	volatile long marker_count[k_rasterizer_profile_maximum_concurrent_frames][k_rasterizer_profile_maximum_markers];
	volatile long marker_pending[k_rasterizer_profile_maximum_concurrent_frames][k_rasterizer_profile_maximum_markers];
	bool shaders_dirty;
	long current_shader;
	long shader_count;
	byte unknown62954[0xC00C]; /* 0x62954 */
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
	real meter_values[k_rasterizer_profile_meter_count];
	long shader_change_count;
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

void rasterizer_profile_set_artist_mode(long artist_mode);
void rasterizer_profile_draw_meter(real_rectangle2d const *bounds, long meter_index);
void rasterizer_profile_pushbuffer_check(void);
real rasterizer_profile_query_gpu_shader_time(long shader_index);
long rasterizer_profile_query_gpu_shader_times(long maximum_count, long *shader_indices, real *milliseconds, long *occurrences, bool sort);
void rasterizer_profile_set_shader_dirty_flag(void);
void rasterizer_profile_stall_spin_begin(long stall_type);
void rasterizer_profile_stall_spin_end(void);
real rasterizer_profile_query_stall_max(long stall_type, long *occurrence);
real_rgb_color const *rasterizer_profile_get_stall_color(long stall_type);
void rasterizer_profile_sort_shaders(void);
void rasterizer_profile_process_time_markers(void);
void rasterizer_profile_submit_time_marker(long profile, bool begin, long marker_type);

static real get_visible_cluster_count(void);
static real get_dynamic_light_count(void);
static real get_effect_count(void);
static real get_active_object_count(void);
static real get_object_vertex_count(void);
static real get_structure_vertex_count(void);
static real get_shader_change_count(void);
static real get_total_pushbuffer_usage(void);
static real get_texture_cache_locked_size(void);
static real get_geometry_cache_locked_size(void);
static real get_cpu_render_total(void);
static real get_cpu_game_total(void);
static long rasterizer_profile_get_index_from_name(char const *profile_name);
static void rasterizer_profile_warning(bool condition, long marker, char const *message);
static bool rasterizer_profile_enabled(void);
static void rasterizer_profile_record_stall(long stall_type, __int64 cycles);
static __int64 rasterizer_profile_get_time_in_cycles(void);
static void rasterizer_profile_time_marker_execute(long marker, long marker_type, __int64 timer);
static void __cdecl rasterizer_profile_callback_function_gpu_time(unsigned long context);
static void __cdecl rasterizer_profile_callback_function_gpu_shader_time(unsigned long context);

/* ---------- globals */

long g_rasterizer_profiling_set_index;

static s_rasterizer_profile_meter const rasterizer_profile_meters[k_rasterizer_profile_meter_count] =
{
	{ "gpu", 20.0f, 31.0f, 1, { _rasterizer_profile_all }, NULL, FLAG(_rasterizer_profile_artist_mode_gpu) },
	{ "cpu render", 7.0f, 18.0f, 0, { 0 }, get_cpu_render_total, FLAG(_rasterizer_profile_artist_mode_cpu) },
	{ "cpu game", 4.0f, 15.0f, 0, { 0 }, get_cpu_game_total, 0 },
	{ "base", 5.5f, 7.0f, 3, { _rasterizer_profile_texture_accumulate, _rasterizer_profile_overlay, _rasterizer_profile_lightmap }, NULL, FLAG(_rasterizer_profile_artist_mode_gpu) },
	{ "env map", 1.5f, 2.0f, 1, { _rasterizer_profile_environment_map }, NULL, FLAG(_rasterizer_profile_artist_mode_gpu) },
	{ "self illum", 0.5f, 0.8f, 1, { _rasterizer_profile_selfillumination }, NULL, FLAG(_rasterizer_profile_artist_mode_gpu) },
	{ "diffuse light", 2.5f, 4.5f, 2, { _rasterizer_profile_lightaccum_diffuse, _rasterizer_profile_lightaccum_albedo }, NULL, FLAG(_rasterizer_profile_artist_mode_gpu) },
	{ "specular light", 1.0f, 1.5f, 1, { _rasterizer_profile_lightaccum_specular }, NULL, FLAG(_rasterizer_profile_artist_mode_gpu) },
	{ "shadows", 1.5f, 3.0f, 3, { _rasterizer_profile_stencil, _rasterizer_profile_shadow_buffer_generate, _rasterizer_profile_shadow_buffer }, NULL, FLAG(_rasterizer_profile_artist_mode_gpu) },
	{ "render effects", 3.0f, 7.0f, 3, { _rasterizer_profile_fog, _rasterizer_profile_transparent, _rasterizer_profile_screen_effect }, NULL, FLAG(_rasterizer_profile_artist_mode_gpu) },
	{ "visible clusters", 12.0f, 12.0f, 0, { 0 }, get_visible_cluster_count, FLAG(_rasterizer_profile_artist_mode_cpu) },
	{ "visible lights", 2.0f, 4.0f, 0, { 0 }, get_dynamic_light_count, FLAG(_rasterizer_profile_artist_mode_cpu) },
	{ "visible objects", 30.0f, 65.0f, 0, { 0 }, get_active_object_count, FLAG(_rasterizer_profile_artist_mode_cpu) },
	{ "active effects", 5.0f, 20.0f, 0, { 0 }, get_effect_count, FLAG(_rasterizer_profile_artist_mode_cpu) },
	{ "texture cache", 13631488.0f, 18874368.0f, 0, { 0 }, get_texture_cache_locked_size, FLAG(_rasterizer_profile_artist_mode_cpu) },
	{ "geometry cache", 6291456.0f, 8388608.0f, 0, { 0 }, get_geometry_cache_locked_size, FLAG(_rasterizer_profile_artist_mode_cpu) },
	{ "object vertices", 61440.0f, 81920.0f, 0, { 0 }, get_object_vertex_count, FLAG(_rasterizer_profile_artist_mode_gpu) | FLAG(_rasterizer_profile_artist_mode_cpu) },
	{ "environment/instance vertices", 30720.0f, 46080.0f, 0, { 0 }, get_structure_vertex_count, FLAG(_rasterizer_profile_artist_mode_gpu) | FLAG(_rasterizer_profile_artist_mode_cpu) },
	{ "shader changes", 80.0f, 160.0f, 0, { 0 }, get_shader_change_count, FLAG(_rasterizer_profile_artist_mode_gpu) },
	{ "bandwidth", 512000.0f, 921600.0f, 0, { 0 }, get_total_pushbuffer_usage, FLAG(_rasterizer_profile_artist_mode_gpu) }
};

static char const *rasterizer_profile_descriptions[k_rasterizer_profile_count_old] =
{
	"frame",
	"bumpaccum",
	"texaccum",
	"lightmap",
	"sh_prt",
	"water alpha",
	"selfillum",
	"envmap",
	"stencil",
	"shadowbufgen",
	"shadowbuf",
	"lightaccum diffuse",
	"lightaccum specular",
	"lightaccum albedo",
	"overlay",
	"transparent",
	"fog",
	"sky",
	"bloomination",
	"lens-flare-submit",
	"lens-flare-query",
	"lens-flare",
	"interface",
	"screen-effect",
	"error",
	"debug",
	"interface-overlay",
	"occlusion tests",
	"patchy fog",
	"water",
	"water refraction",
	"weather",
	"weather particles",
	"atmospheric fog",

	/* The name lookup stops at k_rasterizer_profile_count. The older labels follow it. */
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
	"old water",
	"env decals water",
	"detail objects",
	"queued transparents",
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

static real get_visible_cluster_count(void)
{
	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
	c_index_collection *clusters = collection->get_clusters();

	return (real)clusters->get_count();
}

static real get_dynamic_light_count(void)
{
	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
	c_index_collection *lights = collection->get_lights();

	return (real)lights->get_count();
}

static real get_effect_count(void)
{
	effects_information information;

	effects_information_get(&information);

	return (real)information.active_effect_count;
}

static real get_active_object_count(void)
{
	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
	c_index_collection *objects = collection->get_objects();

	return (real)objects->get_count();
}

static real get_object_vertex_count(void)
{
	real vertex_count = 0.0f;

	vertex_count += (real)render_submit_profile_get(_render_submit_profile_type_visible, _render_submit_geometry_type_models, _render_submit_attribute_indices);

	return vertex_count;
}

static real get_structure_vertex_count(void)
{
	real vertex_count = 0.0f;

	vertex_count += (real)render_submit_profile_get(_render_submit_profile_type_visible, _render_submit_geometry_type_instances, _render_submit_attribute_indices);
	vertex_count += (real)render_submit_profile_get(_render_submit_profile_type_visible, _render_submit_geometry_type_environment, _render_submit_attribute_indices);

	return vertex_count;
}

static real get_shader_change_count(void)
{
	return (real)rasterizer_profile_globals.shader_change_count;
}

static real get_total_pushbuffer_usage(void)
{
	long total = 0;
	long pushbuffer_layer;

	for (pushbuffer_layer = _rasterizer_profile_texture_accumulate; pushbuffer_layer <= _rasterizer_profile_sky; pushbuffer_layer++)
	{
		match_assert(THIS_FILE, 380, rasterizer_profile_globals.frame_index>=0 && rasterizer_profile_globals.frame_index<k_rasterizer_profile_maximum_concurrent_frames);
		match_assert(THIS_FILE, 381, pushbuffer_layer>=0 && pushbuffer_layer<k_rasterizer_profile_count_old);
		total += rasterizer_profile_globals.pushbuffer_usage[rasterizer_profile_globals.frame_index][pushbuffer_layer];
	}

	return (real)total;
}

static real get_texture_cache_locked_size(void)
{
	return (real)texture_cache_get_locked_size();
}

static real get_geometry_cache_locked_size(void)
{
	return (real)geometry_cache_get_locked_size();
}

static real get_cpu_render_total(void)
{
	real result = profile_get_interval_count(_profile_interval_render);
	return result;
}

static real get_cpu_game_total(void)
{
	real result = profile_get_interval_count(_profile_interval_game_tick);
	return result;
}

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
	match_assert(THIS_FILE, 763, mode>=0 && mode<k_rasterizer_profile_mode_count);

	rasterizer_profile_globals.mode = mode;
	if (mode == _rasterizer_profile_mode_none)
	{
		rasterizer_profile_globals.disable_count = 1;
	}
	else
	{
		rasterizer_profile_globals.disable_count = 0;
	}
}

bool rasterizer_profile_query_pushbuffer(void)
{
	return rasterizer_profile_globals.mode == _rasterizer_profile_mode_pushbuffer || rasterizer_profile_globals.mode == _rasterizer_profile_mode_gpu_time;
}

void rasterizer_profile_set_artist_mode(long artist_mode)
{
	if (artist_mode < 0 || artist_mode >= k_rasterizer_profile_artist_mode_count)
	{
		artist_mode = _rasterizer_profile_artist_mode_none;
	}

	if (rasterizer_profile_globals.artist_mode != artist_mode)
	{
		rasterizer_profile_globals.artist_mode = artist_mode;
		profile_enable_artist_profiling(artist_mode);

		switch (artist_mode)
		{
		case _rasterizer_profile_artist_mode_none:
			rasterizer_profile_set_mode(_rasterizer_profile_mode_none);
			break;
		case _rasterizer_profile_artist_mode_gpu:
			rasterizer_profile_set_mode(_rasterizer_profile_mode_overview);
			break;
		case _rasterizer_profile_artist_mode_cpu:
			rasterizer_profile_set_mode(_rasterizer_profile_mode_overview);
			break;
		}
	}
}

void rasterizer_profile_draw_meter(real_rectangle2d const *bounds, long meter_index)
{
	long occurrences;
	real milliseconds = 0.0f;
	long profile_index;

	for (profile_index = 0; profile_index < rasterizer_profile_meters[meter_index].element_count; profile_index++)
	{
		milliseconds += rasterizer_profile_query_gpu_time(rasterizer_profile_meters[meter_index].elements[profile_index], &occurrences);
	}

	if (rasterizer_profile_meters[meter_index].value_function)
	{
		milliseconds += rasterizer_profile_meters[meter_index].value_function();
	}

	rasterizer_profile_globals.meter_values[meter_index] *= 0.95f;
	rasterizer_profile_globals.meter_values[meter_index] += 0.05f * milliseconds;

	rasterizer_debug_draw_meter(bounds,
		rasterizer_profile_meters[meter_index].warning_value,
		rasterizer_profile_meters[meter_index].maximum_value,
		rasterizer_profile_globals.meter_values[meter_index],
		rasterizer_profile_meters[meter_index].name);
}

void rasterizer_profile_artist_mode_display(void)
{
	real_rectangle2d bounds;
	long meter_count = 0;

	rasterizer_debug_end();

	for (long meter_index = 0; meter_index < k_rasterizer_profile_meter_count; meter_index++)
	{
		if (TEST_BIT(rasterizer_profile_meters[meter_index].artist_mode_flags, rasterizer_profile_globals.artist_mode))
		{
			meter_count++;
		}
	}

	set_real_rectangle2d(&bounds, 40.0f, 100.0f, 400.0f - meter_count * 15.0f, 400.0f - meter_count * 15.0f + 10.0f);

	for (long meter_index = 0; meter_index < k_rasterizer_profile_meter_count; meter_index++)
	{
		if (TEST_BIT(rasterizer_profile_meters[meter_index].artist_mode_flags, rasterizer_profile_globals.artist_mode))
		{
			rasterizer_profile_draw_meter(&bounds, meter_index);
			bounds.y0 += 15.0f;
			bounds.y1 += 15.0f;
		}
	}

	rasterizer_debug_begin(true);
}

void rasterizer_profile_initialize_for_new_map(void)
{
	rasterizer_profile_initialize();
}

bool rasterizer_profile_initialize(void)
{
	__int64 cycles_per_second;

	csmemset(&rasterizer_profile_globals, 0, sizeof(rasterizer_profile_globals));
	csmemset(&rasterizer_profile_stall_spin_globals, 0, sizeof(rasterizer_profile_stall_spin_globals));
	csmemset(&rasterizer_profile_shader_globals, 0, sizeof(rasterizer_profile_shader_globals));

	rasterizer_profile_globals.error_marker = NONE;
	rasterizer_profile_globals.error_marker_type = NONE;
	rasterizer_profile_globals.error_maximum_index = NONE;
	rasterizer_profile_globals.mode = _rasterizer_profile_mode_none;
	rasterizer_profile_globals.current_profile = NONE;
	rasterizer_profile_globals.profile_depth = 0;
	rasterizer_profile_globals.current_shader = NONE;
	rasterizer_profile_globals.shaders_dirty = true;
	rasterizer_profile_globals.artist_mode = _rasterizer_profile_artist_mode_none;

	cycles_per_second = 733333333;
	rasterizer_profile_globals.cycles_to_milliseconds = 1000.0f / cycles_per_second;

	return true;
}

void rasterizer_profile_dispose(void)
{
}

void rasterizer_profile_increment_shader_changes(void)
{
	rasterizer_profile_globals.shader_change_count++;
}

void rasterizer_profile_frame_begin(void)
{
	D3DPUSHBUFFERINFO pushbuffer_info;

	rasterizer_profile_set_artist_mode(g_rasterizer_profiling_set_index);

	if (rasterizer_profile_globals.mode != _rasterizer_profile_mode_none && rasterizer_profile_globals.disable_count == 0)
	{
		rasterizer_profile_warning(rasterizer_profile_globals.current_profile == NONE, NONE, "rasterizer profile error");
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
		rasterizer_profile_globals.shader_change_count = 0;

		rasterizer_profile_globals.frame_index++;
		if (rasterizer_profile_globals.frame_index >= k_rasterizer_profile_maximum_concurrent_frames)
		{
			rasterizer_profile_globals.frame_index = 0;
		}
		rasterizer_profile_globals.query_frame_index = (rasterizer_profile_globals.frame_index + 2) % k_rasterizer_profile_maximum_concurrent_frames;

		if (rasterizer_profile_query_pushbuffer() || rasterizer_profile_globals.mode == _rasterizer_profile_mode_overview)
		{
			D3DDevice_KickPushBuffer();
			D3DPERF_GetPushBufferInfo(&pushbuffer_info);
			rasterizer_profile_globals.pushbuffer_begin[rasterizer_profile_globals.frame_index][_rasterizer_profile_all] = pushbuffer_info.PushBufferBytesWritten;
			if (rasterizer_profile_query_pushbuffer())
			{
				rasterizer_profile_globals.pushbuffer_last = pushbuffer_info.PushBufferBytesWritten;
			}
		}

		csmemset(&rasterizer_profile_globals.stalls[rasterizer_profile_globals.frame_index], 0, sizeof(rasterizer_profile_globals.stalls[0]));
		csmemset((void *)rasterizer_profile_globals.marker_total_cycles[rasterizer_profile_globals.frame_index], 0, sizeof(rasterizer_profile_globals.marker_total_cycles[0]));
		csmemset((void *)rasterizer_profile_globals.marker_count[rasterizer_profile_globals.frame_index], 0, sizeof(rasterizer_profile_globals.marker_count[0]));
		csmemset(rasterizer_profile_globals.pushbuffer_usage[rasterizer_profile_globals.frame_index], 0, sizeof(rasterizer_profile_globals.pushbuffer_usage[0]));

		rasterizer_profile_sort_shaders();
		rasterizer_profile_process_time_markers();
		rasterizer_profile_submit_time_marker(_rasterizer_profile_all, true, _rasterizer_profile_marker_gpu_time);
	}
}

void rasterizer_profile_frame_end(void)
{
	D3DPUSHBUFFERINFO pushbuffer_info;
	__int64 pushbuffer_leak;

	if (rasterizer_profile_globals.mode != _rasterizer_profile_mode_none && rasterizer_profile_globals.disable_count == 0)
	{
		if (rasterizer_profile_query_pushbuffer() || rasterizer_profile_globals.mode == _rasterizer_profile_mode_overview)
		{
			D3DPERF_GetPushBufferInfo(&pushbuffer_info);
			rasterizer_profile_globals.pushbuffer_usage[rasterizer_profile_globals.frame_index][_rasterizer_profile_all] = pushbuffer_info.PushBufferBytesWritten - rasterizer_profile_globals.pushbuffer_begin[rasterizer_profile_globals.frame_index][_rasterizer_profile_all];
			if (rasterizer_profile_query_pushbuffer())
			{
				pushbuffer_leak = pushbuffer_info.PushBufferBytesWritten - rasterizer_profile_globals.pushbuffer_last;
				rasterizer_profile_warning(pushbuffer_leak < k_rasterizer_profile_maximum_pushbuffer_leak, NONE, "rasterizer profile pushbuffer leak");
				rasterizer_profile_globals.pushbuffer_last = pushbuffer_info.PushBufferBytesWritten;
			}
		}

		rasterizer_profile_submit_time_marker(_rasterizer_profile_all, false, _rasterizer_profile_marker_gpu_time);
	}
}

void rasterizer_profile_reset_state(void)
{
	rasterizer_profile_dispose();
	rasterizer_profile_initialize();
	rasterizer_profile_globals.disable_count = 1;
}

void rasterizer_profile_begin(long profile)
{
	D3DPUSHBUFFERINFO pushbuffer_info;
	__int64 pushbuffer_leak;

	match_assert(THIS_FILE, 1109, profile>=0 && profile<k_rasterizer_profile_count_old);
	match_assert(THIS_FILE, 1110, profile!=_rasterizer_profile_all);

	if (rasterizer_profile_globals.profile_depth == 0)
	{
		rasterizer_profile_globals.current_profile = profile;
		if (rasterizer_profile_enabled())
		{
			if (rasterizer_profile_query_pushbuffer())
			{
				D3DPERF_GetPushBufferInfo(&pushbuffer_info);
				rasterizer_profile_globals.pushbuffer_begin[rasterizer_profile_globals.frame_index][profile] = pushbuffer_info.PushBufferBytesWritten;
				pushbuffer_leak = pushbuffer_info.PushBufferBytesWritten - rasterizer_profile_globals.pushbuffer_last;
				rasterizer_profile_warning(pushbuffer_leak < k_rasterizer_profile_maximum_pushbuffer_leak, NONE, "rasterizer profile pushbuffer leak");
				rasterizer_profile_globals.pushbuffer_last = pushbuffer_info.PushBufferBytesWritten;
			}
			rasterizer_profile_submit_time_marker(profile, true, _rasterizer_profile_marker_gpu_time);
		}
	}
	rasterizer_profile_globals.profile_depth++;
}

void rasterizer_profile_end(long profile)
{
	D3DPUSHBUFFERINFO pushbuffer_info;

	match_assert(THIS_FILE, 1150, profile>=0 && profile<k_rasterizer_profile_count_old);
	match_assert(THIS_FILE, 1151, profile!=_rasterizer_profile_all);

	if (--rasterizer_profile_globals.profile_depth == 0)
	{
		if (rasterizer_profile_enabled())
		{
			if (rasterizer_profile_query_pushbuffer())
			{
				D3DPERF_GetPushBufferInfo(&pushbuffer_info);
				rasterizer_profile_globals.pushbuffer_usage[rasterizer_profile_globals.frame_index][profile] += pushbuffer_info.PushBufferBytesWritten - rasterizer_profile_globals.pushbuffer_begin[rasterizer_profile_globals.frame_index][profile];
				rasterizer_profile_globals.pushbuffer_last = pushbuffer_info.PushBufferBytesWritten;
			}
			rasterizer_profile_submit_time_marker(profile, false, _rasterizer_profile_marker_gpu_time);
		}
		rasterizer_profile_globals.current_profile = NONE;
	}
}

void rasterizer_profile_pushbuffer_check(void)
{
	D3DPUSHBUFFERINFO pushbuffer_info;
	__int64 pushbuffer_leak;

	rasterizer_profile_warning(rasterizer_profile_globals.current_profile == NONE, NONE, "rasterizer profile error");

	if (rasterizer_profile_enabled() && rasterizer_profile_query_pushbuffer())
	{
		D3DPERF_GetPushBufferInfo(&pushbuffer_info);
		pushbuffer_leak = pushbuffer_info.PushBufferBytesWritten - rasterizer_profile_globals.pushbuffer_last;
		rasterizer_profile_warning(pushbuffer_leak < k_rasterizer_profile_maximum_pushbuffer_leak, NONE, "rasterizer profile pushbuffer leak");
		rasterizer_profile_globals.pushbuffer_last = pushbuffer_info.PushBufferBytesWritten;
	}
}

real rasterizer_profile_query_gpu_time(long profile, long *occurrence)
{
	real milliseconds = 0.0f;

	match_assert(THIS_FILE, 1216, occurrence);

	if (rasterizer_profile_enabled() &&
		(rasterizer_profile_globals.mode == _rasterizer_profile_mode_gpu_time ||
		rasterizer_profile_globals.mode == _rasterizer_profile_mode_overview && profile == _rasterizer_profile_all))
	{
		match_assert(THIS_FILE, 1222, profile>=0 && profile<k_rasterizer_profile_count_old);

		rasterizer_profile_warning(rasterizer_profile_globals.marker_pending[rasterizer_profile_globals.query_frame_index][profile] == 0, RASTERIZER_PROFILE_MARKER(rasterizer_profile_globals.query_frame_index, profile), "profile query happened before completion");
		milliseconds = rasterizer_profile_globals.marker_total_cycles[rasterizer_profile_globals.query_frame_index][profile] * rasterizer_profile_globals.cycles_to_milliseconds;
		*occurrence = rasterizer_profile_globals.marker_count[rasterizer_profile_globals.query_frame_index][profile];
	}
	else
	{
		*occurrence = 0;
	}

	rasterizer_profile_warning(milliseconds >= 0.0f, NONE, "rasterizer profile query returned negative result");

	return FLOOR(milliseconds, 0.0f);
}

long rasterizer_profile_query_pushbuffer(long profile)
{
	long result = 0;

	if (rasterizer_profile_enabled() &&
		(rasterizer_profile_query_pushbuffer() ||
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
			match_assert(THIS_FILE, 1261, profile>=0 && profile<k_rasterizer_profile_count_old);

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

	match_assert(THIS_FILE, 1281, profile>=0 && profile<k_rasterizer_profile_count);
	description = rasterizer_profile_descriptions[profile];

	return description;
}

void rasterizer_profile_begin_shader(long shader_index)
{
}

void rasterizer_profile_end_shader(long shader_index)
{
}

real rasterizer_profile_query_gpu_shader_time(long shader_index)
{
	real milliseconds = 0.0f;

	return FLOOR(milliseconds, 0.0f);
}

long rasterizer_profile_query_gpu_shader_times(long maximum_count, long *shader_indices, real *milliseconds, long *occurrences, bool sort)
{
	long shader_count = 0;

	return shader_count;
}

void rasterizer_profile_set_shader_dirty_flag(void)
{
	rasterizer_profile_globals.shaders_dirty = true;
}

void rasterizer_profile_shaders_include(char const *name)
{
	long profile_index = rasterizer_profile_get_index_from_name(name);

	if (profile_index != NONE)
	{
		match_assert(THIS_FILE, 1571, profile_index>=0 && profile_index<k_rasterizer_profile_count);
		BIT_VECTOR_SET_FLAG(rasterizer_profile_globals.profile_exclusion_bitvector, profile_index, false);
	}
}

static long rasterizer_profile_get_index_from_name(char const *profile_name)
{
	long result = NONE;
	long profile_index;

	match_assert(THIS_FILE, 1545, profile_name);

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
		match_assert(THIS_FILE, 1602, profile_index>=0 && profile_index<k_rasterizer_profile_count);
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

void rasterizer_profile_overdraw_z(void)
{
	stencilshadow_control.shader_profile_mode = stencilshadow_control.shader_profile_mode == _shader_profile_mode_overdraw_z ? _shader_profile_mode_none : _shader_profile_mode_overdraw_z;
}

void rasterizer_profile_overdraw(void)
{
	stencilshadow_control.shader_profile_mode = stencilshadow_control.shader_profile_mode == _shader_profile_mode_overdraw ? _shader_profile_mode_none : _shader_profile_mode_overdraw;
}

void rasterizer_profile_layers_overdraw_z(void)
{
	stencilshadow_control.shader_profile_mode = stencilshadow_control.shader_profile_mode == _shader_profile_mode_layers_overdraw_z ? _shader_profile_mode_none : _shader_profile_mode_layers_overdraw_z;
}

void rasterizer_profile_layers_overdraw(void)
{
	stencilshadow_control.shader_profile_mode = stencilshadow_control.shader_profile_mode == _shader_profile_mode_layers_overdraw ? _shader_profile_mode_none : _shader_profile_mode_layers_overdraw;
}

void rasterizer_profile_insert_section_begin(char const *name, real_argb_color const *color)
{
	if (rasterizer_debug_options.karma_events)
	{
		unsigned long pixel_color = color == NULL ? 0xffffffff : real_argb_color_to_pixel32(color);

		D3DPERF_BeginEvent(D3DCOLOR_ARGB(pixel_color >> 24, (pixel_color >> 16) & 0xff, (pixel_color >> 8) & 0xff, pixel_color & 0xff), name);
	}
}

void rasterizer_profile_insert_section_end(void)
{
	if (rasterizer_debug_options.karma_events)
	{
		D3DPERF_EndEvent();
	}
}

void rasterizer_profile_insert_marker(char const *name, real_argb_color const *color)
{
	if (rasterizer_debug_options.karma_events)
	{
		unsigned long pixel_color = color == NULL ? 0xffffffff : real_argb_color_to_pixel32(color);

		D3DPERF_SetMarker(D3DCOLOR_ARGB(pixel_color >> 24, (pixel_color >> 16) & 0xff, (pixel_color >> 8) & 0xff, pixel_color & 0xff), name);
	}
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
	match_assert(THIS_FILE, 1766, !rasterizer_profile_globals.wait_in_progress);

	rasterizer_profile_globals.wait_in_progress = true;
	rasterizer_profile_globals.wait_begin_cycles = rasterizer_profile_get_time_in_cycles();
	rasterizer_profile_globals.wait_flags = flags;
}

void rasterizer_profile_wait_end(void)
{
	__int64 wait_cycles = rasterizer_profile_get_time_in_cycles() - rasterizer_profile_globals.wait_begin_cycles;

	match_assert(THIS_FILE, 1779, rasterizer_profile_globals.wait_in_progress);

	if (wait_cycles > rasterizer_profile_globals.stall_threshold && rasterizer_profile_globals.error_flags == 0)
	{
		long stall_type = _rasterizer_profile_stall_unknown;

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
	match_assert(THIS_FILE, 1871, stall_type>=0 && stall_type<k_rasterizer_profile_stall_count);

	return rasterizer_profile_globals.stall_exists[stall_type];
}

real rasterizer_profile_query_stall_total(long stall_type, long *occurrence)
{
	s_rasterizer_profile_stalls *stall_info = &rasterizer_profile_globals.stalls[rasterizer_profile_globals.query_frame_index];
	__int64 total_cycles = 0;
	long stall_index;

	match_assert(THIS_FILE, 1883, occurrence);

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

	match_assert(THIS_FILE, 1907, occurrence);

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

	match_assert(THIS_FILE, 1928, stall_type>=0 && stall_type<k_rasterizer_profile_stall_count);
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
	match_assert(THIS_FILE, 2131, message);

	if (!condition)
	{
		long const k_maximum_warning_count = 3;

		if (rasterizer_profile_warning_count < k_maximum_warning_count)
		{
			char tempbuf[256];

			if (marker != NONE)
			{
				long index = RASTERIZER_PROFILE_MARKER_INDEX(marker);
				long frame = RASTERIZER_PROFILE_MARKER_FRAME(marker);

				csnzprintf(tempbuf, sizeof(tempbuf), "%s (index=%d, frame=%d)", message, index, frame);
			}
			else
			{
				csstrnzcpy(tempbuf, message, sizeof(tempbuf));
			}

			error(_error_silent, "### RASTERIZER PROFILE: %s", tempbuf);
			rasterizer_profile_warning_count++;
		}
	}
}

static bool rasterizer_profile_enabled(void)
{
	bool enabled = false;

	if (rasterizer_profile_globals.mode != _rasterizer_profile_mode_none && rasterizer_profile_globals.disable_count == 0)
	{
		if (rasterizer_profile_globals.current_profile == NONE || !BIT_VECTOR_TEST_FLAG(rasterizer_profile_globals.profile_exclusion_bitvector, rasterizer_profile_globals.current_profile))
		{
			enabled = true;
		}
	}
	else if (rasterizer_profile_globals.artist_mode != _rasterizer_profile_artist_mode_none)
	{
		enabled = true;
	}

	return enabled;
}

void rasterizer_profile_sort_shaders(void)
{
}

void rasterizer_profile_process_time_markers(void)
{
	if (rasterizer_profile_globals.visibility_test_markers && RASTERIZER_PROFILE_VISIBILITY_TEST_MARKERS)
	{
		while (rasterizer_profile_globals.visibility_test_read_index != rasterizer_profile_globals.visibility_test_write_index)
		{
			bool done = true;

			if (BIT_VECTOR_TEST_FLAG(rasterizer_profile_globals.visibility_test_pending, rasterizer_profile_globals.visibility_test_read_index))
			{
				unsigned __int64 time_stamp = 0;
				HRESULT result = S_OK;
				UINT visible_pixels = 0;

				match_vassert(THIS_FILE, 2306, false, "BAD PROGRAMMER!!");

				result = D3DDevice_GetVisibilityTestResult(rasterizer_profile_globals.visibility_test_read_index, &visible_pixels, &time_stamp);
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
	bool submit = false;

	if (marker_type == _rasterizer_profile_marker_gpu_time)
	{
		submit = true;
	}

	if (submit)
	{
		long marker = RASTERIZER_PROFILE_MARKER(profile, rasterizer_profile_globals.frame_index) | (begin ? RASTERIZER_PROFILE_MARKER_BEGIN : 0);

		if (begin)
		{
			rasterizer_profile_globals.marker_pending[rasterizer_profile_globals.frame_index][profile]++;
		}

		if (rasterizer_profile_globals.visibility_test_markers && RASTERIZER_PROFILE_VISIBILITY_TEST_MARKERS)
		{
			rasterizer_profile_warning(!(rasterizer_profile_globals.visibility_test_pending[rasterizer_profile_globals.visibility_test_write_index >> LONG_BITS_BITS] & FLAG(rasterizer_profile_globals.visibility_test_write_index & (LONG_BITS - 1))), marker, "rasterizer profile visibility test collision");
			match_vassert(THIS_FILE, 2411, false, "BAD PROGRAMMER!!");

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
			match_vassert(THIS_FILE, 2427, rasterizer_profile_globals.visibility_test_write_index != rasterizer_profile_globals.visibility_test_read_index, "fuckasaurus just ate a bagel salad dog");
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
				match_unreachable(THIS_FILE, 2446);
			}
		}
	}
}

static __int64 rasterizer_profile_get_time_in_cycles(void)
{
	__int64 cycles = 0;

	cycles = RDTSC();

	return cycles;
}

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

				match_assert(THIS_FILE, 2506, timer>0);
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
