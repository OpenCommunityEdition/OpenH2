/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "memory/crc.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/logic/storage/network_storage_queue.h"
#include "networking/online/online.h"
#include "networking/online/online_storage.h"
#include "networking/online/online_storage_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\logic\\storage\\network_storage_queue.cpp"

enum e_network_storage_queues
{
	_network_storage_upload_queue = 0,
	_network_storage_download_queue,
	k_total_network_storage_queues,
};

enum e_network_storage_queue_constants
{
	k_max_entries_in_each_queue = 16,
	k_max_queue_member_count = 32,
};

/* ---------- types */

struct s_network_storage_queue_member
{
	c_network_storage_item_interface *item_instance;
	long online_task_index;
	unsigned long buffer_size;
	s_network_storage_file_header *buffer;
	unsigned long bytes_recieved;
};

/* ---------- prototypes */

static void network_storage_queue_dispose_member(long id, e_network_storage_queue_task_result result_code);
static s_network_storage_queue_member *get_queue_member(long id);
static void clear_queue_member(long id);
static long find_available_slot_in_member_list();
static long find_available_slot_in_queue(long queue_index);

/* ---------- globals */

static long const max_active_entries_in_queue[k_total_network_storage_queues] = { 1, 1 };
static long g_network_storage_queue[k_total_network_storage_queues][k_max_entries_in_each_queue];
static s_network_storage_queue_member g_network_storage_queue_members[k_max_queue_member_count];

/* ---------- code */

void network_storage_queue_stop_task(long id)
{
	network_storage_queue_dispose_member(id, _network_storage_queue_task_result_aborted);
}

static void network_storage_queue_dispose_member(long id, e_network_storage_queue_task_result result_code)
{
	s_network_storage_queue_member *member = get_queue_member(id);

	if (member->item_instance != NULL)
	{
		if (member->online_task_index != NONE)
		{
			online_task_dispose(member->online_task_index);
		}

		member->item_instance->notify_task_completed(result_code);

		if (member->item_instance->get_type() == _network_storage_item_temp_buffer &&
			member->item_instance->get_queue_id() == NONE)
		{
			member->item_instance->abort_online_task();
			member->item_instance->dispose_temp_buffer();
		}

		clear_queue_member(id);

		for (long queue_index = 0; queue_index < k_total_network_storage_queues; queue_index++)
		{
			long *queue = g_network_storage_queue[queue_index];

			for (long entry_index = 0; entry_index < k_max_entries_in_each_queue; entry_index++)
			{
				if (queue[entry_index] == id)
				{
					queue[entry_index] = NONE;
				}
				if (entry_index > 0 && queue[entry_index - 1] == NONE)
				{
					queue[entry_index - 1] = queue[entry_index];
					queue[entry_index] = NONE;
				}
			}
		}
	}
}

static s_network_storage_queue_member *get_queue_member(long id)
{
	match_assert(THIS_FILE, 55, id >= 0);
	match_assert(THIS_FILE, 56, id < k_max_queue_member_count);
	return &g_network_storage_queue_members[id];
}

static void clear_queue_member(long id)
{
	s_network_storage_queue_member *member = get_queue_member(id);
	member->item_instance = NULL;
	member->online_task_index = NONE;
	member->buffer_size = 0;
	member->buffer = NULL;
}

void network_storage_queue_clear()
{
	csmemset(g_network_storage_queue, NONE, sizeof(g_network_storage_queue));

	for (long id = 0; id < k_max_queue_member_count; id++)
	{
		clear_queue_member(id);
	}
}

void network_storage_queue_stop_all_tasks()
{
	for (long id = 0; id < k_max_queue_member_count; id++)
	{
		network_storage_queue_stop_task(id);
	}
}

void network_storage_initialize()
{
	network_storage_queue_clear();
}

void network_storage_dispose()
{
	network_storage_queue_stop_all_tasks();
	network_storage_queue_clear();
}

