/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_definitions.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "main/console.h"
#include "math/color_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stdarg.h>

#ifdef OPENH2_NATIVE
/* port: wait for pending animation reads and report allocation failure to the shell. */
#include "xbox/async.h"
#include <new>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\cache\\xbox_animation_cache.cpp"

long const k_maximum_animation_blocks = 512;

enum
{
	k_maximum_predicted_animations = 128,

	k_animation_cache_page_size_bits = 11,
	k_animation_cache_page_size = 1 << k_animation_cache_page_size_bits,
	k_animation_cache_size_bytes = 4 * MEG,
	k_animation_cache_small_size_bytes = 3 * MEG,

	k_animation_cache_recent_age = 10,
	k_animation_cache_young_age = 30,
	k_animation_cache_eviction_attempts = 3,

	k_animation_cache_maximum_logged_requests = 128,
	k_animation_cache_request_line_count = 8,
	k_animation_cache_displayed_request_ticks = 30,
	k_animation_cache_stat_interval = 31,

	k_animation_cache_warning_interval_milliseconds = 30000
};

enum e_animation_loading_type
{
	_animation_loading_type_blocking = 0,
	_animation_loading_type_important,
	_animation_loading_type_predicted,
	k_total_animation_loading_types
};

enum e_animation_record_type
{
	_animation_record_type_none = 0,
	_animation_record_type_addition,
	_animation_record_type_precache,
	_animation_record_type_eviction
};

enum
{
	_animation_cache_stat_blocking_time = 0,
	_animation_cache_stat_loading_tasks,
	_animation_cache_stat_prediction_queue,
	_animation_cache_stat_predictions_in,
	_animation_cache_stat_predictions_out,
	_animation_cache_stat_requests,
	_animation_cache_stat_recycles,
	_animation_cache_stat_additions,
	_animation_cache_stat_promotions,
	_animation_cache_stat_thrashing,
	_animation_cache_stat_evictions,
	_animation_cache_stat_young_evictions,
	_animation_cache_stat_stalled_evictions,
	_animation_cache_stat_blocks_used,
	_animation_cache_stat_blocks_recent,
	_animation_cache_stat_memory_used,
	_animation_cache_stat_memory_recent,
	_animation_cache_stat_locked_pages,
	_animation_cache_stat_efficiency,
	k_animation_cache_stat_count
};

/* ---------- macros */

#define animation_block_datum_get(index) (DATUM_GET(xbox_animation_cache_globals.animation_blocks, (index), s_animation_block_datum))
#define animation_predict_datum_get(index) (DATUM_GET(xbox_animation_cache_globals.predicted_animation, (index), s_animation_predict_datum))

/* ---------- types */

struct s_animation_block_datum : s_datum_header
{
	word pad;
	bool volatile animation_available;
	long task_id;
	s_animation_block_info *block_info;
};

struct s_animation_predict_datum : s_datum_header
{
	e_animation_loading_type loading_type;
	s_animation_block_info *block_info;
};

struct s_animation_loading_parameters
{
	e_async_priority priority;
	long age;
	long minimum_age;
};

struct s_xbox_animation_cache_globals
{
	s_data_array *animation_blocks;
	s_data_array *predicted_animation;
	void *cache_base_address;
	s_lruv_cache *cache;
	long animation_cache_size_bytes;
	long animation_cache_page_count;
};

struct s_animation_cache_stat
{
	void advance(real amount)
	{
		current += amount;
	}

	void update(char const *name, s_status_line *status_line, long tick)
	{
		last = current;
		maximum = MAX(maximum, current);
		total += current;
		running_total += current;
		current = 0.0f;

		if ((tick & k_animation_cache_stat_interval) == 0)
		{
			displayed_maximum = maximum;
			displayed_average = total / k_animation_cache_stat_interval;
			total = 0.0f;
			maximum = 0.0f;
		}

		print_status_line(name, status_line);
	}

	void print_status_line(char const *name, s_status_line *status_line)
	{
		status_line->text.print("%16s: %02.02f, max %02.02f, avg %02.02f, total %02.02f", name, last, displayed_maximum, displayed_average, running_total);
	}

	real current;
	real maximum;
	real total;
	real running_total;
	real last;
	real displayed_maximum;
	real displayed_average;
};

struct s_animation_cache_request
{
	long tick;
	long owner_tag_index;
	e_animation_record_type record_type;
	real milliseconds;
	string_id animation_name;
};

/* ---------- prototypes */

static bool animation_cache_use_allowed(void);
static long animation_cache_find_precache_entry(s_animation_block_info *block_info);
static void *compute_base_address(long runtime_cache_block_index);
static s_animation_block_datum *animation_cache_create_new_entry(s_animation_block_info *animation_block_info);
static long internal_animation_cache_create_new_lruv_block(s_animation_block_info *animation_block_info, long minimum_age, bool must_succeed);
static s_animation_block_datum *internal_setup_new_animation_cache_block_datum(s_animation_block_info *animation_block_info, long runtime_cache_block_index);
static void animation_cache_begin_load(s_animation_block_datum *animation_block_datum, string_id animation_name, e_animation_loading_type loading_type);
static bool wait_for_task_to_complete(s_animation_block_datum *animation_block_datum, string_id animation_name, e_animation_record_type record_type);
static bool animation_cache_locked_block_proc(long block_index);
static void animation_cache_delete_block_proc(long block_index);
static real_rgb_color const *animation_lruv_render_page_usage_callback(long row, unsigned char page_usage);
static void animation_cache_list_print_string(char *buffer, long buffer_size, long block_index);
static void animation_cache_predict_idle(void);
static long animation_cache_count_incoming(void);
static void animation_cache_process_prediction_queue(void);
static bool animation_cache_begin_precaching_block(s_animation_block_info *animation_block_info, e_animation_loading_type loading_type);
static s_animation_block_datum *animation_cache_try_and_create_new_precache_entry(s_animation_block_info *animation_block_info, e_animation_loading_type loading_type);

