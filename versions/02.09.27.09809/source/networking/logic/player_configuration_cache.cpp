/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "game/players.h"
#include "math/random_math.h"
#include "memory/crc.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/logic/player_configuration_cache.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_statistics.h"
#include "networking/online/online_xbox.h"
#include "networking/session/network_session_membership.h"
#include "saved_games/player_profile.h"
#include "tag_files/files.h"
#include "text/unicode.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\logic\\player_configuration_cache.cpp"

enum
{
	k_max_player_configuration_cache_members = 350,
	k_player_configuration_cache_version = 8,
	k_player_configuration_cache_save_interval_ms = 10000,
	k_player_configuration_cache_expiration_hours = 72,
	k_online_player_configuration_leaderboard_id = 97,
	k_online_player_configuration_stat_count = 4,
	k_online_player_configuration_long_stat_count = 3,
	k_player_configuration_cache_test_iteration_count = 350000
};

enum e_player_configuration_cache_entry_flags
{
	_entry_flag_upload_desired_bit = 0,
	_entry_flag_download_desired_bit,
	_entry_flag_is_local_bit,
	_entry_flag_never_downloaded_bit,
	_entry_flag_is_recent_bit,
	k_entry_flag_count
};

/* ---------- macros */

/* ---------- types */

struct s_leaderboard_long_values
{
	long values[k_online_player_configuration_long_stat_count];
};

struct s_player_configuration_cache_entry
{
	s_cached_player_configuration player_data;
	short previous_update_index;
	short next_update_index;
	short previous_access_index;
	short next_access_index;
	unsigned long flags;
	unsigned long timestamp;
};

struct s_player_configuration_cache_data
{
	long total_occupied_slots;
	long first_access_index;
	long last_access_index;
	long first_update_index;
	long last_update_index;
	s_player_configuration_cache_entry entries[k_max_player_configuration_cache_members];
};

struct s_player_configuration_cache
{
	long version;
	unsigned long checksum;
	s_player_configuration_cache_data data;
};

/* ---------- prototypes */

static void clear_player_configuration_cache();
static void extract_cached_data_from_player_configuration(s_cached_player_configuration *player_data, s_player_identifier const *player_identifier, s_player_configuration const *player_configuration, s_cached_player_configuration const *existing_data);
static bool load_player_configuration_cache();
#ifdef _XBOX
static void build_player_configuration_cache_file_reference(s_file_reference *file_reference);
#endif
void player_configuration_cache_save_file();
static bool internal_save_player_configuration_cache();
static unsigned long get_configuration_timestamp();
static s_player_configuration_cache_entry *get_player_configuration_cache_entry(long index);
static long internal_find_player_configuration_cache_entry(s_player_identifier const *identifier, long *out_insert_position);
static void pop_entry_to_top_of_access_chain(long index);
static void remove_entry_from_access_chain(long index);
static long insert_new_entry_for_retrieval(s_player_identifier const *identifier, long insert_position);
static long internal_insert_cache_member_at_index(s_player_identifier const *identifier, long insert_position, s_player_configuration const *configuration);
static void remove_entry_from_update_chain(long index);
static void internal_player_configuration_cache_update_recent_player(s_player_identifier const *identifier, s_player_configuration const *configuration, bool is_local, bool is_recent);
static void pop_entry_to_top_of_update_chain(long index);
static bool validate_player_configuration_cache();
#ifdef DEBUG
void player_configuration_cache_test();
#endif

/* ---------- globals */

#ifdef _XBOX
static bool volatile g_cache_file_io_done = true;
static s_file_handle g_cache_file_handle = { (void *)NONE };
#endif
static s_player_configuration_cache g_player_configuration_cache;
static bool g_player_configuration_cache_initialized;
static unsigned long g_last_save_time;
static bool g_cache_dirty;

/* ---------- code */

void player_configuration_cache_initialize()
{
	if (!load_player_configuration_cache())
	{
		clear_player_configuration_cache();
	}

	g_last_save_time = system_milliseconds();
	g_player_configuration_cache_initialized = true;
}

static void clear_player_configuration_cache()
{
	g_player_configuration_cache.version = k_player_configuration_cache_version;
	g_player_configuration_cache.checksum = 0;
	g_player_configuration_cache.data.total_occupied_slots = 0;
	g_player_configuration_cache.data.last_access_index = NONE;
	g_player_configuration_cache.data.first_access_index = NONE;
	g_player_configuration_cache.data.first_update_index = NONE;
	g_player_configuration_cache.data.last_update_index = NONE;

	for (long index = 0; index < k_max_player_configuration_cache_members; index++)
	{
		s_player_information info;
		player_information_initialize(&info);
		extract_cached_data_from_player_configuration(
			&g_player_configuration_cache.data.entries[index].player_data,
			&info.identifier,
			&info.configuration,
			NULL);
		g_player_configuration_cache.data.entries[index].previous_access_index = NONE;
		g_player_configuration_cache.data.entries[index].previous_update_index = NONE;
		g_player_configuration_cache.data.entries[index].next_access_index = NONE;
		g_player_configuration_cache.data.entries[index].next_update_index = NONE;
		g_player_configuration_cache.data.entries[index].flags = 0;
		g_player_configuration_cache.data.entries[index].timestamp = 0;
	}
}