void network_storage_queue_update()
{
	for (long queue_index = 0; queue_index < k_total_network_storage_queues; queue_index++)
	{
		long const *queue = g_network_storage_queue[queue_index];
		long max_active_members = max_active_entries_in_queue[queue_index];
		long active_members = 0;
		long entry_index = 0;

		for (entry_index = 0; entry_index < k_max_entries_in_each_queue; entry_index++)
		{
			long id = queue[entry_index];
			if (id != NONE)
			{
				s_network_storage_queue_member const *member = get_queue_member(id);
				match_assert(THIS_FILE, 212, member->item_instance != NULL);
				if (member->online_task_index != NONE)
				{
					active_members++;
				}
			}
		}

		entry_index = 0;
		bool stop_processing = false;
		while (entry_index < k_max_entries_in_each_queue && active_members < max_active_members && !stop_processing)
		{
			long id = queue[entry_index];
			if (id != NONE)
			{
				s_network_storage_queue_member *member = get_queue_member(id);
				match_assert(THIS_FILE, 231, member->item_instance != NULL);
				bool download_skipped = false;

				if (member->online_task_index == NONE)
				{
					match_assert(THIS_FILE, 237, member->item_instance);
					match_assert(THIS_FILE, 238, member->item_instance->get_definition());

					c_network_storage_item_interface const *item_instance = member->item_instance;
					s_network_storage_item_definition const *item_definition = item_instance->get_definition();
					e_controller_index controller_index = item_instance->get_controller_index();
					s_xuid source_id = item_instance->get_source_xuid();
					e_online_storage_location online_location = item_definition->online_location;
					wchar_t const *filename = item_definition->online_filename;
					e_online_storage_request_results result = _online_storage_request_success;
					long task = NONE;

					switch (queue_index)
					{
					case _network_storage_upload_queue:
						{
							s_network_storage_item_definition const *definition = member->item_instance->get_definition();
							short type = member->item_instance->get_type();
							if (type == _network_storage_item_package_file)
							{
								match_assert(THIS_FILE, 262, definition->local_directory != NULL);
								result = online_storage_start_package_upload(controller_index, online_location, &source_id, filename, definition->local_directory, &task);
							}
							else
							{
								match_assert(THIS_FILE, 268, member->buffer != NULL);
								match_assert(THIS_FILE, 269, member->buffer_size != 0);
								result = online_storage_start_buffer_upload(controller_index, online_location, &source_id, filename, (byte *)member->buffer, member->buffer_size, &task);
							}
						}
						break;

					case _network_storage_download_queue:
						{
							s_network_storage_item_definition const *definition = member->item_instance->get_definition();
							short type = member->item_instance->get_type();
							if (member->item_instance->get_simulation_type() == _network_storage_item_simulation_download)
							{
								download_skipped = true;
							}
							else if (type == _network_storage_item_package_file)
							{
								match_assert(THIS_FILE, 293, definition->local_directory != NULL);
								result = online_storage_start_package_download(controller_index, online_location, &source_id, filename, definition->local_directory, &task);
							}
							else
							{
								if (type == _network_storage_item_temp_buffer)
								{
									unsigned long temp_buffer_size = 0;
									match_assert(THIS_FILE, 302, member->buffer == NULL);
									if (member->item_instance->allocate_temp_buffer(&member->buffer, &temp_buffer_size))
									{
										member->buffer_size = member->item_instance->get_total_maximum_size();
										match_assert(THIS_FILE, 308, member->buffer_size<=temp_buffer_size);
									}
									else
									{
										download_skipped = true;
										stop_processing = true;
									}
								}
								if (!download_skipped)
								{
									match_assert(THIS_FILE, 321, member->buffer != NULL);
									match_assert(THIS_FILE, 322, member->buffer_size != 0);
									result = online_storage_start_buffer_download(controller_index, online_location, &source_id, filename, (byte *)member->buffer, member->buffer_size, &task);
								}
							}
						}
						break;
					}

					if (!download_skipped)
					{
						if (result == _online_storage_request_success)
						{
							match_assert(THIS_FILE, 336, task!=NONE);
							member->online_task_index = task;
							result = _online_storage_request_unknown_error;
							active_members++;
						}
						else
						{
							e_network_storage_queue_task_result result_code = _network_storage_queue_task_result_unknown_error;
							switch (result)
							{
							case _online_storage_request_service_error:
								result_code = _network_storage_queue_task_result_service_error;
								break;
							case _online_storage_request_permission_error:
								result_code = _network_storage_queue_task_result_permission_error;
								break;
							case _online_storage_request_location_error:
								result_code = _network_storage_queue_task_result_location_error;
								break;
							case _online_storage_request_file_not_found:
								result_code = _network_storage_queue_task_result_file_not_found;
								break;
							default:
								result_code = _network_storage_queue_task_result_unknown_error;
								break;
							}
							network_storage_queue_dispose_member(id, result_code);
							if (entry_index + 1 < k_max_entries_in_each_queue)
							{
								entry_index--;
							}
							stop_processing = true;
						}
					}
				}
			}
			entry_index++;
		}
	}
}

