/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/transport_security.h"
#include "networking/transport/winsockx.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\transport\\transport_address.cpp"

/* ---------- globals */

char g_transport_address_string[256];

/* ---------- public code */

bool transport_address_valid(transport_address const *address)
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

bool transport_address_equivalent(transport_address const *a, transport_address const *b, bool include_port)
{
	match_assert(THIS_FILE, 69, a!=NULL);
	match_assert(THIS_FILE, 70, b!=NULL);

	bool equivalent;

	if (a->address_length > 0 &&
		a->address_length == b->address_length &&
		csmemcmp(a, b, a->address_length) == 0 &&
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

char *transport_address_to_string(transport_address const *address, char *string, short maximum_string_length, bool include_port, bool include_authentication_info)
{
	match_assert(THIS_FILE, 94, address != NULL);
	match_assert(THIS_FILE, 95, maximum_string_length>0);

	string[0] = '\0';

	if (address->address_length == IPV4_ADDRESS_LENGTH)
	{
		if (include_port)
		{
			_snprintf(
				string,
				maximum_string_length,
				"%hd.%hd.%hd.%hd:%hd",
				(address->address.ipv4_address >> 24) & 0xFF,
				(address->address.ipv4_address >> 16) & 0xFF,
				(address->address.ipv4_address >> 8) & 0xFF,
				address->address.ipv4_address & 0xFF,
				address->port);
		}
		else
		{
			_snprintf(
				string,
				maximum_string_length,
				"%hd.%hd.%hd.%hd",
				(address->address.ipv4_address >> 24) & 0xFF,
				(address->address.ipv4_address >> 16) & 0xFF,
				(address->address.ipv4_address >> 8) & 0xFF,
				address->address.ipv4_address & 0xFF);
		}

#ifdef _XBOX
		if (include_authentication_info)
		{
			XNADDR temp_secure_address;
			char authentication_string[256];
			long key_slot;

			if (transport_secure_address_retrieve(address, 0, &key_slot, (s_transport_secure_address *)&temp_secure_address))
			{
				dword ip_address = SWAP4(temp_secure_address.ina.S_un.S_addr);
				dword online_address = SWAP4(temp_secure_address.inaOnline.S_un.S_addr);
				word online_port = SWAP2(temp_secure_address.wPortOnline);

				csnzprintf(
					authentication_string,
					sizeof(authentication_string),
					" (slot %d: %hd.%hd.%hd.%hd / %hd.%hd.%hd.%hd:%hd / MAC %02X:%02X:%02X:%02X:%02X:%02X)",
					key_slot,
					(ip_address >> 24) & 0xFF,
					(ip_address >> 16) & 0xFF,
					(ip_address >> 8) & 0xFF,
					ip_address & 0xFF,
					(online_address >> 24) & 0xFF,
					(online_address >> 16) & 0xFF,
					(online_address >> 8) & 0xFF,
					online_address & 0xFF,
					online_port,
					temp_secure_address.abEnet[0],
					temp_secure_address.abEnet[1],
					temp_secure_address.abEnet[2],
					temp_secure_address.abEnet[3],
					temp_secure_address.abEnet[4],
					temp_secure_address.abEnet[5]);
			}
			else
			{
				strcpy(authentication_string, " (unknown)");
			}

			csstrnzcat(string, authentication_string, maximum_string_length - strlen(string));
		}
#endif
	}
	else if (address->address_length == IPV6_ADDRESS_LENGTH)
	{
		if (include_port)
		{
			_snprintf(
				string,
				maximum_string_length,
				"%4X.%4X.%4X.%4X.%4X.%4X.%4X.%4X:%hd",
				address->address.ipv6_address[0],
				address->address.ipv6_address[1],
				address->address.ipv6_address[2],
				address->address.ipv6_address[3],
				address->address.ipv6_address[4],
				address->address.ipv6_address[5],
				address->address.ipv6_address[6],
				address->address.ipv6_address[7],
				address->port);
		}
		else
		{
			_snprintf(
				string,
				maximum_string_length,
				"%4X.%4X.%4X.%4X.%4X.%4X.%4X.%4X",
				address->address.ipv6_address[0],
				address->address.ipv6_address[1],
				address->address.ipv6_address[2],
				address->address.ipv6_address[3],
				address->address.ipv6_address[4],
				address->address.ipv6_address[5],
				address->address.ipv6_address[6],
				address->address.ipv6_address[7]);
		}
	}
	else if (address->address_length == -1)
	{
		strncpy(string, address->address.file_socket_name, maximum_string_length);
	}
	else
	{
		match_assert(THIS_FILE, 192, !"invalid transport address");
	}

	string[maximum_string_length - 1] = '\0';

	return string;
}

char const *transport_address_get_string(transport_address const *addr)
{
	return transport_address_to_string(addr, g_transport_address_string, sizeof(g_transport_address_string), false, false);
}

bool transport_address_is_loopback(transport_address const *address)
{
	bool loopback = false;

	match_assert(THIS_FILE, 215, address);

	switch (address->address_length)
	{
	case IPV4_ADDRESS_LENGTH:
		loopback = address->address.ipv4_address == IPV4_LOOPBACK_ADDRESS;
		break;
	}

	return loopback;
}

void transport_get_listen_address(transport_address *address, unsigned short port)
{
	match_assert(THIS_FILE, 231, address);
	address->address_length = IPV4_ADDRESS_LENGTH;
	address->address.ipv4_address = IPV4_UNKNOWN_ADDRESS;
	address->port = port;
}

void transport_get_loopback_address(transport_address *address, unsigned short port)
{
	match_assert(THIS_FILE, 243, address);
	address->address_length = IPV4_ADDRESS_LENGTH;
	address->address.ipv4_address = IPV4_LOOPBACK_ADDRESS;
	address->port = port;
}

void transport_get_broadcast_address(transport_address *address, unsigned short port)
{
	match_assert(THIS_FILE, 255, address);
	address->address_length = IPV4_ADDRESS_LENGTH;
	address->address.ipv4_address = IPV4_BROADCAST_ADDRESS;
	address->port = port;
}

void transport_address_ipv4_build(transport_address *address, unsigned long ipv4_address, unsigned short port)
{
	match_assert(THIS_FILE, 269, address);
	address->address_length = IPV4_ADDRESS_LENGTH;
	address->address.ipv4_address = ipv4_address;
	address->port = port;
}

unsigned long transport_address_ipv4_extract(transport_address const *address)
{
	match_assert(THIS_FILE, 280, address);
	return address->address.ipv4_address;
}

