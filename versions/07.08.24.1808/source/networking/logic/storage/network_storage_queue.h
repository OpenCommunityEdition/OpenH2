#ifndef __NETWORK_STORAGE_QUEUE_H__
#define __NETWORK_STORAGE_QUEUE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/online_storage.h"

/* ---------- constants */

enum e_network_storage_queue_task_status
{
	_network_storage_queue_task_status_invalid = 0,
	_network_storage_queue_task_status_queued,
	_network_storage_queue_task_status_in_progress,
	_network_storage_queue_task_status_completed,
	k_network_storage_total_queue_task_states
};

enum e_network_storage_queue_task_result
{
	_network_storage_queue_task_result_invalid = 0,
	_network_storage_queue_task_result_success,
	_network_storage_queue_task_result_unknown_error,
	_network_storage_queue_task_result_service_error,
	_network_storage_queue_task_result_permission_error,
	_network_storage_queue_task_result_location_error,
	_network_storage_queue_task_result_file_not_found,
	_network_storage_queue_task_result_communication_failed,
	_network_storage_queue_task_result_crc_failed,
	_network_storage_queue_task_result_buffer_size_mismatch,
	_network_storage_queue_task_result_header_invalid,
	_network_storage_queue_task_result_old_version,
	_network_storage_queue_task_result_new_version,
	_network_storage_queue_task_result_aborted,
	k_network_storage_total_queue_task_results
};

/* ---------- forward declarations */

class c_network_storage_item_interface;

/* ---------- types */

struct s_network_storage_file_header
{
	dword network_storage_crc_value;
	dword network_storage_version_number;
	dword network_storage_total_size;
	dword network_storage_padding_of_the_future;
};

/* ---------- prototypes */

void network_storage_queue_stop_task(long id);
long network_storage_queue_upload_item(c_network_storage_item_interface *item, s_network_storage_file_header *buffer, long buffer_size);
long network_storage_queue_download_item(c_network_storage_item_interface *item, s_network_storage_file_header *buffer, long buffer_size);
e_network_storage_queue_task_status network_storage_queue_get_item_status(long queue_id);
bool network_storage_queue_get_item_progress(long queue_id, real *progress_ratio);
void network_storage_handle_task_result(long task, e_online_storage_request_results input_code);
void network_storage_initialize();
void network_storage_dispose();
void network_storage_queue_update();
void network_storage_queue_stop_all_tasks();
void network_storage_queue_clear();

#endif // __NETWORK_STORAGE_QUEUE_H__
