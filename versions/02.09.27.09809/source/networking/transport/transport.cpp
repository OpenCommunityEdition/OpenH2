/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "networking/network_event.h"
#include "networking/online/online_error.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_endpoint_set_winsock.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "networking/transport/winsockx.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\transport\\transport.cpp"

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

#ifdef _XBOX
struct XONLINE_STARTUP_PARAMS
{
	dword dwReserved;
};
#endif

/* ---------- prototypes */

#ifdef _XBOX
extern "C"
{
	long __stdcall XOnlineStartup(XONLINE_STARTUP_PARAMS const *pxosp);
	long __stdcall XOnlineCleanup(void);
}
#endif

static bool transport_network_available(void);
static void transport_startup(void);
static void transport_shutdown(void);

/* ---------- globals */

static s_transport_globals transport_globals;

/* ---------- code */

void transport_initialize(void)
{
	csmemset(&transport_globals, 0, sizeof(transport_globals));
	transport_security_initialize();
	transport_qos_initialize();
	transport_globals.initialized = true;
	if (transport_network_available())
	{
		transport_startup();
	}
}

void transport_dispose(void)
{
	if (transport_globals.initialized)
	{
		transport_shutdown();
		transport_qos_dispose();
		transport_security_dispose();
		transport_globals.transition_function_count = 0;
		transport_globals.initialized = false;
	}
}

void transport_reset(void)
{
	match_assert(THIS_FILE, 102, transport_globals.initialized);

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
	match_assert(THIS_FILE, 122, startup_func!=NULL || shutdown_func!=NULL || reset_func!=NULL);
	match_assert(THIS_FILE, 123, transport_globals.transition_function_count<NUMBEROF(transport_globals.startup_functions));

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

static bool transport_network_available(void)
{
#ifdef _XBOX
	static dword previous_link_status = 0;
#endif
	static long x_link_status_override = NONE;

	bool connection_live = transport_globals.initialized;
#ifdef _XBOX
	dword link_status = XNetGetEthernetLinkStatus();
	if (previous_link_status != link_status)
	{
		NETWORK_EVENT(_network_event_level_message, ("transport: link status 0x%08X -> 0x%08X", previous_link_status, link_status));
		previous_link_status = link_status;
	}
	if ((link_status & XNET_ETHERNET_LINK_ACTIVE) == 0)
	{
		connection_live = false;
	}
#endif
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
			if (network_available)
			{
				NETWORK_EVENT(_network_event_level_message, ("transport: network interface connection restored, resetting networking"));
				transport_startup();
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("transport: network interface connection lost"));
				transport_shutdown();
			}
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
#ifdef _XBOX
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
#else
	switch (transport_type)
	{
	case _transport_type_udp:
	case _transport_type_vdp:
		overhead = IP_PACKET_HEADER_SIZE + UDP_PACKET_HEADER_SIZE;
		break;

	case _transport_type_tcp:
		overhead = IP_PACKET_HEADER_SIZE + TCP_PACKET_HEADER_SIZE;
		break;
	}
#endif
	return overhead;
}

long transport_get_packet_maximum_payload(long transport_type)
{
#ifdef _XBOX
	long maximum_payload = XBOX_MAXIMUM_PAYLOAD_SIZE;
#else
	long maximum_payload = PC_MAXIMUM_PAYLOAD_SIZE;
#endif
	return maximum_payload;
}

static void transport_startup(void)
{
	if (!transport_globals.started)
	{
		bool success = true;
		bool winsock_initialized = false;
#ifdef _XBOX
		bool xnet_started = false;
		bool xonline_started = false;
#endif
		WSAData info = { 0 };
		long status;

#ifdef _XBOX
		if (success)
		{
			XNetStartupParams xnsp = { 0 };
			xnsp.cfgSizeOfStruct = sizeof(XNetStartupParams);
			xnsp.cfgFlags = 0;
			xnsp.cfgFlags |= XNET_STARTUP_BYPASS_SECURITY;
			xnsp.cfgPrivatePoolSizeInPages = 12;
			xnsp.cfgEnetReceiveQueueLength = 8;
			xnsp.cfgIpFragMaxSimultaneous = 4;
			xnsp.cfgIpFragMaxPacketDiv4 = 8;
			xnsp.cfgSockMaxSockets = 24;
#ifdef DEBUG
			xnsp.cfgSockDefaultRecvBufsizeInK = 255;
#else
			xnsp.cfgSockDefaultRecvBufsizeInK = 8;
#endif
			xnsp.cfgSockDefaultSendBufsizeInK = 8;
			xnsp.cfgKeyRegMax = 8;
			xnsp.cfgSecRegMax = 40;
			xnsp.cfgQosDataLimitDiv4 = 255;

			status = XNetGetEthernetLinkStatus();
			NETWORK_EVENT(_network_event_level_verbose, (
				"transport: ethernet link is %s%s%s%s%s",
				(status & XNET_ETHERNET_LINK_ACTIVE) ? "connected" : "not connected",
				(status & XNET_ETHERNET_LINK_100MBPS) ? " at 100 Mbps" : "",
				(status & XNET_ETHERNET_LINK_10MBPS) ? " at 10 Mbps" : "",
				(status & XNET_ETHERNET_LINK_FULL_DUPLEX) ? " in full-duplex mode" : "",
				(status & XNET_ETHERNET_LINK_HALF_DUPLEX) ? " in half-duplex mode" : ""));

			system_debug_memory_internal("before XNetStartup", THIS_FILE, 323);
			DEBUG_XBOX_MEMORY_CONSUMER("XNetStartup", 325);
			status = XNetStartup(&xnsp);
			xbox_memory_consumer_end();
			system_debug_memory_internal("after XNetStartup", THIS_FILE, 329);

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
#endif

		if (success)
		{
#ifdef _XBOX
			DEBUG_XBOX_MEMORY_CONSUMER("WSAStartup", 346);
#endif
			status = WSAStartup(0x0002, &info);
#ifdef _XBOX
			xbox_memory_consumer_end();
#endif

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

#ifdef _XBOX
		if (success)
		{
			XONLINE_STARTUP_PARAMS xosp = { 0 };
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStartup", 369);
			status = XOnlineStartup(&xosp);
			xbox_memory_consumer_end();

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
#endif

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

#ifdef _XBOX
			if (xonline_started)
			{
				XOnlineCleanup();
			}
#endif
			if (winsock_initialized)
			{
				WSACleanup();
			}
#ifdef _XBOX
			if (xnet_started)
			{
				XNetCleanup();
			}
#endif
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
#ifdef _XBOX
		XOnlineCleanup();
#endif
		WSACleanup();
#ifdef _XBOX
		XNetCleanup();
#endif
	}
}
