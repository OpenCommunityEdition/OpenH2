/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#include "cache/sound_cache.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#ifdef OPENH2_NATIVE
/* port: use the desktop physical map and shell allocation failure path. */
#include "xbox/physical_memory.h"
#include <new>
#else
#include "cseries/system_headers.h"
#endif
#include "data_mining/data_mining.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\cache\\xbox_sound_cache.cpp"

#ifdef _XBOX
#define SOUND_STABBED_FILE_NAME "d:\\sound_stabbed.txt"
#define STABBED_FILE_NAME "d:\\stabbed.txt"
#else
#define SOUND_STABBED_FILE_NAME "sound_stabbed.txt"
#define STABBED_FILE_NAME "stabbed.txt"
#endif

enum
{
	k_sound_cache_page_size_bits = 14,
	k_sound_cache_page_count = 192,
	k_sound_cache_size = k_sound_cache_page_count << k_sound_cache_page_size_bits,
	k_sound_cache_maximum_sound_count = c_sound_cache_debugger::k_number_of_reference_counts,

	k_sound_cache_buffer_size = 65536,

	k_sound_cache_close_timeout_milliseconds = 5000,
	k_sound_cache_stabbed_interval_milliseconds = 10000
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

#define cache_sound_get(cache_block_index) (DATUM_GET(xbox_sound_cache_globals.cache_sounds, cache_block_index, s_cache_sound_datum))

/* ---------- types */

struct s_cache_sound_datum : s_datum_header
{
	bool available;
	bool postprocessed;
	byte software_reference_count;
	byte hardware_reference_count;
	long owner_tag_index;
	s_sound_permutation_chunk *sound;
};

struct s_xbox_sound_cache_globals
{
	s_data_array *cache_sounds;
	void *base_address;
	s_lruv_cache *cache;
};

/* ---------- prototypes */

static bool sound_cache_locked_block_proc(long block_index);
static void sound_cache_delete_block_proc(long block_index);
static char const *sound_cache_get_sound_cache_packet_name(char *buffer, long buffer_size, long block_index);
static void *sound_cache_get_sound_base_address(long cache_block_index);
static void sound_cache_protect_sound(s_sound_permutation_chunk *sound, bool read_only);
static void sound_cache_start_loading_sound(long tag_index, s_sound_permutation_chunk *sound);
#ifdef TAG_BUILD
void sound_byte_swap_samples(short compression, void *samples, long size);
#endif
static real_rgb_color const *sound_lruv_render_page_usage_callback(long row, unsigned char page_usage);

/* ---------- globals */

bool sound_cache_graph = false;
bool debug_sound_cache = false;
bool debug_sound_stabbed = false;
bool debug_sound_reference_counts = false;
s_status_line sound_cache_lines[k_sound_cache_line_count];

static s_xbox_sound_cache_globals xbox_sound_cache_globals;

/* ---------- code */

void sound_cache_new(void)
{
	xbox_sound_cache_globals.cache_sounds = data_new("xbox sound", k_sound_cache_maximum_sound_count, sizeof(s_cache_sound_datum), 0, THIS_FILE, 93, g_normal_allocation);
	match_assert(THIS_FILE, 94, xbox_sound_cache_globals.cache_sounds);

	xbox_sound_cache_globals.cache = lruv_new(
		"xbox sound cache",
		k_sound_cache_page_count,
		k_sound_cache_page_size_bits,
		k_sound_cache_maximum_sound_count,
		sound_cache_delete_block_proc,
		sound_cache_locked_block_proc,
		NULL,
		THIS_FILE,
		97,
		g_normal_allocation);
	lruv_debug_register(xbox_sound_cache_globals.cache);
	match_assert(THIS_FILE, 98, xbox_sound_cache_globals.cache);
#ifdef OPENH2_NATIVE
	/* port: the shell releases partial caches on allocation failure. */
	if (!xbox_sound_cache_globals.cache_sounds || !xbox_sound_cache_globals.cache)
		throw std::bad_alloc();
#endif
	lruv_set_hole_algorithm(xbox_sound_cache_globals.cache, _lruv_hole_algorithm_blend);

#ifdef _XBOX
	xbox_sound_cache_globals.base_address = _physical_memory_malloc(_memory_stage_game_initialize, "sound cache", k_sound_cache_size, 0, THIS_FILE, 102);
#else
	xbox_sound_cache_globals.base_address = VirtualAlloc(NULL, k_sound_cache_size, MEM_COMMIT, PAGE_READWRITE);
#endif
	match_assert(THIS_FILE, 106, xbox_sound_cache_globals.base_address);

#ifdef OPENH2_NATIVE
	/* port: Shipping keeps the allocation writable and skips Profile status lines. */
	if (!xbox_sound_cache_globals.base_address)
		throw std::bad_alloc();
#else
	status_lines_initialize(sound_cache_lines, &debug_sound_cache, NUMBEROF(sound_cache_lines));

#ifdef _XBOX
	XPhysicalProtect(xbox_sound_cache_globals.base_address, k_sound_cache_size, PAGE_READONLY);
#endif
#endif
}

void sound_cache_delete(void)
{
#ifdef OPENH2_NATIVE
	/* port: release partial allocations and retire the native physical memory entry. */
	if (xbox_sound_cache_globals.cache_sounds)
		data_dispose(xbox_sound_cache_globals.cache_sounds, THIS_FILE, 122);
	if (xbox_sound_cache_globals.cache)
		lruv_delete(xbox_sound_cache_globals.cache, THIS_FILE, 123);
	if (xbox_sound_cache_globals.base_address)
		physical_memory_free(xbox_sound_cache_globals.base_address);
	xbox_sound_cache_globals = {};
#else
	data_dispose(xbox_sound_cache_globals.cache_sounds, THIS_FILE, 122);
	lruv_delete(xbox_sound_cache_globals.cache, THIS_FILE, 123);
	lruv_debug_unregister(xbox_sound_cache_globals.cache);
	xbox_sound_cache_globals.base_address = NULL;
#endif
}

void sound_cache_open(void)
{
	data_make_valid(xbox_sound_cache_globals.cache_sounds);
}

void sound_cache_flush(void)
{
	c_data_iterator<s_cache_sound_datum> sound_iterator;

	sound_iterator.begin(xbox_sound_cache_globals.cache_sounds);
	while (sound_iterator.next())
	{
		s_cache_sound_datum *sound = sound_iterator.get_datum();

		if (!sound_cache_locked_block_proc(sound_iterator.get_index()))
		{
			sound_cache_sound_delete(sound->sound);
		}
	}
}

void sound_cache_close(void)
{
	unsigned long start_msec = system_milliseconds();
	c_data_iterator<s_cache_sound_datum> sound_iterator;

	sound_iterator.begin(xbox_sound_cache_globals.cache_sounds);
	while (sound_iterator.next())
	{
		s_cache_sound_datum *sound = sound_iterator.get_datum();

		match_assert(THIS_FILE, 170, sound->software_reference_count==0);

		while (sound_cache_locked_block_proc(sound_iterator.get_index()))
		{
			async_idle();

			if (system_milliseconds() - start_msec >= k_sound_cache_close_timeout_milliseconds)
			{
#ifdef DEBUG
				long datum_index = sound_iterator.get_index();
				char packet_name[256];

				error(
					_error_log,
					"sound_cache_close stalled trying to delete sound 0x%x\n\t%s\n\tavailable: %d\n\tpostprocessed: %d\n\tsoftware_reference_count: %d\n\thardware_reference_count: %d\n",
					datum_index,
					sound_cache_get_sound_cache_packet_name(packet_name, sizeof(packet_name), datum_index),
					sound->available,
					sound->postprocessed,
					sound->software_reference_count,
					sound->hardware_reference_count);
				match_vassert(THIS_FILE, 195, false, "sound cache spin lock on close (see previous error)");
#endif
				break;
			}
		}

		sound_cache_sound_delete(sound->sound);
	}

	data_make_invalid(xbox_sound_cache_globals.cache_sounds);
}

void sound_cache_idle(void)
{
	lruv_idle(xbox_sound_cache_globals.cache);
}

#ifdef TAG_BUILD
void sound_cache_sound_new(long tag_index, s_sound_permutation_chunk *sound, bool (*write_proc)(void *user_data, void *samples, long sample_size, s_sound_permutation_chunk *sound), void *user_data)
{
	byte sound_buffer[k_sound_cache_buffer_size];

	sound->cache_block_index = NONE;

	if (write_proc)
	{
		bool success = false;

		match_assert(THIS_FILE, 231, sizeof(sound_buffer)>=cache_file_round_up_read_size(sound->get_sample_size()));

		if (tag_file_read(sound->file_offset, cache_file_round_up_read_size(sound->get_sample_size()), false, sound_buffer))
		{
			sound_definition const *definition = (sound_definition const *)tag_get(SOUND_DEFINITION_TAG, tag_index);

			sound_byte_swap_samples((e_sound_compression)definition->compression, sound_buffer, sound->get_sample_size());
			success = write_proc(user_data, sound_buffer, sound->get_sample_size(), sound);
		}

		if (!success)
		{
			error(_error_silent, "### WARNING: couldn't cache sound chunk from '%s'", tag_get_name(tag_index));
		}
	}
}
#endif

void sound_cache_sound_delete(s_sound_permutation_chunk *sound)
{
	if (sound->cache_block_index != NONE)
	{
		match_vassert(THIS_FILE, 262, cache_sound_get(sound->cache_block_index)->software_reference_count == 0,
			csnzprintf(temporary, sizeof(temporary), "tried to delete sound %s(%s) from the cache while it was playing (soft).",
				tag_get_name(cache_sound_get(sound->cache_block_index)->owner_tag_index),
				sound_permutation_chunk_get_debug_name(sound)));
		match_vassert(THIS_FILE, 263, cache_sound_get(sound->cache_block_index)->hardware_reference_count == 0,
			csnzprintf(temporary, sizeof(temporary), "tried to delete sound %s(%s) from the cache while it was playing (hard).",
				tag_get_name(cache_sound_get(sound->cache_block_index)->owner_tag_index),
				sound_permutation_chunk_get_debug_name(sound)));

		lruv_block_delete(xbox_sound_cache_globals.cache, sound->cache_block_index);
	}

	match_assert(THIS_FILE, 267, sound->cache_block_index == NONE);
}

bool sound_cache_sound_loaded(s_sound_permutation_chunk *sound)
{
	unsigned long cache_entry_flags = _sound_cache_sound_request(NONE, sound, 0);

	return TEST_BIT(cache_entry_flags, _sound_cache_entry_available_bit);
}

bool sound_cache_sound_add_reference(s_sound_permutation_chunk *sound)
{
	unsigned long cache_entry_flags = _sound_cache_sound_request(NONE, sound, FLAG(_sound_cache_request_add_reference_bit));

	return TEST_BIT(cache_entry_flags, _sound_cache_entry_added_reference_bit);
}

long sound_cache_sound_get_owner_tag_index(s_sound_permutation_chunk *sound)
{
	long owner_tag_index = NONE;

	if (sound->cache_block_index != NONE)
	{
		s_cache_sound_datum const *cache_sound = cache_sound_get(sound->cache_block_index);

		owner_tag_index = cache_sound->owner_tag_index;
	}

	return owner_tag_index;
}

unsigned long _sound_cache_sound_request(long tag_index, s_sound_permutation_chunk *sound, unsigned long request_flags)
{
	unsigned long return_entry_flags = 0;
	bool block = TEST_BIT(request_flags, _sound_cache_request_block_bit);
	bool load = TEST_BIT(request_flags, _sound_cache_request_load_bit);
	bool reference = TEST_BIT(request_flags, _sound_cache_request_add_reference_bit);

	match_assert(THIS_FILE, 320, load || !block);
	match_assert(THIS_FILE, 322, sound->cache_block_index!=0);
	match_assert(THIS_FILE, 323, tag_index!=NONE || sound->cache_block_index!=NONE);

	if (sound->cache_block_index == NONE && tag_index != NONE && load)
	{
		sound_cache_start_loading_sound(tag_index, sound);
	}

	if (sound->cache_block_index != NONE)
	{
		s_cache_sound_datum *cache_sound;

		lruv_block_touch(xbox_sound_cache_globals.cache, sound->cache_block_index);
		cache_sound = cache_sound_get(sound->cache_block_index);

		if (block)
		{
			match_vwarn(THIS_FILE, 342, false, "sound shouldn't block");
			async_yield_until_done_attributed(&cache_sound->available, false, _yield_for_sound_cache);
		}

		if (async_test_completion_flag(&cache_sound->available))
		{
			if (!cache_sound->postprocessed)
			{
#ifdef TAG_BUILD
				sound_definition const *definition = (sound_definition const *)tag_get(SOUND_DEFINITION_TAG, cache_sound->owner_tag_index);

				sound_byte_swap_samples((e_sound_compression)definition->compression, sound_cache_get_sound_base_address(sound->cache_block_index), sound->get_sample_size());
#endif
				sound_cache_protect_sound(sound, true);
				cache_sound->postprocessed = true;
			}

			SET_BIT(return_entry_flags, _sound_cache_entry_available_bit, true);
		}

		if (reference)
		{
			if (debug_sound_reference_counts)
			{
				error(_error_silent, "--- request %d %s", cache_sound->software_reference_count, sound_permutation_chunk_get_debug_name(sound));
			}

			match_assert(THIS_FILE, 375, cache_sound->software_reference_count<UNSIGNED_CHAR_MAX);
			cache_sound->software_reference_count++;
			SET_BIT(return_entry_flags, _sound_cache_entry_added_reference_bit, true);
		}
	}

	SET_BIT(
		return_entry_flags,
		_sound_cache_entry_loading_bit,
		!TEST_BIT(return_entry_flags, _sound_cache_entry_available_bit) && sound->cache_block_index != NONE);

	return return_entry_flags;
}

void sound_cache_sound_finished(s_sound_permutation_chunk *sound)
{
	s_cache_sound_datum *cache_sound = cache_sound_get(sound->cache_block_index);

	if (debug_sound_reference_counts || cache_sound->software_reference_count == 0)
	{
		error(_error_silent, "--- finish %d %s", cache_sound->software_reference_count, sound_permutation_chunk_get_debug_name(sound));
	}

	match_assert(THIS_FILE, 405, cache_sound->software_reference_count);
	cache_sound->software_reference_count--;
}

void *sound_cache_sound_hardware_lock(s_sound_permutation_chunk *sound)
{
	s_cache_sound_datum *cache_sound = cache_sound_get(sound->cache_block_index);

	if (cache_sound->hardware_reference_count < UNSIGNED_CHAR_MAX)
	{
		cache_sound->hardware_reference_count++;
	}
	else
	{
		match_vassert(THIS_FILE, 429, false, "hardware sound reference count failure.");
	}

	return sound_cache_get_sound_base_address(sound->cache_block_index);
}

void sound_cache_sound_hardware_unlock(s_sound_permutation_chunk *sound)
{
	s_cache_sound_datum *cache_sound = cache_sound_get(sound->cache_block_index);

	if (cache_sound->hardware_reference_count != 0)
	{
		cache_sound->hardware_reference_count--;
	}
	else
	{
		match_vassert(THIS_FILE, 446, false, "hardware sound reference count failure.");
	}
}

static bool sound_cache_locked_block_proc(long block_index)
{
	s_cache_sound_datum *cache_sound = cache_sound_get(block_index);
	bool locked = cache_sound->software_reference_count != 0 || cache_sound->hardware_reference_count != 0;

	if (!locked && !async_test_completion_flag(&cache_sound->available))
	{
		locked = true;
	}

	return locked;
}

static void sound_cache_delete_block_proc(long block_index)
{
	s_cache_sound_datum *cache_sound = cache_sound_get(block_index);

	match_vassert(THIS_FILE, 490, cache_sound->software_reference_count == 0 && cache_sound->hardware_reference_count == 0,
		csnzprintf(temporary, sizeof(temporary), "tried to delete sound %s(%s) from the cache while it was playing.",
			tag_get_name(cache_sound->owner_tag_index),
			sound_permutation_chunk_get_debug_name(cache_sound->sound)));
	match_assert(THIS_FILE, 493, cache_sound->sound->cache_block_index==block_index);

	cache_sound->sound->cache_block_index = NONE;
	datum_delete(xbox_sound_cache_globals.cache_sounds, block_index);
}

static char const *sound_cache_get_sound_cache_packet_name(char *buffer, long buffer_size, long block_index)
{
	s_cache_sound_datum *cache_sound = cache_sound_get(block_index);

	return csnzprintf(
		buffer,
		buffer_size,
		"%s (%s:%d)",
		tag_get_name(cache_sound->owner_tag_index),
		sound_permutation_chunk_get_debug_name(cache_sound->sound),
		sound_permutation_chunk_get_debug_index(cache_sound->sound));
}

#ifdef TAG_BUILD
/* blam.exe has this function here. Nothing calls it and no map names it: name and parameters are unknown. */
bool sound_cache_unknown0(void)
{
	return false;
}
#endif

static void *sound_cache_get_sound_base_address(long cache_block_index)
{
	return offset_pointer(xbox_sound_cache_globals.base_address, lruv_block_get_address(xbox_sound_cache_globals.cache, cache_block_index));
}

static void sound_cache_protect_sound(s_sound_permutation_chunk *sound, bool read_only)
{
#ifdef _XBOX
	if (sound->cache_block_index != NONE)
	{
		unsigned long size = align_address(sound->get_sample_size(), k_sound_cache_page_size_bits);
		void *base_address = sound_cache_get_sound_base_address(sound->cache_block_index);

		XPhysicalProtect(base_address, size, read_only ? PAGE_READONLY : PAGE_READWRITE);
	}
#endif
}

static void sound_cache_start_loading_sound(long tag_index, s_sound_permutation_chunk *sound)
{
	long cache_block_index = lruv_block_new(xbox_sound_cache_globals.cache, sound->get_sample_size(), 0);

	if (cache_block_index != NONE)
	{
		byte *base_address = (byte *)xbox_sound_cache_globals.base_address + lruv_block_get_address(xbox_sound_cache_globals.cache, cache_block_index);
		long new_cache_sound_index = datum_new_at_index(xbox_sound_cache_globals.cache_sounds, cache_block_index);
		s_cache_sound_datum *cache_sound = cache_sound_get(cache_block_index);

		match_assert(THIS_FILE, 575, new_cache_sound_index==cache_block_index);

		sound->cache_block_index = cache_block_index;
		cache_sound->owner_tag_index = tag_index;
		cache_sound->sound = sound;
		sound_cache_protect_sound(sound, false);
		cache_sound->software_reference_count = 0;
		cache_sound->hardware_reference_count = 0;
		cache_sound->postprocessed = false;

		cache_file_read(
			tag_index,
			sound->file_offset,
			cache_file_round_up_read_size(sound->get_sample_size()),
			base_address,
			&cache_sound->available,
			_async_category_cache_file_sound,
			_async_priority_sound);
	}
#ifndef OPENH2_NATIVE
	/* port: Shipping returns on allocation failure without the Profile dump or upload. */
	else
	{
		static unsigned long last_warning_milliseconds = 0;

		if (debug_sound_stabbed
			&& !profile_active()
			&& system_milliseconds() - last_warning_milliseconds > k_sound_cache_stabbed_interval_milliseconds)
		{
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
			error(_error_silent, "SOUND CACHE BLOWN!!!! (upload your sound_stabbed.txt)");
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");

			lruv_debug_to_file(
				SOUND_STABBED_FILE_NAME,
				sound_permutation_chunk_get_debug_name(sound),
				sound->get_sample_size(),
				xbox_sound_cache_globals.cache,
				scenario_debug_to_file,
				sound_cache_get_sound_cache_packet_name);
			last_warning_milliseconds = system_milliseconds();

			if (data_mine_tracking_event(_event_file_upload))
			{
				/* not the name of the file that was written above */
				data_mine_upload_file(sound_permutation_chunk_get_debug_name(sound), STABBED_FILE_NAME);
			}
		}
	}
#endif
}

void sound_cache_debug_render(void)
{
	if (sound_cache_graph)
	{
		lruv_render_page_usage(
			xbox_sound_cache_globals.cache,
			"sound cache:",
			sound_lruv_render_page_usage_callback,
			k_lruv_cache_page_usage_flags_built_in_count,
			200);
	}

	if (debug_sound_cache)
	{
		long page_count = lruv_get_page_count(xbox_sound_cache_globals.cache);
		unsigned char page_info[k_sound_cache_page_count];

		lruv_cache_get_page_usage(xbox_sound_cache_globals.cache, page_info);

		{
			long page_usage_counts[k_lruv_cache_page_usage_flags_built_in_count] = { 0 };
			long page_index;
			long bit;

			for (page_index = 0; page_index < page_count; page_index++)
			{
				for (bit = 0; bit < k_lruv_cache_page_usage_flags_built_in_count; bit++)
				{
					if (TEST_BIT(page_info[page_index], bit))
					{
						page_usage_counts[bit]++;
					}
				}
			}

			sound_cache_lines[_sound_cache_line_allocated].text.print("sound pages allocated: %dkb",
				(page_usage_counts[_lruv_cache_page_usage_allocated_bit] << k_sound_cache_page_size_bits) / 1024);
			sound_cache_lines[_sound_cache_line_used_this_frame].text.print("sound pages used this frame: %dkb",
				(page_usage_counts[_lruv_cache_page_usage_used_this_frame_bit] << k_sound_cache_page_size_bits) / 1024);
			sound_cache_lines[_sound_cache_line_old].text.print("sound pages old: %dkb",
				(page_usage_counts[_lruv_cache_page_usage_old_bit] << k_sound_cache_page_size_bits) / 1024);
			sound_cache_lines[_sound_cache_line_locked].text.print("sound pages locked: %dkb",
				(page_usage_counts[_lruv_cache_page_usage_locked_bit] << k_sound_cache_page_size_bits) / 1024);
		}
	}
}

static real_rgb_color const *sound_lruv_render_page_usage_callback(long row, unsigned char page_usage)
{
	real_rgb_color const *color = NULL;
	real_rgb_color const *colors[k_lruv_cache_page_usage_flags_built_in_count];

	colors[_lruv_cache_page_usage_allocated_bit] = global_real_rgb_red;
	colors[_lruv_cache_page_usage_used_this_frame_bit] = global_real_rgb_green;
	colors[_lruv_cache_page_usage_old_bit] = global_real_rgb_blue;
	colors[_lruv_cache_page_usage_locked_bit] = global_real_rgb_yellow;

	if (TEST_BIT(page_usage, row))
	{
		color = colors[row];
	}

	return color;
}

c_sound_cache_debugger::c_sound_cache_debugger()
{
	csmemset(m_software_reference_counts, 0, sizeof(m_software_reference_counts));
	csmemset(m_hardware_reference_counts, 0, sizeof(m_hardware_reference_counts));
	m_referenced_sound_bit_vector.clear();
}

void c_sound_cache_debugger::add_reference(s_sound_permutation_chunk *permutation)
{
	match_assert(THIS_FILE, 722, permutation);
	match_assert(THIS_FILE, 723, permutation->cache_block_index);
	match_assert(THIS_FILE, 724, m_software_reference_counts[DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index)]<UNSIGNED_CHAR_MAX);

