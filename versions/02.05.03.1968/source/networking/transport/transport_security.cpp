/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "math/random_math.h"
#include "memory/byte_swapping.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_dns_winsock.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/transport_security.h"

#ifdef _XBOX
#include "cseries/cseries_platform.h"
#else
#include "networking/transport/winsockx.h"
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\transport\\transport_security.cpp"

enum
{
	k_meg = 1024 * 1024,
	k_transport_secure_identifier_length = 8,
	k_transport_secure_key_length = 16,
	k_transport_secure_address_length = 36,
	k_transport_secure_key_slot_count = 2,
	k_transport_address_resolution_timeout = 10000,
};

/* ---------- types */

struct s_transport_security_key
{
	bool active;
	bool generated_locally;
	long key_platform;
	s_transport_secure_identifier key_id;
	s_transport_secure_key key;
};

struct s_transport_security_globals
{
	bool initialized;
	bool local_address_resolved;
	bool local_address_valid;
	s_transport_secure_address local_secure_address;
	transport_address local_insecure_address;
	s_transport_security_key keys[k_transport_secure_key_slot_count];
};

/* ---------- prototypes */

static bool transport_secure_address_decode_internal(long key_slot, long key_platform, s_transport_secure_address const *secure_address, unsigned short port, transport_address *usable_address);

/* ---------- globals */

static s_transport_security_globals transport_security_globals;

/* ---------- code */

bool transport_security_initialize(void)
{
	csmemset(&transport_security_globals, 0, sizeof(transport_security_globals));

#ifdef _XBOX
	match_assert(THIS_FILE, 60, k_transport_secure_identifier_length==sizeof(XNKID));
	match_assert(THIS_FILE, 61, k_transport_secure_key_length==sizeof(XNKEY));
	match_assert(THIS_FILE, 62, k_transport_secure_address_length==sizeof(XNADDR));
#endif

	transport_secure_address_resolve();
	transport_security_globals.initialized = true;

	return true;
}

void transport_security_dispose(void)
{
	for (long key_slot = 0; key_slot < k_transport_secure_key_slot_count; key_slot++)
	{
		transport_secure_key_discard(key_slot);
	}
}

bool transport_secure_key_create(long key_slot, long key_platform)
{
	s_transport_secure_identifier key_id;
	s_transport_secure_key key;
	bool success = true;

	switch (key_platform)
	{
	case _transport_platform_xbox:
#ifdef _XBOX
		success = XNetCreateKey((XNKID *)&key_id, (XNKEY *)&key) == ERROR_SUCCESS;
#else
		error(_error_silent, "### ERROR unable to create secure xbox keys on this platform");
#endif
		break;

	default:
		csmemset(&key_id, 0, sizeof(key_id));
		csmemset(&key, 0, sizeof(key));
		success = true;
		break;
	}

	success = success && transport_secure_key_register(key_slot, key_platform, true, &key_id, &key);
	return success;
}

bool transport_secure_key_register(long key_slot, long key_platform, bool generated_locally, s_transport_secure_identifier const *key_id, s_transport_secure_key const *key)
{
	s_transport_security_key *key_entry = &transport_security_globals.keys[key_slot];
	bool succeeded = false;

	match_assert(THIS_FILE, 136, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);
	match_assert(THIS_FILE, 137, key_id);
	match_assert(THIS_FILE, 138, key);

	if (key_entry->active)
	{
		if (key_entry->generated_locally)
		{
			error(
				_error_silent,
				"### WARNING transport_secure_key_register: overriding local key in slot %d with new %s %s key",
				key_slot,
				generated_locally ? "local" : "remote",
				key_platform == _transport_platform_xbox ? "xbox" : (key_platform == _transport_platform_pc ? "pc" : "unknown-platform"));
		}
		transport_secure_key_discard(key_slot);
	}

	switch (key_platform)
	{
	case _transport_platform_xbox:
#ifdef _XBOX
		succeeded = XNetRegisterKey((XNKID const *)key_id, (XNKEY const *)key) == ERROR_SUCCESS;
#else
		error(_error_silent, "### ERROR unable to register secure xbox keys on this platform");
#endif
		break;

	default:
		succeeded = true;
		break;
	}

	if (succeeded)
	{
		key_entry->key_id = *key_id;
		key_entry->key = *key;
		key_entry->generated_locally = generated_locally;
		key_entry->key_platform = key_platform;
		key_entry->active = true;
	}

	return succeeded;
}