static void extract_cached_data_from_player_configuration(
	s_cached_player_configuration *player_data,
	s_player_identifier const *player_identifier,
	s_player_configuration const *player_configuration,
	s_cached_player_configuration const *existing_data)
{
	match_assert(THIS_FILE, 123, player_data);
	match_assert(THIS_FILE, 124, player_identifier);
	match_assert(THIS_FILE, 125, player_configuration);
	match_assert(THIS_FILE, 126, player_appearance_valid(&player_configuration->appearance));

	csmemset(player_data, 0, sizeof(s_cached_player_configuration));
	csmemcpy(&player_data->identifier, player_identifier, sizeof(s_player_identifier));
	csmemcpy(player_data->player_name, player_configuration->name, sizeof(player_data->player_name));
	csmemcpy(player_data->leaderboard_data.change_color_index, player_configuration->appearance.change_color_index, sizeof(player_data->leaderboard_data.change_color_index));
	player_data->leaderboard_data.player_character_type = player_configuration->appearance.player_character_type;
	player_data->leaderboard_data.emblem_info.foreground_emblem_index = player_configuration->appearance.emblem_info.foreground_emblem_index;
	player_data->leaderboard_data.emblem_info.background_emblem_index = player_configuration->appearance.emblem_info.background_emblem_index;
	player_data->leaderboard_data.emblem_info.flags = player_configuration->appearance.emblem_info.flags;

	if (player_configuration->overall_skill != NONE || existing_data == NULL)
	{
		player_data->leaderboard_data.skill_level_overall = player_configuration->overall_skill;
	}
	else
	{
		player_data->leaderboard_data.skill_level_overall = existing_data->leaderboard_data.skill_level_overall;
	}
}

/* the Windows programs keep the cache only in memory */
static bool load_player_configuration_cache()
{
#ifdef _XBOX
	bool result = false;
	s_file_reference file_reference;

	build_player_configuration_cache_file_reference(&file_reference);

	unsigned long error = 0;

	if (file_exists(&file_reference))
	{
		unsigned long file_size = 0;

		if (file_get_size(&file_reference, &file_size) && file_size == sizeof(g_player_configuration_cache))
		{
			if (file_open(&file_reference, FLAG(_permission_read_bit), &error))
			{
				if (file_read(&file_reference, sizeof(g_player_configuration_cache), true, &g_player_configuration_cache))
				{
					unsigned long checksum;
					crc_new(&checksum);
					crc_checksum_buffer(&checksum, &g_player_configuration_cache.data, sizeof(g_player_configuration_cache.data));

					if (checksum == g_player_configuration_cache.checksum && validate_player_configuration_cache())
					{
						result = true;
					}
				}

				file_close(&file_reference);
			}
		}
	}

	return result;
#else
	return false;
#endif
}

#ifdef _XBOX
static void build_player_configuration_cache_file_reference(s_file_reference *file_reference)
{
	match_assert(THIS_FILE, 198, file_reference);

	file_reference_create_from_path(file_reference, "z:\\player_configuration_cache.dat", false);
}
#endif

void player_configuration_cache_save_file()
{
	if (g_player_configuration_cache_initialized)
	{
		unsigned long current_time = system_milliseconds();

		if (current_time - g_last_save_time > k_player_configuration_cache_save_interval_ms)
		{
			if (internal_save_player_configuration_cache())
			{
				g_cache_dirty = false;
			}

			g_last_save_time = current_time;
		}
	}
}

static bool internal_save_player_configuration_cache()
{
#ifdef _XBOX
	bool result = false;
	s_file_reference file_reference;

	build_player_configuration_cache_file_reference(&file_reference);

	if (!file_handle_is_valid(g_cache_file_handle))
	{
		async_create_file_from_reference_blocking(
			&file_reference,
			FLAG(_permission_write_bit),
			_open_disposition_open_always_create_directories,
			FLAG(_file_flag_sequential_scan_bit),
			_async_category_cache_misc,
			&g_cache_file_handle);
		g_cache_file_io_done = true;

		if (file_handle_is_valid(g_cache_file_handle))
		{
			async_set_file_size(
				g_cache_file_handle,
				0,
				_async_category_cache_misc,
				_async_priority_blocking_generic,
				NULL,
				&g_cache_file_io_done);
		}
	}

	if (file_handle_is_valid(g_cache_file_handle))
	{
		crc_new(&g_player_configuration_cache.checksum);
		crc_checksum_buffer(&g_player_configuration_cache.checksum, &g_player_configuration_cache.data, sizeof(g_player_configuration_cache.data));
		g_player_configuration_cache.version = k_player_configuration_cache_version;
		async_yield_until_done(&g_cache_file_io_done, false);
		async_write_position(
			g_cache_file_handle,
			&g_player_configuration_cache,
			sizeof(g_player_configuration_cache),
			0,
			_async_category_cache_misc,
			_async_priority_blocking_generic,
			NULL,
			&g_cache_file_io_done);
		result = true;
	}

	return result;
#else
	return false;
#endif
}

void player_configuration_cache_update()
{
	match_assert(THIS_FILE, 723, g_player_configuration_cache_initialized);

	if (g_cache_dirty)
	{
		player_configuration_cache_save_file();
	}

	unsigned long current_timestamp = get_configuration_timestamp();

	for (long index = 0; index < g_player_configuration_cache.data.total_occupied_slots; index++)
	{
		unsigned long age = current_timestamp - g_player_configuration_cache.data.entries[index].timestamp;

		if (age > k_player_configuration_cache_expiration_hours)
		{
			SET_FLAG(g_player_configuration_cache.data.entries[index].flags, _entry_flag_download_desired_bit, true);
		}
	}
}

static unsigned long get_configuration_timestamp()
{
#ifdef _XBOX
	unsigned long result = 0;
	unsigned __int64 system_time = 0;

	GetSystemTimeAsFileTime((FILETIME *)&system_time);

	/* an original bug: the system time counts in units of 100 nanoseconds, so these are intervals of 6 minutes, not hours,
		and the entries of the cache are out of date after 7.2 hours instead of 72 */
	unsigned __int64 divisor = 3600;
	divisor *= 1000000;

	unsigned __int64 intervals = system_time / divisor;
	result = (unsigned long)intervals;

	return result;
#else
	return 0;
#endif
}

void player_configuration_cache_get_player_data(s_player_identifier const *identifier, s_cached_player_configuration *configuration)
{
	match_assert(THIS_FILE, 747, g_player_configuration_cache_initialized);
	match_assert(THIS_FILE, 748, identifier);
	match_assert(THIS_FILE, 749, configuration);

	long insert_index = 0;
	long cache_index = internal_find_player_configuration_cache_entry(identifier, &insert_index);

	if (cache_index == NONE)
	{
		cache_index = insert_new_entry_for_retrieval(identifier, insert_index);
	}

	match_assert(THIS_FILE, 761, cache_index!= NONE);

	s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(cache_index);

	match_assert(THIS_FILE, 767, !memcmp(&entry->player_data.identifier, identifier, sizeof(s_player_identifier)));

	csmemcpy(configuration, &entry->player_data, sizeof(s_cached_player_configuration));
	pop_entry_to_top_of_access_chain(cache_index);
}

