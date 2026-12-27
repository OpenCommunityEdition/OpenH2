#ifndef __ONLINE_STORAGE_H__
#define __ONLINE_STORAGE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_online_storage_location
{
	_online_storage_location_title = 0,
	_online_storage_location_user,
	_online_storage_location_team,

	k_online_storage_location_count
};

enum e_online_storage_request_results
{
	_online_storage_request_success = 0,
	_online_storage_request_unknown_error,
	_online_storage_request_service_error,
	_online_storage_request_permission_error,
	_online_storage_request_location_error,
	_online_storage_request_file_not_found,
	_online_storage_request_communication_error,

	k_total_online_storage_request_results
};

#endif // __ONLINE_STORAGE_H__
