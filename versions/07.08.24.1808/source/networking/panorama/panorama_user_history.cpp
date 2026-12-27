/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/integer_math.h"
#include "networking/network_event.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/panorama/panorama_user_history.h"

#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\networking\\panorama\\panorama_user_history.cpp"

/* the levels that have to be played for an achievement: the first two do not count */
static unsigned long const k_min_campaign_map_index = 2;
static unsigned long const k_max_campaign_map_index = 14;
static unsigned long const k_max_multiplayer_map_index = 22;
static unsigned long const k_max_variant_index = 38;

/* ---------- macros */

#define PANORAMA_USER_HISTORY_BLOCK_SIZE(block) \
	(sizeof(s_panorama_user_history_block) - (k_max_history_entry_count - (block).map_history_count) * sizeof(s_panorama_map_history))

/* ---------- public code */

c_panorama_user_history::c_panorama_user_history(void)
{
	m_state = NULL;
	m_signed_in = false;
	m_have_query_results = false;
	m_download_pending = false;
	m_upload_pending = false;
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));
	csmemset(&m_local_history_block, 0, sizeof(m_local_history_block));
	csmemset(&m_pending_history_block, 0, sizeof(m_pending_history_block));
}

void c_panorama_user_history::initialize(void)
{
}

void c_panorama_user_history::dispose(void)
{
	if (m_upload_pending)
	{
		match_assert(THIS_FILE, 41, !m_download_pending);
		cancel_upload();
	}

	if (m_download_pending)
	{
		match_assert(THIS_FILE, 47, !m_upload_pending);
		cancel_download();
	}
}

void c_panorama_user_history::update(void)
{
	if (m_state)
	{
		(this->*m_state)();
	}
}

void c_panorama_user_history::signin_state_changed(long signin_state)
{
	if (m_upload_pending)
	{
		match_assert(THIS_FILE, 74, !m_download_pending);
		cancel_upload();
		NETWORK_EVENT(_network_event_level_warning, ("user history: upload aborted due to signin state change"));
	}

	if (m_download_pending)
	{
		match_assert(THIS_FILE, 81, !m_upload_pending);
		cancel_download();
		NETWORK_EVENT(_network_event_level_warning, ("user history: download aborted due to signin state change"));
	}

	if (signin_state == _xlive_signin_state_signed_in_to_live)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("user history: new user logged in, starting download"));
		m_signed_in = true;
		m_have_query_results = false;
		csmemset(&m_local_history_block, 0, sizeof(m_local_history_block));
		csmemset(&m_pending_history_block, 0, sizeof(m_pending_history_block));
		start_download();
	}
	else
	{
		m_signed_in = false;
	}
}

bool c_panorama_user_history::start_download(void)
{
	if (m_upload_pending)
	{
		match_assert(THIS_FILE, 122, !m_download_pending);
		return false;
	}

	cancel_download();
	NETWORK_EVENT(_network_event_level_verbose, ("user history: state changed to 'start_download'"));
	m_state = &c_panorama_user_history::begin_download;
	m_download_pending = true;

	return true;
}

bool c_panorama_user_history::cancel_download(void)
{
	bool cancelled = false;

	if (m_download_pending)
	{
		match_assert(THIS_FILE, 146, !m_upload_pending);

		if (xlive_overlapped_is_pending(&m_overlapped))
		{
			XCancelOverlapped(&m_overlapped);
		}

		csmemset(&m_overlapped, 0, sizeof(m_overlapped));
		m_download_pending = false;
		NETWORK_EVENT(_network_event_level_verbose, ("user history: state changed to 'NONE'"));
		m_state = NULL;
		m_have_query_results = false;
		cancelled = true;
	}

	return cancelled;
}

bool c_panorama_user_history::download_pending(void) const
{
	return m_download_pending;
}