/* ---------- globals */

long maximum_incoming_animation_blocks = 8;

static s_animation_loading_parameters g_animation_loading_parameters[k_total_animation_loading_types] =
{
	{ _async_priority_blocking_animation, 0, 0 },
	{ _async_priority_very_important_non_blocking, 10, 30 },
	{ _async_priority_important_non_blocking, 20, 50 }
};

char const *g_stat_names[k_animation_cache_stat_count] =
{
	"blocking_time",
	"loading_tasks",
	"prediction_queue",
	"predictions_in",
	"predictions_out",
	"requests",
	"recycles",
	"additions",
	"promotions",
	"thrashing",
	"evictions",
	"young_evictions",
	"stalled_evictions",
	"%blocks_used",
	"%blocks_recent",
	"%memory_used",
	"%memory_recent",
	"%locked_pages",
	"%efficiency"
};

static s_xbox_animation_cache_globals xbox_animation_cache_globals;
static bool g_animation_cache_initialized = false;
static bool g_animation_cache_opened = false;
static bool g_animation_cache_xsync_in_progress = false;

s_animation_cache_debug_options_definition animation_cache_debug_options = { false };
bool g_animation_cache_generate_log = false;
bool g_animation_cache_list_delays = false;

/* ---------- classes */

class c_animation_cache_profile
{
public:
	c_animation_cache_profile() :
		m_tick(0),
		m_log_file_open(false),
		m_last_heavy_tick(0)
	{
		csmemset(m_stats, 0, sizeof(m_stats));
		csmemset(m_requests, 0, sizeof(m_requests));
	}

	~c_animation_cache_profile()
	{
	}

	void init()
	{
		status_lines_initialize(m_status_lines, &animation_cache_debug_options.status, NUMBEROF(m_status_lines));
		csmemset(m_stats, 0, sizeof(m_stats));
		csmemset(m_requests, 0, sizeof(m_requests));
		m_log_file_open = false;

		char const *log_file_name = "animation_cache_log.txt";
		unsigned long error_code;

		file_reference_create_from_path(&m_log_file, log_file_name, false);
		if (file_create(&m_log_file))
		{
			m_log_file_open = file_open(&m_log_file, FLAG(_permission_write_bit), &error_code);
		}
	}

	void format_block_log_text(char *buffer, long tick, long buffer_size, long request_index)
	{
		if (m_requests[request_index].owner_tag_index != NONE && m_requests[request_index].owner_tag_index != 0)
		{
			switch (m_requests[request_index].record_type)
			{
				case _animation_record_type_addition:
					csnzprintf(buffer, buffer_size, "%i ADD(%02.02f)%s->%s", tick, m_requests[request_index].milliseconds, tag_name_strip_path(tag_get_name(m_requests[request_index].owner_tag_index)), string_id_get_string_const(m_requests[request_index].animation_name));
					break;
				case _animation_record_type_precache:
					csnzprintf(buffer, buffer_size, "%i PRE(%02.02f)%s->%s", tick, m_requests[request_index].milliseconds, tag_name_strip_path(tag_get_name(m_requests[request_index].owner_tag_index)), string_id_get_string_const(m_requests[request_index].animation_name));
					break;
				case _animation_record_type_eviction:
					csnzprintf(buffer, buffer_size, "%i EVI(%02.02f)%s->%s", tick, m_requests[request_index].milliseconds, tag_name_strip_path(tag_get_name(m_requests[request_index].owner_tag_index)), string_id_get_string_const(m_requests[request_index].animation_name));
					break;
			}
		}
	}

	void advance(long stat_index, real amount)
	{
		m_stats[stat_index].advance(amount);
	}

	void begin_time_sample()
	{
		m_sample_start_time = profile_get_time();
	}

	void end_time_sample(e_animation_record_type record_type, s_animation_block_info *block_info, string_id animation_name)
	{
		__int64 end_time = profile_get_time();
		real milliseconds = profile_time_to_msec(m_sample_start_time, end_time);

		m_stats[_animation_cache_stat_blocking_time].advance(milliseconds);
		log_request_type(record_type, block_info, milliseconds, animation_name);
	}

	void log_request_type(e_animation_record_type record_type, s_animation_block_info *block_info, real milliseconds, string_id animation_name)
	{
		long oldest_request_index = NONE;
		long oldest_tick = LONG_MAX;

		for (long request_index = 0; request_index < k_animation_cache_maximum_logged_requests; request_index++)
		{
			if (m_requests[request_index].tick < oldest_tick || oldest_request_index == NONE)
			{
				oldest_request_index = request_index;
				oldest_tick = m_requests[request_index].tick;
			}
		}

		if (oldest_request_index != NONE)
		{
			m_requests[oldest_request_index].tick = m_tick;
			m_requests[oldest_request_index].record_type = record_type;
			m_requests[oldest_request_index].owner_tag_index = block_info->owner_tag_index;
			m_requests[oldest_request_index].milliseconds = milliseconds;
			m_requests[oldest_request_index].animation_name = animation_name;
		}
	}

	void log(char const *format, ...)
	{
		if (g_animation_cache_generate_log)
		{
			va_list arguments;

			va_start(arguments, format);
			log(format, arguments);
			va_end(arguments);
		}
	}

	void log(char const *format, va_list &arguments)
	{
		if (g_animation_cache_generate_log && format && m_log_file_open)
		{
			file_vprintf(&m_log_file, format, arguments);
		}
	}

	void external_log_event(char const *format, va_list &arguments)
	{
		if (g_animation_cache_generate_log && format && m_log_file_open)
		{
			log("TICK %08i ", m_tick);
			log(format, arguments);
			log("\r\n");
		}
	}