static s_player_configuration_cache_entry *get_player_configuration_cache_entry(long index)
{
	match_assert(THIS_FILE, 286, index>=0);
	match_assert(THIS_FILE, 287, index<k_max_player_configuration_cache_members);

	return &g_player_configuration_cache.data.entries[index];
}

static long internal_find_player_configuration_cache_entry(s_player_identifier const *identifier, long *out_insert_position)
{
	match_assert(THIS_FILE, 298, identifier);

	long cache_index = NONE;
	long insert_pos = 0;
	long range_low = 0;
	long range_high = g_player_configuration_cache.data.total_occupied_slots - 1;
	bool done = false;

	while (cache_index == NONE && !done && range_high >= range_low)
	{
		done = (range_low == range_high);

		long middle = (range_low + range_high) >> 1;
		s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(middle);
		int comparison = csmemcmp(identifier, &entry->player_data.identifier, sizeof(s_player_identifier));

		if (comparison == 0)
		{
			insert_pos = middle;
			cache_index = middle;
		}
		else if (comparison < 0)
		{
			insert_pos = middle;
			range_high = middle - 1;
		}
		else
		{
			insert_pos = middle + 1;
			range_low = middle + 1;
		}
	}

	if (out_insert_position != NULL)
	{
		*out_insert_position = insert_pos;
	}

	return cache_index;
}

static void pop_entry_to_top_of_access_chain(long index)
{
	if (g_player_configuration_cache.data.first_access_index != index)
	{
		remove_entry_from_access_chain(index);

		if (g_player_configuration_cache.data.first_access_index != NONE)
		{
			s_player_configuration_cache_entry *first_entry = get_player_configuration_cache_entry(g_player_configuration_cache.data.first_access_index);
			match_assert(THIS_FILE, 419, first_entry->previous_access_index == NONE);
			first_entry->previous_access_index = (short)index;
		}

		s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(index);
		entry->previous_access_index = NONE;
		entry->next_access_index = (short)g_player_configuration_cache.data.first_access_index;
		g_player_configuration_cache.data.first_access_index = index;
	}
}

static void remove_entry_from_access_chain(long index)
{
	s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(index);

	if (entry->previous_access_index != NONE)
	{
		s_player_configuration_cache_entry *previous_entry = get_player_configuration_cache_entry(entry->previous_access_index);
		match_assert(THIS_FILE, 354, previous_entry->next_access_index == index);
		previous_entry->next_access_index = entry->next_access_index;
	}

	if (entry->next_access_index != NONE)
	{
		s_player_configuration_cache_entry *next_entry = get_player_configuration_cache_entry(entry->next_access_index);
		match_assert(THIS_FILE, 360, next_entry->previous_access_index == index);
		next_entry->previous_access_index = entry->previous_access_index;
	}

	if (g_player_configuration_cache.data.first_access_index == index)
	{
		g_player_configuration_cache.data.first_access_index = entry->next_access_index;
	}

	if (g_player_configuration_cache.data.last_access_index == index)
	{
		g_player_configuration_cache.data.last_access_index = entry->previous_access_index;
	}
}

static long insert_new_entry_for_retrieval(s_player_identifier const *identifier, long insert_position)
{
	match_assert(THIS_FILE, 656, identifier);

	long cache_index = NONE;
	s_player_configuration configuration;

	player_configuration_initialize(&configuration);
	configuration.appearance.change_color_index[_object_change_color_primary] = _player_color_10;
	configuration.appearance.change_color_index[_object_change_color_secondary] = _player_color_10;
	configuration.appearance.change_color_index[_object_change_color_tertiary] = _player_color_00;
	configuration.appearance.change_color_index[_object_change_color_quaternary] = _player_color_00;
	configuration.appearance.emblem_info.foreground_emblem_index = 0;
	configuration.appearance.emblem_info.background_emblem_index = 0;

	cache_index = internal_insert_cache_member_at_index(identifier, insert_position, &configuration);

	if (cache_index != NONE)
	{
		s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(cache_index);
		SET_FLAG(entry->flags, _entry_flag_download_desired_bit, true);
		SET_FLAG(entry->flags, _entry_flag_never_downloaded_bit, true);
	}

	return cache_index;
}

