#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/transport_security.h"

#undef memcmp
#undef memcpy

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\transport\\transport_address.cpp"

bool shell_has_external_host();
bool g_network_external_launch;
word const k_ipv6_listen_address[8] = {};
word const k_ipv6_loopback_address[8] = { 0, 0, 0, 0, 0, 0, 0, 1 };
word const k_ipv6_broadcast_address[8] = { 0, 0, 0, 0, 0, 0xffff, 0xffff, 0xffff };

/* ---------- public code */

bool network_broadcast_enabled()
{
	return !shell_has_external_host();
}

void network_set_external_launch(bool external_launch)
{
	g_network_external_launch = external_launch;
}

void transport_address_ipv6_build(transport_address *address, word const *ipv6_address, unsigned short port)
{
	match_assert(THIS_FILE, 326, address);
	address->address_length = IPV6_ADDRESS_LENGTH;
	memcpy(address->address.ipv6_address, ipv6_address, sizeof(address->address.ipv6_address));
	address->port = port;
}

bool transport_address_valid(
	transport_address const *address)
{
	bool valid = false;

	if (address != NULL)
	{
		switch (address->address_length)
		{
		case IPV4_ADDRESS_LENGTH:
			valid = address->address.ipv4_address != 0;
			if (!valid)
				error(_error_silent, "networking:transport:transport_address_valid: the IPV4 address is NOT valid");
			break;

		case sizeof(s_transport_secure_address):
			valid = true;
			break;

		case IPV6_ADDRESS_LENGTH:
			for (long address_word_index = 0; address_word_index < (long)NUMBEROF(address->address.ipv6_address); address_word_index++)
			{
				if (address->address.ipv6_address[address_word_index] != 0)
				{
					valid = true;
					break;
				}
			}
			if (!valid)
				error(_error_silent, "networking:transport:transport_address_valid: the IPV6 address is NOT valid");
			break;

		case -1:
			valid = address->address.file_socket_name != NULL;
			break;
		}
	}

	return valid;
}

bool transport_address_equivalent(
	transport_address const *a,
	transport_address const *b,
	bool include_port)
{
	short min_length = MIN(a->address_length, b->address_length);
	match_assert(THIS_FILE, 69, a!=NULL);
	match_assert(THIS_FILE, 70, b!=NULL);

	bool equivalent;

	if (a->address_length > 0 &&
		a->address_length == b->address_length &&
		memcmp(a, b, min_length) == 0 &&
		(!include_port || a->port == b->port))
	{
		equivalent = true;
	}
	else
	{
		equivalent = false;
	}

	return equivalent;
}