	void update()
	{
		status_lines_set_flags(m_status_lines, _status_line_inhibit_drawing_bit, false, NUMBEROF(m_status_lines));
		status_lines_set_flags(m_status_lines, _status_line_left_justify_bit, true, NUMBEROF(m_status_lines));
		status_lines_clear_text(m_status_lines, k_animation_cache_stat_count);
		m_tick++;

		for (long stat_index = 0; stat_index < NUMBEROF(m_stats); stat_index++)
		{
			m_stats[stat_index].update(g_stat_names[stat_index], &m_status_lines[stat_index], m_tick);
		}

		if (m_stats[_animation_cache_stat_blocking_time].last > 1.0f)
		{
			long heavy_tick = m_tick - 1;
			long calm_tick_count = heavy_tick - m_last_heavy_tick;

			if (g_animation_cache_list_delays || g_animation_cache_generate_log || animation_cache_debug_options.status)
			{
				if (g_animation_cache_list_delays)
				{
					error(_error_silent, "ANIMATION CACHE BLOCKED %02.02f (%i elapsed)", m_stats[_animation_cache_stat_blocking_time].last, calm_tick_count);
				}

				if (g_animation_cache_generate_log)
				{
					log("\r\n");
					log("[HEAVY TICK ENCOUNTERED: %i (%i calm ticks elapsed)]\r\n", heavy_tick, calm_tick_count);

					for (long stat_index = 0; stat_index < k_animation_cache_stat_count; stat_index++)
					{
						log("\t %16s: %02.02f\r\n", g_stat_names[stat_index], m_stats[stat_index].last);
					}

					log("\t BLOCKING ACTIONS LIST\r\n");
				}

				long first_tick = heavy_tick;

				if (animation_cache_debug_options.status)
				{
					first_tick = heavy_tick - k_animation_cache_displayed_request_ticks;
					status_lines_clear_text(&m_status_lines[k_animation_cache_stat_count], k_animation_cache_request_line_count);
				}

				long line_count = 0;

				for (long request_index = 0; request_index < k_animation_cache_maximum_logged_requests; request_index++)
				{
					if (m_requests[request_index].tick >= first_tick)
					{
						char text[256];

						format_block_log_text(text, m_requests[request_index].tick - first_tick, sizeof(text) - 1, request_index);

						if (animation_cache_debug_options.status && line_count < k_animation_cache_request_line_count)
						{
							m_status_lines[k_animation_cache_stat_count + line_count].text.print(text);
						}

						if (g_animation_cache_list_delays)
						{
							error(_error_silent, text);
						}

						if (g_animation_cache_generate_log)
						{
							log(text);
						}

						line_count++;
					}
				}
			}

			m_last_heavy_tick = heavy_tick;
		}
	}

private:
	long m_tick;
	s_animation_cache_stat m_stats[k_animation_cache_stat_count];
	s_status_line m_status_lines[k_animation_cache_stat_count + k_animation_cache_request_line_count];
	s_file_reference m_log_file;
	bool m_log_file_open;
	s_animation_cache_request m_requests[k_animation_cache_maximum_logged_requests];
	__int64 m_sample_start_time;
	long m_last_heavy_tick;
};

c_animation_cache_profile g_animation_cache_profile_data;

/* ---------- code */

void animation_cache_new(void)
{
	if (!g_animation_cache_initialized)
	{
		g_animation_cache_initialized = true;

		xbox_animation_cache_globals.animation_blocks = data_new("xbox animation", k_maximum_animation_blocks, sizeof(s_animation_block_datum), 0, THIS_FILE, 563, g_normal_allocation);
		match_assert(THIS_FILE, 564, xbox_animation_cache_globals.animation_blocks);

		xbox_animation_cache_globals.predicted_animation = data_new("xbox predicted animations", k_maximum_predicted_animations, sizeof(s_animation_predict_datum), 0, THIS_FILE, 570, g_normal_allocation);
		match_assert(THIS_FILE, 571, xbox_animation_cache_globals.predicted_animation);

		xbox_animation_cache_globals.cache = lruv_new("xbox animation cache", 0, k_animation_cache_page_size_bits, k_maximum_animation_blocks, animation_cache_delete_block_proc, animation_cache_locked_block_proc, NULL, THIS_FILE, 582, g_normal_allocation);
		lruv_debug_register(xbox_animation_cache_globals.cache);
		match_assert(THIS_FILE, 583, xbox_animation_cache_globals.cache);

		xbox_animation_cache_globals.animation_cache_page_count = 0;
		xbox_animation_cache_globals.animation_cache_size_bytes = 0;
		xbox_animation_cache_globals.cache_base_address = NULL;

#ifdef OPENH2_NATIVE
		/* port: Shipping has no Profile status lines or log. The shell releases partial caches. */
		if (!xbox_animation_cache_globals.animation_blocks || !xbox_animation_cache_globals.predicted_animation ||
			!xbox_animation_cache_globals.cache)
			throw std::bad_alloc();
#else
		g_animation_cache_profile_data.init();
#endif
	}
}

void animation_cache_memory_initialize(e_map_memory_configuration memory_configuration)
{
	if (xbox_animation_cache_globals.cache)
	{
		if (map_memory_configuration_is_campaign(memory_configuration))
		{
			xbox_animation_cache_globals.animation_cache_size_bytes = k_animation_cache_small_size_bytes;
			xbox_animation_cache_globals.animation_cache_page_count = k_animation_cache_small_size_bytes / k_animation_cache_page_size;
		}
		else
		{
			xbox_animation_cache_globals.animation_cache_size_bytes = k_animation_cache_size_bytes;
			xbox_animation_cache_globals.animation_cache_page_count = k_animation_cache_size_bytes / k_animation_cache_page_size;
		}

		xbox_animation_cache_globals.cache_base_address = _physical_memory_malloc(_memory_stage_map_configuration, "animation cache", xbox_animation_cache_globals.animation_cache_size_bytes, 0, THIS_FILE, 617);
		match_assert(THIS_FILE, 619, xbox_animation_cache_globals.cache_base_address != NULL);

		lruv_resize(xbox_animation_cache_globals.cache, xbox_animation_cache_globals.animation_cache_page_count);
	}
}