void c_panorama_user_history::handle_multiplayer_map_loaded(e_map_id map_id, s_map_id const *custom_map_id, s_game_variant const *game_variant)
{
	bool found = false;

	if (!m_signed_in)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("user history: failed to add game because user is not signed into Live"));
	}
	else if (!m_have_query_results)
	{
		NETWORK_EVENT(_network_event_level_error, ("user history: failed to add game because previous history not available"));
	}
	else
	{
		match_assert(THIS_FILE, 193, custom_map_id!=NULL);
		match_assert(THIS_FILE, 194, game_variant!=NULL);
		match_assert(THIS_FILE, 195, m_have_query_results);
		match_assert(THIS_FILE, 196, !m_download_pending);

		for (long game_type_index = 0; game_type_index < k_number_of_game_engine_types; game_type_index++)
		{
			m_local_history_block.game_type_histories[game_type_index] <<= 1;
			match_assert(THIS_FILE, 206, (m_local_history_block.game_type_histories[game_type_index] & 0x1) == 0);
		}
		m_local_history_block.game_type_histories[game_variant->game_engine_index] |= 0x1;

		for (long map_index = 0; map_index < m_local_history_block.map_history_count; map_index++)
		{
			s_panorama_map_history *map_history = &m_local_history_block.map_histories[map_index];

			map_history->games <<= 1;
			/* the parenthesis stands in the wrong place: maps of the user are never equal */
			if (map_history->map_id == map_id)
			{
				if (map_history->map_id != NONE || csmemcmp(&map_history->custom_map_id.hash, &custom_map_id->hash, sizeof(crypto_hash) == 0))
				{
					map_history->games |= 0x1;
					found = true;
				}
			}
			else if (map_history->games == 0)
			{
				long bytes_to_move = (m_local_history_block.map_history_count - map_index - 1) * sizeof(s_panorama_map_history);

				match_assert(THIS_FILE, 233, bytes_to_move >= 0);
				if (bytes_to_move > 0)
				{
					csmemmove(map_history, &m_local_history_block.map_histories[map_index + 1], bytes_to_move);
					csmemset(&m_local_history_block.map_histories[m_local_history_block.map_history_count], 0, sizeof(s_panorama_map_history));
					map_index--;
				}
				m_local_history_block.map_history_count--;
			}
		}

		if (!found)
		{
			if (m_local_history_block.map_history_count >= k_max_history_entry_count)
			{
				long oldest_map_index = 0;
				unsigned long oldest_games = 0;

				for (long map_index = 0; map_index < k_max_history_entry_count; map_index++)
				{
					if (m_local_history_block.map_histories[map_index].games > oldest_games)
					{
						oldest_map_index = map_index;
						oldest_games = m_local_history_block.map_histories[map_index].games;
					}
				}

				long bytes_to_move = (k_max_history_entry_count - oldest_map_index - 1) * sizeof(s_panorama_map_history);

				m_local_history_block.map_history_count = k_max_history_entry_count;
				s_panorama_map_history *oldest_map_history = &m_local_history_block.map_histories[oldest_map_index];
				match_assert(THIS_FILE, 273, bytes_to_move >= 0);
				if (bytes_to_move > 0)
				{
					csmemmove(oldest_map_history, &m_local_history_block.map_histories[oldest_map_index + 1], bytes_to_move);
					csmemset(&m_local_history_block.map_histories[m_local_history_block.map_history_count], 0, sizeof(s_panorama_map_history));
				}
				m_local_history_block.map_history_count--;
			}

			match_assert(THIS_FILE, 282, m_local_history_block.map_history_count < k_max_history_entry_count);

			m_local_history_block.map_histories[m_local_history_block.map_history_count].map_id = map_id;
			m_local_history_block.map_histories[m_local_history_block.map_history_count].custom_map_id = *custom_map_id;
			m_local_history_block.map_histories[m_local_history_block.map_history_count].games = 0x1;
			m_local_history_block.map_history_count++;
		}

		cancel_upload();
		start_upload();
	}
}

