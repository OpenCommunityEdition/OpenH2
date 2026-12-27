/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\transport\\transport_address.cpp"

/* ---------- public code */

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
	long min_length = MIN(a->address_length, b->address_length);
	match_assert(THIS_FILE, 69, a!=NULL);
	match_assert(THIS_FILE, 70, b!=NULL);

	bool equivalent;

	if (a->address_length > 0 &&
		a->address_length == b->address_length &&
		csmemcmp(a, b, min_length) == 0 &&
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
	match_assert(THIS_FILE, 95, address);
	match_assert(THIS_FILE, 96, string);
	match_assert(THIS_FILE, 97, maximum_string_length>0);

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
#ifdef _XBOX
		if (include_authentication_info)
		{
			s_transport_secure_address temp_secure_address;
			if (secure_address == NULL &&
				transport_secure_address_retrieve(address, 0, NULL, NULL, NULL, &temp_secure_address))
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
#endif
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
	else if (address->address_length == -1)
	{
		csstrnzcpy(string, address->address.file_socket_name, maximum_string_length);
	}
	else
	{
		match_vassert(THIS_FILE, 164, false, "invalid transport address");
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

	match_assert(THIS_FILE, 188, address);

	switch (address->address_length)
	{
	case IPV4_ADDRESS_LENGTH:
		loopback = address->address.ipv4_address == IPV4_LOOPBACK_ADDRESS;
		break;
	}

	return loopback;
}

void transport_get_listen_address(
	transport_address *address,
	unsigned short port)
{
	match_assert(THIS_FILE, 204, address);
	address->address_length = IPV4_ADDRESS_LENGTH;
	address->address.ipv4_address = IPV4_UNKNOWN_ADDRESS;
	address->port = port;
}

void transport_get_loopback_address(
	transport_address *address,
	unsigned short port)
{
	match_assert(THIS_FILE, 216, address);
	address->address_length = IPV4_ADDRESS_LENGTH;
	address->address.ipv4_address = IPV4_LOOPBACK_ADDRESS;
	address->port = port;
}

void transport_get_broadcast_address(
	transport_address *address,
	unsigned short port)
{
	match_assert(THIS_FILE, 228, address);
	address->address_length = IPV4_ADDRESS_LENGTH;
	address->address.ipv4_address = IPV4_BROADCAST_ADDRESS;
	address->port = port;
}

void transport_address_ipv4_build(
	transport_address *address,
	unsigned long ipv4_address,
	unsigned short port)
{
	match_assert(THIS_FILE, 242, address);
	address->address_length = IPV4_ADDRESS_LENGTH;
	address->address.ipv4_address = ipv4_address;
	address->port = port;
}

unsigned long transport_address_ipv4_extract(
	transport_address const *address)
{
	match_assert(THIS_FILE, 253, address);
	return address->address.ipv4_address;
}

