/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#include "cache/sound_cache.h"
#include "cache/xbox_sound_cache.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "sound/sound_definitions.h"

#include <stdio.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\cache\\xbox_sound_cache.cpp"

enum
{
	k_sound_cache_page_size_bits = 12,
	k_sound_cache_page_count = 768,
	k_sound_cache_size = k_sound_cache_page_count << k_sound_cache_page_size_bits,
	k_sound_cache_maximum_sound_count = 512,

	k_sound_cache_stabbed_interval_milliseconds = 10000,
	k_sound_cache_usage_row_height = 10
};

enum
{
	_sound_cache_line_allocated = 0,
	_sound_cache_line_used_this_frame,
	_sound_cache_line_old,
	_sound_cache_line_locked,
	k_sound_cache_line_count
};

/* ---------- macros */

#define cache_sound_get(cache_block_index) (DATUM_GET(xbox_sound_cache_globals.cache_sounds, cache_block_index, cache_sound_datum))

/* ---------- types */

struct cache_sound_datum
{
	short identifier;
	bool available;
	bool postprocessed;
	byte software_reference_count;
	byte hardware_reference_count;
	sound_permutation *sound;
};

struct s_xbox_sound_cache_globals
{
	s_data_array *cache_sounds;
	void *base_address;
	lruv_cache *cache;
};

/* ---------- prototypes */

static void *sound_cache_get_sound_base_address(long cache_block_index);
static bool sound_cache_locked_block_proc(long block_index);
static void sound_cache_delete_block_proc(long block_index);
static void sound_cache_protect_sound(sound_permutation *sound, bool read_only);
static void sound_cache_start_loading_sound(sound_permutation *sound);

/* ---------- globals */

bool display_sound_cache_usage = false;
bool debug_sound_cache = false;
status_line sound_cache_lines[k_sound_cache_line_count];
short assertion_count = 0;
bool debug_sound_reference_counts = false;

static s_xbox_sound_cache_globals xbox_sound_cache_globals;

/* ---------- code */

void sound_cache_new(void)
{
	xbox_sound_cache_globals.cache_sounds = data_new("xbox sound", k_sound_cache_maximum_sound_count, sizeof(cache_sound_datum));
	match_assert(THIS_FILE, 79, xbox_sound_cache_globals.cache_sounds);

	xbox_sound_cache_globals.cache = lruv_new(
		"xbox sound cache",
		k_sound_cache_page_count,
		k_sound_cache_page_size_bits,
		k_sound_cache_maximum_sound_count,
		sound_cache_delete_block_proc,
		sound_cache_locked_block_proc,
		NULL);
	match_assert(THIS_FILE, 83, xbox_sound_cache_globals.cache);

	xbox_sound_cache_globals.base_address = _physical_memory_malloc(_memory_stage_game_initialize, "sound cache", k_sound_cache_size, FLAG(_physical_memory_write_combine_bit), THIS_FILE, 85);
	match_assert(THIS_FILE, 86, xbox_sound_cache_globals.base_address);

	status_line_initialize(sound_cache_lines, &debug_sound_cache, NUMBEROF(sound_cache_lines));
}

void sound_cache_delete(void)
{
	data_dispose(xbox_sound_cache_globals.cache_sounds);
	lruv_delete(xbox_sound_cache_globals.cache);
	xbox_sound_cache_globals.base_address = NULL;
}

void sound_cache_open(void)
{
	data_make_valid(xbox_sound_cache_globals.cache_sounds);
}

void sound_cache_flush(void)
{
	c_data_iterator<cache_sound_datum> iterator;

	iterator.begin(xbox_sound_cache_globals.cache_sounds);
	while (iterator.next())
	{
		cache_sound_datum *sound = iterator.get_datum();

		if (sound->software_reference_count == 0 && sound->hardware_reference_count == 0)
		{
			sound_cache_sound_delete(sound->sound);
		}
	}
}

void sound_cache_close(void)
{
	c_data_iterator<cache_sound_datum> sound_iterator;

	sound_iterator.begin(xbox_sound_cache_globals.cache_sounds);
	while (sound_iterator.next())
	{
		cache_sound_datum *sound = sound_iterator.get_datum();

		sound_cache_sound_delete(sound->sound);
	}

	data_make_invalid(xbox_sound_cache_globals.cache_sounds);
}

