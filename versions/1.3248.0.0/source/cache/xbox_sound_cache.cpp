/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "math/color_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "../sound/sound_opus.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\xbox_sound_cache.cpp"
#define SOUND_DEFINITIONS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_definitions.h"
#define STATIC_ARRAYS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\static_arrays.h"
#define SOUND_STABBED_FILE_NAME "sound_stabbed.txt"

#define SOUND_DEFINITION_TAG 'snd!'
#define MEG (1024.0f * 1024.0f)

#undef match_assert
#undef match_vassert
#undef match_vwarn
#define match_assert(file, line, expression) \
	do \
	{ \
		if (!(expression)) \
		{ \
			match_display_assert(file, line, false, #expression, true); \
		} \
	} while (0)
#define match_vassert(file, line, expression, string) \
	do \
	{ \
		if (!(expression)) \
		{ \
			match_display_assert(file, line, false, string, true); \
		} \
	} while (0)
#define match_vwarn(file, line, expression, string) \
	do \
	{ \
		if (!(expression)) \
		{ \
			match_display_assert(file, line, false, string, false); \
		} \
	} while (0)

#ifndef FLAG
#define FLAG(bit) (1 << (bit))
#endif

#ifndef TEST_BIT
#define TEST_BIT(flags, bit) (((flags) & FLAG(bit)) != 0)
#endif

#ifndef SET_BIT
#define SET_BIT(flags, bit, enable) ((flags) = (enable) ? ((flags) | FLAG(bit)) : ((flags) & ~FLAG(bit)))
#endif

#ifndef VALID_INDEX
#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))
#endif

#ifndef UNSIGNED_CHAR_MAX
#define UNSIGNED_CHAR_MAX 0xff
#endif

#define BIT_VECTOR_TEST_FLAG(vector, bit) ((((unsigned long const *)(vector))[(bit) >> LONG_BITS_BITS] & FLAG((bit) & (LONG_BITS - 1))) != 0)
#define BIT_VECTOR_SET_FLAG(vector, bit, value) \
	((value) ? (((unsigned long *)(vector))[(bit) >> LONG_BITS_BITS] |= FLAG((bit) & (LONG_BITS - 1))) \
		: (((unsigned long *)(vector))[(bit) >> LONG_BITS_BITS] &= ~FLAG((bit) & (LONG_BITS - 1))))

template<typename t_type>
static inline t_type _match_assert_return(char const *file, long line, char const *expression_string, t_type value)
{
	if (!value)
	{
		match_display_assert(file, line, false, expression_string, true);
	}
	return value;
}

#define match_assert_return(file, line, expression) _match_assert_return((file), (line), #expression, (expression))

enum
{
	_sound_cache_request_block_bit = 0,
	_sound_cache_request_load_bit,
	_sound_cache_request_add_reference_bit,
	_sound_cache_request_predict_bit,
	k_number_of_sound_cache_request_flags
};

enum
{
	_sound_cache_entry_loading_bit = 0,
	_sound_cache_entry_available_bit,
	_sound_cache_entry_added_reference_bit,
	k_number_of_sound_cache_entry_flags
};

enum
{
	k_sound_cache_page_size_bits = 13,
	k_sound_cache_page_count = 0x4000,
	k_sound_cache_size = k_sound_cache_page_count << k_sound_cache_page_size_bits,
	k_sound_cache_maximum_sound_count = 2048,

	k_max_adpcm_chunk_size = 0x80000,

	k_sound_cache_close_timeout_milliseconds = 5000,
	k_sound_cache_stabbed_interval_milliseconds = 10000
};

enum
{
	_sound_cache_line_blocks = 0,
	_sound_cache_line_allocated,
	_sound_cache_line_used_this_frame,
	_sound_cache_line_old,
	_sound_cache_line_locked,
	k_sound_cache_line_count
};

enum e_sound_encoding
{
	_sound_encoding_mono = 0,
	_sound_encoding_stereo,
	_sound_encoding_codec,
	_sound_encoding_quad,
	k_sound_encoding_count
};

enum e_sound_compression
{
	_sound_compression_none_big_endian = 0,
	_sound_compression_xbox_adpcm,
	_sound_compression_ima_adpcm,
	_sound_compression_none_little_endian,
	_sound_compression_wma,
	_sound_compression_opus,
	k_sound_compression_count
};

/* ---------- macros */

#define cache_sound_get(cache_block_index) ((s_cache_sound_datum *)datum_get(xbox_sound_cache_globals.cache_sounds, (cache_block_index)))
#define pcm_size_from_adpcm_size(size) xbox_adpcm_get_decompressed_size(size)

/* ---------- types */

struct s_cache_file_sound_definition;
typedef s_cache_file_sound_definition sound_definition;

struct s_sound_permutation_chunk
{
	long file_offset;
	unsigned long encoded_size_and_flags;
	long uncompressed_sample_size;
	long cache_block_index;

	long get_sample_size(void) const
	{
		return encoded_size_and_flags & 0x1fffffff;
	}

	bool is_last_chunk(void) const
	{
		return ((encoded_size_and_flags >> 29) & 1) != 0;
	}

	long get_decompressed_size(void) const;
};

template<long t_type_maximum_count>
class c_static_flags
{
public:
	void clear(void)
	{
		csmemset(m_flags, 0, sizeof(m_flags));
	}

	void set(long index, bool value)
	{
		match_assert(STATIC_ARRAYS_H, 1890, VALID_INDEX(index, t_type_maximum_count));

		BIT_VECTOR_SET_FLAG(match_assert_return(STATIC_ARRAYS_H, 1891, m_flags), index, value);
	}

	bool test(long index) const;

private:
	unsigned long m_flags[BIT_VECTOR_SIZE_IN_LONGS(t_type_maximum_count)];
};

template<long t_type_maximum_count>
bool c_static_flags<t_type_maximum_count>::test(long index) const
{
	match_assert(STATIC_ARRAYS_H, 1900, VALID_INDEX(index, t_type_maximum_count));

	return BIT_VECTOR_TEST_FLAG(match_assert_return(STATIC_ARRAYS_H, 1902, m_flags), index);
}

/* Counts the references the sound code knows of, to compare them with those of the cache. */
class c_sound_cache_debugger
{
public:
	enum
	{
		k_number_of_reference_counts = 512
	};

	c_sound_cache_debugger(void);
	void add_reference(s_sound_permutation_chunk *permutation);
	void lock_sound(s_sound_permutation_chunk *permutation);
	void verify(void);

private:
	c_static_flags<k_number_of_reference_counts> m_referenced_sound_bit_vector;
	byte m_software_reference_counts[k_number_of_reference_counts];
	byte m_hardware_reference_counts[k_number_of_reference_counts];
};

struct s_cache_sound_datum : s_datum_header
{
	bool available;
	bool postprocessed;
	byte software_reference_count;
	byte hardware_reference_count;
	long owner_tag_index;
	s_sound_permutation_chunk *sound;
};

struct s_sound_ear_candy_task
{
	long cache_block_index;
	long encoding;
	long sample_bytes;
	long read_task_id;
	long pad_10;
	long compression;
	bool last_chunk;
};

template<long k_maximum_count>
class c_static_string
{
public:
	char const *print(char const *format, ...);

private:
	char m_string[k_maximum_count];
};

struct s_status_line
{
	c_static_string<256> text;
	unsigned char pad[0x30];
};

static_assert(sizeof(s_cache_sound_datum) == 0x18, "s_cache_sound_datum");
static_assert(sizeof(s_status_line) == 0x130, "s_status_line");

struct s_xbox_sound_cache_globals
{
	bool initialized;
	s_data_array *cache_sounds;
	void *base_address;
	s_lruv_cache *cache;
};

/* ---------- external declarations */

extern c_normal_allocation *g_normal_allocation;
extern bool debug_memory_display_lines;
extern s_status_line debug_memory_lines[9];
extern real_argb_color const *global_real_argb_purple;
extern real_rgb_color const *global_real_rgb_red;
extern real_rgb_color const *global_real_rgb_green;
extern real_rgb_color const *global_real_rgb_blue;
extern real_rgb_color const *global_real_rgb_yellow;

unsigned long system_milliseconds(void);
void *debug_malloc(unsigned __int64 size, long flags, char const *file, long line, char const *a, char const *b, char const *c);
void debug_free(void *pointer, char const *file, long line);
void *tag_get(unsigned long group_tag, long tag_index);
long cache_file_read(long tag_index, long offset, long size, void *buffer, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority);
long cache_file_round_up_read_size(long size);
void status_lines_initialize(s_status_line *lines, bool *enable, long count);
void terminal_printf(real_argb_color const *color, char const *format, ...);
void scenario_debug_to_file(_iobuf *file);
void lruv_cache_get_block_usage(s_lruv_cache *cache, long *used_blocks, long *max_blocks);

long sound_definition_get_encoding(sound_definition const *definition);
long sound_definition_get_compression(sound_definition const *definition);
long sound_encoding_get_channel_count(e_sound_encoding encoding);
char const *sound_permutation_chunk_get_debug_name(s_sound_permutation_chunk *chunk);
long xbox_adpcm_decompress(void const *compressed_data, long compressed_size, void *samples, long *samples_size, long channel_count);
long sound_align_sample_size(long uncompressed_size, long channel_count);
long sound_opus_get_decoder(long cache_block_index, long channel_count, long owner_tag_index);
void sound_opus_release_decoder(long cache_idx);
bool sound_opus_decode(s_sound_opus_state *state, byte const *encoded_data, long encoded_size, long channels, void *out_pcm_data, long out_pcm_data_size_max, long *out_pcm_data_size, long *encoded_size_processed);

/* ---------- prototypes */

void sound_cache_sound_delete(s_sound_permutation_chunk *sound);
unsigned long _sound_cache_sound_request(long tag_index, s_sound_permutation_chunk *sound, unsigned long request_flags);
static bool sound_cache_locked_block_proc(long block_index);
static void sound_cache_delete_block_proc(long block_index);
static char const *sound_cache_get_sound_cache_packet_name(char *buffer, long buffer_size, long block_index);
static void *sound_cache_get_sound_base_address(long cache_block_index);
static void sound_cache_start_loading_sound(long tag_index, s_sound_permutation_chunk *sound, unsigned long request_flags);
static e_async_completion sound_cache_ear_candy_callback(s_async_task *task);
static real_rgb_color const *sound_lruv_render_page_usage_callback(long row, unsigned char page_usage);

/* ---------- globals */

bool debug_sound_cache = false;
bool sound_cache_graph = false;
bool debug_sound_reference_counts = false;
bool debug_sound_stabbed = false;
static s_status_line sound_cache_lines[k_sound_cache_line_count];

static s_xbox_sound_cache_globals xbox_sound_cache_globals;

/* ---------- code */

__declspec(noinline) long s_sound_permutation_chunk::get_decompressed_size(void) const
{
	match_assert(SOUND_DEFINITIONS_H, 334, uncompressed_sample_size > 0);
	return uncompressed_sample_size;
}

static inline long xbox_adpcm_get_decompressed_size(long size)
{
	return size / 36 * 128;
}

static inline void *sound_cache_get_sound_base_address(long cache_block_index)
{
	return (byte *)xbox_sound_cache_globals.base_address + lruv_block_get_address(xbox_sound_cache_globals.cache, cache_block_index);
}

void sound_cache_new(void)
{
	match_assert(THIS_FILE, 119, !xbox_sound_cache_globals.initialized);

	xbox_sound_cache_globals.initialized = true;
	xbox_sound_cache_globals.cache_sounds = data_new("xbox sound", k_sound_cache_maximum_sound_count, sizeof(s_cache_sound_datum), 0, THIS_FILE, 122, g_normal_allocation);
	match_assert(THIS_FILE, 123, xbox_sound_cache_globals.cache_sounds);

	xbox_sound_cache_globals.cache = lruv_new(
		"xbox sound cache",
		k_sound_cache_page_count,
		k_sound_cache_page_size_bits,
		k_sound_cache_maximum_sound_count,
		sound_cache_delete_block_proc,
		sound_cache_locked_block_proc,
		NULL,
		THIS_FILE,
		126,
		g_normal_allocation);
	match_assert(THIS_FILE, 127, xbox_sound_cache_globals.cache);
	lruv_set_hole_algorithm(xbox_sound_cache_globals.cache, _lruv_hole_algorithm_blend_prefer_unused);

	xbox_sound_cache_globals.base_address = debug_malloc(k_sound_cache_size, 0, THIS_FILE, 130, NULL, NULL, NULL);
	match_assert(THIS_FILE, 131, xbox_sound_cache_globals.base_address);

	status_lines_initialize(sound_cache_lines, &debug_sound_cache, NUMBEROF(sound_cache_lines));
}

void sound_cache_delete(void)
{
	xbox_sound_cache_globals.initialized = false;

	if (xbox_sound_cache_globals.cache_sounds)
	{
		data_dispose(xbox_sound_cache_globals.cache_sounds, THIS_FILE, 147);
		xbox_sound_cache_globals.cache_sounds = NULL;
	}

	if (xbox_sound_cache_globals.cache)
	{
		lruv_delete(xbox_sound_cache_globals.cache, THIS_FILE, 153);
		xbox_sound_cache_globals.cache = NULL;
	}

	if (xbox_sound_cache_globals.base_address)
	{
		debug_free(xbox_sound_cache_globals.base_address, THIS_FILE, 159);
		xbox_sound_cache_globals.base_address = NULL;
	}
}

void sound_cache_flush(void)
{
	if (xbox_sound_cache_globals.initialized)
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
}

void sound_cache_close(void)
{
	if (xbox_sound_cache_globals.initialized)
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
					match_vassert(THIS_FILE, 252, false, "sound cache spin lock on close (see previous error)");
					break;
				}
			}

			sound_cache_sound_delete(sound->sound);
		}

		data_make_invalid(xbox_sound_cache_globals.cache_sounds);
	}
}

