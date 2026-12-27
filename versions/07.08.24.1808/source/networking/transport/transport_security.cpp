/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "memory/byte_swapping.h"
#include "networking/network_event.h"
#include "networking/online/online_error.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_dns_winsock.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/transport_security.h"
#include "networking/transport/winsockx.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\transport\\transport_security.cpp"

enum
{
	k_meg = 1024 * 1024,
	k_transport_secure_identifier_length = 8,
	k_transport_secure_key_length = 16,
	k_transport_secure_address_length = 36,
	k_transport_unique_identifier_length = 6,
	k_transport_secure_key_slot_count = 8,
};

/* ---------- types */

struct s_transport_security_key
{
	bool active;
	bool generated_locally;
	bool externally_registered;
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
	s_transport_unique_identifier local_unique_identifier;
	s_transport_security_key keys[k_transport_secure_key_slot_count];
};

/* ---------- prototypes */

static void transport_secure_address_reset_for_new_networking_mode(void *context);
static bool transport_secure_address_decode_internal(long key_slot, long key_platform, s_transport_secure_address const *secure_address, unsigned short port, transport_address *usable_address);
static void transport_unique_identifier_resolve(void);
static bool transport_address_get_insecure_xbox_address(transport_address const *insecure_address, in_addr *xbox_address);

extern "C" long __stdcall XLocatorCreateKey(XNKID *pxnkid, XNKEY *pxnkey); /* 5238 of xlive.dll */

/* ---------- globals */

extern s_transport_secure_nonce const *global_invalid_nonce = (s_transport_secure_nonce const *)g_zero_buffer;

static s_transport_security_globals transport_security_globals;

/* ---------- code */

void transport_security_initialize(
	void)
{
	csmemset(&transport_security_globals, 0, sizeof(transport_security_globals));

	match_assert(THIS_FILE, 79, k_transport_secure_identifier_length==sizeof(XNKID));
	match_assert(THIS_FILE, 80, k_transport_secure_key_length==sizeof(XNKEY));
	match_assert(THIS_FILE, 81, k_transport_secure_address_length==sizeof(XNADDR));
	match_assert(THIS_FILE, 82, k_transport_unique_identifier_length==sizeof(((XNADDR *)NULL)->abEnet));

	transport_register_transition_functions(
		NULL,
		transport_secure_address_reset_for_new_networking_mode,
		transport_secure_address_reset_for_new_networking_mode,
		NULL);

	transport_security_globals.initialized = true;
}

void transport_security_startup(
	void)
{
	transport_unique_identifier_resolve();
	transport_secure_address_resolve();
}

void transport_security_shutdown(
	void)
{
	for (long key_slot = 0; key_slot < k_transport_secure_key_slot_count; key_slot++)
	{
		transport_secure_key_discard(key_slot);
	}
}

void transport_security_dispose(
	void)
{
}

bool transport_security_incompatible_version_detected(
	bool *newer_version)
{
#ifdef _XBOX
	bool incompatible_version = false;
	dword status = XNetGetBroadcastVersionStatus(0);

	switch (status)
	{
	case 0:
		break;

	case XNET_BROADCAST_VERSION_OLDER:
		incompatible_version = true;
		if (newer_version != NULL)
		{
			*newer_version = false;
		}
		break;

	case XNET_BROADCAST_VERSION_NEWER:
		incompatible_version = true;
		if (newer_version != NULL)
		{
			*newer_version = true;
		}
		break;

	default:
		NETWORK_EVENT(_network_event_level_error, ("transport:security: XNetGetBroadcastVersionStatus returned unknown status 0x%08X", status));
		transport_security_incompatible_version_clear();
		break;
	}

	return incompatible_version;
#else
	return false;
#endif
}

void transport_security_incompatible_version_clear(
	void)
{
#ifdef _XBOX
	XNetGetBroadcastVersionStatus(1);
#endif
}