static long internal_insert_cache_member_at_index(
	s_player_identifier const *identifier,
	long insert_position,
	s_player_configuration const *configuration)
{
	match_assert(THIS_FILE, 458, identifier);
	match_assert(THIS_FILE, 459, insert_position>=0);
	match_assert(THIS_FILE, 461, insert_position<k_max_player_configuration_cache_members || (insert_position==k_max_player_configuration_cache_members && g_player_configuration_cache.data.total_occupied_slots == k_max_player_configuration_cache_members));

	long result = NONE;
	long discard_index = NONE;

	if (g_player_configuration_cache.data.total_occupied_slots == k_max_player_configuration_cache_members)
	{
		match_assert(THIS_FILE, 469, g_player_configuration_cache.data.last_access_index != NONE);
		discard_index = g_player_configuration_cache.data.last_access_index;
		remove_entry_from_access_chain(discard_index);
		remove_entry_from_update_chain(discard_index);
	}

	bool shift_left = false;
	long range_start = NONE;
	long range_end = NONE;

	if (discard_index != NONE)
	{
		range_start = MIN(discard_index, insert_position);
		range_end = MAX(discard_index, insert_position);

		if (discard_index > insert_position)
		{
			shift_left = false;
		}
		else if (discard_index < insert_position)
		{
			shift_left = true;
			range_end--;
			insert_position--;
		}
	}
	else if (insert_position < g_player_configuration_cache.data.total_occupied_slots)
	{
		range_start = insert_position;
		range_end = g_player_configuration_cache.data.total_occupied_slots;
		shift_left = false;
	}

	match_assert(THIS_FILE, 510, insert_position>=0);
	match_assert(THIS_FILE, 511, insert_position<k_max_player_configuration_cache_members);

	if (range_end > range_start)
	{
		match_assert(THIS_FILE, 516, range_start>=0);
		match_assert(THIS_FILE, 517, range_end>=0);
		match_assert(THIS_FILE, 518, range_start<k_max_player_configuration_cache_members);
		match_assert(THIS_FILE, 519, range_end<k_max_player_configuration_cache_members);

		if (shift_left)
		{
			for (long index = range_start + 1; index <= range_end; index++)
			{
				g_player_configuration_cache.data.entries[index - 1] = g_player_configuration_cache.data.entries[index];
			}
		}
		else
		{
			for (long index = range_end - 1; index >= range_start; index--)
			{
				g_player_configuration_cache.data.entries[index + 1] = g_player_configuration_cache.data.entries[index];
			}
		}

		long delta = shift_left ? -1 : 1;

		for (long index = 0; index < k_max_player_configuration_cache_members; index++)
		{
			if (g_player_configuration_cache.data.entries[index].previous_access_index >= range_start &&
				g_player_configuration_cache.data.entries[index].previous_access_index <= range_end)
			{
				g_player_configuration_cache.data.entries[index].previous_access_index = (short)(g_player_configuration_cache.data.entries[index].previous_access_index + delta);
			}

			if (g_player_configuration_cache.data.entries[index].next_access_index >= range_start &&
				g_player_configuration_cache.data.entries[index].next_access_index <= range_end)
			{
				g_player_configuration_cache.data.entries[index].next_access_index = (short)(g_player_configuration_cache.data.entries[index].next_access_index + delta);
			}

			if (g_player_configuration_cache.data.entries[index].previous_update_index >= range_start &&
				g_player_configuration_cache.data.entries[index].previous_update_index <= range_end)
			{
				g_player_configuration_cache.data.entries[index].previous_update_index = (short)(g_player_configuration_cache.data.entries[index].previous_update_index + delta);
			}

			if (g_player_configuration_cache.data.entries[index].next_update_index >= range_start &&
				g_player_configuration_cache.data.entries[index].next_update_index <= range_end)
			{
				g_player_configuration_cache.data.entries[index].next_update_index = (short)(g_player_configuration_cache.data.entries[index].next_update_index + delta);
			}
		}

		if (g_player_configuration_cache.data.first_access_index >= range_start &&
			g_player_configuration_cache.data.first_access_index <= range_end)
		{
			g_player_configuration_cache.data.first_access_index += delta;
		}

		if (g_player_configuration_cache.data.last_access_index >= range_start &&
			g_player_configuration_cache.data.last_access_index <= range_end)
		{
			g_player_configuration_cache.data.last_access_index += delta;
		}

		if (g_player_configuration_cache.data.first_update_index >= range_start &&
			g_player_configuration_cache.data.first_update_index <= range_end)
		{
			g_player_configuration_cache.data.first_update_index += delta;
		}

		if (g_player_configuration_cache.data.last_update_index >= range_start &&
			g_player_configuration_cache.data.last_update_index <= range_end)
		{
			g_player_configuration_cache.data.last_update_index += delta;
		}
	}

	s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(insert_position);
	entry->next_access_index = (short)g_player_configuration_cache.data.first_access_index;
	entry->previous_access_index = NONE;
	entry->next_update_index = NONE;
	entry->previous_update_index = (short)g_player_configuration_cache.data.last_update_index;
	entry->flags = 0;
	entry->timestamp = get_configuration_timestamp();

	extract_cached_data_from_player_configuration(&entry->player_data, identifier, configuration, NULL);

	if (g_player_configuration_cache.data.first_access_index != NONE &&
		g_player_configuration_cache.data.first_access_index != insert_position)
	{
		s_player_configuration_cache_entry *first_access_entry = get_player_configuration_cache_entry(g_player_configuration_cache.data.first_access_index);
		first_access_entry->previous_access_index = (short)insert_position;
	}

	g_player_configuration_cache.data.first_access_index = insert_position;

	if (g_player_configuration_cache.data.last_access_index == NONE)
	{
		g_player_configuration_cache.data.last_access_index = insert_position;
	}

	if (g_player_configuration_cache.data.last_update_index != NONE &&
		g_player_configuration_cache.data.last_update_index != insert_position)
	{
		s_player_configuration_cache_entry *last_update_entry = get_player_configuration_cache_entry(g_player_configuration_cache.data.last_update_index);
		last_update_entry->next_update_index = (short)insert_position;
	}

	g_player_configuration_cache.data.last_update_index = insert_position;

	if (g_player_configuration_cache.data.first_update_index == NONE)
	{
		g_player_configuration_cache.data.first_update_index = insert_position;
	}

	if (discard_index == NONE)
	{
		match_assert(THIS_FILE, 642, g_player_configuration_cache.data.total_occupied_slots<k_max_player_configuration_cache_members);
		g_player_configuration_cache.data.total_occupied_slots++;
	}

	g_cache_dirty = true;
	result = insert_position;

	return result;
}

static void remove_entry_from_update_chain(long index)
{
	s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(index);

	if (entry->previous_update_index != NONE)
	{
		s_player_configuration_cache_entry *previous_entry = get_player_configuration_cache_entry(entry->previous_update_index);
		match_assert(THIS_FILE, 385, previous_entry->next_update_index == index);
		previous_entry->next_update_index = entry->next_update_index;
	}

	if (entry->next_update_index != NONE)
	{
		s_player_configuration_cache_entry *next_entry = get_player_configuration_cache_entry(entry->next_update_index);
		match_assert(THIS_FILE, 391, next_entry->previous_update_index == index);
		next_entry->previous_update_index = entry->previous_update_index;
	}

	if (g_player_configuration_cache.data.first_update_index == index)
	{
		g_player_configuration_cache.data.first_update_index = entry->next_update_index;
	}

	if (g_player_configuration_cache.data.last_update_index == index)
	{
		g_player_configuration_cache.data.last_update_index = entry->previous_update_index;
	}
}