void sound_cache_open(void)
{
	if (xbox_sound_cache_globals.initialized)
	{
		data_make_valid(xbox_sound_cache_globals.cache_sounds);
	}
}

void sound_cache_idle(void)
{
	if (xbox_sound_cache_globals.initialized)
	{
		lruv_idle(xbox_sound_cache_globals.cache);

		if (debug_memory_display_lines)
		{
			long total_size = lruv_get_page_count(xbox_sound_cache_globals.cache) << k_sound_cache_page_size_bits;

			debug_memory_lines[7].text.print("total sound size:  %.1f megs", (real)total_size / MEG);
		}
	}
}

void sound_cache_sound_delete(s_sound_permutation_chunk *sound)
{
	if (sound->cache_block_index != NONE)
	{
		match_vassert(THIS_FILE, 335, cache_sound_get(sound->cache_block_index)->hardware_reference_count == 0,
			csnzprintf(temporary, sizeof(temporary), "tried to delete sound %s(%s) from the cache while it was playing (hard).",
				tag_get_name(cache_sound_get(sound->cache_block_index)->owner_tag_index),
				sound_permutation_chunk_get_debug_name(sound)));

		lruv_block_delete(xbox_sound_cache_globals.cache, sound->cache_block_index);
	}

	match_assert(THIS_FILE, 339, sound->cache_block_index == NONE);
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
	match_assert(THIS_FILE, 385, xbox_sound_cache_globals.initialized);

	unsigned long return_entry_flags = 0;
	bool block = TEST_BIT(request_flags, _sound_cache_request_block_bit);
	bool load = TEST_BIT(request_flags, _sound_cache_request_load_bit) || TEST_BIT(request_flags, _sound_cache_request_predict_bit);
	bool reference = TEST_BIT(request_flags, _sound_cache_request_add_reference_bit);

	match_assert(THIS_FILE, 394, load || !block);
	match_assert(THIS_FILE, 396, sound);
	match_assert(THIS_FILE, 398, sound->cache_block_index!=0);
	match_assert(THIS_FILE, 399, tag_index!=NONE || sound->cache_block_index!=NONE);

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
			match_vwarn(THIS_FILE, 418, false, "sound shouldn't block");
			async_yield_until_done_attributed(&cache_sound->available, false, _yield_for_sound_cache);
		}

		if (async_test_completion_flag(&cache_sound->available))
		{
			SET_BIT(return_entry_flags, _sound_cache_entry_available_bit, true);
		}

		if (reference)
		{
			if (debug_sound_reference_counts)
			{
				error(_error_silent, "--- request %d %s", cache_sound->software_reference_count, sound_permutation_chunk_get_debug_name(sound));
			}

			match_assert(THIS_FILE, 514, cache_sound->software_reference_count<UNSIGNED_CHAR_MAX);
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

	match_assert(THIS_FILE, 548, cache_sound->software_reference_count);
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
		match_vassert(THIS_FILE, 572, false, "hardware sound reference count failure.");
	}

	void *base_address = sound_cache_get_sound_base_address(sound->cache_block_index);
	sound_definition const *definition = (sound_definition const *)tag_get(SOUND_DEFINITION_TAG, cache_sound->owner_tag_index);
	long encoding = sound_definition_get_encoding(definition);
	long compression = sound_definition_get_compression(definition);

	if (encoding != _sound_encoding_codec && !cache_sound->postprocessed)
	{
		byte adpcm[k_max_adpcm_chunk_size];
		long channels = sound_encoding_get_channel_count((e_sound_encoding)encoding);

		if (compression == _sound_compression_xbox_adpcm)
		{
			long sample_bytes = sound->get_sample_size();
			long adpcm_size;
			unsigned long pcm_size;
			long result;

			match_assert(THIS_FILE, 589, sample_bytes < k_max_adpcm_chunk_size);
			match_assert(THIS_FILE, 590, sample_bytes % (channels * 36) == 0);

			adpcm_size = MIN(sample_bytes, (long)sizeof(adpcm));
			csmemcpy(adpcm, base_address, adpcm_size);
			pcm_size = xbox_adpcm_get_decompressed_size(sample_bytes);
			result = xbox_adpcm_decompress(adpcm, adpcm_size, base_address, (long *)&pcm_size, channels);
			match_assert(THIS_FILE, 605, result == 0);
			match_vassert(THIS_FILE, 606, pcm_size == (unsigned long)(pcm_size_from_adpcm_size(sample_bytes)), "pcm_size == (DWORD)(pcm_size_from_adpcm_size(sample_bytes))");
			cache_sound->postprocessed = true;
		}
		else if (compression == _sound_compression_opus)
		{
			match_assert(THIS_FILE, 612, false);

			long encoded_size = sound->get_sample_size();
			csmemcpy(adpcm, base_address, encoded_size);

			long pcm_size = 0;
			long encoded_size_processed = 0;
			long cache_idx = sound_opus_get_decoder(sound->cache_block_index, channels, cache_sound->owner_tag_index);

			match_assert(THIS_FILE, 626, cache_idx >= 0);

			bool result = sound_opus_decode(
				&sound_opus_globals.states[cache_idx],
				adpcm,
				encoded_size,
				channels,
				base_address,
				sound_align_sample_size(sound->get_decompressed_size(), channels),
				&pcm_size,
				&encoded_size_processed);

			match_assert(THIS_FILE, 636, encoded_size_processed == encoded_size);
			match_assert(THIS_FILE, 637, result);

			if (sound->is_last_chunk())
			{
				sound_opus_release_decoder(cache_idx);
			}
			cache_sound->postprocessed = true;
		}
	}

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
		match_vassert(THIS_FILE, 663, false, "hardware sound reference count failure.");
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

	match_assert(THIS_FILE, 703, cache_sound->sound->cache_block_index==block_index);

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

