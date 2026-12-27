/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/game_lsp_statistics.h"
#include "game/game_options.h"
#include "memory/data_compress.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "networking/online/online_lsp_xbox.h"
#include "networking/tools/http_client.h"
#include "networking/tools/network_webstats.h"
#include "networking/transport/winsockx.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\tools\\network_webstats.cpp"

enum
{
	k_upload_retry_count = 3,
	k_upload_timeout_milliseconds = 120000,
	k_large_upload_buffer_size = 40960,
	k_small_upload_buffer_size = 1024,
	k_webstats_upload_version = 1,
};

/* ---------- types */

struct s_webstats_header
{
	unsigned long size;
	unsigned long version;
};

struct s_webstats_globals
{
	bool disabled;
	bool lsp_service_available;
	c_http_client upload_client;
	long unknownB84;
	byte *upload_buffer;
	long upload_buffer_size;
	unsigned long upload_buffer_count;
	bool upload_ready;
	long upload_fail_count;
	unsigned long timeout_time;
};

/* ---------- prototypes */

static void do_uploading_work(void);
static void upload_success(void);
static void upload_failed(void);
static long get_current_server_count(void);
static bool upload_step_is_taking_too_long(void);
static bool start_lsp_upload(void);
static bool start_raw_upload(void);

/* ---------- globals */

char const *k_webstats_upload_url = "/upload_server/stats.ashx";

static unsigned short k_lsp_upload_port = htons(1000);
static unsigned short k_raw_upload_port = htons(80);
static c_static_string<16> const k_raw_upload_servers[] =
{
	c_static_string<16>("131.107.36.90"),
};

s_webstats_globals g_webstats_globals = { false };

/* ---------- public code */

void network_webstats_memory_initialize(
	e_map_memory_configuration memory_configuration)
{
	long buffer_size = 0;

	if (map_memory_configuration_is_online_campaign(memory_configuration))
	{
		buffer_size = k_small_upload_buffer_size;
	}
	else if (!map_memory_configuration_is_campaign(memory_configuration))
	{
		buffer_size = k_large_upload_buffer_size;
	}

	if (buffer_size > 0)
	{
		match_assert(THIS_FILE, 108, g_webstats_globals.upload_buffer==NULL);
		g_webstats_globals.upload_buffer = (byte *)_physical_memory_malloc(
			_memory_stage_map_configuration,
			"webstats",
			buffer_size,
			0,
			THIS_FILE,
			109);
		g_webstats_globals.upload_buffer_size = buffer_size;
	}
}

void network_webstats_memory_dispose(
	void)
{
	if (g_webstats_globals.upload_buffer != NULL)
	{
		g_webstats_globals.upload_client.stop();
		physical_memory_free(g_webstats_globals.upload_buffer);
		g_webstats_globals.upload_buffer = NULL;
		g_webstats_globals.upload_buffer_size = 0;
		g_webstats_globals.upload_buffer_count = 0;
		g_webstats_globals.upload_ready = false;
	}
}

void network_webstats_update(
	void)
{
	bool lsp_available = online_lsp_service_available();

	if (g_webstats_globals.lsp_service_available != lsp_available)
	{
		g_webstats_globals.lsp_service_available = lsp_available;
		online_lsp_deactivate();
		g_webstats_globals.upload_client.stop();
		g_webstats_globals.upload_fail_count = 0;
	}
	else if (lsp_available && online_lsp_is_searching())
	{
		if (upload_step_is_taking_too_long())
		{
			upload_failed();
		}
		else
		{
			online_lsp_search_update();
			if (!online_lsp_is_searching() && !online_lsp_is_active())
			{
				upload_failed();
			}
		}
	}
	else if (g_webstats_globals.upload_ready)
	{
		if (lsp_available)
		{
			if (!online_lsp_is_active())
			{
				online_lsp_begin_search();
			}
			else
			{
				do_uploading_work();
			}
		}
		else if (!lsp_available)
		{
			do_uploading_work();
		}
	}
}

bool network_webstats_submit_game_results(
	s_game_results const *game_results)
{
	s_lsp_game_results lsp_game_results;

	match_assert(THIS_FILE, 212, game_results);

	load_game_results_into_webstats_structures(game_results, &lsp_game_results);

	return network_webstats_submit(&lsp_game_results, sizeof(lsp_game_results), "application/x-halo2pcr");
}

bool network_webstats_submit_campaign_level_complete_results(
	game_options const *options)
{
	s_lsp_campaign_level_complete_results lsp_results;

	match_assert(THIS_FILE, 223, options);

	load_campaign_level_complete_results_into_webstats_structures(options, &lsp_results);

	return network_webstats_submit(&lsp_results, sizeof(lsp_results), "application/x-halo2campaign");
}