long network_storage_queue_upload_item(c_network_storage_item_interface *item, s_network_storage_file_header *buffer, long buffer_size)
{
	long member_index = find_available_slot_in_member_list();
	match_assert(THIS_FILE, 394, member_index!=NONE);

	long queue_entry_index = find_available_slot_in_queue(_network_storage_upload_queue);
	match_assert(THIS_FILE, 398, queue_entry_index!=NONE);

	if (item->get_type() == _network_storage_item_read_only_buffer ||
		item->get_type() == _network_storage_item_read_write_buffer)
	{
		match_assert(THIS_FILE, 403, buffer);
		match_assert(THIS_FILE, 404, buffer_size);
		crc_new(&buffer->network_storage_crc_value);
		crc_checksum_buffer(&buffer->network_storage_crc_value, buffer, buffer_size);
	}
	else
	{
		match_assert(THIS_FILE, 412, buffer==NULL);
		match_assert(THIS_FILE, 413, buffer_size==0);
	}

	g_network_storage_queue_members[member_index].item_instance = item;
	g_network_storage_queue_members[member_index].online_task_index = NONE;
	g_network_storage_queue_members[member_index].buffer_size = buffer_size;
	g_network_storage_queue_members[member_index].buffer = buffer;
	g_network_storage_queue[_network_storage_upload_queue][queue_entry_index] = member_index;

	return member_index;
}

static long find_available_slot_in_member_list()
{
	long result = NONE;

	for (long index = 0; result == NONE && index < k_max_queue_member_count; index++)
	{
		if (g_network_storage_queue_members[index].item_instance == NULL)
		{
			result = index;
		}
	}

	return result;
}

static long find_available_slot_in_queue(long queue_index)
{
	match_assert(THIS_FILE, 144, queue_index>=0);
	match_assert(THIS_FILE, 145, queue_index<k_total_network_storage_queues);

	long result = NONE;

	for (long index = 0; result == NONE && index < k_max_entries_in_each_queue; index++)
	{
		if (g_network_storage_queue[queue_index][index] == NONE)
		{
			result = index;
		}
	}

	return result;
}

long network_storage_queue_download_item(c_network_storage_item_interface *item, s_network_storage_file_header *buffer, long buffer_size)
{
	long member_index = find_available_slot_in_member_list();
	match_assert(THIS_FILE, 434, member_index!=NONE);

	long queue_entry_index = find_available_slot_in_queue(_network_storage_download_queue);
	match_assert(THIS_FILE, 438, queue_entry_index!=NONE);

	g_network_storage_queue_members[member_index].item_instance = item;
	g_network_storage_queue_members[member_index].online_task_index = NONE;
	g_network_storage_queue_members[member_index].buffer_size = buffer_size;
	g_network_storage_queue_members[member_index].buffer = buffer;
	g_network_storage_queue[_network_storage_download_queue][queue_entry_index] = member_index;

	return member_index;
}