void sound_cache_idle(void)
{
	lruv_idle(xbox_sound_cache_globals.cache);
	if (assertion_count)
	{
		match_vassert(THIS_FILE, 162, false, "hardware sound reference count failure.");
	}
}

void sound_cache_sound_new(long tag_index, sound_permutation *sound)
{
	match_assert(THIS_FILE, 172, sound->cache_base_address==NULL);

	sound->cache_block_index = NONE;
	sound->cache_base_address = NULL;
	sound->cache_tag_index = tag_index;
}

void sound_cache_sound_delete(sound_permutation *sound)
{
	if (sound->cache_block_index != NONE)
	{
		match_vassert(THIS_FILE, 187, cache_sound_get(sound->cache_block_index)->software_reference_count == 0,
			csprintf(temporary, "tried to delete sound %s(%s) from the cache while it was playing (soft).",
				tag_get_name(cache_sound_get(sound->cache_block_index)->sound->runtime_tag_index),
				cache_sound_get(sound->cache_block_index)->sound->name));
		match_vassert(THIS_FILE, 188, cache_sound_get(sound->cache_block_index)->hardware_reference_count == 0,
			csprintf(temporary, "tried to delete sound %s(%s) from the cache while it was playing (hard).",
				tag_get_name(cache_sound_get(sound->cache_block_index)->sound->runtime_tag_index),
				cache_sound_get(sound->cache_block_index)->sound->name));

		lruv_block_delete(xbox_sound_cache_globals.cache, sound->cache_block_index);
	}

	sound->cache_block_index = NONE;
	sound->cache_base_address = NULL;
}

bool sound_cache_sound_loaded(sound_permutation *sound)
{
	unsigned long cache_entry_flags = _sound_cache_sound_request(sound, 0);

	match_vwarn(THIS_FILE, 204, TEST_BIT(cache_entry_flags, _sound_cache_entry_available_bit) || TEST_BIT(cache_entry_flags, _sound_cache_entry_loading_bit),
		csprintf(temporary, "permutation '%s' has not started loading", sound->name));

	return TEST_BIT(cache_entry_flags, _sound_cache_entry_available_bit);
}

bool sound_cache_sound_add_reference(sound_permutation *sound)
{
	unsigned long cache_entry_flags = _sound_cache_sound_request(sound, FLAG(_sound_cache_request_add_reference_bit));

	match_vwarn(THIS_FILE, 215, TEST_BIT(cache_entry_flags, _sound_cache_entry_available_bit) || TEST_BIT(cache_entry_flags, _sound_cache_entry_loading_bit),
		csprintf(temporary, "permutation '%s' has not started loading", sound->name));

	return TEST_BIT(cache_entry_flags, _sound_cache_entry_added_reference_bit);
}

unsigned long _sound_cache_sound_request(sound_permutation *sound, unsigned long request_flags)
{
	unsigned long return_entry_flags = 0;
	bool block = TEST_BIT(request_flags, _sound_cache_request_block_bit);
	bool load = TEST_BIT(request_flags, _sound_cache_request_load_bit);
	bool reference = TEST_BIT(request_flags, _sound_cache_request_add_reference_bit);

	match_assert(THIS_FILE, 231, load || !block);
	match_assert(THIS_FILE, 233, sound->cache_tag_index!=0);

	if (sound->cache_block_index == NONE && load)
	{
		sound_cache_start_loading_sound(sound);
	}

	if (sound->cache_block_index != NONE)
	{
		cache_sound_datum *cache_sound;

		lruv_block_touch(xbox_sound_cache_globals.cache, sound->cache_block_index);
		cache_sound = cache_sound_get(sound->cache_block_index);

		if (block)
		{
			match_vwarn(THIS_FILE, 253, false, "sound shouldn't block");
			async_yield_until_done_attributed(&cache_sound->available, false, _yield_for_sound_cache);
		}

		if (async_test_completion_flag(&cache_sound->available))
		{
			if (!cache_sound->postprocessed)
			{
				sound_cache_protect_sound(sound, true);
				cache_sound->postprocessed = true;
				cache_sound->software_reference_count = 0;
				cache_sound->hardware_reference_count = 0;
			}

			if (reference)
			{
				if (debug_sound_reference_counts)
				{
					error(_error_silent, "--- request %d %s", cache_sound->software_reference_count, cache_sound->sound->name);
				}

				match_assert(THIS_FILE, 278, cache_sound->software_reference_count<UNSIGNED_CHAR_MAX);
				cache_sound->software_reference_count++;
				SET_FLAG(return_entry_flags, _sound_cache_entry_added_reference_bit, true);
			}

			SET_FLAG(return_entry_flags, _sound_cache_entry_available_bit, true);
		}
	}

	SET_FLAG(
		return_entry_flags,
		_sound_cache_entry_loading_bit,
		!TEST_BIT(return_entry_flags, _sound_cache_entry_available_bit) && sound->cache_block_index != NONE);

	return return_entry_flags;
}