bool network_webstats_submit(
	void const *buffer,
	long size,
	char const *content_type)
{
	bool success = false;

	match_assert(THIS_FILE, 239, buffer);
	match_assert(THIS_FILE, 240, content_type);

	if (g_webstats_globals.upload_buffer != NULL)
	{
		if (!g_webstats_globals.upload_ready && !g_webstats_globals.disabled)
		{
			unsigned long const k_upload_header_size = sizeof(s_webstats_header);
			unsigned long const k_upload_version = k_webstats_upload_version;
			void *scratch_buffer = texture_cache_malloc(k_data_compression_scratch_size,
				_texture_cache_allocation_most_reliable, THIS_FILE, 254, NULL, NULL, NULL);

			if (scratch_buffer)
			{
				if (runtime_data_compress(
					buffer,
					size,
					g_webstats_globals.upload_buffer + k_upload_header_size,
					&g_webstats_globals.upload_buffer_count,
					g_webstats_globals.upload_buffer_size - k_upload_header_size,
					k_zlib_compression_good,
					k_data_compression_scratch_size,
					scratch_buffer))
				{
					s_webstats_header *header = (s_webstats_header *)g_webstats_globals.upload_buffer;
					header->size = g_webstats_globals.upload_buffer_count + k_upload_header_size;
					header->version = k_upload_version;
					g_webstats_globals.upload_buffer_count += k_upload_header_size;

					g_webstats_globals.upload_client.submit_buffer(
						g_webstats_globals.upload_buffer,
						g_webstats_globals.upload_buffer_count,
						NULL,
						content_type);
					g_webstats_globals.upload_fail_count = 0;
					g_webstats_globals.timeout_time = system_milliseconds() + k_upload_timeout_milliseconds;
					g_webstats_globals.upload_ready = true;
					success = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("webstats: compression failed."));
				}

				texture_cache_free(scratch_buffer, THIS_FILE, 290);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"webstats: failed to allocate %d bytes from texture cache for compression",
					k_data_compression_scratch_size));
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("webstats: memory stage map allocation not available."));
	}

	return success;
}

void network_webstats_disable(
	bool disabled)
{
	g_webstats_globals.disabled = disabled;
}

/* ---------- private code */

static void do_uploading_work(
	void)
{
	if (!g_webstats_globals.upload_client.is_started())
	{
		bool started = false;
		if (online_lsp_is_active())
		{
			started = start_lsp_upload();
		}
		else
		{
			started = start_raw_upload();
		}

		if (!started)
		{
			error(_error_silent, "setup upload failed in do_uploading_work()");
			upload_failed();
		}
	}
	else
	{
		bool upload_complete = false;
		if (!g_webstats_globals.upload_client.do_work(&upload_complete) || upload_step_is_taking_too_long())
		{
			upload_failed();
		}
		else if (upload_complete)
		{
			upload_success();
		}
	}
}

static void upload_success(
	void)
{
	g_webstats_globals.upload_ready = false;
	online_lsp_deactivate();

	NETWORK_EVENT(_network_event_level_message, ("webstats: upload successful."));
}

static void upload_failed(
	void)
{
	g_webstats_globals.upload_fail_count += 1;

	if (g_webstats_globals.upload_fail_count >= k_upload_retry_count * get_current_server_count())
	{
		unsigned long ip_address = 0;
		if (online_lsp_is_active())
		{
			ip_address = online_lsp_get_activated_ip_address();
		}
		online_lsp_deactivate();

		if (ip_address == 0)
		{
			NETWORK_EVENT(_network_event_level_warning, ("webstats: upload failed too many times, cancelling."));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"webstats: upload failed too many times, cancelling.  Last upload server's internet IP was 0x%08x.",
				ip_address));
		}

		g_webstats_globals.upload_ready = false;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"webstats: upload failed (count %d < %d).",
			g_webstats_globals.upload_fail_count,
			k_upload_retry_count * get_current_server_count()));
	}
}

static long get_current_server_count(
	void)
{
	long server_count = 0;

	if (online_lsp_is_active())
	{
		server_count = online_lsp_get_server_count();
	}
	else
	{
		server_count = 1;
	}

	return server_count;
}

static bool upload_step_is_taking_too_long(
	void)
{
	return system_milliseconds() >= g_webstats_globals.timeout_time;
}

static bool start_lsp_upload(
	void)
{
	bool success = false;
	int server_index = (unsigned long)g_webstats_globals.upload_fail_count % online_lsp_get_server_count();
	unsigned long ip;

	if (online_lsp_retrieve_and_activate_server(server_index, &ip))
	{
		if (g_webstats_globals.upload_client.start(
			ip,
			k_lsp_upload_port,
			k_webstats_upload_url,
			false))
		{
			success = true;
		}
	}

	return success;
}

static bool start_raw_upload(
	void)
{
	bool success = false;
	long server_index = g_webstats_globals.upload_fail_count % (long)NUMBEROF(k_raw_upload_servers);
	c_static_string<16> server_addr = k_raw_upload_servers[server_index];

	if (g_webstats_globals.upload_client.start(
		inet_addr(server_addr),
		k_raw_upload_port,
		k_webstats_upload_url,
		true))
	{
		success = true;
	}

	return success;
}