bool c_panorama_user_history::add_campaign_map(e_map_id map_id, short difficulty, short *lowest_difficulty)
{
	bool new_difficulty_valid = false;
	long map_index = panorama_presence_get_campaign_map(map_id);

	*lowest_difficulty = NONE;
	if (map_index != NONE)
	{
		if (map_index >= k_min_campaign_map_index)
		{
			match_assert(THIS_FILE, 321, map_index<=k_max_campaign_map_index);
			error(
				_error_silent,
				"achievements: add campaign map.  before completed %d, before difficulty %d",
				m_local_history_block.campaign_maps_completed,
				m_local_history_block.campaign_map_difficulties);

			bool completed = campaign_map_completed(map_index);
			short previous_difficulty = get_campaign_map_difficulty(map_index);
			if (!completed || difficulty > previous_difficulty)
			{
				bool previously_all_completed = all_campaign_maps_completed();
				short previous_lowest_difficulty = get_lowest_campaign_difficulty();

				set_campaign_map_completed(map_index);
				set_campaign_map_difficulty(map_index, difficulty);
				cancel_upload();
				start_upload();

				bool all_completed = all_campaign_maps_completed();
				short new_lowest_difficulty = get_lowest_campaign_difficulty();
				if (all_completed && (!previously_all_completed || new_lowest_difficulty > previous_lowest_difficulty))
				{
					*lowest_difficulty = new_lowest_difficulty;
					new_difficulty_valid = true;
				}

				error(
					_error_silent,
					"achievements: add campaign map.  after completed %d, after difficulty %d, new difficulty valid %d, new difficulty %d",
					m_local_history_block.campaign_maps_completed,
					m_local_history_block.campaign_map_difficulties,
					new_difficulty_valid,
					*lowest_difficulty);
			}
		}
	}
	else
	{
		match_vassert(THIS_FILE, 367, false, "Achievement History: Campaign map id unknown!");
	}

	return new_difficulty_valid;
}

void c_panorama_user_history::add_multiplayer_map(e_map_id map_id, s_game_variant const *game_variant, bool *all_maps_played, bool *all_variants_played)
{
	long map_index = panorama_presence_get_multiplayer_map(map_id) - 1;
	long variant_index = game_variant->description_index;
	bool changed = false;

	error(
		_error_silent,
		"achievements: add_multiplayer_session_to_achievement_history start.  map index: %d, variant index: %d, maps completed: 0x%x, variants completed: 0x%x",
		map_index,
		variant_index,
		m_local_history_block.multiplayer_maps_completed,
		m_local_history_block.variants_completed);

	if (map_index != NONE)
	{
		match_assert(THIS_FILE, 399, map_index<=k_max_multiplayer_map_index);
		if (!multiplayer_map_completed(map_index))
		{
			set_multiplayer_map_completed(map_index);
			changed = true;
			*all_maps_played = all_multiplayer_maps_completed();
			error(_error_silent, "achievements: new map completed.  all done? %d", all_multiplayer_maps_completed());
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("Achievement History: Multiplayer map unknown"));
	}

	if (variant_index != NONE && variant_index <= k_max_variant_index)
	{
		match_assert(THIS_FILE, 424, variant_index>=0);
		if (!variant_completed(variant_index))
		{
			set_variant_completed(variant_index);
			changed = true;
			*all_variants_played = all_variants_completed();
			error(_error_silent, "achievements: new variant completed.  all done? %d", all_variants_completed());
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("Achievement History: Multiplayer variant unknown"));
	}

	if (changed)
	{
		cancel_upload();
		start_upload();
	}
}

bool c_panorama_user_history::set_checkpoint(void const *checkpoint, unsigned long checkpoint_size, long checkpoint_index)
{
	match_assert(THIS_FILE, 462, checkpoint_index >= 0 && checkpoint_index < k_max_checkpoints_stored_on_live);

	bool success = false;

	if (m_signed_in && checkpoint != NULL)
	{
		success = crypto_hash_data(checkpoint, checkpoint_size, &m_local_history_block.checkpoint_hashes[checkpoint_index], checkpoint_size);
		m_local_history_block.checkpoints_valid[checkpoint_index] = success;
		cancel_upload();
		start_upload();
	}

	return success;
}

