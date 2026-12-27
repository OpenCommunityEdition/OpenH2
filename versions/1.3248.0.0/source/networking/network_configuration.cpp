#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/system_headers.h"
#include "math/real_math.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/network_configuration.h"
#include "networking/online/online.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_configuration.cpp"

/* ---------- globals */

extern s_network_configuration g_network_configuration;
extern bool network_configuration_initialized;
extern c_network_storage_item_interface g_network_configuration_storage_interface;

/* ---------- code */

void network_configuration_initialize(void)
{
	if (!network_configuration_initialized)
	{
		g_network_configuration_storage_interface.use_default_data_proc();
		network_configuration_initialized = true;
	}
}

s_simulation_event_configuration const *network_configuration_get_event_configuration(long event_type)
{
	s_simulation_event_configuration const *event_configuration = NULL;

	match_assert(THIS_FILE, 955, IN_RANGE(event_type, 0, k_simulation_event_type_count-1));

	event_configuration = &g_network_configuration.simulation.events[event_type];

	return event_configuration;
}

real network_configuration_get_event_zero_relevance_distance(long event_type)
{
	match_assert(THIS_FILE, 965, IN_RANGE(event_type, 0, k_simulation_event_type_count-1));

	return g_network_configuration.simulation.events[event_type].zero_relevance_distance;
}

bool network_configuration_downloading(real *progress_ratio)
{
	bool downloading = false;

	if (g_network_configuration_storage_interface.valid() && g_network_configuration_storage_interface.download_in_progress())
	{
		downloading = true;
		if (progress_ratio != NULL)
		{
			g_network_configuration_storage_interface.get_online_progress_ratio(progress_ratio);
		}
	}

	return downloading;
}
