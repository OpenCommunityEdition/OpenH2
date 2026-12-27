/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_file_verification.h"
#include "cseries/cseries_errors.h"
#include "game/scenarios_online_signatures.h"
#include "memory/data_compress.h"
#include "networking/logic/storage/network_storage_item.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\game\\scenarios_online_signatures.cpp"

enum
{
	k_online_signatures_buffer_max_size = 0x20000,
	k_online_signatures_decompressed_size = sizeof(s_online_scenario_signatures)
};

/* ---------- prototypes */

static bool scenarios_online_signatures_download_completed(c_network_storage_item_interface *interface_item);

/* ---------- globals */

static s_network_storage_item_definition g_scenarios_online_signatures_file_definition =
{
	_online_storage_location_title,
	L"online_signatures.dat",
	1,
	NULL,
	NULL,
	NULL,
	scenarios_online_signatures_download_completed
};

static c_network_storage_item_interface g_scenarios_online_signatures_file_interface(
	&g_scenarios_online_signatures_file_definition,
	k_online_signatures_buffer_max_size,
	k_data_decompression_scratch_size + k_online_signatures_decompressed_size);

/* ---------- code */

bool scenarios_online_signatures_start_download(e_controller_index controller_index)
{
	s_xuid xuid;
	xuid.userid = 0;
	xuid.user_flags = 0;

	scenarios_online_signatures_reset_downloaded_data();
	return g_scenarios_online_signatures_file_interface.begin_download(
		controller_index, xuid, FLAG(_network_storage_transmission_no_defaults_on_download_error_bit));
}

bool scenarios_online_signatures_downloading(void)
{
	bool downloading = false;
	if (g_scenarios_online_signatures_file_interface.valid() && g_scenarios_online_signatures_file_interface.download_in_progress())
	{
		downloading = true;
	}
	return downloading;
}

bool scenarios_online_signatures_ready(void)
{
	bool ready = false;
	if (g_scenarios_online_signatures_file_interface.valid() && g_scenarios_online_signatures_file_interface.ready())
	{
		ready = true;
	}
	return ready;
}

void scenarios_online_signatures_clear_ready_flag(void)
{
	scenarios_online_signatures_reset_downloaded_data();
	g_scenarios_online_signatures_file_interface.clear_ready_flag();
}

static bool scenarios_online_signatures_download_completed(c_network_storage_item_interface *interface_item)
{
	if (interface_item->ready() && interface_item->get_last_result() == _network_storage_queue_task_result_success)
	{
		byte const *compressed_buffer = interface_item->get_readonly_payload();
		unsigned long compressed_size = interface_item->get_payload_size();

		match_assert(THIS_FILE, 106, compressed_buffer);

		if (compressed_size > 0 && compressed_size <= k_online_signatures_buffer_max_size)
		{
			unsigned long decompressed_size = data_decompressed_size(compressed_buffer, compressed_size);

			if (decompressed_size == k_online_signatures_decompressed_size)
			{
				s_network_storage_file_header *temp_buffer;
				unsigned long temp_buffer_size;

				if (interface_item->get_temp_buffer(&temp_buffer, &temp_buffer_size))
				{
					unsigned long const scratch_size = k_data_decompression_scratch_size;
					match_assert(THIS_FILE, 131, temp_buffer_size>=k_online_signatures_buffer_max_size+scratch_size+decompressed_size);

					void *scratch_buffer = offset_pointer(temp_buffer, k_online_signatures_buffer_max_size);
					void *decompressed_buffer = offset_pointer(temp_buffer, k_online_signatures_buffer_max_size + scratch_size);

					match_assert(THIS_FILE, 136, offset_pointer(compressed_buffer, compressed_size)<=scratch_buffer);
					match_assert(THIS_FILE, 137, offset_pointer(scratch_buffer, scratch_size)<=decompressed_buffer);

					unsigned long actual_size = 0;
					if (runtime_data_decompress(compressed_buffer, compressed_size, decompressed_buffer, &actual_size,
						decompressed_size, scratch_size, scratch_buffer))
					{
						return scenarios_online_signatures_load_downloaded_data((s_online_scenario_signatures const *)decompressed_buffer);
					}
					else
					{
						error(_error_silent, "NETWORK STORAGE: error decompressing online signatures structure (failed to decompress, %d/%d bytes)",
							actual_size, decompressed_size);
					}
				}
				else
				{
					error(_error_silent, "NETWORK STORAGE: error decompressing online signatures structure (temp buffer not available)");
				}
			}
			else
			{
				error(_error_silent, "NETWORK STORAGE: error decompressing online signatures structure (compressed size %d, invalid decompressed size %d != expected %d",
					compressed_size, decompressed_size, k_online_signatures_decompressed_size);
			}
		}
		else
		{
			error(_error_silent, "NETWORK STORAGE: error decompressing online signatures structure (invalid compressed size %d outside (0, %d))",
				compressed_size, k_online_signatures_buffer_max_size);
		}

		return false;
	}

	return false;
}
