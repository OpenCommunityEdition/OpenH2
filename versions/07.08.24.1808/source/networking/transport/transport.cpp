/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "networking/locator/network_locator_service.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/online/online_error.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_endpoint_set_winsock.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "networking/transport/winsockx.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\transport\\transport.cpp"

enum
{
	k_transport_maximum_transition_functions = 8,
};

/* ---------- types */

struct s_transport_globals
{
	bool initialized;
	bool started;
	bool network_available;
	long transition_function_count;
	transport_startup_function startup_functions[k_transport_maximum_transition_functions];
	transport_shutdown_function shutdown_functions[k_transport_maximum_transition_functions];
	transport_reset_function reset_functions[k_transport_maximum_transition_functions];
	void *transport_function_context[k_transport_maximum_transition_functions];
};

/* ---------- prototypes */

static bool transport_network_available(void);
static void transport_startup(void);
static void transport_shutdown(void);

/* ---------- globals */

static s_transport_globals transport_globals;

bool global_panorama_enabled;
bool global_panorama_initialized;
static bool panorama_initialized_by_transport;
static short transport_system_link_port;

/* ---------- code */

void transport_initialize(void)
{
	if (!transport_globals.initialized)
	{
		csmemset(&transport_globals, 0, sizeof(transport_globals));
		transport_security_initialize();
		transport_qos_initialize();
		transport_globals.initialized = true;
		transport_startup();
	}
}

void transport_dispose(void)
{
	if (transport_globals.initialized)
	{
		transport_shutdown();
		if (global_panorama_initialized)
		{
			XLiveUninitialize();
			global_panorama_initialized = false;
			panorama_initialized_by_transport = false;
		}
		transport_qos_dispose();
		transport_security_dispose();
		transport_globals.transition_function_count = 0;
		transport_globals.initialized = false;
	}
}

void transport_reset(void)
{
	match_assert(THIS_FILE, 118, transport_globals.initialized);

	for (long function_index = 0; function_index < transport_globals.transition_function_count; function_index++)
	{
		transport_reset_function reset_func = transport_globals.reset_functions[function_index];
		if (reset_func != NULL)
		{
			reset_func(transport_globals.transport_function_context[function_index]);
		}
	}
}

void transport_register_transition_functions(
	transport_startup_function startup_func,
	transport_shutdown_function shutdown_func,
	transport_reset_function reset_func,
	void *context)
{
	match_assert(THIS_FILE, 138, startup_func!=NULL || shutdown_func!=NULL || reset_func!=NULL);
	match_assert(THIS_FILE, 139, transport_globals.transition_function_count<NUMBEROF(transport_globals.startup_functions));

	transport_globals.startup_functions[transport_globals.transition_function_count] = startup_func;
	transport_globals.shutdown_functions[transport_globals.transition_function_count] = shutdown_func;
	transport_globals.reset_functions[transport_globals.transition_function_count] = reset_func;
	transport_globals.transport_function_context[transport_globals.transition_function_count] = context;

	transport_globals.transition_function_count++;
}

bool transport_available(void)
{
	return transport_globals.initialized && transport_globals.started;
}

bool transport_system_link_available(void)
{
	return transport_globals.initialized && transport_globals.started && transport_system_link_port != 0;
}

void transport_set_system_link_port(short port)
{
	if (port != transport_system_link_port)
	{
		dword status = XNetSetSystemLinkPort(XSocketHTONS(port));
		if (status == 0)
		{
			transport_system_link_port = port;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport: XNetSetSystemLinkPort failed for port %u with error %u", port, status));
			transport_system_link_port = 0;
		}
	}
}

static bool transport_network_available(void)
{
	static dword previous_link_status = 0;
	static long x_link_status_override = NONE;

	bool connection_live = transport_globals.initialized;
	dword link_status = XNetGetEthernetLinkStatus();
	if (previous_link_status != link_status)
	{
		NETWORK_EVENT(_network_event_level_message, ("transport: link status 0x%08X -> 0x%08X", previous_link_status, link_status));
		previous_link_status = link_status;
	}
	if ((link_status & XNET_ETHERNET_LINK_ACTIVE) == 0)
	{
		static long offline_count = NONE;

		offline_count++;
		if (offline_count % 100 == 0)
		{
			NETWORK_EVENT(_network_event_level_message, ("transport: link status %08X - link offline", link_status));
		}
		connection_live = false;
	}
	if (x_link_status_override != NONE)
	{
		connection_live = x_link_status_override > 0;
	}
	return connection_live;
}

void transport_global_update(void)
{
	if (transport_globals.initialized)
	{
		bool network_available = transport_network_available();
		if (transport_globals.network_available != network_available)
		{
			transport_globals.network_available = network_available;
		}

		if (transport_globals.network_available && transport_secure_address_pending())
		{
			transport_secure_address_resolve();
		}
	}
}