bool transport_secure_key_get(long key_slot, s_transport_secure_identifier *key_id, s_transport_secure_key *key)
{
	s_transport_security_key const *slot_data = &transport_security_globals.keys[key_slot];
	bool valid = false;

	match_assert(THIS_FILE, 192, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);
	match_assert(THIS_FILE, 193, key_id);
	match_assert(THIS_FILE, 194, key);

	if (slot_data->active)
	{
		*key_id = slot_data->key_id;
		*key = slot_data->key;
		valid = true;
	}

	return valid;
}

void transport_secure_key_discard(long key_slot)
{
	s_transport_security_key *key_entry = &transport_security_globals.keys[key_slot];

	match_assert(THIS_FILE, 212, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);

	if (key_entry->active)
	{
#ifdef _XBOX
		XNetUnregisterKey((XNKID const *)&key_entry->key_id);
#endif
		key_entry->active = false;
	}
}

bool transport_secure_address_pending(void)
{
	return !transport_security_globals.local_address_resolved;
}

bool transport_secure_address_resolve(void)
{
	if (!transport_security_globals.local_address_resolved)
	{
#ifdef _XBOX
		XNADDR xna;
#endif
		csmemset(&transport_security_globals.local_secure_address, 0, sizeof(transport_security_globals.local_secure_address));
		csmemset(&transport_security_globals.local_insecure_address, 0, sizeof(transport_security_globals.local_insecure_address));

#ifdef _XBOX
		dword result = XNetGetTitleXnAddr(&xna);
		if (result == XNET_GET_XNADDR_PENDING)
		{
		}
		else
		{
			if (result != XNET_GET_XNADDR_NONE)
			{
				transport_security_globals.local_address_valid = true;
				csmemcpy(&transport_security_globals.local_secure_address, &xna, sizeof(transport_security_globals.local_secure_address));

				if (result & (XNET_GET_XNADDR_STATIC | XNET_GET_XNADDR_DHCP | XNET_GET_XNADDR_PPPOE))
				{
					transport_address_ipv4_build(&transport_security_globals.local_insecure_address, SWAP4(xna.ina.S_un.S_addr), 0);
				}
			}
			else
			{
				error(_error_silent, "xnet address resolution failed, networking is unavailable");
				transport_security_globals.local_address_valid = false;
			}
			transport_security_globals.local_address_resolved = true;
		}
#else
		dns_result result;
		csmemset(result.addresses, 0, sizeof(result.addresses));

		gethostname(result.name, sizeof(result.name));
		result.name[k_maximum_dns_name_length] = '\0';

		if (transport_dns_name_to_address(&result))
		{
			transport_security_globals.local_address_valid = true;
			transport_security_globals.local_insecure_address = result.addresses[0];

			dword ipv4_address = SWAP4(result.addresses[0].address.ipv4_address);
			csmemcpy(&transport_security_globals.local_secure_address, &ipv4_address, sizeof(ipv4_address));
		}
		else
		{
			error(_error_silent, "### WARNING dns host '%s' address resolution failed, networking is unavailable", result.name);
			transport_security_globals.local_address_valid = false;
		}
		transport_security_globals.local_address_resolved = true;
#endif
	}

	return transport_security_globals.local_address_resolved;
}

bool transport_secure_address_get(s_transport_secure_address *secure_address, transport_address *insecure_address)
{
	match_assert(THIS_FILE, 314, transport_security_globals.initialized);

	if (!transport_security_globals.local_address_resolved)
	{
		unsigned long start_time = system_milliseconds();

		while (!transport_security_globals.local_address_resolved)
		{
			if (system_milliseconds() >= start_time + k_transport_address_resolution_timeout)
			{
				error(_error_silent, "### WARNING networking unavailable, network address resolution timed out!");
				transport_security_globals.local_address_resolved = true;
				transport_security_globals.local_address_valid = false;
			}
			else
			{
				transport_secure_address_resolve();
			}
		}

		error(_error_silent, "### WARNING blocked for %dms resolving network address", system_milliseconds() - start_time);
	}

	match_assert(THIS_FILE, 339, transport_security_globals.local_address_resolved);

	if (secure_address != NULL)
	{
		*secure_address = transport_security_globals.local_secure_address;
	}
	if (insecure_address != NULL)
	{
		*insecure_address = transport_security_globals.local_insecure_address;
	}

	return transport_security_globals.local_address_valid;
}