void animation_cache_memory_dispose(void)
{
	xbox_animation_cache_globals.animation_cache_page_count = 0;
	xbox_animation_cache_globals.animation_cache_size_bytes = 0;

	if (xbox_animation_cache_globals.cache)
	{
		lruv_resize(xbox_animation_cache_globals.cache, 0);
		physical_memory_free(xbox_animation_cache_globals.cache_base_address);
		xbox_animation_cache_globals.cache_base_address = NULL;
	}
}

void animation_cache_delete(void)
{
	if (g_animation_cache_initialized)
	{
#ifdef OPENH2_NATIVE
		/* port: the worker writes completion flags inside the block array. */
		async_wait_for_category(_async_category_cache_file_animation);
		g_animation_cache_opened = false;
#endif
		if (xbox_animation_cache_globals.animation_blocks)
		{
			data_dispose(xbox_animation_cache_globals.animation_blocks, THIS_FILE, 619);
			xbox_animation_cache_globals.animation_blocks = NULL;
		}

		if (xbox_animation_cache_globals.predicted_animation)
		{
			data_dispose(xbox_animation_cache_globals.predicted_animation, THIS_FILE, 625);
			xbox_animation_cache_globals.predicted_animation = NULL;
		}

		if (xbox_animation_cache_globals.cache)
		{
			lruv_delete(xbox_animation_cache_globals.cache, THIS_FILE, 631);
			lruv_debug_unregister(xbox_animation_cache_globals.cache);
			xbox_animation_cache_globals.cache = NULL;
		}
	}

	g_animation_cache_initialized = false;
}

void animation_cache_open(void)
{
	if (g_animation_cache_initialized && !g_animation_cache_opened)
	{
		g_animation_cache_opened = true;

		if (xbox_animation_cache_globals.animation_blocks)
		{
			data_make_valid(xbox_animation_cache_globals.animation_blocks);
		}

		if (xbox_animation_cache_globals.predicted_animation)
		{
			data_make_valid(xbox_animation_cache_globals.predicted_animation);
		}
	}
}

void animation_cache_close(void)
{
	if (g_animation_cache_initialized && g_animation_cache_opened)
	{
		animation_cache_flush();

		if (xbox_animation_cache_globals.animation_blocks)
		{
			data_make_invalid(xbox_animation_cache_globals.animation_blocks);
		}

		if (xbox_animation_cache_globals.predicted_animation)
		{
			data_make_invalid(xbox_animation_cache_globals.predicted_animation);
		}

		g_animation_cache_opened = false;
	}
}

bool animation_cache_in_use(void)
{
	return g_animation_cache_initialized && g_animation_cache_opened;
}

bool animation_cache_unavailable(void)
{
	return !animation_cache_in_use();
}

void animation_cache_idle(void)
{
	static long animation_cache_tick = 0;

	if (animation_cache_in_use())
	{
		if (animation_cache_debug_options.status || g_animation_cache_generate_log)
		{
			long page_count = lruv_get_page_count(xbox_animation_cache_globals.cache);

			{
				c_data_iterator<s_animation_block_datum> iterator;

				iterator.begin(xbox_animation_cache_globals.animation_blocks);
				while (iterator.next())
				{
					s_animation_block_datum *animation_block_datum = iterator.get_datum();

					if (animation_block_datum->block_info && animation_block_datum->block_info->runtime_cache_block_index != NONE)
					{
						g_animation_cache_profile_data.advance(_animation_cache_stat_blocks_used, 100.0f / (real)k_maximum_animation_blocks);
						g_animation_cache_profile_data.advance(_animation_cache_stat_memory_used, animation_block_datum->block_info->animation_block_size * (100.0f / xbox_animation_cache_globals.animation_cache_size_bytes));

						if (lruv_block_get_age(xbox_animation_cache_globals.cache, animation_block_datum->block_info->runtime_cache_block_index) < k_animation_cache_recent_age)
						{
							g_animation_cache_profile_data.advance(_animation_cache_stat_blocks_recent, 100.0f / (real)k_maximum_animation_blocks);
							g_animation_cache_profile_data.advance(_animation_cache_stat_memory_recent, animation_block_datum->block_info->animation_block_size * (100.0f / xbox_animation_cache_globals.animation_cache_size_bytes));
						}
					}
				}
			}

			if (page_count > 0)
			{
				long locked_page_count = lruv_get_locked_pages(xbox_animation_cache_globals.cache, 0);
				real locked_fraction = (real)locked_page_count / page_count;

				g_animation_cache_profile_data.advance(_animation_cache_stat_locked_pages, locked_fraction * 100.0f);

				long page_aligned_size = 0;
				long requested_size = 0;
				c_data_iterator<s_animation_block_datum> iterator;

				iterator.begin(xbox_animation_cache_globals.animation_blocks);
				while (iterator.next())
				{
					s_animation_block_datum *animation_block_datum = iterator.get_datum();

					requested_size += animation_block_datum->block_info->animation_block_size;
					page_aligned_size += align_up(animation_block_datum->block_info->animation_block_size, k_animation_cache_page_size_bits);
				}

				g_animation_cache_profile_data.advance(_animation_cache_stat_efficiency, requested_size * 100.0f / page_aligned_size);
			}
		}

		g_animation_cache_profile_data.update();
		lruv_set_hole_algorithm(xbox_animation_cache_globals.cache, _lruv_hole_algorithm_age);
		lruv_idle(xbox_animation_cache_globals.cache);
		animation_cache_predict_idle();
		animation_cache_tick++;
	}
}

void animation_cache_flush(void)
{
	if (animation_cache_in_use())
	{
		lruv_flush(xbox_animation_cache_globals.cache);
	}
}