static void sound_cache_start_loading_sound(long tag_index, s_sound_permutation_chunk *sound, unsigned long request_flags)
{
	sound_definition const *definition = (sound_definition const *)tag_get(SOUND_DEFINITION_TAG, tag_index);
	long encoding = sound_definition_get_encoding(definition);
	long compression = sound_definition_get_compression(definition);
	long channels = sound_encoding_get_channel_count((e_sound_encoding)encoding);
	long size = sound->get_decompressed_size();

	if (compression == _sound_compression_opus)
	{
		size = sound_align_sample_size(size, channels);
	}

	long cache_block_index = lruv_block_new(xbox_sound_cache_globals.cache, size, 0);

	if (cache_block_index != NONE)
	{
		byte *base_address = (byte *)sound_cache_get_sound_base_address(cache_block_index);
		long new_cache_sound_index = datum_new_at_index(xbox_sound_cache_globals.cache_sounds, cache_block_index);
		s_cache_sound_datum *cache_sound = cache_sound_get(cache_block_index);
		s_sound_ear_candy_task task;

		match_assert(THIS_FILE, 782, new_cache_sound_index==cache_block_index);

		sound->cache_block_index = cache_block_index;
		cache_sound->owner_tag_index = tag_index;
		cache_sound->sound = sound;
		cache_sound->software_reference_count = 0;
		cache_sound->hardware_reference_count = 0;
		cache_sound->available = false;
		cache_sound->postprocessed = false;

		task.cache_block_index = cache_block_index;
		task.sample_bytes = sound->get_sample_size();
		task.encoding = encoding;
		task.compression = compression;
		task.last_chunk = sound->is_last_chunk();

		task.read_task_id = cache_file_read(
			tag_index,
			sound->file_offset,
			cache_file_round_up_read_size(sound->get_sample_size()),
			base_address,
			&cache_sound->postprocessed,
			_async_category_cache_file_sound,
			_async_priority_sound);
		async_task_add(_async_priority_sound, (s_async_task *)&task, _async_category_cache_file_sound, sound_cache_ear_candy_callback, "sound_cache_load_sound", &cache_sound->available);
	}
	else
	{
		static unsigned long last_warning_milliseconds = 0;

		if (debug_sound_stabbed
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
		}
	}
}