bool transport_secure_address_decode(long key_slot, long key_platform, s_transport_secure_address const *secure_address, unsigned short port, transport_address *usable_address)
{
	bool success = false;

	if (key_slot == NONE)
	{
		for (key_slot = 0; key_slot < k_transport_secure_key_slot_count; key_slot++)
		{
			if (transport_secure_address_decode_internal(key_slot, key_platform, secure_address, port, usable_address))
			{
				success = true;
				break;
			}
		}
	}
	else
	{
		success = transport_secure_address_decode_internal(key_slot, key_platform, secure_address, port, usable_address);
	}

	return success;
}

bool transport_secure_address_retrieve(transport_address const *usable_address, long address_platform, long *key_slot_out, s_transport_secure_address *secure_address)
{
	bool success = false;
	long found_slot = NONE;

	match_assert(THIS_FILE, 389, usable_address);
	match_assert(THIS_FILE, 390, secure_address);

	s_transport_secure_identifier secure_id;

	if (usable_address->address_length == IPV4_ADDRESS_LENGTH && usable_address->address.ipv4_address != 0)
	{
		in_addr xbox_address;
		xbox_address.S_un.S_addr = SWAP4(usable_address->address.ipv4_address);

		switch (address_platform)
		{
		case _transport_platform_xbox:
#ifdef _XBOX
			success = XNetInAddrToXnAddr(xbox_address, (XNADDR *)secure_address, (XNKID *)&secure_id) == ERROR_SUCCESS;
#else
			error(_error_silent, "### ERROR unable to encode secure xbox addresses on this platform");
#endif
			break;

		default:
			csmemset(secure_address, 0, sizeof(*secure_address));
			csmemcpy(secure_address, &xbox_address, sizeof(xbox_address));
			success = true;
			break;
		}
	}

	if (success)
	{
		for (long slot = 0; slot < k_transport_secure_key_slot_count; slot++)
		{
			s_transport_security_key const *key_entry = &transport_security_globals.keys[slot];
			if (key_entry->active && csmemcmp(&key_entry->key_id, &secure_id, sizeof(secure_id)) == 0)
			{
				found_slot = slot;
				break;
			}
		}
	}

	if (key_slot_out != NULL)
	{
		*key_slot_out = found_slot;
	}

	return success;
}

void transport_secure_nonce_generate(s_transport_secure_nonce *nonce)
{
	match_assert(THIS_FILE, 446, nonce);
#ifdef _XBOX
	XNetRandom((byte *)nonce, sizeof(*nonce));
#else
	for (long byte_index = 0; byte_index < sizeof(nonce->data); byte_index++)
	{
		nonce->data[byte_index] = (byte)local_random_range(0, UNSIGNED_CHAR_MAX + 1);
	}
#endif
}

bool transport_secure_nonce_compare(s_transport_secure_nonce const *nonce1, s_transport_secure_nonce const *nonce2)
{
	match_assert(THIS_FILE, 471, nonce1 && nonce2);
	return csmemcmp(nonce1, nonce2, sizeof(*nonce1)) == 0;
}

static bool transport_secure_address_decode_internal(long key_slot, long key_platform, s_transport_secure_address const *secure_address, unsigned short port, transport_address *usable_address)
{
	s_transport_security_key const *key_entry = &transport_security_globals.keys[key_slot];
	bool succeeded = false;

	match_assert(THIS_FILE, 489, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);
	match_assert(THIS_FILE, 490, secure_address);
	match_assert(THIS_FILE, 491, usable_address);

	if (key_entry->active && key_entry->key_platform == key_platform)
	{
		in_addr xbox_address;
		switch (key_platform)
		{
		case _transport_platform_xbox:
#ifdef _XBOX
			succeeded = XNetXnAddrToInAddr((XNADDR const *)secure_address, (XNKID const *)&key_entry->key_id, &xbox_address) == ERROR_SUCCESS;
#else
			error(_error_silent, "### ERROR unable to decode secure xbox addresses on this platform");
#endif
			break;

		default:
			xbox_address = *(in_addr const *)secure_address;
			succeeded = true;
			break;
		}

		if (succeeded)
		{
			transport_address_ipv4_build(usable_address, SWAP4(xbox_address.S_un.S_addr), port);
			succeeded = transport_address_valid(usable_address);
		}
	}

	return succeeded;
}