void animation_cache_flush_tag(long tag_index)
{
	if (animation_cache_in_use() && xbox_animation_cache_globals.animation_blocks && xbox_animation_cache_globals.animation_blocks->valid)
	{
		c_data_iterator<s_animation_block_datum> iterator;
		c_data_iterator<s_animation_predict_datum> predict_iterator;

		iterator.begin(xbox_animation_cache_globals.animation_blocks);
		while (iterator.next())
		{
			s_animation_block_datum *animation_block_datum = iterator.get_datum();

			if (animation_block_datum->block_info->owner_tag_index == tag_index)
			{
				animation_cache_block_delete(animation_block_datum->block_info);
			}
		}

		predict_iterator.begin(xbox_animation_cache_globals.predicted_animation);
		while (predict_iterator.next())
		{
			if (predict_iterator.get_datum()->block_info->owner_tag_index == tag_index)
			{
				datum_delete(xbox_animation_cache_globals.predicted_animation, predict_iterator.get_index());
			}
		}
	}
}

static void *compute_base_address(long runtime_cache_block_index)
{
	match_assert(THIS_FILE, 884, runtime_cache_block_index != NONE);
	match_assert(THIS_FILE, 885, animation_cache_in_use());
	match_assert(THIS_FILE, 886, xbox_animation_cache_globals.cache_base_address != NULL);

	long address_offset = lruv_block_get_address(xbox_animation_cache_globals.cache, runtime_cache_block_index);
	match_assert(THIS_FILE, 888, address_offset < xbox_animation_cache_globals.animation_cache_size_bytes);

	return (byte *)xbox_animation_cache_globals.cache_base_address + address_offset;
}

static long internal_animation_cache_create_new_lruv_block(s_animation_block_info *animation_block_info, long minimum_age, bool must_succeed)
{
	match_assert(THIS_FILE, 897, animation_block_info);
	match_assert(THIS_FILE, 898, minimum_age>=0);

	long block_index = lruv_block_new(xbox_animation_cache_globals.cache, animation_block_info->animation_block_size, minimum_age);

	if (block_index == NONE && must_succeed)
	{
		/* Without the locked proc, blocks that are still loading can be evicted too. */
		lruv_update_function_pointers(xbox_animation_cache_globals.cache, animation_cache_delete_block_proc, NULL);

		long attempts_remaining = k_animation_cache_eviction_attempts;

		while (block_index == NONE && attempts_remaining > 0)
		{
			g_animation_cache_profile_data.advance(_animation_cache_stat_thrashing, 1.0f);
			lruv_idle(xbox_animation_cache_globals.cache);
			block_index = lruv_block_new(xbox_animation_cache_globals.cache, animation_block_info->animation_block_size, minimum_age);
			attempts_remaining--;
		}

		lruv_update_function_pointers(xbox_animation_cache_globals.cache, animation_cache_delete_block_proc, animation_cache_locked_block_proc);
	}

	match_vassert(THIS_FILE, 931, !must_succeed || block_index != NONE, "failed to add a block to the animation cache lruv.");

	return block_index;
}

static s_animation_block_datum *internal_setup_new_animation_cache_block_datum(s_animation_block_info *animation_block_info, long runtime_cache_block_index)
{
	match_vassert(THIS_FILE, 941, runtime_cache_block_index != NONE, "attempting to use an invalid block_datum cache lruv index.");

	void *base_address = compute_base_address(runtime_cache_block_index);
	long l_base_address = (long)base_address;
	long l_start = (long)xbox_animation_cache_globals.cache_base_address;
	long l_end = l_start + lruv_get_page_count(xbox_animation_cache_globals.cache) * k_animation_cache_page_size;

	match_assert(THIS_FILE, 950, xbox_animation_cache_globals.cache_base_address != NULL);
	match_assert(THIS_FILE, 951, l_base_address >= l_start);
	match_assert(THIS_FILE, 952, (l_base_address + cache_file_round_up_read_size(animation_block_info->animation_block_size)) <= l_end);
	match_assert(THIS_FILE, 953, physical_memory_range_writable(base_address, animation_block_info->animation_block_size));

	long datum_index = datum_new_at_index(xbox_animation_cache_globals.animation_blocks, runtime_cache_block_index);
	match_vassert(THIS_FILE, 957, datum_index != NONE, "failed to add a block to the block_datum cache datum.");

	s_animation_block_datum *block_datum = animation_block_datum_get(datum_index);
	match_vassert(THIS_FILE, 960, block_datum != NULL, "failed to read a block to the block_datum cache datum.");

	block_datum->task_id = INVALID_ASYNC_TASK_ID;
	block_datum->animation_available = false;
	match_vassert(THIS_FILE, 966, datum_index == runtime_cache_block_index, "block_datum cache block index mismatch");

	block_datum->block_info = animation_block_info;
	block_datum->block_info->runtime_cache_block_index = runtime_cache_block_index;

	return block_datum;
}

static s_animation_block_datum *animation_cache_try_and_create_new_precache_entry(s_animation_block_info *animation_block_info, e_animation_loading_type loading_type)
{
	match_assert(THIS_FILE, 982, loading_type>=0 && loading_type<= k_total_animation_loading_types);
	match_assert(THIS_FILE, 983, animation_block_info);
	match_vassert(THIS_FILE, 984, animation_block_info->animation_block_offset != NONE && animation_block_info->animation_block_size > 0, "tried to load invalid animation cache block during precache");

	s_animation_block_datum *animation_block_datum = NULL;
	long runtime_cache_block_index = internal_animation_cache_create_new_lruv_block(animation_block_info, g_animation_loading_parameters[loading_type].minimum_age, false);

	if (runtime_cache_block_index != NONE)
	{
		animation_block_datum = internal_setup_new_animation_cache_block_datum(animation_block_info, runtime_cache_block_index);
	}

	return animation_block_datum;
}

static s_animation_block_datum *animation_cache_create_new_entry(s_animation_block_info *animation_block_info)
{
	match_assert(THIS_FILE, 999, animation_block_info);
	match_vassert(THIS_FILE, 1000, animation_block_info->animation_block_offset != NONE && animation_block_info->animation_block_size > 0, "tried to load invalid animation cache block");

	long runtime_cache_block_index = internal_animation_cache_create_new_lruv_block(animation_block_info, 0, true);
	match_vassert(THIS_FILE, 1003, runtime_cache_block_index != NONE, "failed to create a new entry in the animation cache lruv");

	s_animation_block_datum *animation_block_datum = internal_setup_new_animation_cache_block_datum(animation_block_info, runtime_cache_block_index);
	match_vassert(THIS_FILE, 1006, animation_block_datum != NULL, "faled to setup a new entry in the animation cache lruv");

	return animation_block_datum;
}

