#ifndef __TRANSPORT_SECURITY_H__
#define __TRANSPORT_SECURITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_transport_secure_address;
struct s_transport_secure_key;
struct transport_address;

/* ---------- types */

struct s_transport_secure_identifier
{
	byte data[8];
};

struct s_transport_secure_nonce
{
	byte data[8];
};

/* ---------- prototypes */

bool transport_security_initialize(void);
void transport_security_dispose(void);
bool transport_secure_key_create(long key_slot, long key_platform);
bool transport_secure_key_register(long key_slot, long key_platform, bool generated_locally, s_transport_secure_identifier const *key_id, s_transport_secure_key const *key);
bool transport_secure_key_get(long key_slot, s_transport_secure_identifier *key_id, s_transport_secure_key *key);
void transport_secure_key_discard(long key_slot);
bool transport_secure_address_pending(void);
bool transport_secure_address_resolve(void);
bool transport_secure_address_get(s_transport_secure_address *secure_address, transport_address *insecure_address);
bool transport_secure_address_decode(long key_slot, long key_platform, s_transport_secure_address const *secure_address, unsigned short port, transport_address *usable_address);
bool transport_secure_address_retrieve(transport_address const *usable_address, long address_platform, long *key_slot_out, s_transport_secure_address *secure_address);
void transport_secure_nonce_generate(s_transport_secure_nonce *nonce);
bool transport_secure_nonce_compare(s_transport_secure_nonce const *nonce1, s_transport_secure_nonce const *nonce2);

#endif // __TRANSPORT_SECURITY_H__