bool c_panorama_user_history::checkpoint_valid(long checkpoint_index) const
{
	match_assert(THIS_FILE, 480, checkpoint_index >= 0 && checkpoint_index < k_max_checkpoints_stored_on_live);

	return m_signed_in && m_have_query_results && m_local_history_block.checkpoints_valid[checkpoint_index];
}

bool c_panorama_user_history::checkpoint_matches(void const *checkpoint, unsigned long checkpoint_size) const
{
	bool matches = false;

	if (checkpoint_valid(0) || checkpoint_valid(1))
	{
		crypto_hash hash;

		if (crypto_hash_data(checkpoint, checkpoint_size, &hash, checkpoint_size))
		{
			matches = (checkpoint_valid(0) && crypto_hashes_equal(&hash, &m_local_history_block.checkpoint_hashes[0]))
				|| (checkpoint_valid(1) && crypto_hashes_equal(&hash, &m_local_history_block.checkpoint_hashes[1]));
		}
	}

	return matches;
}

long c_panorama_user_history::get_game_type_game_count(long game_engine_index) const
{
	if (m_have_query_results && game_engine_index >= k_first_usable_game_engine_type && game_engine_index <= k_last_usable_game_engine_type)
	{
		return count_bits(m_local_history_block.game_type_histories[game_engine_index]);
	}

	return 0;
}

long c_panorama_user_history::get_total_game_count(void) const
{
	long total_games = 0;

	for (long game_engine_index = 0; game_engine_index < NUMBEROF(m_local_history_block.game_type_histories); game_engine_index++)
	{
		total_games += get_game_type_game_count(game_engine_index);
	}
	match_assert(THIS_FILE, 522, total_games >= 0);

	return total_games;
}

long c_panorama_user_history::get_map_game_count(e_map_id map_id, s_map_id const *custom_map_id) const
{
	match_assert(THIS_FILE, 545, custom_map_id != NULL);

	unsigned long games = 0;

	if (!m_have_query_results)
	{
		return 0;
	}

	for (long map_index = 0; map_index < m_local_history_block.map_history_count; map_index++)
	{
		s_panorama_map_history const *map_history = &m_local_history_block.map_histories[map_index];

		/* the same mistake as in handle_multiplayer_map_loaded */
		if (map_history->map_id == map_id && (map_history->map_id != NONE || csmemcmp(&map_history->custom_map_id.hash, &custom_map_id->hash, sizeof(crypto_hash) == 0)))
		{
			games = map_history->games;
		}
	}

	if (games != 0)
	{
		return count_bits(games);
	}

	return 0;
}

void c_panorama_user_history::get_most_played_game_types(long *game_engine_indices, long *game_counts, unsigned long *count) const
{
	for (unsigned long rank = 0; rank < *count; rank++)
	{
		if (rank >= k_number_of_game_engine_types)
		{
			break;
		}

		long highest_game_count = 0;

		for (long game_engine_index = k_first_usable_game_engine_type; game_engine_index <= k_last_usable_game_engine_type; game_engine_index++)
		{
			long game_count = count_bits(m_local_history_block.game_type_histories[game_engine_index]);

			if (game_count > highest_game_count)
			{
				bool used = false;

				for (unsigned long i = 0; i < rank; i++)
				{
					if (game_engine_indices[i] == game_engine_index)
					{
						used = true;
						break;
					}
				}

				if (!used)
				{
					game_engine_indices[rank] = game_engine_index;
					game_counts[rank] = game_count;
					highest_game_count = game_count;
				}
			}
		}

		if (highest_game_count == 0)
		{
			*count = rank;
			break;
		}
	}
}