static void animation_cache_begin_load(s_animation_block_datum *animation_block_datum, string_id animation_name, e_animation_loading_type loading_type)
{
	match_assert(THIS_FILE, 1016, loading_type>=0 && loading_type<= k_total_animation_loading_types);

	animation_block_datum->animation_available = false;
	match_assert(THIS_FILE, 1019, animation_block_datum->task_id == INVALID_ASYNC_TASK_ID);
	match_assert(THIS_FILE, 1020, animation_block_datum->animation_available == false);
	match_assert(THIS_FILE, 1021, animation_block_datum->block_info->runtime_cache_block_index != NONE);
	match_assert(THIS_FILE, 1022, animation_block_datum->block_info->written_to_cache == true);
	match_assert(THIS_FILE, 1027, xbox_animation_cache_globals.cache_base_address != NULL);

	void *base_address = compute_base_address(animation_block_datum->block_info->runtime_cache_block_index);
	match_assert(THIS_FILE, 1030, base_address != NULL);

	long cache_file_read_size = cache_file_round_up_read_size(animation_block_datum->block_info->animation_block_size);
	match_assert(THIS_FILE, 1034, (long)base_address >= (long)xbox_animation_cache_globals.cache_base_address);
	match_assert(THIS_FILE, 1035, (long)base_address < (long)xbox_animation_cache_globals.cache_base_address + xbox_animation_cache_globals.animation_cache_size_bytes);
	match_assert(THIS_FILE, 1036, (long)base_address+cache_file_read_size >= (long)xbox_animation_cache_globals.cache_base_address);
	match_assert(THIS_FILE, 1037, (long)base_address+cache_file_read_size <= (long)xbox_animation_cache_globals.cache_base_address + xbox_animation_cache_globals.animation_cache_size_bytes);

	animation_block_datum->animation_available = false;
	animation_block_datum->task_id = cache_file_read(
		animation_block_datum->block_info->owner_tag_index,
		animation_block_datum->block_info->animation_block_offset,
		cache_file_read_size,
		base_address,
		&animation_block_datum->animation_available,
		_async_category_cache_file_animation,
		g_animation_loading_parameters[loading_type].priority);
	match_assert(THIS_FILE, 1051, animation_block_datum->task_id != INVALID_ASYNC_TASK_ID || animation_block_datum->animation_available);

	if (loading_type == _animation_loading_type_blocking)
	{
		wait_for_task_to_complete(animation_block_datum, animation_name, _animation_record_type_addition);
	}

	lruv_block_set_age(xbox_animation_cache_globals.cache, animation_block_datum->block_info->runtime_cache_block_index, g_animation_loading_parameters[loading_type].age);

	if (loading_type == _animation_loading_type_blocking)
	{
		g_animation_cache_profile_data.advance(_animation_cache_stat_additions, 1.0f);
	}
	else
	{
		g_animation_cache_profile_data.advance(_animation_cache_stat_promotions, 1.0f);
	}
}

void animation_cache_preload_data(s_animation_block_info *block_info, bool important)
{
	static unsigned long next_warning_time = 0;

	if (animation_cache_use_allowed())
	{
		match_assert(THIS_FILE, 1104, animation_cache_in_use());

		e_animation_loading_type loading_type = important ? _animation_loading_type_important : _animation_loading_type_predicted;

		if (block_info->runtime_cache_block_index == NONE)
		{
			long predict_index = animation_cache_find_precache_entry(block_info);

			if (predict_index == NONE)
			{
				long new_predict_index = datum_new(xbox_animation_cache_globals.predicted_animation);

				if (new_predict_index != NONE)
				{
					s_animation_predict_datum *predict_datum = animation_predict_datum_get(new_predict_index);

					predict_datum->loading_type = loading_type;
					predict_datum->block_info = block_info;
					g_animation_cache_profile_data.advance(_animation_cache_stat_predictions_in, 1.0f);
					animation_cache_process_prediction_queue();
				}
				else if (system_milliseconds() > next_warning_time)
				{
					error(_error_silent, "failed to predict animation (out of space)");
					next_warning_time = system_milliseconds() + k_animation_cache_warning_interval_milliseconds;
				}
			}
		}
		else
		{
			long current_age = lruv_block_get_age(xbox_animation_cache_globals.cache, block_info->runtime_cache_block_index);
			long maximum_age = g_animation_loading_parameters[loading_type].age;

			if (current_age > maximum_age)
			{
				lruv_block_set_age(xbox_animation_cache_globals.cache, block_info->runtime_cache_block_index, maximum_age);
			}
		}
	}
}

static bool animation_cache_use_allowed(void)
{
	return g_animation_cache_opened;
}

static long animation_cache_find_precache_entry(s_animation_block_info *block_info)
{
	long result = NONE;

	if (block_info->runtime_cache_block_index == NONE)
	{
		c_data_iterator<s_animation_predict_datum> iterator;

		iterator.begin(xbox_animation_cache_globals.predicted_animation);
		while (iterator.next())
		{
			if (block_info == iterator.m_datum->block_info)
			{
				result = iterator.get_index();
				break;
			}
		}
	}

	return result;
}