long transport_get_packet_overhead(long transport_type)
{
	long overhead = 0;
	switch (transport_type)
	{
	case _transport_type_udp:
		overhead = XBOX_PACKET_HEADER_SIZE + XBOX_PACKET_UDP_OVERHEAD_SIZE + XBOX_PACKET_TRAILER_SIZE;
		break;

	case _transport_type_vdp:
		overhead = XBOX_PACKET_HEADER_SIZE + XBOX_PACKET_VDP_OVERHEAD_SIZE + XBOX_PACKET_TRAILER_SIZE;
		break;

	case _transport_type_tcp:
		overhead = XBOX_PACKET_HEADER_SIZE + XBOX_PACKET_TCP_OVERHEAD_SIZE + XBOX_PACKET_TRAILER_SIZE;
		break;
	}
	return overhead;
}

long transport_get_packet_maximum_payload(long transport_type)
{
	return XBOX_MAXIMUM_PAYLOAD_SIZE;
}

static void transport_startup(void)
{
	if (!transport_globals.started)
	{
		bool success = true;
		bool winsock_initialized = false;
		bool xwinsock_initialized = false;
		bool xnet_started = false;
		bool xonline_started = false;
		WSAData info = { 0 };
		long status;

		if (global_panorama_enabled)
		{
			if (!global_panorama_initialized)
			{
				long adapter_index = network_configuration_get_adapter_index();
				XLIVE_INITIALIZE_INFO xii = { 0 };
				xii.cbSize = sizeof(xii);
				if (adapter_index != NONE)
				{
					xii.dwFlags = XLIVE_INITFLAG_USE_ADAPTER_NAME;
					xii.pszAdapterName = network_configuration_get_adapter_name(adapter_index);
				}

				status = XLiveInitialize(&xii);
				if (status >= 0)
				{
					global_panorama_initialized = true;
					panorama_initialized_by_transport = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("transport: XLiveInitialize() failed with error 0x%08x", status));
					success = false;
				}
			}
		}

		if (success && global_panorama_enabled)
		{
			match_assert(THIS_FILE, 335, global_panorama_initialized);
			if (!network_locator_service_initialize())
			{
				success = false;
			}
		}

		if (success)
		{
			status = WSAStartup(0x0002, &info);
			if (status == 0)
			{
				winsock_initialized = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("transport: WSAStartup() failed; error= %s", winsock_error_to_string(status)));
				success = false;
			}
		}

		if (success && global_panorama_initialized)
		{
			XNetStartupParams xnsp = { 0 };
			xnsp.cfgQosDataLimitDiv4 = 255;
			xnsp.cfgSizeOfStruct = sizeof(XNetStartupParams);

			status = XNetGetEthernetLinkStatus();
			NETWORK_EVENT(_network_event_level_verbose, (
				"transport: ethernet link is %s%s%s%s%s",
				(status & XNET_ETHERNET_LINK_ACTIVE) ? "connected" : "not connected",
				(status & XNET_ETHERNET_LINK_100MBPS) ? " at 100 Mbps" : "",
				(status & XNET_ETHERNET_LINK_10MBPS) ? " at 10 Mbps" : "",
				(status & XNET_ETHERNET_LINK_FULL_DUPLEX) ? " in full-duplex mode" : "",
				(status & XNET_ETHERNET_LINK_HALF_DUPLEX) ? " in half-duplex mode" : ""));

			system_debug_memory_internal("before XNetStartup", THIS_FILE, 383);
			status = XNetStartup(&xnsp);
			system_debug_memory_internal("after XNetStartup", THIS_FILE, 389);

			if (status == 0)
			{
				xnet_started = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("transport: XNetStartup() failed with error %s", online_error_get_string(status)));
				success = false;
			}
		}

		if (success)
		{
			status = XWSAStartup(0x0002, &info);
			if (status == 0)
			{
				xwinsock_initialized = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("transport: XWSAStartup() failed; error= %s", winsock_error_to_string(status)));
				success = false;
			}
		}

		if (success && global_panorama_initialized)
		{
			status = XOnlineStartup();
			if (status == 0)
			{
				xonline_started = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("transport: XOnlineStartup() failed with error %s", online_error_get_string(status)));
				success = false;
			}
		}

		if (success)
		{
			transport_globals.started = true;
			transport_security_startup();
			transport_qos_startup();

			for (long function_index = 0; function_index < transport_globals.transition_function_count; function_index++)
			{
				transport_startup_function startup_func = transport_globals.startup_functions[function_index];
				if (startup_func != NULL)
				{
					startup_func(transport_globals.transport_function_context[function_index]);
				}
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_critical, ("transport: transport_startup() failed!"));

			if (xwinsock_initialized)
			{
				XWSACleanup();
			}
			if (xnet_started)
			{
				XNetCleanup();
			}
			if (winsock_initialized)
			{
				WSACleanup();
			}
			if (global_panorama_initialized && panorama_initialized_by_transport)
			{
				XLiveUninitialize();
				global_panorama_initialized = false;
				panorama_initialized_by_transport = false;
			}
		}
	}
}

static void transport_shutdown(void)
{
	if (transport_globals.started)
	{
		for (long function_index = 0; function_index < transport_globals.transition_function_count; function_index++)
		{
			transport_shutdown_function shutdown_func = transport_globals.shutdown_functions[function_index];
			if (shutdown_func != NULL)
			{
				shutdown_func(transport_globals.transport_function_context[function_index]);
			}
		}

		transport_qos_shutdown();
		transport_security_shutdown();
		transport_globals.started = false;
		XWSACleanup();
		WSACleanup();
		XNetCleanup();
	}
}