void sound_cache_sound_finished(sound_permutation *sound)
{
	cache_sound_datum *cache_sound = cache_sound_get(sound->cache_block_index);

	if (debug_sound_reference_counts || cache_sound->software_reference_count == 0)
	{
		error(_error_silent, "--- finish %d %s", cache_sound->software_reference_count, cache_sound->sound->name);
	}

	match_assert(THIS_FILE, 312, cache_sound->software_reference_count);
	cache_sound->software_reference_count--;
}

void sound_cache_sound_hardware_lock(sound_permutation *sound)
{
	cache_sound_datum *cache_sound = cache_sound_get(sound->cache_block_index);

	if (cache_sound->hardware_reference_count < UNSIGNED_CHAR_MAX)
	{
		cache_sound->hardware_reference_count++;
	}
	else
	{
		assertion_count++;
	}
}

void sound_cache_sound_hardware_unlock(sound_permutation *sound)
{
	cache_sound_datum *cache_sound = cache_sound_get(sound->cache_block_index);

	if (cache_sound->hardware_reference_count != 0)
	{
		cache_sound->hardware_reference_count--;
	}
	else
	{
		assertion_count++;
	}
}

static bool sound_cache_locked_block_proc(long block_index)
{
	cache_sound_datum *cache_sound = cache_sound_get(block_index);

	return cache_sound->software_reference_count != 0 || cache_sound->hardware_reference_count != 0 || !async_test_completion_flag(&cache_sound->available);
}

static void sound_cache_delete_block_proc(long block_index)
{
	cache_sound_datum *cache_sound = cache_sound_get(block_index);

	match_vassert(THIS_FILE, 371, cache_sound->software_reference_count == 0 && cache_sound->hardware_reference_count == 0,
		csprintf(temporary, "tried to delete sound %s(%s) from the cache while it was playing.",
			tag_get_name(cache_sound->sound->runtime_tag_index),
			cache_sound->sound->name));
	match_assert(THIS_FILE, 374, cache_sound->sound->cache_block_index==block_index);

	cache_sound->sound->cache_block_index = NONE;
	cache_sound->sound->cache_base_address = NULL;
	datum_delete(xbox_sound_cache_globals.cache_sounds, block_index);
}

char const *sound_cache_get_sound_cache_packet_name(char *buffer, long block_index)
{
	cache_sound_datum *cache_sound = cache_sound_get(block_index);

	sprintf(buffer, "%s (%s)", tag_get_name(cache_sound->sound->runtime_tag_index), cache_sound->sound->name);

	return buffer;
}

static void sound_cache_protect_sound(sound_permutation *sound, bool read_only)
{
	if (sound->cache_block_index != NONE)
	{
		unsigned long size = align_address(sound->samples.size, k_sound_cache_page_size_bits);
		void *base_address = sound_cache_get_sound_base_address(sound->cache_block_index);

		XPhysicalProtect(base_address, size, read_only ? PAGE_READONLY : PAGE_READWRITE);
	}
}

static void *sound_cache_get_sound_base_address(long cache_block_index)
{
	return offset_pointer(xbox_sound_cache_globals.base_address, lruv_block_get_address(xbox_sound_cache_globals.cache, cache_block_index));
}