void c_panorama_user_history::get_most_played_maps(e_map_id *map_ids, s_map_id *custom_map_ids, long *game_counts, unsigned long *count) const
{
	for (unsigned long rank = 0; rank < *count; rank++)
	{
		if (rank >= m_local_history_block.map_history_count)
		{
			break;
		}

		long highest_game_count = 0;

		for (long map_index = 0; map_index < m_local_history_block.map_history_count; map_index++)
		{
			s_panorama_map_history const *map_history = &m_local_history_block.map_histories[map_index];
			long game_count = count_bits(map_history->games);

			if (game_count > highest_game_count)
			{
				bool used = false;

				for (unsigned long i = 0; i < rank; i++)
				{
					if (map_ids[i] == map_history->map_id
						&& (map_history->map_id == 0 || csmemcmp(&custom_map_ids[i], &map_history->custom_map_id, sizeof(s_map_id)) == 0))
					{
						used = true;
						break;
					}
				}

				if (!used)
				{
					map_ids[rank] = map_history->map_id;
					custom_map_ids[rank] = map_history->custom_map_id;
					game_counts[rank] = game_count;
					highest_game_count = game_count;
				}
			}
		}

		if (highest_game_count == 0)
		{
			*count = rank;
			break;
		}
	}
}

bool c_panorama_user_history::start_upload(void)
{
	if (m_download_pending)
	{
		match_assert(THIS_FILE, 690, !m_upload_pending);
		return false;
	}

	match_assert(THIS_FILE, 698, !m_upload_pending);

	cancel_upload();
	NETWORK_EVENT(_network_event_level_verbose, ("user history: state changed to 'start_upload'"));
	m_state = &c_panorama_user_history::begin_upload;
	m_upload_pending = true;

	return true;
}

bool c_panorama_user_history::cancel_upload(void)
{
	bool cancelled = false;

	if (m_upload_pending)
	{
		match_assert(THIS_FILE, 716, !m_download_pending);

		if (xlive_overlapped_is_pending(&m_overlapped))
		{
			XCancelOverlapped(&m_overlapped);
		}

		csmemset(&m_overlapped, 0, sizeof(m_overlapped));
		m_upload_pending = false;
		m_state = NULL;
		NETWORK_EVENT(_network_event_level_verbose, ("user history: state changed to 'NONE'"));
		cancelled = true;
	}

	return cancelled;
}

bool c_panorama_user_history::upload_pending(void) const
{
	return m_upload_pending;
}

/* ---------- private code */

void c_panorama_user_history::download_completed(void)
{
	NETWORK_EVENT(_network_event_level_verbose, ("user history: downloaded %u bytes", m_download_results.bytes_total));

	if (m_download_results.bytes_total != 0 && m_download_results.bytes_total != PANORAMA_USER_HISTORY_BLOCK_SIZE(m_pending_history_block))
	{
		NETWORK_EVENT(_network_event_level_error, ("User history block size is bad - did the struct definition change?"));
		XStorageDelete(0, m_server_path, NULL);
		csmemset(&m_pending_history_block, 0, sizeof(m_pending_history_block));
		csmemset(&m_local_history_block, 0, sizeof(m_local_history_block));
	}
	else
	{
		csmemcpy(&m_local_history_block, &m_pending_history_block, sizeof(m_local_history_block));
	}

	match_assert(THIS_FILE, 769, m_download_pending==true);

	m_download_pending = false;
	m_have_query_results = true;
	m_state = NULL;
	NETWORK_EVENT(_network_event_level_verbose, ("user history: state changed to 'NONE'"));
}