void player_configuration_cache_update_recent_player(s_network_session_player const *player)
{
	match_assert(THIS_FILE, 881, g_player_configuration_cache_initialized);
	match_assert(THIS_FILE, 882, player);
	match_assert(THIS_FILE, 883, !player_identifier_is_guest(&player->player_identifier));
	match_assert(THIS_FILE, 884, !player_identifier_is_fake(&player->player_identifier));

	internal_player_configuration_cache_update_recent_player(&player->player_identifier, &player->current_player_data, false, true);
}

static void internal_player_configuration_cache_update_recent_player(
	s_player_identifier const *identifier,
	s_player_configuration const *configuration,
	bool is_local,
	bool is_recent)
{
	match_assert(THIS_FILE, 782, g_player_configuration_cache_initialized);
	match_assert(THIS_FILE, 783, identifier);
	match_assert(THIS_FILE, 784, configuration);
	match_assert(THIS_FILE, 785, !player_identifier_is_guest(identifier));
	match_assert(THIS_FILE, 786, !player_identifier_is_fake(identifier));

	bool changed = false;
	bool need_update = false;
	long insert_pos = 0;
	long cache_index = internal_find_player_configuration_cache_entry(identifier, &insert_pos);

	if (cache_index == NONE)
	{
		cache_index = internal_insert_cache_member_at_index(identifier, insert_pos, configuration);
		changed = true;
	}
	else
	{
		s_player_configuration_cache_entry *member = get_player_configuration_cache_entry(cache_index);
		s_cached_player_configuration new_data;

		extract_cached_data_from_player_configuration(&new_data, identifier, configuration, &member->player_data);
		changed = csmemcmp(&member->player_data, &new_data, sizeof(s_cached_player_configuration)) != 0;

		if (changed)
		{
			if (csmemcmp(&new_data.identifier, &member->player_data.identifier, sizeof(s_player_identifier)) != 0)
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:player-configuration: upload desired, player identifier changed"));
			}

			if (csmemcmp(&new_data.leaderboard_data, &member->player_data.leaderboard_data, sizeof(s_online_player_configuration_leaderboard_data)) != 0)
			{
				if (new_data.leaderboard_data.skill_level_overall != member->player_data.leaderboard_data.skill_level_overall)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"logic:player-configuration: upload desired,skill level overall changed[%d!=%d]",
						new_data.leaderboard_data.skill_level_overall,
						member->player_data.leaderboard_data.skill_level_overall));
				}
			}

			if (csmemcmp(new_data.player_name, member->player_data.player_name, sizeof(new_data.player_name)) != 0)
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:player-configuration: upload desired,leaderboard data changed"));
			}

			csmemcpy(&member->player_data, &new_data, sizeof(s_cached_player_configuration));
		}

		SET_FLAG(member->flags, _entry_flag_download_desired_bit, false);
		SET_FLAG(member->flags, _entry_flag_never_downloaded_bit, false);

		unsigned long new_timestamp = get_configuration_timestamp();

		if (new_timestamp != member->timestamp)
		{
			need_update = true;
		}

		member->timestamp = new_timestamp;
	}

	match_assert(THIS_FILE, 851, cache_index!=NONE);

	s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(cache_index);

	if (is_local && changed)
	{
		SET_FLAG(entry->flags, _entry_flag_upload_desired_bit, true);
	}

	SET_FLAG(entry->flags, _entry_flag_is_local_bit, is_local);

	if (is_recent)
	{
		changed = changed || !TEST_BIT(entry->flags, _entry_flag_is_recent_bit);
		SET_FLAG(entry->flags, _entry_flag_is_recent_bit, is_recent);
	}

	pop_entry_to_top_of_update_chain(cache_index);

	if (changed || need_update)
	{
		g_cache_dirty = true;
	}
}

static void pop_entry_to_top_of_update_chain(long index)
{
	if (g_player_configuration_cache.data.first_update_index != index)
	{
		remove_entry_from_update_chain(index);

		if (g_player_configuration_cache.data.first_update_index != NONE)
		{
			s_player_configuration_cache_entry *first_entry = get_player_configuration_cache_entry(g_player_configuration_cache.data.first_update_index);
			match_assert(THIS_FILE, 442, first_entry->previous_update_index == NONE);
			first_entry->previous_update_index = (short)index;
		}

		s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(index);
		entry->previous_update_index = NONE;
		entry->next_update_index = (short)g_player_configuration_cache.data.first_update_index;
		g_player_configuration_cache.data.first_update_index = index;
	}
}

void player_configuration_cache_update_local_player(s_player_identifier const *identifier, s_player_configuration const *configuration)
{
	match_assert(THIS_FILE, 894, g_player_configuration_cache_initialized);
	match_assert(THIS_FILE, 895, identifier);
	match_assert(THIS_FILE, 896, configuration);
	match_assert(THIS_FILE, 897, !player_identifier_is_guest(identifier));
	match_assert(THIS_FILE, 898, !player_identifier_is_fake(identifier));

	internal_player_configuration_cache_update_recent_player(identifier, configuration, true, false);
}

void c_recent_player_iterator::begin()
{
	match_assert(THIS_FILE, 906, g_player_configuration_cache_initialized);

	m_current_index = g_player_configuration_cache.data.first_update_index;
}