bool transport_secure_key_create(
	long key_slot,
	long key_platform,
	bool online)
{
	s_transport_secure_identifier key_id;
	s_transport_secure_key key;
	bool success = true;

	if (global_panorama_initialized)
	{
		switch (key_platform)
		{
		case _transport_platform_xbox:
		case _transport_platform_pc:
			/* an original bug, as in 2004: success stays true when no key was made, so the uninitialized key is registered below */
			if (online)
			{
				long result = XLocatorCreateKey((XNKID *)&key_id, (XNKEY *)&key);
				if (result >= 0)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"transport:security: XLocatorCreateKey succeeded (%s / %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X)",
						transport_secure_identifier_get_string(&key_id),
						key.data[0], key.data[1], key.data[2], key.data[3],
						key.data[4], key.data[5], key.data[6], key.data[7],
						key.data[8], key.data[9], key.data[10], key.data[11],
						key.data[12], key.data[13], key.data[14], key.data[15]));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("transport:security: failed to create new secure key (XLocatorCreateKey returned 0x%08x)", result));
				}
			}
			else
			{
				dword result = XNetCreateKey((XNKID *)&key_id, (XNKEY *)&key);
				if (result == ERROR_SUCCESS)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"transport:security: XNetCreateKey succeeded (%s / %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X)",
						transport_secure_identifier_get_string(&key_id),
						key.data[0], key.data[1], key.data[2], key.data[3],
						key.data[4], key.data[5], key.data[6], key.data[7],
						key.data[8], key.data[9], key.data[10], key.data[11],
						key.data[12], key.data[13], key.data[14], key.data[15]));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("transport:security: failed to create new secure key (XNetCreateKey returned %s)", online_error_get_string(result)));
				}
			}
			break;

		default:
			csmemset(&key_id, 0, sizeof(key_id));
			csmemset(&key, 0, sizeof(key));
			success = true;
			break;
		}
	}
	else
	{
		csmemset(&key_id, 0, sizeof(key_id));
		csmemset(&key, 0, sizeof(key));
		success = true;
	}

	success = success && transport_secure_key_register(key_slot, key_platform, online, true, false, &key_id, &key);
	return success;
}

bool transport_secure_key_register(
	long key_slot,
	long key_platform,
	bool online,
	bool generated_locally,
	bool externally_registered,
	s_transport_secure_identifier const *key_id,
	s_transport_secure_key const *key)
{
	s_transport_security_key *key_entry = &transport_security_globals.keys[key_slot];
	bool succeeded = false;

	match_assert(THIS_FILE, 225, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);
	match_assert(THIS_FILE, 226, key_id);
	match_assert(THIS_FILE, 227, key);

	if (key_entry->active)
	{
		if (key_entry->generated_locally)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"transport:security: overriding local key in slot %d with new %s %s key",
				key_slot,
				generated_locally ? "local" : "remote",
				key_platform == _transport_platform_xbox ? "xbox" : (key_platform == _transport_platform_pc ? "live anywhere" : "unknown-platform")));
		}
		transport_secure_key_discard(key_slot);
	}

	if (global_panorama_initialized && !externally_registered)
	{
		switch (key_platform)
		{
		case _transport_platform_xbox:
		case _transport_platform_pc:
			{
				dword result = XNetRegisterKey((XNKID const *)key_id, (XNKEY const *)key);
				if (result == ERROR_SUCCESS)
				{
					succeeded = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("transport:security: failed to register secure key (XNetRegisterKey returned %s)", online_error_get_string(result)));
				}
			}
			break;

		default:
			succeeded = true;
			break;
		}
	}
	else
	{
		succeeded = true;
	}

	if (succeeded)
	{
		key_entry->key_id = *key_id;
		key_entry->key = *key;
		key_entry->generated_locally = generated_locally;
		key_entry->externally_registered = externally_registered;
		key_entry->key_platform = key_platform;
		key_entry->active = true;

		if (*(unsigned long long const *)key_id == 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("transport:security: setting key_id to ZERO"));
		}
		if (*(unsigned long const *)key == 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("transport:security: setting key to ZERO"));
		}
		NETWORK_EVENT(_network_event_level_message, (
			"transport:security: new registered key, slot %d, %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X",
			key_slot,
			key->data[0], key->data[1], key->data[2], key->data[3],
			key->data[4], key->data[5], key->data[6], key->data[7],
			key->data[8], key->data[9], key->data[10], key->data[11],
			key->data[12], key->data[13], key->data[14], key->data[15]));
		{
			NETWORK_EVENT(_network_event_level_message, (
				"transport:security: new registered key_id, slot %d, %s",
				key_slot,
				transport_secure_identifier_to_string(key_id)));
		}
	}

	return succeeded;
}