static e_async_completion sound_cache_ear_candy_callback(s_async_task *task)
{
	s_sound_ear_candy_task *ear_candy_task = (s_sound_ear_candy_task *)task;
	s_cache_sound_datum *cache_sound;

	match_assert(THIS_FILE, 869, ear_candy_task->cache_block_index!=NONE);
	cache_sound = cache_sound_get(ear_candy_task->cache_block_index);
	match_assert(THIS_FILE, 871, cache_sound->sound->cache_block_index==ear_candy_task->cache_block_index);

	if (!async_test_completion_flag(&cache_sound->postprocessed))
	{
		return _async_completion_retry;
	}

	if (ear_candy_task->encoding == _sound_encoding_codec)
	{
		return _async_completion_done;
	}

	byte adpcm[k_max_adpcm_chunk_size];
	long channels = sound_encoding_get_channel_count((e_sound_encoding)ear_candy_task->encoding);

	switch (ear_candy_task->compression)
	{
	case _sound_compression_xbox_adpcm:
	{
		void *samples;
		long adpcm_size;
		unsigned long pcm_size;
		long result;

		match_assert(THIS_FILE, 895, ear_candy_task->sample_bytes < k_max_adpcm_chunk_size);
		match_assert(THIS_FILE, 896, ear_candy_task->sample_bytes % (channels * 36) == 0);

		samples = sound_cache_get_sound_base_address(ear_candy_task->cache_block_index);
		adpcm_size = MIN(ear_candy_task->sample_bytes, (long)sizeof(adpcm));
		csmemcpy(adpcm, samples, adpcm_size);
		pcm_size = xbox_adpcm_get_decompressed_size(ear_candy_task->sample_bytes);
		result = xbox_adpcm_decompress(adpcm, adpcm_size, samples, (long *)&pcm_size, channels);
		match_assert(THIS_FILE, 911, result == 0);
		match_vassert(THIS_FILE, 912, pcm_size == (unsigned long)(pcm_size_from_adpcm_size(ear_candy_task->sample_bytes)), "pcm_size == (DWORD)(pcm_size_from_adpcm_size(ear_candy_task->sample_bytes))");
		break;
	}
	case _sound_compression_opus:
	{
		void *samples = sound_cache_get_sound_base_address(ear_candy_task->cache_block_index);
		long encoded_size = ear_candy_task->sample_bytes;
		csmemcpy(adpcm, samples, encoded_size);

		long pcm_size = 0;
		long encoded_size_processed = 0;
		long cache_idx = sound_opus_get_decoder(ear_candy_task->cache_block_index, channels, cache_sound->owner_tag_index);

		match_assert(THIS_FILE, 931, cache_idx >= 0);

		bool result = sound_opus_decode(
			&sound_opus_globals.states[cache_idx],
			adpcm,
			encoded_size,
			channels,
			samples,
			k_max_adpcm_chunk_size,
			&pcm_size,
			&encoded_size_processed);

		match_assert(THIS_FILE, 934, encoded_size_processed == encoded_size);
		match_assert(THIS_FILE, 935, result);

		if (ear_candy_task->last_chunk)
		{
			sound_opus_release_decoder(cache_idx);
		}
		break;
	}
	}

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

			long used_blocks;
			long max_blocks;

			lruv_cache_get_block_usage(xbox_sound_cache_globals.cache, &used_blocks, &max_blocks);
			sound_cache_lines[_sound_cache_line_blocks].text.print("blocks used: %d/%d", used_blocks, max_blocks);
			sound_cache_lines[_sound_cache_line_allocated].text.print("sound pages allocated: %dkb/%dkb",
				(page_usage_counts[_lruv_cache_page_usage_allocated_bit] << k_sound_cache_page_size_bits) / 1024,
				page_count * ((1 << k_sound_cache_page_size_bits) / 1024));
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

c_sound_cache_debugger::c_sound_cache_debugger(void)
{
	csmemset(m_software_reference_counts, 0, sizeof(m_software_reference_counts));
	csmemset(m_hardware_reference_counts, 0, sizeof(m_hardware_reference_counts));
	m_referenced_sound_bit_vector.clear();
}

void c_sound_cache_debugger::add_reference(s_sound_permutation_chunk *permutation)
{
	match_assert(THIS_FILE, 1079, permutation);
	match_assert(THIS_FILE, 1080, permutation->cache_block_index);
	match_assert(THIS_FILE, 1081, m_software_reference_counts[DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index)]<UNSIGNED_CHAR_MAX);

	m_software_reference_counts[DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index)] += 1;
	m_referenced_sound_bit_vector.set(DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index), true);
}

