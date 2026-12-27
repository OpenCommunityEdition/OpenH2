/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "networking/network_event.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_dns_winsock.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/transport_security.h"
#include "networking/transport/winsockx.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\transport\\transport_dns_winsock.cpp"

/* ---------- code */

bool transport_dns_name_to_address(dns_result *result)
{
	bool success = false;

	if (transport_available())
	{
		match_assert(THIS_FILE, 70, result != NULL);

		csmemset(result->addresses, 0, sizeof(result->addresses));

		hostent *host = gethostbyname(result->name);
		if (host != NULL)
		{
			for (short i = 0; i < k_maximum_dns_addresses; i++)
			{
				char const *address_data = host->h_addr_list[i];

				if (address_data == NULL)
				{
					break;
				}

				if (host->h_addrtype == AF_INET)
				{
					in_addr const *ipv4_address = (in_addr const *)address_data;

					result->addresses[i].address.ipv4_address = SWAP4(ipv4_address->S_un.S_addr);
					result->addresses[i].address_length = IPV4_ADDRESS_LENGTH;
				}
				else if (host->h_addrtype == AF_INET6)
				{
					word const *ipv6_address = (word const *)address_data;

					result->addresses[i].address.ipv6_address[0] = SWAP2(ipv6_address[0]);
					result->addresses[i].address.ipv6_address[1] = SWAP2(ipv6_address[1]);
					result->addresses[i].address.ipv6_address[2] = SWAP2(ipv6_address[2]);
					result->addresses[i].address.ipv6_address[3] = SWAP2(ipv6_address[3]);
					result->addresses[i].address.ipv6_address[4] = SWAP2(ipv6_address[4]);
					result->addresses[i].address.ipv6_address[5] = SWAP2(ipv6_address[5]);
					result->addresses[i].address.ipv6_address[6] = SWAP2(ipv6_address[6]);
					result->addresses[i].address.ipv6_address[7] = SWAP2(ipv6_address[7]);
					result->addresses[i].address_length = IPV6_ADDRESS_LENGTH;
				}
				else
				{
					break;
				}

				if (transport_address_valid(&result->addresses[i]))
				{
					success = true;
				}
			}
		}
	}

	return success;
}

bool transport_dns_address_to_name(dns_result *result)
{
	bool success = false;

	if (transport_available())
	{
		char address[IPV6_ADDRESS_LENGTH];
		int address_length = 0;
		int address_type;

		match_assert(THIS_FILE, 147, result != NULL);

		if (result->addresses[0].address_length == IPV4_ADDRESS_LENGTH)
		{
			in_addr *ipv4_address = (in_addr *)address;

			ipv4_address->S_un.S_addr = SWAP4(result->addresses[0].address.ipv4_address);
			address_length = IPV4_ADDRESS_LENGTH;
			address_type = AF_INET;
		}
		else if (result->addresses[0].address_length == IPV6_ADDRESS_LENGTH)
		{
			word *ipv6_address = (word *)address;

			ipv6_address[0] = SWAP2(result->addresses[0].address.ipv6_address[0]);
			ipv6_address[1] = SWAP2(result->addresses[0].address.ipv6_address[1]);
			ipv6_address[2] = SWAP2(result->addresses[0].address.ipv6_address[2]);
			ipv6_address[3] = SWAP2(result->addresses[0].address.ipv6_address[3]);
			ipv6_address[4] = SWAP2(result->addresses[0].address.ipv6_address[4]);
			ipv6_address[5] = SWAP2(result->addresses[0].address.ipv6_address[5]);
			ipv6_address[6] = SWAP2(result->addresses[0].address.ipv6_address[6]);
			ipv6_address[7] = SWAP2(result->addresses[0].address.ipv6_address[7]);
			address_length = IPV6_ADDRESS_LENGTH;
			address_type = AF_INET6;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:dns: reverse dns failed: bad address type"));
		}

		if (address_length != 0)
		{
			hostent *host = gethostbyaddr(address, address_length, address_type);
			if (host != NULL && host->h_aliases[0] != NULL)
			{
				csstrnzcpy(result->name, host->h_aliases[0], sizeof(result->name));
				result->name[sizeof(result->name) - 1] = '\0';
				success = true;
			}
		}
	}

	return success;
}

