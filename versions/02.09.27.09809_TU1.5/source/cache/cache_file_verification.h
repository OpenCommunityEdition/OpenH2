#ifndef __CACHE_FILE_VERIFICATION_H__
#define __CACHE_FILE_VERIFICATION_H__
#pragma once

/* ---------- headers */

#include "memory/secure_signature.h"

/* ---------- constants */

enum
{
	k_scenario_verification_name_length = 260,
	k_maximum_online_scenario_signatures = 20
};

/* ---------- types */

struct s_scenario_signature
{
	char scenario_name[k_scenario_verification_name_length];
	s_secure_signature signature;
};

struct s_online_scenario_signatures
{
	long count;
	s_scenario_signature scenarios[k_maximum_online_scenario_signatures];
};

struct s_scenario_verification_failure
{
	long type;
	long reason;
	char scenario_name[k_scenario_verification_name_length];
	s_secure_signature signature;
};

/* ---------- prototypes */

void cache_file_verification_initialize(char const *scenario_name);
void cache_file_verification_dispose();
bool cache_file_verify_scenario_name(char const *scenario_name, s_scenario_verification_failure *failure_out_ptr);
void cache_file_verification_update(void const *data_ptr, long data_size);
void cache_file_verification_finish();
bool cache_file_verify_scenario_signature(s_scenario_verification_failure *failure_out_ptr);
bool scenarios_online_signatures_load_downloaded_data(s_online_scenario_signatures const *signature_data);
void scenarios_online_signatures_reset_downloaded_data();
void scenario_dump_scenario_signature_enable();
void scenario_force_signature_failure_enable();
void scenario_force_name_failure_enable();
void scenario_ignore_failures_enable();
void scenario_dump_scenario_signature_disable();
void scenario_force_signature_failure_disable();
void scenario_force_name_failure_disable();
void scenario_ignore_failures_disable();

#endif // __CACHE_FILE_VERIFICATION_H__