bool c_recent_player_iterator::get_next_recent_player(s_cached_player_configuration *player_data)
{
	match_assert(THIS_FILE, 913, g_player_configuration_cache_initialized);

	bool result = false;

	if (m_current_index != NONE)
	{
		s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(m_current_index);
		m_current_index = entry->next_update_index;

		while (entry != NULL &&
			(TEST_BIT(entry->flags, _entry_flag_is_local_bit) ||
			!TEST_BIT(entry->flags, _entry_flag_is_recent_bit) ||
			!online_xuid_is_valid((s_xuid const *)&entry->player_data.identifier) ||
			online_xuid_is_team((s_xuid const *)&entry->player_data.identifier) ||
			online_xuid_is_guest_account((s_xuid const *)&entry->player_data.identifier) ||
			entry->player_data.player_name[0] == 0))
		{
			if (m_current_index != NONE)
			{
				entry = get_player_configuration_cache_entry(m_current_index);
				m_current_index = entry->next_update_index;
			}
			else
			{
				entry = NULL;
			}
		}

		if (entry != NULL)
		{
			if (player_data != NULL)
			{
				csmemcpy(player_data, &entry->player_data, sizeof(s_cached_player_configuration));
			}

			result = true;
		}
	}

	return result;
}

static bool validate_player_configuration_cache()
{
	bool valid = true;
	c_static_flags<k_max_player_configuration_cache_members> visited;

	if (g_player_configuration_cache.version != k_player_configuration_cache_version)
	{
		valid = false;
	}

	if (g_player_configuration_cache.data.total_occupied_slots < 0 ||
		g_player_configuration_cache.data.total_occupied_slots > k_max_player_configuration_cache_members)
	{
		valid = false;
	}

	for (long index = 0; valid && index < g_player_configuration_cache.data.total_occupied_slots; index++)
	{
		s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(index);

		if (index > 0)
		{
			s_player_configuration_cache_entry *previous_entry = get_player_configuration_cache_entry(index - 1);

			if (csmemcmp(&previous_entry->player_data.identifier, &entry->player_data.identifier, sizeof(s_player_identifier)) >= 0)
			{
				valid = false;
			}
		}

		if (valid)
		{
			s_player_appearance appearance;
			player_configuration_cache_fill_appearance_data(&appearance, &entry->player_data);
			valid = player_appearance_valid(&appearance);
		}

		if (valid)
		{
			valid = !player_identifier_is_guest(&entry->player_data.identifier) &&
				!player_identifier_is_fake(&entry->player_data.identifier);
		}
	}

	if ((g_player_configuration_cache.data.first_access_index == NONE || g_player_configuration_cache.data.last_access_index == NONE) &&
		g_player_configuration_cache.data.first_access_index != g_player_configuration_cache.data.last_access_index)
	{
		valid = false;
	}

	if (g_player_configuration_cache.data.first_access_index != NONE &&
		(g_player_configuration_cache.data.first_access_index < 0 ||
		g_player_configuration_cache.data.first_access_index >= g_player_configuration_cache.data.total_occupied_slots))
	{
		valid = false;
	}

	if (g_player_configuration_cache.data.last_access_index != NONE &&
		(g_player_configuration_cache.data.last_access_index < 0 ||
		g_player_configuration_cache.data.last_access_index >= g_player_configuration_cache.data.total_occupied_slots))
	{
		valid = false;
	}

	if ((g_player_configuration_cache.data.first_update_index == NONE || g_player_configuration_cache.data.last_update_index == NONE) &&
		g_player_configuration_cache.data.first_update_index != g_player_configuration_cache.data.last_update_index)
	{
		valid = false;
	}

	if (g_player_configuration_cache.data.first_update_index != NONE &&
		(g_player_configuration_cache.data.first_update_index < 0 ||
		g_player_configuration_cache.data.first_update_index >= g_player_configuration_cache.data.total_occupied_slots))
	{
		valid = false;
	}

	if (g_player_configuration_cache.data.last_update_index != NONE &&
		(g_player_configuration_cache.data.last_update_index < 0 ||
		g_player_configuration_cache.data.last_update_index >= g_player_configuration_cache.data.total_occupied_slots))
	{
		valid = false;
	}

	if (valid && g_player_configuration_cache.data.first_access_index != NONE)
	{
		visited.clear();
		long current_index = g_player_configuration_cache.data.first_access_index;
		long count;

		for (count = 0; valid && count < g_player_configuration_cache.data.total_occupied_slots; count++)
		{
			if (visited.test(current_index))
			{
				valid = false;
			}
			else
			{
				visited.set(current_index, true);
				s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(current_index);

				if (count == 0)
				{
					if (entry->previous_access_index != NONE)
					{
						valid = false;
					}
				}
				else if (entry->previous_access_index < 0 || entry->previous_access_index >= g_player_configuration_cache.data.total_occupied_slots)
				{
					valid = false;
				}

				if (count + 1 == g_player_configuration_cache.data.total_occupied_slots)
				{
					if (entry->next_access_index != NONE || current_index != g_player_configuration_cache.data.last_access_index)
					{
						valid = false;
					}
				}
				else if (entry->next_access_index < 0 || entry->next_access_index >= g_player_configuration_cache.data.total_occupied_slots)
				{
					valid = false;
				}
				else
				{
					s_player_configuration_cache_entry *next_entry = get_player_configuration_cache_entry(entry->next_access_index);

					if (next_entry->previous_access_index != current_index)
					{
						valid = false;
					}

					current_index = entry->next_access_index;
				}
			}
		}
	}

	if (valid && g_player_configuration_cache.data.first_update_index != NONE)
	{
		visited.clear();
		long current_index = g_player_configuration_cache.data.first_update_index;
		long count;

		for (count = 0; valid && count < g_player_configuration_cache.data.total_occupied_slots; count++)
		{
			if (visited.test(current_index))
			{
				valid = false;
			}
			else
			{
				visited.set(current_index, true);
				s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(current_index);

				if (count == 0)
				{
					if (entry->previous_update_index != NONE)
					{
						valid = false;
					}
				}
				else if (entry->previous_update_index < 0 || entry->previous_update_index >= g_player_configuration_cache.data.total_occupied_slots)
				{
					valid = false;
				}

				if (count + 1 == g_player_configuration_cache.data.total_occupied_slots)
				{
					if (entry->next_update_index != NONE || current_index != g_player_configuration_cache.data.last_update_index)
					{
						valid = false;
					}
				}
				else if (entry->next_update_index < 0 || entry->next_update_index >= g_player_configuration_cache.data.total_occupied_slots)
				{
					valid = false;
				}
				else
				{
					s_player_configuration_cache_entry *next_entry = get_player_configuration_cache_entry(entry->next_update_index);

					if (next_entry->previous_update_index != current_index)
					{
						valid = false;
					}

					current_index = entry->next_update_index;
				}
			}
		}
	}

	return valid;
}