void c_panorama_user_history::begin_download(void)
{
	unsigned long server_path_length = NUMBEROF(m_server_path);
	unsigned long result = XStorageBuildServerPath(0, _xlive_storage_facility_per_user_title, NULL, 0, L"user_history", m_server_path, &server_path_length);

	if (result == ERROR_SUCCESS)
	{
		csmemset(&m_pending_history_block, 0, sizeof(m_pending_history_block));
		csmemset(&m_overlapped, 0, sizeof(m_overlapped));
		result = XStorageDownloadToMemory(0, m_server_path, sizeof(m_pending_history_block), &m_pending_history_block, sizeof(m_download_results), &m_download_results, &m_overlapped);
		if (result == ERROR_IO_PENDING)
		{
			m_state = &c_panorama_user_history::update_download;
			NETWORK_EVENT(_network_event_level_verbose, ("user history: state changed to 'pending_download'"));
		}
		else
		{
			match_assert(THIS_FILE, 824, result!=ERROR_SUCCESS);
			NETWORK_EVENT(_network_event_level_error, ("user history: failed to download history from Live: 0x%x", result));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("user history: failed to build server path on download: 0x%x", result));
	}

	if (m_state == &c_panorama_user_history::begin_download)
	{
		cancel_download();
	}
}

void c_panorama_user_history::update_download(void)
{
	unsigned long result;

	match_assert(THIS_FILE, 850, m_download_pending);
	match_assert(THIS_FILE, 851, !m_upload_pending);

	result = XGetOverlappedResult(&m_overlapped, NULL, false);
	switch (result)
	{
	case ERROR_SUCCESS:
		download_completed();
		break;
	case ERROR_IO_INCOMPLETE:
		break;
	default:
	{
		unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);
		if (extended_error == k_xlive_result_storage_file_not_found)
		{
			csmemset(&m_pending_history_block, 0, sizeof(m_pending_history_block));
			download_completed();
		}
		else if (extended_error == k_xlive_result_insufficient_buffer)
		{
			NETWORK_EVENT(_network_event_level_critical, ("User history block size is bad - did the struct definition change?"));
			XStorageDelete(0, m_server_path, NULL);
			csmemset(&m_pending_history_block, 0, sizeof(m_pending_history_block));
			download_completed();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("user history: async download failed result=0x%08X, extended_error=0x%08X", result, extended_error));
		}
		cancel_download();
		break;
	}
	}
}

void c_panorama_user_history::delete_history(void)
{
	XStorageDelete(0, m_server_path, NULL);
	csmemset(&m_pending_history_block, 0, sizeof(m_pending_history_block));
	csmemset(&m_local_history_block, 0, sizeof(m_local_history_block));
}

void c_panorama_user_history::begin_upload(void)
{
	unsigned long server_path_length = NUMBEROF(m_server_path);
	unsigned long result = XStorageBuildServerPath(0, _xlive_storage_facility_per_user_title, NULL, 0, L"user_history", m_server_path, &server_path_length);

	if (result == ERROR_SUCCESS)
	{
		csmemcpy(&m_pending_history_block, &m_local_history_block, sizeof(m_pending_history_block));
		csmemset(&m_overlapped, 0, sizeof(m_overlapped));
		result = XStorageUploadFromMemory(0, m_server_path, PANORAMA_USER_HISTORY_BLOCK_SIZE(m_pending_history_block), &m_pending_history_block, &m_overlapped);
		if (result == ERROR_IO_PENDING)
		{
			m_state = &c_panorama_user_history::update_upload;
			NETWORK_EVENT(_network_event_level_verbose, ("user history: state changed to 'pending_upload'"));
		}
		else
		{
			match_assert(THIS_FILE, 948, result!=ERROR_SUCCESS);
			NETWORK_EVENT(_network_event_level_error, ("user history: failed to upload history to Live: 0x%x", result));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("user history: failed to build server path on upload: 0x%x", result));
	}

	if (m_state == &c_panorama_user_history::begin_upload)
	{
		cancel_upload();
	}
}

void c_panorama_user_history::update_upload(void)
{
	unsigned long result;

	match_assert(THIS_FILE, 974, m_upload_pending);
	match_assert(THIS_FILE, 975, !m_download_pending);

	result = XGetOverlappedResult(&m_overlapped, NULL, false);
	switch (result)
	{
	case ERROR_SUCCESS:
		upload_completed();
		break;
	case ERROR_IO_INCOMPLETE:
		break;
	default:
	{
		unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);
		NETWORK_EVENT(_network_event_level_error, ("user history: async upload failed result=0x%08X, extended_error=0x%08X", result, extended_error));
		cancel_upload();
		break;
	}
	}
}

