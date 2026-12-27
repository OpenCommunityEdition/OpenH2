#ifndef __NETWORK_MAP_DOWNLOAD_H__
#define __NETWORK_MAP_DOWNLOAD_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* why the client has stopped; the names are ours */
enum e_map_download_result
{
	_map_download_result_in_progress = NONE,
	_map_download_result_success = 0,
	_map_download_result_connection_lost,
	_map_download_result_file_exists,
	_map_download_result_file_error,
	_map_download_result_map_invalid,
	_map_download_result_path_error,
	_map_download_result_cancelled,
	_map_download_result_internal_error,
	k_map_download_result_count
};

enum e_map_download_flags
{
	_map_download_overwrite_bit = 0,
	k_map_download_flag_count
};

/* ---------- prototypes */

/* the names of these functions are ours */
bool network_map_download_server_start(void);
bool network_map_download_server_started(void);
void network_map_download_server_stop(bool close_sessions);
bool network_map_download_server_set_map(wchar_t const *map_path);

void network_map_download_start(unsigned long flags);
void network_map_download_cancel(void);
/* a value of e_map_download_result: NONE as long as a map is on its way, 0 when there is nothing to report, 1 to 7 the errors */
long network_map_download_get_status(void);
void network_map_download_clear_status(void);
long network_map_download_get_progress(void);

void network_map_download_update(void);

#endif // __NETWORK_MAP_DOWNLOAD_H__