static bool wait_for_task_to_complete(s_animation_block_datum *animation_block_datum, string_id animation_name, e_animation_record_type record_type)
{
	bool blocked = false;

	if (animation_block_datum->task_id != INVALID_ASYNC_TASK_ID)
	{
#ifdef OPENH2_NATIVE
		/* port: synchronise with the worker even when the read has already finished. */
		if (!xbox::async_test_completion_flag(&animation_block_datum->animation_available))
#else
		if (!async_test_completion_flag((void *)&animation_block_datum->animation_available))
#endif
		{
#ifndef OPENH2_NATIVE
			/* port: Shipping raises the task priority without sampling the Profile timer. */
			g_animation_cache_profile_data.begin_time_sample();
#endif

			async_task_change_priority(animation_block_datum->task_id, _async_priority_blocking_animation);
			async_yield_until_done_attributed(&animation_block_datum->animation_available, false, _yield_for_animation_cache);
			match_assert(THIS_FILE, 1172, animation_block_datum->animation_available);

			blocked = true;
#ifndef OPENH2_NATIVE
			/* port: Shipping records no timing sample after the wait. */
			g_animation_cache_profile_data.end_time_sample(record_type, animation_block_datum->block_info, animation_name);
#endif
		}

		animation_block_datum->task_id = INVALID_ASYNC_TASK_ID;
	}

#ifndef OPENH2_NATIVE
	/* port: Shipping returns the wait result without counting recycled blocks. */
	if (!blocked)
	{
		g_animation_cache_profile_data.advance(_animation_cache_stat_recycles, 1.0f);
	}
#endif

	return blocked;
}

void *animation_cache_retrieve_data(s_animation_block_info *block_info, string_id animation_name)
{
	match_assert(THIS_FILE, 1197, animation_cache_in_use());
	match_assert(THIS_FILE, 1198, !g_animation_cache_xsync_in_progress);

	void *base_address = NULL;

	g_animation_cache_profile_data.advance(_animation_cache_stat_requests, 1.0f);

	s_animation_block_datum *animation_block_datum = NULL;
	long predict_index = animation_cache_find_precache_entry(block_info);

	if (predict_index != NONE)
	{
		datum_delete(xbox_animation_cache_globals.predicted_animation, predict_index);
	}

	if (block_info->runtime_cache_block_index == NONE)
	{
		animation_block_datum = animation_cache_create_new_entry(block_info);
		match_assert(THIS_FILE, 1219, animation_block_datum != NULL);

		animation_cache_begin_load(animation_block_datum, animation_name, _animation_loading_type_blocking);
	}
	else
	{
		animation_block_datum = animation_block_datum_get(block_info->runtime_cache_block_index);
		wait_for_task_to_complete(animation_block_datum, animation_name, _animation_record_type_precache);
	}

	match_assert(THIS_FILE, 1233, animation_block_datum!=NULL);
	match_assert(THIS_FILE, 1234, animation_block_datum->animation_available== true);
	match_assert(THIS_FILE, 1235, animation_block_datum->task_id== INVALID_ASYNC_TASK_ID);
	match_assert(THIS_FILE, 1236, block_info->runtime_cache_block_index != NONE);

	lruv_block_touch(xbox_animation_cache_globals.cache, block_info->runtime_cache_block_index);

	base_address = compute_base_address(block_info->runtime_cache_block_index);
	match_assert(THIS_FILE, 1241, base_address != NULL);

	return base_address;
}

void animation_cache_block_new(s_animation_block_info *animation_block_info)
{
	match_assert(THIS_FILE, 1249, animation_block_info);

	animation_block_info->animation_block_offset = 0;
	animation_block_info->animation_block_size = 0;
	animation_block_info->written_to_cache = false;
	animation_block_info->runtime_cache_block_index = NONE;
	animation_block_info->owner_tag_index = NONE;
}

void animation_cache_block_delete(s_animation_block_info *animation_block_info)
{
	match_assert(THIS_FILE, 1264, animation_block_info);

	if (animation_block_info->written_to_cache == true && animation_block_info->runtime_cache_block_index != NONE)
	{
		lruv_block_delete(xbox_animation_cache_globals.cache, animation_block_info->runtime_cache_block_index);
		animation_block_info->runtime_cache_block_index = NONE;
	}
}

static bool animation_cache_locked_block_proc(long block_index)
{
	bool locked = false;
	s_animation_block_datum *animation_block_datum = animation_block_datum_get(block_index);

#ifdef OPENH2_NATIVE
	/* port: the worker can finish the read while the LRU checks this block. */
	if (animation_block_datum->task_id != INVALID_ASYNC_TASK_ID &&
		!xbox::async_test_completion_flag(&animation_block_datum->animation_available))
#else
	if (animation_block_datum->task_id != INVALID_ASYNC_TASK_ID && !animation_block_datum->animation_available)
#endif
	{
		locked = true;
	}

	return locked;
}

static void animation_cache_delete_block_proc(long block_index)
{
	s_animation_block_datum *animation_block_datum = animation_block_datum_get(block_index);
	match_assert(THIS_FILE, 1298, animation_block_datum->block_info->runtime_cache_block_index==block_index);

#ifdef OPENH2_NATIVE
	/* port: Shipping waits for the read without sampling the LRU age for Profile. */
	wait_for_task_to_complete(animation_block_datum, _string_id_unknown, _animation_record_type_eviction);
#else
	if (wait_for_task_to_complete(animation_block_datum, _string_id_unknown, _animation_record_type_eviction))
	{
		g_animation_cache_profile_data.advance(_animation_cache_stat_stalled_evictions, 1.0f);
	}

	g_animation_cache_profile_data.advance(_animation_cache_stat_evictions, 1.0f);

	if (lruv_block_get_age(xbox_animation_cache_globals.cache, block_index) < k_animation_cache_young_age)
	{
		g_animation_cache_profile_data.advance(_animation_cache_stat_young_evictions, 1.0f);
	}
#endif

	animation_block_datum->block_info->runtime_cache_block_index = NONE;
	datum_delete(xbox_animation_cache_globals.animation_blocks, block_index);
}

void animation_cache_debug_render(void)
{
	if (animation_cache_in_use())
	{
		if (animation_cache_debug_options.graph)
		{
			lruv_render_page_usage(xbox_animation_cache_globals.cache, "animation cache:", animation_lruv_render_page_usage_callback, 2, 240);
		}

		if (animation_cache_debug_options.list)
		{
			lruv_render_page_list(xbox_animation_cache_globals.cache, "animation list", animation_cache_list_print_string);
		}
	}
}

