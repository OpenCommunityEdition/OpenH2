/* Nothing is uploaded in 2007: what sent the statistics of Bungie.net is gone, only the buffer for it is still allocated. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "game/game_options.h"
#include "networking/tools/http_client.h"
#include "networking/tools/network_webstats.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\tools\\network_webstats.cpp"

enum
{
	k_large_upload_buffer_size = 40960,
	k_small_upload_buffer_size = 1024
};

/* ---------- types */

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

bool network_webstats_submit(void const *buffer, long size, char const *content_type);

/* ---------- globals */

char const *k_webstats_upload_url = "/upload_server/stats.ashx";

s_webstats_globals g_webstats_globals = { false };

/* ---------- code */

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
		match_assert(THIS_FILE, 106, g_webstats_globals.upload_buffer==NULL);
		g_webstats_globals.upload_buffer = (byte *)_physical_memory_malloc(_memory_stage_map_configuration, "webstats", buffer_size, 0, THIS_FILE, 107);
		match_assert(THIS_FILE, 108, g_webstats_globals.upload_buffer!=NULL);
		g_webstats_globals.upload_buffer_size = buffer_size;
	}
}

void network_webstats_memory_dispose(
	void)
{
	if (g_webstats_globals.upload_buffer != NULL)
	{
		g_webstats_globals.upload_client.stop();
		match_physical_memory_free(THIS_FILE, 122, g_webstats_globals.upload_buffer);
		g_webstats_globals.upload_buffer = NULL;
		g_webstats_globals.upload_buffer_size = 0;
		g_webstats_globals.upload_buffer_count = 0;
		g_webstats_globals.upload_ready = false;
	}
}

void network_webstats_update(
	void)
{
}

bool network_webstats_submit_game_results(
	s_game_results const *game_results)
{
	match_assert(THIS_FILE, 211, game_results);

	return false;
}

bool network_webstats_submit_campaign_level_complete_results(
	game_options const *options)
{
	match_assert(THIS_FILE, 219, options);

	return false;
}

bool network_webstats_submit(
	void const *buffer,
	long size,
	char const *content_type)
{
	match_assert(THIS_FILE, 232, buffer);
	match_assert(THIS_FILE, 233, content_type);

	return false;
}

void network_webstats_disable(
	bool disabled)
{
	g_webstats_globals.disabled = disabled;
}
