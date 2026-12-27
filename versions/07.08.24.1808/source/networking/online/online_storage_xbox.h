#ifndef __ONLINE_STORAGE_XBOX_H__
#define __ONLINE_STORAGE_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/online/online.h"
#include "networking/online/online_storage.h"

/* ---------- prototypes */

e_online_storage_request_results online_storage_start_buffer_upload(e_controller_index controller_index, e_online_storage_location location, s_xuid const *source_id, wchar_t const *filename, byte *source_buffer, long source_buffer_length, long *result_index);
e_online_storage_request_results online_storage_start_buffer_download(e_controller_index controller_index, e_online_storage_location location, s_xuid const *source_id, wchar_t const *filename, byte *desintation_buffer, long desintation_buffer_length, long *result_index);
e_online_storage_request_results online_storage_conclude_buffer_download_task(long index, dword *bytes_found, dword *bytes_recieved);
e_online_storage_request_results online_storage_start_package_upload(e_controller_index controller_index, e_online_storage_location location, s_xuid const *source_id, wchar_t const *filename, char const *local_source_folder, long *result_index);
e_online_storage_request_results online_storage_start_package_download(e_controller_index controller_index, e_online_storage_location location, s_xuid const *source_id, wchar_t const *filename, char const *local_destination_folder, long *result_index);
bool online_storage_get_progress_ratio(long index, real *progress_ratio);

#endif // __ONLINE_STORAGE_XBOX_H__
