#ifndef __CACHE_FILE_VERIFICATION_H__
#define __CACHE_FILE_VERIFICATION_H__
#pragma once

/* The names of the functions follow the message of cache_file_scenario_verify_get_file_handle and the script functions
   that call the last eight; those of the types and the others are ours. */

/* ---------- headers */

#include "math/crypto_windows.h"

/* ---------- constants */

enum
{
	_cache_file_scenario_verify_failure_name = 0,
	_cache_file_scenario_verify_failure_signature,
	_cache_file_scenario_verify_failure_read
};

/* ---------- types */

struct s_cache_file_scenario_verify_failure
{
	long type;                      /* always 0; online_cheater_caught takes the first two */
	long reason;
	char scenario_name[260];
	crypto_hash signature;
};

/* ---------- prototypes */

void cache_file_verification_initialize(void);
void cache_file_verification_start_shared_map(void);
bool cache_file_verification_shared_map_done(void);
bool cache_file_verification_shared_map_verify(s_cache_file_scenario_verify_failure *failure_out_ptr);
void *cache_file_scenario_verify_get_file_handle(char const *scenario_name);
void cache_file_scenario_verify_close_file_handle(void *file_handle);
bool cache_file_scenario_verify_name(char const *scenario_name, s_cache_file_scenario_verify_failure *failure_out_ptr);
bool cache_file_scenario_verify_signature_needed(char const *scenario_name);
bool cache_file_scenario_verify_signature(char const *scenario_name, crypto_hash const *signature, s_cache_file_scenario_verify_failure *failure_out_ptr);
void scenario_dump_scenario_signature_enable(void);
void scenario_force_signature_failure_enable(void);
void scenario_force_name_failure_enable(void);
void scenario_ignore_failures_enable(void);
void scenario_dump_scenario_signature_disable(void);
void scenario_force_signature_failure_disable(void);
void scenario_force_name_failure_disable(void);
void scenario_ignore_failures_disable(void);

#endif // __CACHE_FILE_VERIFICATION_H__