bool transport_secure_key_get(
	long key_slot,
	s_transport_secure_identifier *key_id,
	s_transport_secure_key *key)
{
	s_transport_security_key const *slot_data = &transport_security_globals.keys[key_slot];
	bool valid = false;

	match_assert(THIS_FILE, 320, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);
	match_assert(THIS_FILE, 321, key_id);
	match_assert(THIS_FILE, 322, key);

	if (slot_data->active)
	{
		*key_id = slot_data->key_id;
		*key = slot_data->key;
		NETWORK_EVENT(_network_event_level_verbose, (
			"transport:security: currently registered key, slot %d, %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X",
			key_slot,
			key->data[0], key->data[1], key->data[2], key->data[3],
			key->data[4], key->data[5], key->data[6], key->data[7],
			key->data[8], key->data[9], key->data[10], key->data[11],
			key->data[12], key->data[13], key->data[14], key->data[15]));
		{
			NETWORK_EVENT(_network_event_level_verbose, (
				"transport:security: currently registered key_id, slot %d, %02X %02X %02X %02X %02X %02X %02X %02X",
				key_slot,
				key_id->data[0], key_id->data[1], key_id->data[2], key_id->data[3],
				key_id->data[4], key_id->data[5], key_id->data[6], key_id->data[7]));
		}
		valid = true;
	}

	return valid;
}

void transport_secure_key_discard(
	long key_slot)
{
	s_transport_security_key *key_entry = &transport_security_globals.keys[key_slot];

	match_assert(THIS_FILE, 352, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);

	if (key_entry->active)
	{
		if (global_panorama_initialized && !key_entry->externally_registered)
		{
			NETWORK_EVENT(_network_event_level_message, ("transport:security: calling XNetUnregisterKey(%s)", transport_secure_identifier_get_string(&key_entry->key_id)));

			dword result = XNetUnregisterKey((XNKID const *)&key_entry->key_id);
			if (result != ERROR_SUCCESS)
			{
				NETWORK_EVENT(_network_event_level_warning, ("transport:security: failed to unregister secure key (XNetUnregisterKey returned %s)", online_error_get_string(result)));
			}
		}
		key_entry->active = false;
	}
}

char const *transport_secure_identifier_to_string(
	s_transport_secure_identifier const *session_id)
{
	static char buffer[64];
	match_assert(THIS_FILE, 378, session_id!=NULL);
	char const *string = csnzprintf(
		buffer,
		sizeof(buffer),
		"%02X %02X %02X %02X %02X %02X %02X %02X",
		session_id->data[0], session_id->data[1], session_id->data[2], session_id->data[3],
		session_id->data[4], session_id->data[5], session_id->data[6], session_id->data[7]);
	return string;
}

static void transport_secure_address_reset_for_new_networking_mode(
	void *context)
{
	NETWORK_EVENT(_network_event_level_message, ("transport:security: resetting secure address for new network mode"));

	transport_security_globals.local_address_resolved = false;
	transport_security_globals.local_address_valid = false;
}

bool transport_secure_address_pending(
	void)
{
	return !transport_security_globals.local_address_resolved;
}

bool transport_secure_address_resolve(
	void)
{
	if (!transport_security_globals.local_address_resolved)
	{
		XNADDR xna;

		csmemset(&transport_security_globals.local_secure_address, 0, sizeof(transport_security_globals.local_secure_address));
		csmemset(&transport_security_globals.local_insecure_address, 0, sizeof(transport_security_globals.local_insecure_address));

		if (global_panorama_initialized)
		{
			dword result = XNetGetTitleXnAddr(&xna);
			if (result == XNET_GET_XNADDR_PENDING)
			{
			}
			else if (result != XNET_GET_XNADDR_NONE)
			{
				transport_security_globals.local_address_valid = true;
				csmemcpy(&transport_security_globals.local_secure_address, &xna, sizeof(transport_security_globals.local_secure_address));

				if (result & (XNET_GET_XNADDR_STATIC | XNET_GET_XNADDR_DHCP | XNET_GET_XNADDR_PPPOE))
				{
					transport_address_ipv4_build(
						&transport_security_globals.local_insecure_address,
						XSocketNTOHL(xna.ina.S_un.S_addr),
						0);

					static c_network_event event;
					if (event.query(_network_event_level_message))
					{
						char buffer[128];
						event.generate(
							"transport: xnet address resolved, address= %s",
							transport_address_to_string(
								&transport_security_globals.local_insecure_address,
								&transport_security_globals.local_secure_address,
								buffer,
								sizeof(buffer),
								true,
								true));
					}
				}
				transport_security_globals.local_address_resolved = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("transport: xnet address resolution failed, networking is unavailable (XNetGetTitleXnAddr returned 0x%08X)", result));
				transport_security_globals.local_address_valid = false;
			}
		}
	}

	return transport_security_globals.local_address_resolved;
}