	m_software_reference_counts[DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index)] += 1;
	m_referenced_sound_bit_vector.set(DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index), true);
}

void c_sound_cache_debugger::lock_sound(s_sound_permutation_chunk *permutation)
{
	match_assert(THIS_FILE, 733, permutation);
	match_assert(THIS_FILE, 734, permutation->cache_block_index);
	match_assert(THIS_FILE, 735, m_hardware_reference_counts[DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index)]<UNSIGNED_CHAR_MAX);

	m_hardware_reference_counts[DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index)] += 1;
	m_referenced_sound_bit_vector.set(DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index), true);
}

void c_sound_cache_debugger::verify()
{
	if (xbox_sound_cache_globals.cache_sounds->valid)
	{
		c_data_iterator<s_cache_sound_datum> sound_iterator;

		sound_iterator.begin(xbox_sound_cache_globals.cache_sounds);

		c_static_flags<k_number_of_reference_counts> actual_sound_bit_vector;

		actual_sound_bit_vector.clear();
		while (sound_iterator.next())
		{
			long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(sound_iterator.get_index());
			s_cache_sound_datum const *sound = sound_iterator.get_datum();

			actual_sound_bit_vector.set(absolute_index, true);
			if (m_referenced_sound_bit_vector.test(absolute_index))
			{
				match_assert(THIS_FILE, 761, sound->software_reference_count==m_software_reference_counts[absolute_index]);
				match_assert(THIS_FILE, 762, sound->hardware_reference_count==m_hardware_reference_counts[absolute_index]);
			}
			else
			{
				match_assert(THIS_FILE, 766, sound->software_reference_count==0);
				match_assert(THIS_FILE, 767, sound->hardware_reference_count==0);
			}
		}

		for (long sound_index = 0; sound_index < k_number_of_reference_counts; sound_index++)
		{
			match_assert(THIS_FILE, 775, !m_referenced_sound_bit_vector.test(sound_index) || actual_sound_bit_vector.test(sound_index)==m_referenced_sound_bit_vector.test(sound_index));
		}
	}
}