void player_configuration_cache_add_download_requests(
	long available_spec_slots,
	s_online_stat_spec *specs,
	long available_stat_slots,
	s_online_stat *stats,
	long available_stat_strings,
	s_network_leaderboard_string *stat_strings,
	long *specs_used,
	long *stats_used,
	long *stat_strings_used)
{
	match_assert(THIS_FILE, 1204, g_player_configuration_cache_initialized);

	long spec_index = 0;
	long stat_index = 0;
	long string_index = 0;

	for (long index = 0; index < g_player_configuration_cache.data.total_occupied_slots; index++)
	{
		if (TEST_BIT(g_player_configuration_cache.data.entries[index].flags, _entry_flag_download_desired_bit))
		{
			if (available_spec_slots > 0 && available_stat_slots >= k_online_player_configuration_stat_count && available_stat_strings > 0)
			{
				s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(index);
				s_cached_player_configuration *member = &entry->player_data;

				match_assert(THIS_FILE, 1220, available_spec_slots);
				csmemcpy(&specs[spec_index].identifier, &member->identifier, sizeof(s_player_identifier));
				specs[spec_index].leaderboard_identifier.value = k_online_player_configuration_leaderboard_id;
				specs[spec_index].number_of_stats = k_online_player_configuration_stat_count;
				specs[spec_index].stats = &stats[stat_index];
				spec_index++;
				available_spec_slots--;

				match_assert(THIS_FILE, 1229, available_stat_slots);
				match_assert(THIS_FILE, 1230, available_stat_strings);
				stats[stat_index].identifier = _leaderboard_statistic_player_name;
				stats[stat_index].type = _online_stat_type_string;
				stats[stat_index].string_value = &stat_strings[string_index];
				stat_index++;
				string_index++;
				available_stat_slots--;
				available_stat_strings--;

				for (long long_index = 0; long_index < k_online_player_configuration_long_stat_count; long_index++)
				{
					match_assert(THIS_FILE, 1242, available_stat_slots);
					stats[stat_index].identifier = (e_leaderboard_statistic)(long_index + 1);
					stats[stat_index].type = _online_stat_type_long;
					stats[stat_index].long_value = 0;
					stat_index++;
					available_stat_slots--;
				}
			}
			else
			{
				break;
			}
		}
	}

	if (specs_used != NULL)
	{
		*specs_used = spec_index;
	}

	if (stats_used != NULL)
	{
		*stats_used = stat_index;
	}

	if (stat_strings_used != NULL)
	{
		*stat_strings_used = string_index;
	}
}

void player_configuration_cache_process_downloaded_stats(long spec_count, s_online_stat_spec *specs)
{
	match_assert(THIS_FILE, 1276, g_player_configuration_cache_initialized);

	for (long index = 0; index < spec_count; index++)
	{
		s_online_stat_spec *spec = &specs[index];

		if (spec->leaderboard_identifier.value == k_online_player_configuration_leaderboard_id &&
			spec->number_of_stats == k_online_player_configuration_stat_count)
		{
			long insert_position = 0;
			long cache_index = internal_find_player_configuration_cache_entry(&spec->identifier, &insert_position);

			if (cache_index != NONE)
			{
				s_online_stat *entry_stats = spec->stats;
				long found_count = 0;
				long empty_stats = 0;
				long long_values[k_online_player_configuration_long_stat_count];

				if (entry_stats[0].type == _online_stat_type_none)
				{
					empty_stats++;
				}
				else if (entry_stats[0].type == _online_stat_type_string && entry_stats[0].string_value != NULL)
				{
					found_count++;
				}

				for (long stat_index = 0; stat_index < k_online_player_configuration_long_stat_count; stat_index++)
				{
					if (entry_stats[stat_index + 1].type == _online_stat_type_none)
					{
						empty_stats++;
					}
					else if (entry_stats[stat_index + 1].type == _online_stat_type_long)
					{
						long_values[stat_index] = spec->stats[stat_index + 1].long_value;
						found_count++;
					}
				}

				if (found_count + empty_stats == k_online_player_configuration_stat_count)
				{
					s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(cache_index);

					if (found_count == k_online_player_configuration_stat_count)
					{
						ustrnzcpy(entry->player_data.player_name, entry_stats[0].string_value->string, NUMBEROF(entry->player_data.player_name));
						csmemcpy(&entry->player_data.leaderboard_data, long_values, sizeof(s_online_player_configuration_leaderboard_data));
						SET_FLAG(entry->flags, _entry_flag_never_downloaded_bit, false);
					}

					entry->timestamp = get_configuration_timestamp();
					SET_FLAG(entry->flags, _entry_flag_download_desired_bit, false);
				}
			}
		}
	}
}