static void sound_cache_start_loading_sound(sound_permutation *sound)
{
	long cache_block_index = lruv_block_new(xbox_sound_cache_globals.cache, sound->samples.size, 0);

	if (cache_block_index != NONE)
	{
		byte *base_address = (byte *)xbox_sound_cache_globals.base_address + lruv_block_get_address(xbox_sound_cache_globals.cache, cache_block_index);
		long new_cache_sound_index = datum_new_at_index(xbox_sound_cache_globals.cache_sounds, cache_block_index);
		cache_sound_datum *cache_sound = cache_sound_get(cache_block_index);

		match_assert(THIS_FILE, 438, new_cache_sound_index==cache_block_index);

		sound->cache_block_index = cache_block_index;
		sound->cache_base_address = base_address;
		cache_sound->sound = sound;
		sound_cache_protect_sound(sound, false);
		cache_file_read(sound->cache_tag_index, sound->samples.stream_position, cache_file_round_up_read_size(sound->samples.size), base_address, &cache_sound->available, _async_priority_sound);
	}
	else
	{
		static unsigned long last_warning_milliseconds = 0;

		if (!profile_active() && system_milliseconds() - last_warning_milliseconds > k_sound_cache_stabbed_interval_milliseconds)
		{
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
			error(_error_silent, "SOUND CACHE BLOWN!!!! (please tell mat, and upload your stabbed.txt)");
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");

			lruv_debug_to_file("d:\\stabbed.txt", sound->name, sound->samples.size, xbox_sound_cache_globals.cache, scenario_debug_to_file, sound_cache_get_sound_cache_packet_name);
			last_warning_milliseconds = system_milliseconds();
		}
	}
}

void sound_cache_debug_render(void)
{
	if (debug_sound_cache)
	{
		unsigned char page_info[k_sound_cache_page_count];

		lruv_cache_get_page_usage(xbox_sound_cache_globals.cache, page_info);

		{
			long page_usage_counts[k_lruv_cache_page_usage_flags_built_in_count] = { 0 };
			unsigned long page_index;

			for (page_index = 0; page_index < NUMBEROF(page_info); page_index++)
			{
				for (long bit = 0; bit < k_lruv_cache_page_usage_flags_built_in_count; bit++)
				{
					if (TEST_BIT(page_info[page_index], bit))
					{
						page_usage_counts[bit]++;
					}
				}
			}

			_snprintf(sound_cache_lines[_sound_cache_line_allocated].text, sizeof(sound_cache_lines[_sound_cache_line_allocated].text), "sound pages allocated: %dkb",
				(page_usage_counts[_lruv_cache_page_usage_allocated_bit] << k_sound_cache_page_size_bits) / 1024);
			_snprintf(sound_cache_lines[_sound_cache_line_used_this_frame].text, sizeof(sound_cache_lines[_sound_cache_line_used_this_frame].text), "sound pages used this frame: %dkb",
				(page_usage_counts[_lruv_cache_page_usage_used_this_frame_bit] << k_sound_cache_page_size_bits) / 1024);
			_snprintf(sound_cache_lines[_sound_cache_line_old].text, sizeof(sound_cache_lines[_sound_cache_line_old].text), "sound pages old: %dkb",
				(page_usage_counts[_lruv_cache_page_usage_old_bit] << k_sound_cache_page_size_bits) / 1024);
			_snprintf(sound_cache_lines[_sound_cache_line_locked].text, sizeof(sound_cache_lines[_sound_cache_line_locked].text), "sound pages locked: %dkb",
				(page_usage_counts[_lruv_cache_page_usage_locked_bit] << k_sound_cache_page_size_bits) / 1024);
		}

		if (display_sound_cache_usage)
		{
			rasterizer_debug_immediate_begin_screenspace();
			{
				long width = render.camera.window_bounds.x1 - render.camera.window_bounds.x0;
				real_rgb_color const *colors[k_lruv_cache_page_usage_flags_built_in_count] =
				{
					global_real_rgb_red,
					global_real_rgb_green,
					global_real_rgb_blue,
					global_real_rgb_yellow
				};
				long page_index;

				for (page_index = 0; page_index < k_sound_cache_page_count; page_index++)
				{
					for (long bit = 0; bit < k_lruv_cache_page_usage_flags_built_in_count; bit++)
					{
						if (TEST_BIT(page_info[page_index], bit))
						{
							long x = render.camera.window_bounds.x0 + page_index % width;
							long y = render.camera.window_bounds.y0 + (bit + page_index / width * k_lruv_cache_page_usage_flags_built_in_count) * k_sound_cache_usage_row_height;
							point2d p[2];

							p[0].x = (short)x;
							p[0].y = (short)y;
							p[1].x = (short)x;
							p[1].y = (short)(y + k_sound_cache_usage_row_height);
							rasterizer_debug_immediate_line_screenspace(&p[0], &p[1], colors[bit], colors[bit]);
						}
					}
				}
			}
			rasterizer_debug_immediate_end_screenspace();
		}
	}
}