void c_panorama_user_history::upload_completed(void)
{
	match_assert(THIS_FILE, 1006, m_download_pending==false);

	m_upload_pending = false;
	m_state = NULL;
	NETWORK_EVENT(_network_event_level_verbose, ("user history: state changed to 'NONE'"));
}

bool c_panorama_user_history::campaign_map_completed(long map_index) const
{
	return TEST_BIT(m_local_history_block.campaign_maps_completed, map_index);
}

void c_panorama_user_history::set_campaign_map_completed(long map_index)
{
	SET_FLAG(m_local_history_block.campaign_maps_completed, map_index, true);
}

short c_panorama_user_history::get_campaign_map_difficulty(long map_index) const
{
	match_assert(THIS_FILE, 1031, 2*map_index < SIZEOF_BITS(dword));

	return static_cast<short>((m_local_history_block.campaign_map_difficulties & (3 << (2 * map_index))) >> (2 * map_index));
}

void c_panorama_user_history::set_campaign_map_difficulty(long map_index, short difficulty)
{
	match_assert(THIS_FILE, 1042, 2*map_index < SIZEOF_BITS(dword));
	match_assert(THIS_FILE, 1046, difficulty>=0);
	match_assert(THIS_FILE, 1047, difficulty<=3);

	m_local_history_block.campaign_map_difficulties &= ~(3 << (2 * map_index));
	m_local_history_block.campaign_map_difficulties |= difficulty << (2 * map_index);
}

bool c_panorama_user_history::multiplayer_map_completed(long map_index) const
{
	return TEST_BIT(m_local_history_block.multiplayer_maps_completed, map_index);
}

void c_panorama_user_history::set_multiplayer_map_completed(long map_index)
{
	SET_FLAG(m_local_history_block.multiplayer_maps_completed, map_index, true);
}

bool c_panorama_user_history::variant_completed(long variant_index) const
{
	return TEST_BIT_64(m_local_history_block.variants_completed, variant_index);
}

void c_panorama_user_history::set_variant_completed(long variant_index)
{
	SET_BIT_64(m_local_history_block.variants_completed, variant_index, true);
}

bool c_panorama_user_history::all_campaign_maps_completed(void) const
{
	bool all_completed = true;

	for (long map_index = k_min_campaign_map_index; map_index <= k_max_campaign_map_index; map_index++)
	{
		if (!campaign_map_completed(map_index))
		{
			all_completed = false;
			break;
		}
	}

	return all_completed;
}

short c_panorama_user_history::get_lowest_campaign_difficulty(void) const
{
	short lowest_difficulty = NONE;

	if (all_campaign_maps_completed())
	{
		lowest_difficulty = 3;
		for (long map_index = k_min_campaign_map_index; map_index <= k_max_campaign_map_index; map_index++)
		{
			short difficulty = get_campaign_map_difficulty(map_index);
			if (difficulty < lowest_difficulty)
			{
				lowest_difficulty = difficulty;
			}
		}
	}

	return lowest_difficulty;
}

bool c_panorama_user_history::all_multiplayer_maps_completed(void) const
{
	bool all_completed = true;

	for (long map_index = 0; map_index <= k_max_multiplayer_map_index; map_index++)
	{
		if (!multiplayer_map_completed(map_index))
		{
			all_completed = false;
			break;
		}
	}

	return all_completed;
}

bool c_panorama_user_history::all_variants_completed(void) const
{
	bool all_completed = true;

	for (long variant_index = 0; variant_index <= k_max_variant_index; variant_index++)
	{
		if (!variant_completed(variant_index))
		{
			all_completed = false;
			break;
		}
	}

	return all_completed;
}