void player_configuration_cache_add_upload_requests(
	long available_spec_slots,
	s_online_stat_spec *specs,
	long available_stat_slots,
	s_online_stat *stats,
	long available_stat_strings,
	s_network_leaderboard_string *stat_strings,
	long *specs_used,
	long *stats_used,
	long *stat_strings_used)
{
	match_assert(THIS_FILE, 1358, g_player_configuration_cache_initialized);

	long spec_index = 0;
	long stat_index = 0;
	long string_index = 0;

	for (long index = 0; index < g_player_configuration_cache.data.total_occupied_slots; index++)
	{
		if (TEST_BIT(g_player_configuration_cache.data.entries[index].flags, _entry_flag_upload_desired_bit))
		{
			if (available_spec_slots > 0 && available_stat_slots >= k_online_player_configuration_stat_count)
			{
				s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(index);
				s_cached_player_configuration *member = &entry->player_data;
				s_leaderboard_long_values long_values;

				match_assert(THIS_FILE, 1423, sizeof(s_leaderboard_long_values) == sizeof(s_online_player_configuration_leaderboard_data));
				csmemcpy(&long_values, &member->leaderboard_data, sizeof(s_online_player_configuration_leaderboard_data));

				match_assert(THIS_FILE, 1426, available_spec_slots);
				csmemcpy(&specs[spec_index].identifier, &member->identifier, sizeof(s_player_identifier));
				specs[spec_index].leaderboard_identifier.value = k_online_player_configuration_leaderboard_id;
				specs[spec_index].number_of_stats = k_online_player_configuration_stat_count;
				specs[spec_index].stats = &stats[stat_index];
				spec_index++;
				available_spec_slots--;

				match_assert(THIS_FILE, 1388, available_stat_slots);
				match_assert(THIS_FILE, 1389, available_stat_strings);
				csmemcpy(stat_strings[string_index].string, member->player_name, sizeof(member->player_name));
				stats[stat_index].identifier = _leaderboard_statistic_player_name;
				stats[stat_index].type = _online_stat_type_string;
				stats[stat_index].string_value = &stat_strings[string_index];
				stat_index++;
				string_index++;
				available_stat_slots--;
				available_stat_strings--;

				for (long long_index = 0; long_index < k_online_player_configuration_long_stat_count; long_index++)
				{
					match_assert(THIS_FILE, 1406, available_stat_slots);
					stats[stat_index].identifier = (e_leaderboard_statistic)(long_index + 1);
					stats[stat_index].type = _online_stat_type_long;
					stats[stat_index].long_value = long_values.values[long_index];
					stat_index++;
					available_stat_slots--;
				}
			}
			else
			{
				break;
			}
		}
	}

	if (specs_used != NULL)
	{
		*specs_used = spec_index;
	}

	if (stats_used != NULL)
	{
		*stats_used = stat_index;
	}

	if (stat_strings_used != NULL)
	{
		*stat_strings_used = string_index;
	}
}

void player_configuration_cache_process_uploaded_stats(long spec_count, s_online_stat_spec *specs)
{
	match_assert(THIS_FILE, 1440, g_player_configuration_cache_initialized);

	for (long index = 0; index < spec_count; index++)
	{
		s_online_stat_spec *spec = &specs[index];

		if (spec->leaderboard_identifier.value == k_online_player_configuration_leaderboard_id &&
			spec->number_of_stats == k_online_player_configuration_stat_count)
		{
			long insert_position = 0;
			long cache_index = internal_find_player_configuration_cache_entry(&spec->identifier, &insert_position);

			if (cache_index != NONE)
			{
				s_online_stat *stats = spec->stats;
				long valid_count = 0;

				if (stats[0].type == _online_stat_type_string)
				{
					valid_count++;
				}

				for (long stat_index = 0; stat_index < k_online_player_configuration_long_stat_count; stat_index++)
				{
					if (stats[stat_index + 1].type == _online_stat_type_long)
					{
						valid_count++;
					}
				}

				if (valid_count == k_online_player_configuration_stat_count)
				{
					s_player_configuration_cache_entry *entry = get_player_configuration_cache_entry(cache_index);
					SET_FLAG(entry->flags, _entry_flag_upload_desired_bit, false);
				}
			}
		}
	}
}

void player_configuration_cache_fill_appearance_data(s_player_appearance *player_appearance, s_cached_player_configuration const *player_data)
{
	match_assert(THIS_FILE, 1485, player_appearance);
	match_assert(THIS_FILE, 1486, player_data);

	player_appearance_initialize(player_appearance);
	csmemcpy(player_appearance->change_color_index, player_data->leaderboard_data.change_color_index, sizeof(player_appearance->change_color_index));
	player_appearance->player_character_type = player_data->leaderboard_data.player_character_type;
	player_appearance->emblem_info.foreground_emblem_index = player_data->leaderboard_data.emblem_info.foreground_emblem_index;
	player_appearance->emblem_info.background_emblem_index = player_data->leaderboard_data.emblem_info.background_emblem_index;
	player_appearance->emblem_info.flags = player_data->leaderboard_data.emblem_info.flags;

	match_assert(THIS_FILE, 1495, player_appearance_valid(player_appearance));
}

#ifdef DEBUG
void player_configuration_cache_test()
{
	long iteration;

	set_local_random_seed(0);
	player_configuration_cache_initialize();

	for (iteration = 0; iteration < k_player_configuration_cache_test_iteration_count; iteration++)
	{
		s_player_identifier identifier;
		s_cached_player_configuration configuration;

		csmemset(&identifier, 0, sizeof(identifier));
		((long *)&identifier)[0] = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1526, 1, 2 * k_max_player_configuration_cache_members);
		((long *)&identifier)[1] = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1527, 1, 2 * k_max_player_configuration_cache_members);
		((long *)&identifier)[2] = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1528, 1, 2 * k_max_player_configuration_cache_members);
		player_configuration_cache_get_player_data(&identifier, &configuration);

		if (!validate_player_configuration_cache())
		{
			error(_error_silent, "validate_player_configuration failed.");
		}
	}

	for (iteration = 0; iteration < k_player_configuration_cache_test_iteration_count; iteration++)
	{
		s_player_identifier identifier;
		s_network_session_player player;

		csmemset(&identifier, 0, sizeof(identifier));
		((long *)&identifier)[0] = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1545, 1, 2 * k_max_player_configuration_cache_members);
		((long *)&identifier)[1] = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1546, 1, 2 * k_max_player_configuration_cache_members);
		((long *)&identifier)[2] = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1547, 1, 2 * k_max_player_configuration_cache_members);
		csmemcpy(&player.player_identifier, &identifier, sizeof(player.player_identifier));
		csmemset(&player.current_player_data, 0, sizeof(player.current_player_data));
		player_configuration_cache_update_recent_player(&player);

		if (!validate_player_configuration_cache())
		{
			error(_error_silent, "validate_player_configuration failed.");
		}
	}
}
#endif