static real_rgb_color const *animation_lruv_render_page_usage_callback(long row, unsigned char page_usage)
{
	real_rgb_color const *color = NULL;

	switch (row)
	{
		case 0:
			if (TEST_BIT(page_usage, _lruv_cache_page_usage_allocated_bit))
			{
				color = global_real_rgb_yellow;
			}
			else
			{
				color = global_real_rgb_grey;
			}
			break;
		case 1:
			if (TEST_BIT(page_usage, _lruv_cache_page_usage_allocated_bit))
			{
				if (TEST_BIT(page_usage, _lruv_cache_page_usage_used_this_frame_bit))
				{
					color = global_real_rgb_green;
				}
				else if (TEST_BIT(page_usage, _lruv_cache_page_usage_locked_bit))
				{
					color = global_real_rgb_red;
				}
				else if (!TEST_BIT(page_usage, _lruv_cache_page_usage_old_bit))
				{
					color = global_real_rgb_blue;
				}
			}
			break;
	}

	return color;
}

static void animation_cache_list_print_string(char *buffer, long buffer_size, long block_index)
{
	s_animation_block_datum *animation_block_datum = animation_block_datum_get(block_index);

	csnzprintf(buffer, buffer_size, "%s", tag_get_name(animation_block_datum->block_info->owner_tag_index));
}

void animation_cache_stats_reset(void)
{
	g_animation_cache_profile_data.init();
}

void animation_cache_prepare_for_tag_reload(void)
{
	match_assert(THIS_FILE, 1420, !g_animation_cache_xsync_in_progress);

	g_animation_cache_xsync_in_progress = true;

	if (g_animation_cache_initialized && g_animation_cache_opened)
	{
		animation_cache_flush();
	}
}

bool animation_cache_recover_from_tag_reload(void)
{
	bool success = true;

	match_assert(THIS_FILE, 1437, g_animation_cache_xsync_in_progress);

	g_animation_cache_xsync_in_progress = false;

	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, MODEL_ANIMATION_GRAPH_TAG);
	while (success && (tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		success = animation_graph_verify_cached_data(tag_index);
	}

	return success;
}

static void animation_cache_predict_idle(void)
{
	animation_cache_process_prediction_queue();

	long incoming_count = animation_cache_count_incoming();

	g_animation_cache_profile_data.advance(_animation_cache_stat_prediction_queue, (real)xbox_animation_cache_globals.predicted_animation->actual_count);
	g_animation_cache_profile_data.advance(_animation_cache_stat_loading_tasks, (real)incoming_count);
}

static long animation_cache_count_incoming(void)
{
	long count = 0;
	c_data_iterator<s_animation_block_datum> iterator;

	iterator.begin(xbox_animation_cache_globals.animation_blocks);
	while (iterator.next())
	{
#ifdef OPENH2_NATIVE
		/* port: observe worker completion just as the eviction callbacks do. */
		if (!xbox::async_test_completion_flag(&iterator.get_datum()->animation_available))
#else
		if (!iterator.get_datum()->animation_available)
#endif
		{
			count++;
		}
	}

	return count;
}

static void animation_cache_process_prediction_queue(void)
{
	static bool last_queue_empty = true;

	s_data_array *predicted_animation = xbox_animation_cache_globals.predicted_animation;

	if (predicted_animation->valid && !async_busy_hint())
	{
		long incoming_count = animation_cache_count_incoming();
		long maximum_incoming_count = maximum_incoming_animation_blocks;
		c_data_iterator<s_animation_predict_datum> iterator;
		bool queue_is_empty = xbox_animation_cache_globals.predicted_animation->actual_count == 0;

		if (!last_queue_empty && queue_is_empty && animation_cache_debug_options.block_warning)
		{
			console_printf("finished prediction");
		}
		last_queue_empty = queue_is_empty;

		iterator.begin(xbox_animation_cache_globals.predicted_animation);
		while (iterator.next() && incoming_count < maximum_incoming_count)
		{
			if (iterator.get_datum()->loading_type == _animation_loading_type_important)
			{
				if (animation_cache_begin_precaching_block(iterator.get_datum()->block_info, iterator.get_datum()->loading_type))
				{
					datum_delete(xbox_animation_cache_globals.predicted_animation, iterator.get_index());
					incoming_count++;
				}
			}
		}

		iterator.begin(xbox_animation_cache_globals.predicted_animation);
		while (iterator.next() && incoming_count < maximum_incoming_count)
		{
			if (animation_cache_begin_precaching_block(iterator.get_datum()->block_info, iterator.get_datum()->loading_type))
			{
				datum_delete(xbox_animation_cache_globals.predicted_animation, iterator.get_index());
				incoming_count++;
			}
		}
	}
}

static bool animation_cache_begin_precaching_block(s_animation_block_info *animation_block_info, e_animation_loading_type loading_type)
{
	match_assert(THIS_FILE, 1459, loading_type>=0 && loading_type<= k_total_animation_loading_types);

	bool success = false;

	if (animation_cache_use_allowed())
	{
		match_assert(THIS_FILE, 1465, animation_cache_in_use());

		if (animation_block_info->runtime_cache_block_index == NONE)
		{
			s_animation_block_datum *animation_block_datum = animation_cache_try_and_create_new_precache_entry(animation_block_info, loading_type);

			if (animation_block_datum)
			{
				animation_cache_begin_load(animation_block_datum, _string_id_unknown, loading_type);
				g_animation_cache_profile_data.advance(_animation_cache_stat_predictions_out, 1.0f);
				success = true;
			}
		}
		else
		{
			success = true;
		}
	}

	return success;
}

void animation_cache_log_event(char const *format, ...)
{
	if (g_animation_cache_generate_log)
	{
		va_list arguments;

		va_start(arguments, format);
		g_animation_cache_profile_data.external_log_event(format, arguments);
		va_end(arguments);
	}
}