char *transport_address_to_string(
	transport_address const *address,
	s_transport_secure_address const *secure_address,
	char *string,
	short maximum_string_length,
	bool include_port,
	bool include_authentication_info)
{
	match_assert(THIS_FILE, 113, address);
	match_assert(THIS_FILE, 114, string);
	match_assert(THIS_FILE, 115, maximum_string_length>0);

	csstrnzcpy(string, "", maximum_string_length);

	if (address->address_length == IPV4_ADDRESS_LENGTH)
	{
		csnzprintf(
			string,
			maximum_string_length,
			"%hd.%hd.%hd.%hd",
			(address->address.ipv4_address >> 24) & 0xFF,
			(address->address.ipv4_address >> 16) & 0xFF,
			(address->address.ipv4_address >> 8) & 0xFF,
			address->address.ipv4_address & 0xFF);
		if (include_port)
		{
			csnzappendf(string, maximum_string_length, ":%hd", address->port);
		}
		if (include_authentication_info)
		{
			s_transport_secure_address temp_secure_address;
			if (secure_address == NULL &&
				transport_secure_address_retrieve(address, _transport_platform_pc, NULL, NULL, NULL, &temp_secure_address))
			{
				secure_address = &temp_secure_address;
			}
			if (secure_address != NULL)
			{
				char secure_address_string[256];
				transport_secure_address_to_string(secure_address, secure_address_string, sizeof(secure_address_string), true, true);
				csstrnzcat(string, secure_address_string, maximum_string_length);
			}
			else
			{
				csnzappendf(string, maximum_string_length, " (insecure)");
			}
		}
	}
	else if (address->address_length == IPV6_ADDRESS_LENGTH)
	{
		csnzprintf(
			string,
			maximum_string_length,
			"%04X.%04X.%04X.%04X.%04X.%04X.%04X.%04X",
			address->address.ipv6_address[0],
			address->address.ipv6_address[1],
			address->address.ipv6_address[2],
			address->address.ipv6_address[3],
			address->address.ipv6_address[4],
			address->address.ipv6_address[5],
			address->address.ipv6_address[6],
			address->address.ipv6_address[7]);
		if (include_port)
		{
			csnzappendf(string, maximum_string_length, ":%hd", address->port);
		}
	}
	else if (address->address_length == sizeof(s_transport_secure_address))
	{
		char secure_address_string[256];
		transport_secure_address_to_string((s_transport_secure_address const *)address, secure_address_string, sizeof(secure_address_string), false, false);
		csstrnzcat(string, secure_address_string, maximum_string_length);
		if (include_port)
		{
			csnzappendf(string, maximum_string_length, ":%hd", address->port);
		}
	}
	else if (address->address_length == -1)
	{
		csstrnzcpy(string, address->address.file_socket_name, maximum_string_length);
	}
	else if (address->address_length == 0)
	{
		csstrnzcpy(string, "NULL_ADDRESS", maximum_string_length);
	}
	else
	{
		match_vassert(THIS_FILE, 196, false, "invalid transport address");
	}

	return string;
}

char const *transport_address_get_string(
	transport_address const *addr)
{
	static char static_string[256];

	return transport_address_to_string(addr, NULL, static_string, sizeof(static_string), true, false);
}

bool transport_address_is_loopback(
	transport_address const *address)
{
	bool loopback = false;

	match_assert(THIS_FILE, 220, address);

	switch (address->address_length)
	{
	case IPV4_ADDRESS_LENGTH:
		loopback = address->address.ipv4_address == IPV4_LOOPBACK_ADDRESS;
		break;
	case IPV6_ADDRESS_LENGTH:
	{
		unsigned long i;
		for (i = 0; i < NUMBEROF(k_ipv6_loopback_address); i++)
		{
			if (address->address.ipv6_address[i] != k_ipv6_loopback_address[i])
				break;
		}
		if (i == NUMBEROF(k_ipv6_loopback_address))
		{
			loopback = true;
		}
		break;
	}
	}

	return loopback;
}

void transport_get_listen_address(
	transport_address *address,
	unsigned short port)
{
	match_assert(THIS_FILE, 263, address);
	if (!g_network_external_launch)
	{
		transport_address_ipv4_build(address, IPV4_UNKNOWN_ADDRESS, port);
	}
	else
	{
		transport_address_ipv6_build(address, k_ipv6_listen_address, port);
	}
}

void transport_get_loopback_address(
	transport_address *address,
	unsigned short port)
{
	match_assert(THIS_FILE, 277, address);
	if (!g_network_external_launch)
	{
		transport_address_ipv4_build(address, IPV4_LOOPBACK_ADDRESS, port);
	}
	else
	{
		transport_address_ipv6_build(address, k_ipv6_loopback_address, port);
	}
}

void transport_get_broadcast_address(
	transport_address *address,
	unsigned short port)
{
	match_assert(THIS_FILE, 291, address);
	if (!g_network_external_launch)
	{
		transport_address_ipv4_build(address, IPV4_BROADCAST_ADDRESS, port);
	}
	else
	{
		transport_address_ipv6_build(address, k_ipv6_broadcast_address, port);
	}
}

void transport_address_ipv4_build(
	transport_address *address,
	unsigned long ipv4_address,
	unsigned short port)
{
	match_assert(THIS_FILE, 306, address);
	address->address_length = IPV4_ADDRESS_LENGTH;
	address->address.ipv4_address = ipv4_address;
	address->port = port;
}

unsigned long transport_address_ipv4_extract(
	transport_address const *address)
{
	match_assert(THIS_FILE, 317, address);
	return address->address.ipv4_address;
}
