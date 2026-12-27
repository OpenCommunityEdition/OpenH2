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

struct s_transport_unique_identifier
{
	byte data[6];
};

/* ---------- prototypes */

void transport_security_initialize(void);
void transport_security_startup(void);
void transport_security_shutdown(void);
void transport_security_dispose(void);
bool transport_security_incompatible_version_detected(bool *newer_version);
void transport_security_incompatible_version_clear(void);
bool transport_secure_key_create(long key_slot, long key_platform, bool online);
bool transport_secure_key_register(long key_slot, long key_platform, bool online, bool generated_locally, s_transport_secure_identifier const *key_id, s_transport_secure_key const *key);
bool transport_secure_key_get(long key_slot, s_transport_secure_identifier *key_id, s_transport_secure_key *key);
void transport_secure_key_discard(long key_slot);
char const *transport_secure_identifier_to_string(s_transport_secure_identifier const *session_id);
bool transport_secure_address_pending(void);
bool transport_secure_address_resolve(void);
bool transport_secure_address_get(s_transport_secure_address *secure_address, transport_address *insecure_address);
bool transport_secure_address_decode(long key_slot, long key_platform, s_transport_secure_address const *secure_address, unsigned short port, transport_address *usable_address);
bool transport_secure_address_retrieve(transport_address const *usable_address, long address_platform, long *key_slot_out, s_transport_secure_identifier *key_id_out, s_transport_secure_key *key_out, s_transport_secure_address *secure_address);
bool transport_secure_address_compare(s_transport_secure_address const *address1, s_transport_secure_address const *address2);
void transport_secure_address_extract_identifier(s_transport_secure_address const *address, s_transport_unique_identifier *identifier);
void transport_secure_address_build_from_identifier(s_transport_unique_identifier const *identifier, s_transport_secure_address *address);
unsigned __int64 transport_secure_address_get_machine_id(s_transport_secure_address const *address);
unsigned __int64 transport_get_local_machine_id(void);
bool transport_secure_connection_initiate(transport_address const *address);
long transport_secure_connection_status(transport_address const *address);
void transport_secure_connection_terminate(transport_address const *address);
void transport_secure_nonce_generate(s_transport_secure_nonce *nonce);
char const *transport_secure_nonce_get_string(s_transport_secure_nonce const *nonce);
bool transport_secure_nonce_compare(s_transport_secure_nonce const *nonce1, s_transport_secure_nonce const *nonce2);
bool transport_secure_nonce_valid(s_transport_secure_nonce const *nonce);
void transport_secure_random(long random_length, byte *random_data);
s_transport_unique_identifier const *transport_unique_identifier_get(void);
char const *transport_secure_address_get_mac_string(s_transport_secure_address const *address);
char const *transport_unique_identifier_get_string(s_transport_unique_identifier const *unique_identifier);
char *transport_secure_address_get_string(s_transport_secure_address const *secure_address);
char *transport_secure_address_to_string(s_transport_secure_address const *address, char *string, long length, bool include_online, bool include_mac);
char *transport_secure_identifier_get_string(s_transport_secure_identifier const *identifier);

#endif // __TRANSPORT_SECURITY_H__