bool transport_secure_address_get(
	s_transport_secure_address *secure_address,
	transport_address *insecure_address)
{
	match_assert(THIS_FILE, 488, transport_security_globals.initialized);

	if (transport_available())
	{
		transport_secure_address_resolve();
	}
	else
	{
		match_assert(THIS_FILE, 497, !transport_security_globals.local_address_valid);
	}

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

bool transport_secure_address_decode(
	long key_slot,
	long key_platform,
	s_transport_secure_address const *secure_address,
	unsigned short port,
	transport_address *usable_address)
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

bool transport_secure_address_retrieve(
	transport_address const *usable_address,
	long address_platform,
	long *key_slot_out,
	s_transport_secure_identifier *key_id_out,
	s_transport_secure_key *key_out,
	s_transport_secure_address *secure_address)
{
	s_transport_secure_key secure_key;
	bool succeeded = false;
	bool find_key = false;

	match_assert(THIS_FILE, 554, usable_address);
	match_assert(THIS_FILE, 555, secure_address);

	s_transport_secure_identifier secure_id;
	long key_slot = NONE;

	csmemset(&secure_id, 0, sizeof(secure_id));
	csmemset(&secure_key, 0, sizeof(secure_key));

	if (usable_address->address_length == IPV4_ADDRESS_LENGTH && usable_address->address.ipv4_address != 0)
	{
		in_addr xbox_address = { 0 };

		if (global_panorama_initialized)
		{
			switch (address_platform)
			{
			case _transport_platform_xbox:
			case _transport_platform_pc:
				if (transport_address_get_insecure_xbox_address(usable_address, &xbox_address))
				{
					dword result = XNetInAddrToXnAddr(xbox_address, (XNADDR *)secure_address, (XNKID *)&secure_id);
					if (result == ERROR_SUCCESS)
					{
						succeeded = true;
						find_key = true;
					}
				}
				break;

			default:
				xbox_address.S_un.S_addr = XSocketHTONL(usable_address->address.ipv4_address);
				csmemset(secure_address, 0, sizeof(*secure_address));
				csmemcpy(secure_address, &xbox_address, sizeof(xbox_address));
				succeeded = true;
				break;
			}
		}
		else
		{
			/* an original bug: the address was not copied, so this is 0 */
			csmemset(secure_address, 0, sizeof(*secure_address));
			csmemcpy(secure_address, &xbox_address, sizeof(xbox_address));
			succeeded = true;
		}
	}

	if (succeeded && find_key)
	{
		for (long slot = 0; slot < k_transport_secure_key_slot_count; slot++)
		{
			s_transport_security_key const *key_entry = &transport_security_globals.keys[slot];
			if (key_entry->active && csmemcmp(&key_entry->key_id, &secure_id, sizeof(secure_id)) == 0)
			{
				key_slot = slot;
				secure_key = key_entry->key;
				break;
			}
		}
	}

	if (key_slot_out != NULL)
	{
		*key_slot_out = key_slot;
	}
	if (key_id_out != NULL)
	{
		*key_id_out = secure_id;
	}
	if (key_out != NULL)
	{
		*key_out = secure_key;
	}

	return succeeded;
}

bool transport_secure_address_compare(
	s_transport_secure_address const *address1,
	s_transport_secure_address const *address2)
{
	return csmemcmp(address1, address2, sizeof(*address1)) == 0;
}

void transport_secure_address_extract_identifier(
	s_transport_secure_address const *address,
	s_transport_unique_identifier *identifier)
{
	XNADDR const *xnaddr = (XNADDR const *)address;
	match_assert(THIS_FILE, 703, sizeof(*address)==sizeof(*xnaddr));
	csmemcpy(identifier, xnaddr->abEnet, sizeof(*identifier));
}

void transport_secure_address_build_from_identifier(
	s_transport_unique_identifier const *identifier,
	s_transport_secure_address *address)
{
	XNADDR *xnaddr = (XNADDR *)address;
	match_assert(THIS_FILE, 723, sizeof(*address)==sizeof(*xnaddr));
	csmemset(xnaddr, 0, sizeof(*xnaddr));
	csmemcpy(xnaddr->abEnet, identifier, sizeof(xnaddr->abEnet));
}

bool transport_secure_connection_initiate(
	transport_address const *address)
{
	bool success = false;

	if (global_panorama_initialized)
	{
		in_addr xbox_address;

		if (transport_address_get_insecure_xbox_address(address, &xbox_address))
		{
			dword result = XNetConnect(xbox_address);
			if (result == ERROR_SUCCESS)
			{
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"transport:security: XNetConnect([%s]) failed with result %s",
					transport_address_get_string(address),
					online_error_get_string(result)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:security: transport_secure_connection_initiate with an invalid address"));
		}
	}

	return success;
}

long transport_secure_connection_status(
	transport_address const *address)
{
	in_addr xbox_address;
	long status;

	if (!global_panorama_initialized)
	{
		return _transport_secure_connection_none;
	}

	if (transport_address_get_insecure_xbox_address(address, &xbox_address))
	{
		dword result = XNetGetConnectStatus(xbox_address);
		switch (result)
		{
		case XNET_CONNECT_STATUS_IDLE:
			status = _transport_secure_connection_none;
			NETWORK_EVENT(_network_event_level_message, ("transport:security: XNetGetConnectStatus(%s) returned unconnected state IDLE", transport_address_get_string(address)));
			break;

		case XNET_CONNECT_STATUS_PENDING:
			status = _transport_secure_connection_connecting;
			NETWORK_EVENT(_network_event_level_message, ("transport:security: XNetGetConnectStatus(%s) returned unconnected state PENDING", transport_address_get_string(address)));
			break;

		case XNET_CONNECT_STATUS_CONNECTED:
			status = _transport_secure_connection_established;
			break;

		case XNET_CONNECT_STATUS_LOST:
			NETWORK_EVENT(_network_event_level_warning, ("transport:security: XNetGetConnectStatus(%s) returned unconnected state LOST", transport_address_get_string(address)));
			status = _transport_secure_connection_lost;
			break;

		default:
			NETWORK_EVENT(_network_event_level_error, (
				"transport:security: XNetGetConnectStatus(%s) returned unknown result 0x%08X",
				transport_address_get_string(address),
				result));
			status = _transport_secure_connection_invalid;
			break;
		}
	}
	else
	{
		status = _transport_secure_connection_invalid;
	}

	return status;
}

void transport_secure_connection_terminate(
	transport_address const *address)
{
	if (global_panorama_initialized)
	{
		in_addr xbox_address;

		if (transport_address_get_insecure_xbox_address(address, &xbox_address))
		{
			NETWORK_EVENT(_network_event_level_message, ("transport:security: calling XNetUnregisterInAddr(%s)", transport_address_get_string(address)));
			XNetUnregisterInAddr(xbox_address);
		}
	}
}

void transport_secure_nonce_generate(
	s_transport_secure_nonce *nonce)
{
	match_assert(THIS_FILE, 783, nonce);

	do
	{
		transport_secure_random(sizeof(*nonce), (byte *)nonce);
	} while (!transport_secure_nonce_valid(nonce));
}

char const *transport_secure_nonce_get_string(
	s_transport_secure_nonce const *nonce)
{
	static char buffer[64];
	match_assert(THIS_FILE, 799, nonce!=NULL);
	char const *string = csnzprintf(
		buffer,
		sizeof(buffer),
		"%02X %02X %02X %02X %02X %02X %02X %02X",
		nonce->data[0], nonce->data[1], nonce->data[2], nonce->data[3],
		nonce->data[4], nonce->data[5], nonce->data[6], nonce->data[7]);
	return string;
}

bool transport_secure_nonce_compare(
	s_transport_secure_nonce const *nonce1,
	s_transport_secure_nonce const *nonce2)
{
	match_assert(THIS_FILE, 828, nonce1 && nonce2);
	return csmemcmp(nonce1, nonce2, sizeof(*nonce1)) == 0;
}

bool transport_secure_nonce_valid(
	s_transport_secure_nonce const *nonce)
{
	return csmemcmp(global_invalid_nonce, nonce, sizeof(*nonce)) != 0;
}

void transport_secure_random(
	long random_length,
	byte *random_data)
{
	bool generated = false;

	match_assert(THIS_FILE, 847, random_data);
	match_assert(THIS_FILE, 848, random_length>0 && random_length<k_meg);

	if (transport_security_globals.initialized && global_panorama_initialized)
	{
		XNetRandom(random_data, random_length);
		generated = true;
	}

	if (!generated)
	{
		unsigned long seed = generate_random_seed();
		long byte_index;
		for (byte_index = 0; byte_index < random_length; byte_index++)
		{
			random_data[byte_index] = (byte)_random_range(&seed, NULL, THIS_FILE, 867, 0, UNSIGNED_CHAR_MAX + 1);
		}
	}
}

s_transport_unique_identifier const *transport_unique_identifier_get(
	void)
{
	match_assert(THIS_FILE, 878, transport_security_globals.initialized);
	return &transport_security_globals.local_unique_identifier;
}

char const *transport_secure_address_get_mac_string(
	s_transport_secure_address const *address)
{
	s_transport_unique_identifier identifier;
	transport_secure_address_extract_identifier(address, &identifier);
	return transport_unique_identifier_get_string(&identifier);
}

char const *transport_unique_identifier_get_string(
	s_transport_unique_identifier const *unique_identifier)
{
	static char buffer[13];
	match_assert(THIS_FILE, 896, unique_identifier!=NULL);
	char const *string = csnzprintf(
		buffer,
		sizeof(buffer),
		"%02X%02X%02X%02X%02X%02X",
		unique_identifier->data[0], unique_identifier->data[1], unique_identifier->data[2],
		unique_identifier->data[3], unique_identifier->data[4], unique_identifier->data[5]);
	return string;
}

char *transport_secure_address_get_string(
	s_transport_secure_address const *secure_address)
{
	static char buffer[32];
	transport_secure_address_to_string(secure_address, buffer, sizeof(buffer), false, false);
	return buffer;
}

char *transport_secure_address_to_string(
	s_transport_secure_address const *address,
	char *string,
	long length,
	bool include_online,
	bool include_mac)
{
	if (global_panorama_initialized)
	{
		XNADDR local_xnaddr = *(XNADDR const *)address;

		unsigned short online_port = XSocketNTOHS(local_xnaddr.wPortOnline);
		unsigned long ipv4_address = XSocketNTOHL(local_xnaddr.ina.S_un.S_addr);

		csnzprintf(
			string,
			length,
			"%hd.%hd.%hd.%hd",
			(ipv4_address >> 24) & 0xFF,
			(ipv4_address >> 16) & 0xFF,
			(ipv4_address >> 8) & 0xFF,
			ipv4_address & 0xFF);

		if (include_mac)
		{
			csnzappendf(
				string,
				length,
				"!MAC=%02X:%02X:%02X:%02X:%02X:%02X",
				local_xnaddr.abEnet[0], local_xnaddr.abEnet[1], local_xnaddr.abEnet[2],
				local_xnaddr.abEnet[3], local_xnaddr.abEnet[4], local_xnaddr.abEnet[5]);
		}

		if (include_online)
		{
			unsigned long online_address = XSocketNTOHL(local_xnaddr.inaOnline.S_un.S_addr);
			csnzappendf(
				string,
				length,
				"!online=%hd.%hd.%hd.%hd:%hd",
				(online_address >> 24) & 0xFF,
				(online_address >> 16) & 0xFF,
				(online_address >> 8) & 0xFF,
				online_address & 0xFF,
				online_port);

			if (include_mac)
			{
				csnzappendf(
					string,
					length,
					"!online-ident=%08X:%08X:%08X:%08X:%08X",
					(local_xnaddr.abOnline[0] << 24) | (local_xnaddr.abOnline[1] << 16) | (local_xnaddr.abOnline[2] << 8) | local_xnaddr.abOnline[3],
					(local_xnaddr.abOnline[4] << 24) | (local_xnaddr.abOnline[5] << 16) | (local_xnaddr.abOnline[6] << 8) | local_xnaddr.abOnline[7],
					(local_xnaddr.abOnline[8] << 24) | (local_xnaddr.abOnline[9] << 16) | (local_xnaddr.abOnline[10] << 8) | local_xnaddr.abOnline[11],
					(local_xnaddr.abOnline[12] << 24) | (local_xnaddr.abOnline[13] << 16) | (local_xnaddr.abOnline[14] << 8) | local_xnaddr.abOnline[15],
					(local_xnaddr.abOnline[16] << 24) | (local_xnaddr.abOnline[17] << 16) | (local_xnaddr.abOnline[18] << 8) | local_xnaddr.abOnline[19]);
			}
		}
	}

	return string;
}

char *transport_secure_identifier_get_string(
	s_transport_secure_identifier const *identifier)
{
	static char buffer[32];
	csnzprintf(
		buffer,
		sizeof(buffer),
		"%02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X",
		identifier->data[0], identifier->data[1], identifier->data[2], identifier->data[3],
		identifier->data[4], identifier->data[5], identifier->data[6], identifier->data[7]);
	return buffer;
}

static bool transport_secure_address_decode_internal(
	long key_slot,
	long key_platform,
	s_transport_secure_address const *secure_address,
	unsigned short port,
	transport_address *usable_address)
{
	s_transport_security_key const *key_entry = &transport_security_globals.keys[key_slot];
	bool succeeded = false;

	match_assert(THIS_FILE, 1008, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);
	match_assert(THIS_FILE, 1009, secure_address);
	match_assert(THIS_FILE, 1010, usable_address);

	if (global_panorama_initialized && key_entry->active && key_entry->key_platform == key_platform)
	{
		in_addr xbox_address;
		switch (key_platform)
		{
		case _transport_platform_xbox:
		case _transport_platform_pc:
			succeeded = XNetXnAddrToInAddr((XNADDR const *)secure_address, (XNKID const *)&key_entry->key_id, &xbox_address) == ERROR_SUCCESS;
			break;

		default:
			xbox_address = *(in_addr const *)secure_address;
			succeeded = true;
			break;
		}

		if (succeeded)
		{
			transport_address_ipv4_build(usable_address, XSocketNTOHL(xbox_address.S_un.S_addr), port);
			succeeded = transport_address_valid(usable_address);
		}
	}

	return succeeded;
}

static void transport_unique_identifier_resolve(
	void)
{
	XNADDR title_xnaddr;
	csmemset(&title_xnaddr, 0, sizeof(title_xnaddr));

	if (global_panorama_initialized)
	{
		XNetGetTitleXnAddr(&title_xnaddr);
		transport_secure_address_extract_identifier((s_transport_secure_address const *)&title_xnaddr, &transport_security_globals.local_unique_identifier);

		s_transport_unique_identifier blank_identifier;
		csmemset(&blank_identifier, 0, sizeof(blank_identifier));
		match_assert(THIS_FILE, 1070, memcmp(&blank_identifier, &transport_security_globals.local_unique_identifier, sizeof(blank_identifier))!=0);
	}
}

static bool transport_address_get_insecure_xbox_address(
	transport_address const *insecure_address,
	in_addr *xbox_address)
{
	bool valid = false;

	match_assert(THIS_FILE, 1085, insecure_address);
	match_assert(THIS_FILE, 1086, xbox_address);

	if (transport_address_valid(insecure_address) && insecure_address->address_length == IPV4_ADDRESS_LENGTH)
	{
		xbox_address->S_un.S_addr = XSocketHTONL(insecure_address->address.ipv4_address);
		if (xbox_address->S_un.S_un_b.s_b1 == 0)
		{
			valid = true;
		}
	}

	return valid;
}