e_network_storage_queue_task_status network_storage_queue_get_item_status(long queue_id)
{
	e_network_storage_queue_task_status status = _network_storage_queue_task_status_invalid;
	s_network_storage_queue_member const *member = get_queue_member(queue_id);

	if (member->item_instance != NULL)
	{
		if (member->online_task_index != NONE)
		{
			status = _network_storage_queue_task_status_in_progress;
		}
		else
		{
			status = _network_storage_queue_task_status_queued;
		}
	}

	return status;
}

bool network_storage_queue_get_item_progress(long queue_id, real *progress_ratio)
{
	match_assert(THIS_FILE, 476, progress_ratio);

	bool result = false;
	s_network_storage_queue_member const *member = get_queue_member(queue_id);
	match_assert(THIS_FILE, 480, member->item_instance != NULL);

	if (member->online_task_index != NONE)
	{
		result = online_storage_get_progress_ratio(member->online_task_index, progress_ratio);
	}
	else
	{
		*progress_ratio = 0.0f;
		result = true;
	}

	return result;
}

void network_storage_handle_task_result(long task, e_online_storage_request_results input_code)
{
	long member_index = NONE;

	for (long search_index = 0; search_index < k_max_queue_member_count; search_index++)
	{
		if (g_network_storage_queue_members[search_index].item_instance != NULL &&
			g_network_storage_queue_members[search_index].online_task_index == task)
		{
			member_index = search_index;
			break;
		}
	}

	match_assert(THIS_FILE, 515, member_index>=0 && member_index<k_max_queue_member_count);

	s_network_storage_queue_member *member = &g_network_storage_queue_members[member_index];
	e_online_task_type online_task_type = online_task_get_type(member->online_task_index);
	e_network_storage_queue_task_result result_code = _network_storage_queue_task_result_unknown_error;
	unsigned long bytes_found = 0;
	unsigned long bytes_recieved = 0;

	if (input_code == _online_storage_request_success && online_task_type == _online_task_network_storage_download_buffer)
	{
		input_code = online_storage_conclude_buffer_download_task(task, &bytes_found, &bytes_recieved);
	}

	switch (input_code)
	{
	case _online_storage_request_success:
		result_code = _network_storage_queue_task_result_success;
		break;
	case _online_storage_request_unknown_error:
		result_code = _network_storage_queue_task_result_unknown_error;
		break;
	case _online_storage_request_service_error:
		result_code = _network_storage_queue_task_result_service_error;
		break;
	case _online_storage_request_permission_error:
		result_code = _network_storage_queue_task_result_permission_error;
		break;
	case _online_storage_request_location_error:
		result_code = _network_storage_queue_task_result_location_error;
		break;
	case _online_storage_request_file_not_found:
		result_code = _network_storage_queue_task_result_file_not_found;
		break;
	case _online_storage_request_communication_error:
		result_code = _network_storage_queue_task_result_communication_failed;
		break;
	default:
		result_code = _network_storage_queue_task_result_unknown_error;
		break;
	}

	if (result_code == _network_storage_queue_task_result_success && online_task_type == _online_task_network_storage_download_buffer)
	{
		if (bytes_found > member->buffer_size)
		{
			result_code = _network_storage_queue_task_result_buffer_size_mismatch;
		}
		else if (bytes_found != bytes_recieved)
		{
			result_code = _network_storage_queue_task_result_communication_failed;
		}
		else
		{
			match_assert(THIS_FILE, 584, bytes_recieved <= member->buffer_size);
			result_code = member->item_instance->validate_buffer_contents(member->buffer, bytes_recieved);
		}
	}

	network_storage_queue_dispose_member(member_index, result_code);
}
