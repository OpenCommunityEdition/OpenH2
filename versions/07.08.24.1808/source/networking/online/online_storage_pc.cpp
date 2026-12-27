/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/online_storage_xbox.h"

/* The PC has no online storage. The name of this file is inferred. */

/* ---------- public code */

e_online_storage_request_results online_storage_start_buffer_upload(
	e_controller_index controller_index,
	e_online_storage_location location,
	s_xuid const *source_id,
	wchar_t const *filename,
	byte *source_buffer,
	long source_buffer_length,
	long *result_index)
{
	return _online_storage_request_unknown_error;
}

e_online_storage_request_results online_storage_start_buffer_download(
	e_controller_index controller_index,
	e_online_storage_location location,
	s_xuid const *source_id,
	wchar_t const *filename,
	byte *desintation_buffer,
	long desintation_buffer_length,
	long *result_index)
{
	return _online_storage_request_unknown_error;
}

e_online_storage_request_results online_storage_start_package_upload(
	e_controller_index controller_index,
	e_online_storage_location location,
	s_xuid const *source_id,
	wchar_t const *filename,
	char const *local_source_folder,
	long *result_index)
{
	return _online_storage_request_unknown_error;
}

e_online_storage_request_results online_storage_start_package_download(
	e_controller_index controller_index,
	e_online_storage_location location,
	s_xuid const *source_id,
	wchar_t const *filename,
	char const *local_destination_folder,
	long *result_index)
{
	return _online_storage_request_unknown_error;
}

e_online_storage_request_results online_storage_conclude_buffer_download_task(
	long index,
	dword *bytes_found,
	dword *bytes_recieved)
{
	return _online_storage_request_unknown_error;
}

bool online_storage_get_progress_ratio(
	long index,
	real *progress_ratio)
{
	return false;
}
