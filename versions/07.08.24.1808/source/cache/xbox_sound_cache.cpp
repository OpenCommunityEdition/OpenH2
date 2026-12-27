/* ---------- headers */

#include "cseries/cseries.h"

/* first: the winsock2.h in it does not like a windows.h before it */
#include "cseries/system_headers.h"

#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#include "cache/sound_cache.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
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

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "..\\cache\\xbox_sound_cache.cpp"

#ifdef _XBOX
#define SOUND_STABBED_FILE_NAME "d:\\sound_stabbed.txt"
#else
#define SOUND_STABBED_FILE_NAME "sound_stabbed.txt"
#endif

enum
{
	k_sound_cache_page_size_bits = 13,
	k_sound_cache_page_count = 0x4000,
	k_sound_cache_size = k_sound_cache_page_count << k_sound_cache_page_size_bits,
	k_sound_cache_maximum_sound_count = 2048,

	k_sound_cache_buffer_size = 65536,
	k_max_adpcm_chunk_size = 0x24000,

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

/* The assertions call a pointer to it ear_candy_task. */
struct s_sound_ear_candy_task
{
	long cache_block_index;
	long encoding;
	long sample_bytes;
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
static void sound_cache_start_loading_sound(long tag_index, s_sound_permutation_chunk *sound, unsigned long request_flags);
static e_async_completion sound_cache_ear_candy_callback(s_async_task *task);
#ifdef TAG_BUILD
void sound_byte_swap_samples(short compression, void *samples, long size);
#endif
long xbox_adpcm_decompress(void const *compressed_data, long compressed_size, void *samples, long *samples_size, long channel_count);
static real_rgb_color const *sound_lruv_render_page_usage_callback(long row, unsigned char page_usage);

/* ---------- globals */

extern bool debug_memory_display_lines;
extern s_status_line debug_memory_lines[9];

bool sound_cache_graph = false;
bool debug_sound_cache = false;
bool debug_sound_stabbed = false;
bool debug_sound_reference_counts = false;
s_status_line sound_cache_lines[k_sound_cache_line_count];

static s_xbox_sound_cache_globals xbox_sound_cache_globals;

/* ---------- code */

void sound_cache_new(void)
{
	xbox_sound_cache_globals.cache_sounds = data_new("xbox sound", k_sound_cache_maximum_sound_count, sizeof(s_cache_sound_datum), 0, THIS_FILE, 111, g_normal_allocation);
	match_assert(THIS_FILE, 112, xbox_sound_cache_globals.cache_sounds);

	xbox_sound_cache_globals.cache = lruv_new(
		"xbox sound cache",
		k_sound_cache_page_count,
		k_sound_cache_page_size_bits,
		k_sound_cache_maximum_sound_count,
		sound_cache_delete_block_proc,
		sound_cache_locked_block_proc,
		NULL,
		THIS_FILE,
		115,
		g_normal_allocation);
	lruv_debug_register(xbox_sound_cache_globals.cache);
	match_assert(THIS_FILE, 116, xbox_sound_cache_globals.cache);
	lruv_set_hole_algorithm(xbox_sound_cache_globals.cache, _lruv_hole_algorithm_blend);

	xbox_sound_cache_globals.base_address = VirtualAlloc(NULL, k_sound_cache_size, MEM_COMMIT, PAGE_READWRITE);
	match_malloc_assert(THIS_FILE, 120, xbox_sound_cache_globals.base_address);

	status_lines_initialize(sound_cache_lines, &debug_sound_cache, NUMBEROF(sound_cache_lines));
}

void sound_cache_delete(void)
{
	data_dispose(xbox_sound_cache_globals.cache_sounds, THIS_FILE, 132);
	lruv_delete(xbox_sound_cache_globals.cache, THIS_FILE, 133);
	lruv_debug_unregister(xbox_sound_cache_globals.cache);
	xbox_sound_cache_globals.base_address = NULL;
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
	c_data_iterator<s_cache_sound_datum> sound_iterator;
	unsigned long start_msec = system_milliseconds();

	sound_iterator.begin(xbox_sound_cache_globals.cache_sounds);
	while (sound_iterator.next())
	{
		s_cache_sound_datum *sound = sound_iterator.get_datum();

		while (sound_cache_locked_block_proc(sound_iterator.get_index()))
		{
			async_idle();

			if (system_milliseconds() - start_msec >= k_sound_cache_close_timeout_milliseconds)
			{
#ifdef DEBUG
				long datum_index = sound_iterator.get_index();
				char packet_name[256];

#ifdef TAG_BUILD
				error(
					_error_log,
#ifdef TAG_BUILD
					c_string_resource(2630).c_str(),
#else
					"sound_cache_close stalled trying to delete sound 0x%x\n\t%s\n\tavailable: %d\n\tpostprocessed: %d\n\tsoftware_reference_count: %d\n\thardware_reference_count: %d\n",
#endif
					datum_index,
					sound_cache_get_sound_cache_packet_name(packet_name, sizeof(packet_name), datum_index),
					sound->available,
					sound->postprocessed,
					sound->software_reference_count,
					sound->hardware_reference_count);
#else
				error(
					_error_log,
					"sound_cache_close stalled trying to delete sound 0x%x\n\t%s\n\tavailable: %d\n\tpostprocessed: %d\n\tsoftware_reference_count: %d\n\thardware_reference_count: %d\n",
					datum_index,
					sound_cache_get_sound_cache_packet_name(packet_name, sizeof(packet_name), datum_index),
					sound->available,
					sound->postprocessed,
					sound->software_reference_count,
					sound->hardware_reference_count);
#endif
				match_vassert(THIS_FILE, 216, false, "sound cache spin lock on close (see previous error)");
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

	if (debug_memory_display_lines)
	{
		long total_size = lruv_get_page_count(xbox_sound_cache_globals.cache) << k_sound_cache_page_size_bits;

		debug_memory_lines[7].text.print("total sound size:  %.1f megs", (real)total_size / MEG);
	}
}

#ifdef TAG_BUILD
void sound_cache_sound_new(long tag_index, s_sound_permutation_chunk *sound, bool (*write_proc)(void *user_data, void *samples, long sample_size, s_sound_permutation_chunk *sound), void *user_data)
{
	byte sound_buffer[k_sound_cache_buffer_size];

	sound->cache_block_index = NONE;

	if (write_proc)
	{
		match_assert(THIS_FILE, 260, sizeof(sound_buffer)>=cache_file_round_up_read_size(sound->get_sample_size()));

		bool success = false;

		if (tag_file_read(sound->file_offset, cache_file_round_up_read_size(sound->get_sample_size()), false, sound_buffer))
		{
			sound_definition const *definition = (sound_definition const *)tag_get(SOUND_DEFINITION_TAG, tag_index);

			sound_byte_swap_samples((e_sound_compression)definition->compression, sound_buffer, sound->get_sample_size());
			success = write_proc(user_data, sound_buffer, sound->get_sample_size(), sound);
		}

		if (!success)
		{
			error(_error_silent, c_string_resource(2631).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
		}
	}
}
#endif

void sound_cache_sound_delete(s_sound_permutation_chunk *sound)
{
	if (sound->cache_block_index != NONE)
	{
		match_vassert(THIS_FILE, 296, cache_sound_get(sound->cache_block_index)->hardware_reference_count == 0,
			csnzprintf(temporary, sizeof(temporary), "tried to delete sound %s(%s) from the cache while it was playing (hard).",
				tag_get_name(cache_sound_get(sound->cache_block_index)->owner_tag_index),
				sound_permutation_chunk_get_debug_name(sound)));

		lruv_block_delete(xbox_sound_cache_globals.cache, sound->cache_block_index);
	}

	match_assert(THIS_FILE, 300, sound->cache_block_index == NONE);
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
	bool load = TEST_BIT(request_flags, _sound_cache_request_load_bit) || TEST_BIT(request_flags, _sound_cache_request_predict_bit);
	bool reference = TEST_BIT(request_flags, _sound_cache_request_add_reference_bit);

	match_assert(THIS_FILE, 353, load || !block);
	match_assert(THIS_FILE, 355, sound);
	match_assert(THIS_FILE, 357, sound->cache_block_index!=0);
	match_assert(THIS_FILE, 358, tag_index!=NONE || sound->cache_block_index!=NONE);

	if (sound->cache_block_index == NONE && tag_index != NONE && load)
	{
		sound_cache_start_loading_sound(tag_index, sound, request_flags);
	}

	if (sound->cache_block_index != NONE)
	{
		s_cache_sound_datum *cache_sound;

		lruv_block_touch(xbox_sound_cache_globals.cache, sound->cache_block_index);
		cache_sound = cache_sound_get(sound->cache_block_index);

		if (block)
		{
			match_vwarn(THIS_FILE, 377, false, "sound shouldn't block");
			async_yield_until_done_attributed(&cache_sound->available, false, _yield_for_sound_cache);
		}

		if (async_test_completion_flag(&cache_sound->available))
		{
#ifdef TAG_BUILD
			if (!cache_sound->postprocessed)
			{
				sound_definition const *definition = (sound_definition const *)tag_get(SOUND_DEFINITION_TAG, cache_sound->owner_tag_index);

				sound_byte_swap_samples((e_sound_compression)definition->compression, sound_cache_get_sound_base_address(sound->cache_block_index), sound->get_sample_size());

				if (definition->encoding != _sound_encoding_codec)
				{
					long channel_count = definition->encoding == _sound_encoding_mono ? 1 : 2;
					void *samples = sound_cache_get_sound_base_address(sound->cache_block_index);
					byte adpcm[k_max_adpcm_chunk_size];
					unsigned long adpcm_size = MIN(sound->get_sample_size(), sizeof(adpcm));
					unsigned long pcm_size;
					long result;

					csmemcpy(adpcm, samples, adpcm_size);
					pcm_size = xbox_adpcm_get_decompressed_size(sound->get_sample_size());
					result = xbox_adpcm_decompress(adpcm, adpcm_size, samples, (long *)&pcm_size, channel_count);
					match_assert(THIS_FILE, 408, result==0);
					match_vassert(THIS_FILE, 409, pcm_size==xbox_adpcm_get_decompressed_size(sound->get_sample_size()), "pcm_size==(DWORD)(pcm_size_from_adpcm_size(sound->get_sample_size()))");
				}

				cache_sound->postprocessed = true;
			}

#endif
			SET_BIT(return_entry_flags, _sound_cache_entry_available_bit, true);
		}

		if (reference)
		{
			if (debug_sound_reference_counts)
			{
#ifdef TAG_BUILD
				error(_error_silent, c_string_resource(2632).c_str(), cache_sound->software_reference_count, c_string_converter(sound_permutation_chunk_get_debug_name(sound)).get_wide());
#else
				error(_error_silent, "--- request %d %s", cache_sound->software_reference_count, sound_permutation_chunk_get_debug_name(sound));
#endif
			}

			match_assert(THIS_FILE, 433, cache_sound->software_reference_count<UNSIGNED_CHAR_MAX);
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

/* an assertion calls it pcm_size_from_adpcm_size: 36 bytes hold 64 samples */
long xbox_adpcm_get_decompressed_size(long size)
{
	return size / 36 * 128;
}

void sound_cache_sound_finished(s_sound_permutation_chunk *sound)
{
	s_cache_sound_datum *cache_sound = cache_sound_get(sound->cache_block_index);

	if (debug_sound_reference_counts || cache_sound->software_reference_count == 0)
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2633).c_str(), cache_sound->software_reference_count, c_string_converter(sound_permutation_chunk_get_debug_name(sound)).get_wide());
#else
		error(_error_silent, "--- finish %d %s", cache_sound->software_reference_count, sound_permutation_chunk_get_debug_name(sound));
#endif
	}

	match_assert(THIS_FILE, 467, cache_sound->software_reference_count);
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
		match_vassert(THIS_FILE, 491, false, "hardware sound reference count failure.");
	}

	void *base_address = sound_cache_get_sound_base_address(sound->cache_block_index);

#ifndef TAG_BUILD
	sound_definition const *definition = (sound_definition const *)tag_get(SOUND_DEFINITION_TAG, cache_sound->owner_tag_index);

	if (definition->encoding != _sound_encoding_codec && !cache_sound->postprocessed)
	{
		byte adpcm[k_max_adpcm_chunk_size];
		long sample_bytes = sound->get_sample_size();
		long channels;
		unsigned long adpcm_size;
		unsigned long pcm_size;
		long result;

		match_assert(THIS_FILE, 501, sample_bytes<k_max_adpcm_chunk_size);
		channels = definition->encoding == _sound_encoding_mono ? 1 : 2;
		match_assert(THIS_FILE, 503, sample_bytes%(channels*36)==0);

		adpcm_size = MIN(sample_bytes, sizeof(adpcm));
		csmemcpy(adpcm, base_address, adpcm_size);
		pcm_size = xbox_adpcm_get_decompressed_size(sample_bytes);
		result = xbox_adpcm_decompress(adpcm, adpcm_size, base_address, (long *)&pcm_size, channels);
		match_assert(THIS_FILE, 516, result==0);
		match_vassert(THIS_FILE, 517, pcm_size==xbox_adpcm_get_decompressed_size(sample_bytes), "pcm_size==(DWORD)(pcm_size_from_adpcm_size(sample_bytes))");
		cache_sound->postprocessed = true;
	}

#endif
	return base_address;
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
		match_vassert(THIS_FILE, 536, false, "hardware sound reference count failure.");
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

	match_assert(THIS_FILE, 576, cache_sound->sound->cache_block_index==block_index);

	cache_sound->sound->cache_block_index = NONE;
	datum_delete(xbox_sound_cache_globals.cache_sounds, block_index);
}

static char const *sound_cache_get_sound_cache_packet_name(char *buffer, long buffer_size, long block_index)
{
	s_cache_sound_datum *cache_sound = cache_sound_get(block_index);

	return csnzprintf(
		buffer,
		buffer_size,
		"%s",
		tag_get_name(cache_sound->owner_tag_index));
}

static void *sound_cache_get_sound_base_address(long cache_block_index)
{
	return offset_pointer(xbox_sound_cache_globals.base_address, lruv_block_get_address(xbox_sound_cache_globals.cache, cache_block_index));
}

static void sound_cache_start_loading_sound(long tag_index, s_sound_permutation_chunk *sound, unsigned long request_flags)
{
	long size;
	sound_definition const *definition = (sound_definition const *)tag_get(SOUND_DEFINITION_TAG, tag_index);
	long cache_block_index;

	if (definition->encoding == _sound_encoding_codec)
	{
		size = sound->get_sample_size();
	}
	else
	{
		size = sound->get_decompressed_size();
	}

	cache_block_index = lruv_block_new(xbox_sound_cache_globals.cache, size, 0);

	if (cache_block_index != NONE)
	{
		byte *base_address = (byte *)xbox_sound_cache_globals.base_address + lruv_block_get_address(xbox_sound_cache_globals.cache, cache_block_index);
		long new_cache_sound_index = datum_new_at_index(xbox_sound_cache_globals.cache_sounds, cache_block_index);
		s_cache_sound_datum *cache_sound = cache_sound_get(cache_block_index);
		s_sound_ear_candy_task task;

		match_assert(THIS_FILE, 648, new_cache_sound_index==cache_block_index);

		sound->cache_block_index = cache_block_index;
		cache_sound->owner_tag_index = tag_index;
		cache_sound->sound = sound;
		cache_sound->software_reference_count = 0;
		cache_sound->hardware_reference_count = 0;
		cache_sound->available = false;
		cache_sound->postprocessed = false;

		task.cache_block_index = cache_block_index;
		task.sample_bytes = sound->get_sample_size();
		task.encoding = definition->encoding;

		cache_file_read(
			tag_index,
			sound->file_offset,
			cache_file_round_up_read_size(sound->get_sample_size()),
			base_address,
			&cache_sound->postprocessed,
			_async_category_cache_file_sound,
			_async_priority_sound);
		async_task_add(_async_priority_sound, (s_async_task *)&task, _async_category_cache_file_sound, sound_cache_ear_candy_callback, &cache_sound->available);
	}
	else
	{
		static unsigned long last_warning_milliseconds = 0;

		if (debug_sound_stabbed
			&& !profile_active()
			&& system_milliseconds() - last_warning_milliseconds > k_sound_cache_stabbed_interval_milliseconds)
		{
#ifdef TAG_BUILD
			char debug_path[MAX_PATH];

#ifdef TAG_BUILD
			terminal_printf(global_real_argb_purple, c_string_resource(2611).c_str());
#else
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
#endif
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2634).c_str());
#else
			error(_error_silent, "SOUND CACHE BLOWN!!!! (upload your sound_stabbed.txt)");
#endif
#ifdef TAG_BUILD
			terminal_printf(global_real_argb_purple, c_string_resource(2611).c_str());
#else
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
#endif

			/* an original bug: the directory is wide, %s takes its first letter only */
			sprintf_s(debug_path, sizeof(debug_path), "%s\\%s", architect_personal_directory(), SOUND_STABBED_FILE_NAME);
#else
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
			error(_error_silent, "SOUND CACHE BLOWN!!!! (upload your sound_stabbed.txt)");
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");

#endif
			lruv_debug_to_file(
#ifdef TAG_BUILD
				debug_path,
#else
				SOUND_STABBED_FILE_NAME,
#endif
				sound_permutation_chunk_get_debug_name(sound),
				sound->get_sample_size(),
				xbox_sound_cache_globals.cache,
				scenario_debug_to_file,
				sound_cache_get_sound_cache_packet_name);
			last_warning_milliseconds = system_milliseconds();
		}
	}
}

/* Called until the samples are read; then the sound is available, and its samples are not swapped yet. */
static e_async_completion sound_cache_ear_candy_callback(s_async_task *task)
{
	s_sound_ear_candy_task *ear_candy_task = (s_sound_ear_candy_task *)task;
	s_cache_sound_datum *cache_sound;

	match_assert(THIS_FILE, 718, ear_candy_task->cache_block_index!=NONE);
	cache_sound = cache_sound_get(ear_candy_task->cache_block_index);
	match_assert(THIS_FILE, 720, cache_sound->sound->cache_block_index==ear_candy_task->cache_block_index);

	if (!async_test_completion_flag(&cache_sound->postprocessed))
	{
		return _async_completion_retry;
	}

	if (ear_candy_task->encoding == _sound_encoding_codec)
	{
#ifdef TAG_BUILD
		cache_sound->postprocessed = false;

#endif
		return _async_completion_done;
	}

#ifdef TAG_BUILD
	cache_sound->postprocessed = false;
#else
	{
		byte adpcm[k_max_adpcm_chunk_size];
		long channels;
		void *samples;
		unsigned long adpcm_size;
		unsigned long pcm_size;
		long result;

		match_assert(THIS_FILE, 738, ear_candy_task->sample_bytes<k_max_adpcm_chunk_size);
		channels = ear_candy_task->encoding == _sound_encoding_mono ? 1 : 2;
		match_assert(THIS_FILE, 740, ear_candy_task->sample_bytes%(channels*36)==0);

		samples = (byte *)xbox_sound_cache_globals.base_address + lruv_block_get_address(xbox_sound_cache_globals.cache, ear_candy_task->cache_block_index);
		adpcm_size = MIN(ear_candy_task->sample_bytes, sizeof(adpcm));
		csmemcpy(adpcm, samples, adpcm_size);
		pcm_size = xbox_adpcm_get_decompressed_size(ear_candy_task->sample_bytes);
		result = xbox_adpcm_decompress(adpcm, adpcm_size, samples, (long *)&pcm_size, channels);
		match_assert(THIS_FILE, 754, result==0);
		match_vassert(THIS_FILE, 755, pcm_size==xbox_adpcm_get_decompressed_size(ear_candy_task->sample_bytes), "pcm_size==(DWORD)(pcm_size_from_adpcm_size(ear_candy_task->sample_bytes))");
	}
#endif

	return _async_completion_done;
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
	match_assert(THIS_FILE, 869, permutation);
	match_assert(THIS_FILE, 870, permutation->cache_block_index);
	match_assert(THIS_FILE, 871, m_software_reference_counts[DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index)]<UNSIGNED_CHAR_MAX);

	m_software_reference_counts[DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index)] += 1;
	m_referenced_sound_bit_vector.set(DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index), true);
}

void c_sound_cache_debugger::lock_sound(s_sound_permutation_chunk *permutation)
{
	match_assert(THIS_FILE, 880, permutation);
	match_assert(THIS_FILE, 881, permutation->cache_block_index);
	match_assert(THIS_FILE, 882, m_hardware_reference_counts[DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index)]<UNSIGNED_CHAR_MAX);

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
				match_assert(THIS_FILE, 910, sound->software_reference_count==m_software_reference_counts[absolute_index]);
				match_assert(THIS_FILE, 911, sound->hardware_reference_count==m_hardware_reference_counts[absolute_index]);
			}
			else
			{
				match_assert(THIS_FILE, 915, sound->software_reference_count==0);
				match_assert(THIS_FILE, 916, sound->hardware_reference_count==0);
			}
		}

		/* an original bug: there are only k_number_of_reference_counts bits */
		for (long sound_index = 0; sound_index < k_sound_cache_maximum_sound_count; sound_index++)
		{
			match_assert(THIS_FILE, 924, !m_referenced_sound_bit_vector.test(sound_index) || actual_sound_bit_vector.test(sound_index)==m_referenced_sound_bit_vector.test(sound_index));
		}
	}
}
