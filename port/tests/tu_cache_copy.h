#pragma once

/* ---------- cache copy services */

/* TU controls the copy buffer size and lifetime. Supply physical pages in place of texture storage. */
static void *copy_buffer;
static bool allow_save_copy;

void *texture_cache_malloc(long size, e_texture_cache_allocation speed, char const *, long, void *user_data,
	void (*idle)(void *, void *), void (*terminate)(void *, void *))
{
	CHECK(!copy_buffer && speed == _texture_cache_allocation_fast);
	CHECK(!user_data);
	if (idle == game_state_idle_save_game_block)
	{
		CHECK(terminate == game_state_terminate_save_game_block && size == xbox_game_state_globals.buffer_size);
		if (!allow_save_copy)
			return NULL;
		return _physical_memory_malloc(_memory_stage_game_initialize, "save copy", size, 0, __FILE__, __LINE__);
	}
	CHECK(!idle && terminate == cache_file_copy_texture_cache_termination_proc);
	CHECK(size == (cache_file_copy_globals.current_request.action == _cache_file_load_action_precache_level
		? 256 * 1024 : MEG));
	copy_buffer = XPhysicalAlloc(size, 0x61000, 0, PAGE_READWRITE);
	CHECK(copy_buffer);
	return copy_buffer;
}

void texture_cache_free(void *buffer, char const *, long)
{
	if (buffer && buffer == xbox_game_state_globals.stolen_buffer)
	{
		CHECK(xbox::async_test_completion_flag(&xbox_game_state_globals.write_done));
		physical_memory_free(buffer);
		return;
	}
	CHECK(copy_buffer && copy_buffer == buffer && XPhysicalFree(buffer));
	copy_buffer = NULL;
}

/* No pending reads at close, developer display, live game or downloaded content. */
void status_printf(char const *, ...) { abort(); }
bool game_in_progress(void) { return false; }
e_map_id network_get_last_session_map_id(void) { abort(); }
bool multiplayer_game_hopper_map_is_downloadable(e_map_id) { abort(); }
char const *levels_get_path(e_campaign_id, e_map_id) { abort(); }
bool levels_verify_downloaded_map_checksum(e_map_id, unsigned long) { abort(); }
c_network_event::c_network_event(void) { abort(); }
bool c_network_event::query(e_network_event_level) { abort(); }
void c_network_event::generate(char *, ...) { abort(); }

/* ---------- complete map copies */

enum e_test_copy_stop
{
	_keep_copying,
	_stop_during_copy,
	_stop_while_pending
};

static void check_map_copy(char const *path, e_test_copy_stop stop)
{
	CHECK(cache_files_get_file_status(path) == _cache_file_not_loaded);
	CHECK(cache_files_copy_map_start_only(path, _cache_file_load_action_request_level));
	CHECK(cache_files_get_file_status(path) == _cache_file_pending);
	CHECK(cache_files_get_load_action(path) == _cache_file_load_action_request_level);
	if (stop == _stop_while_pending)
	{
		cache_files_copy_stop(path);
		CHECK(cache_files_get_file_status(path) == _cache_file_pending);
		CHECK(cache_files_get_load_action(path) == _cache_file_load_action_precache_level);
	}

	s_cache_file_copy_globals &copy = cache_file_copy_globals;
	e_map_file_index slot = k_no_cached_map_file_index;
	while (cache_files_copy_in_progress())
	{
		cache_files_copy_do_work();
		if (stop == _stop_during_copy && copy.copy_state == _cache_copy_state_verify_copy_map_data)
		{
			CHECK(SDL_WaitSemaphoreTimeout(paused, 5000));
			CHECK(!xbox::async_test_completion_flag(&copy.copy_task_is_done));
			CHECK(cache_files_get_file_status(path) == _cache_file_loading);
			slot = copy.copying_to_map_file_index;
			cache_files_copy_stop(path);
			cache_files_copy_do_work();
			CHECK(copy.copy_state == _cache_copy_state_halt && copy_buffer);
			SDL_SignalSemaphore(resume_worker);
		}
		async_yield_until_done(&copy.copy_task_is_done, false);
	}
	CHECK(!copy_buffer && !async_tasks_in_queue() && !errors);
	CHECK(!file_handle_is_valid(copy.source_file_handle));
	if (stop == _stop_during_copy)
	{
		CHECK(copy.finish_reason == _cache_copy_finish_reason_canceled);
		CHECK(slot >= k_first_cached_map_file && slot < k_cached_map_files_count);
		s_cache_file_header empty;
		SDL_memset(&empty, 0, sizeof(empty));
		s_cached_map_file *file = cached_map_file_get(slot);
		CHECK(!SDL_memcmp(&file->header, &empty, sizeof(empty)));
		check_slot_header(file);
		CHECK(cache_files_get_file_status(path) == _cache_file_not_loaded);
		return;
	}

	CHECK(copy.finish_reason == _cache_copy_finish_reason_copied);
	CHECK(cache_files_get_file_status(path) == _cache_file_loaded);
	CHECK(cache_files_individual_map_progress(path) == 1.0f);
	CHECK(!cache_files_copy_map_start_only(path, _cache_file_load_action_request_level));
	s_cache_file_header header;
	CHECK(cache_file_open(path, &header));
	check_slot_header(cached_map_file_get(cache_file_globals.open_map_file_index));
	s_dvd_file const *file = dvd_find_file(path);
	CHECK(file && header.size == file->size);
	CHECK(!SDL_strcasecmp(path, header.path.get_string()));

	byte *buffer = (byte *)XPhysicalAlloc(0x41000, 0x61000, 0, PAGE_READWRITE);
	CHECK(buffer);
	for (long offset = sizeof(header); offset < header.size; )
	{
		long size = MIN(header.size - offset, k_transfer_size);
		check_read(buffer, path, offset, size, size);
		offset += size;
	}
	CHECK(XPhysicalFree(buffer));
	cache_file_close();
}

static void check_map_copies(int count, char **paths)
{
	CHECK(count >= k_cached_map_files_count);
	for (long i = 0; i < count; i++)
	{
		if (i == count - 1)
		{
			pause_worker_on(_async_completion_retry);
			check_map_copy(paths[i], _stop_during_copy);
			dispose_worker_pause();
		}
		check_map_copy(paths[i], i == count - 1 ? _stop_while_pending : _keep_copying);
	}
	for (e_map_file_index i = k_first_cached_map_file; i < k_cached_map_files_count; i++)
		CHECK(cache_map_file_is_loaded(i));
	printf("Verified TU map publication, cancellation and pending precache on one worker, map count %d\n", count);
}