void c_sound_cache_debugger::lock_sound(s_sound_permutation_chunk *permutation)
{
	match_assert(THIS_FILE, 1090, permutation);
	match_assert(THIS_FILE, 1091, permutation->cache_block_index);
	match_assert(THIS_FILE, 1092, m_hardware_reference_counts[DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index)]<UNSIGNED_CHAR_MAX);

	m_hardware_reference_counts[DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index)] += 1;
	m_referenced_sound_bit_vector.set(DATUM_INDEX_TO_ABSOLUTE_INDEX(permutation->cache_block_index), true);
}

void c_sound_cache_debugger::verify(void)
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
				match_assert(THIS_FILE, 1120, sound->software_reference_count==m_software_reference_counts[absolute_index]);
				match_assert(THIS_FILE, 1121, sound->hardware_reference_count==m_hardware_reference_counts[absolute_index]);
			}
			else
			{
				match_assert(THIS_FILE, 1125, sound->software_reference_count==0);
				match_assert(THIS_FILE, 1126, sound->hardware_reference_count==0);
			}
		}

		for (long sound_index = 0; sound_index < k_sound_cache_maximum_sound_count; sound_index++)
		{
			match_assert(THIS_FILE, 1134, !m_referenced_sound_bit_vector.test(sound_index) || actual_sound_bit_vector.test(sound_index)==m_referenced_sound_bit_vector.test(sound_index));
		}
	}
}
