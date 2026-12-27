/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_file_verification.h"
#include "cseries/cseries_errors.h"
#include "memory/static_arrays.h"

#include <stddef.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\cache\\cache_file_verification.cpp"

enum
{
	_verification_type_scenario = 0,
	_scenario_verification_unknown_name = 0,
	_scenario_verification_modified,
	_scenario_verification_secure_api_failure
};

/* ---------- types */

struct s_scenario_verification_data
{
	char scenario_name[k_scenario_verification_name_length];
	s_secure_signature secure_signature;
	HANDLE signature_handle;
	bool validation_required;
	bool initialized;
	bool secure_api_failure;
};

struct s_downloaded_scenario_signatures
{
	s_online_scenario_signatures data;
	bool initialized;
};

typedef char t_scenario_verification_layout[
	sizeof(s_scenario_signature) == 0x118 &&
	sizeof(s_online_scenario_signatures) == 0x15E4 &&
	sizeof(s_downloaded_scenario_signatures) == 0x15E8 &&
	sizeof(s_scenario_verification_failure) == 0x120 &&
	offsetof(s_scenario_verification_failure, signature) == 0x10C &&
	offsetof(s_scenario_verification_data, signature_handle) == 0x118 &&
	sizeof(s_scenario_verification_data) == 0x120 ? 1 : -1];

/* ---------- prototypes */

static bool scenario_has_signature(char const *scenario_name);
static bool scenario_is_campaign(char const *scenario_name);
s_secure_signature const *scenario_get_signature(char const *scenario_name);

/* ---------- globals */

static s_scenario_signature const k_scenario_signatures[] =
{
#include "generated/scenario_signatures.inl"
};

static char const *k_campaign_scenario_names[] =
{
#include "generated/campaign_scenario_names.inl"
};

static bool g_ignore_scenario_failures = true;
static s_scenario_verification_data g_scenario_verification_data = { "", { 0 }, INVALID_HANDLE_VALUE };
static s_downloaded_scenario_signatures g_downloaded_scenario_signatures;
static bool g_dump_scenario_signature;
static bool g_force_scenario_signature_failure;
static bool g_force_scenario_name_failure;

/* ---------- public code */

void cache_file_verification_initialize(char const *scenario_name)
{
	match_assert(THIS_FILE, 213, scenario_name);
	match_assert(THIS_FILE, 214, g_scenario_verification_data.initialized==false);
	match_assert(THIS_FILE, 215, g_scenario_verification_data.signature_handle==INVALID_HANDLE_VALUE);
	match_assert(THIS_FILE, 216, g_scenario_verification_data.secure_api_failure==false);
	match_assert(THIS_FILE, 217, g_scenario_verification_data.validation_required==false);

	g_scenario_verification_data.secure_api_failure = false;
	csstrnzcpy(g_scenario_verification_data.scenario_name, scenario_name, sizeof(g_scenario_verification_data.scenario_name));
	g_scenario_verification_data.validation_required = scenario_has_signature(scenario_name);

	if (g_scenario_verification_data.validation_required)
	{
		DWORD signature_flags = XCALCSIG_FLAG_DIGEST;
		g_scenario_verification_data.signature_handle = XCalculateSignatureBegin(signature_flags);
		match_assert(THIS_FILE, 235, sizeof(g_scenario_verification_data.secure_signature)==XCalculateSignatureGetSize(signature_flags));
		if (g_scenario_verification_data.signature_handle == INVALID_HANDLE_VALUE)
		{
			g_scenario_verification_data.secure_api_failure = true;
		}
	}
	g_scenario_verification_data.initialized = true;
}

void cache_file_verification_dispose()
{
	if (g_scenario_verification_data.signature_handle != INVALID_HANDLE_VALUE)
	{
		XCalculateSignatureEnd(g_scenario_verification_data.signature_handle, NULL);
	}

	csmemset(g_scenario_verification_data.scenario_name, 0, sizeof(g_scenario_verification_data.scenario_name));
	g_scenario_verification_data.secure_api_failure = false;
	csmemset(&g_scenario_verification_data.secure_signature, 0, sizeof(g_scenario_verification_data.secure_signature));
	g_scenario_verification_data.signature_handle = INVALID_HANDLE_VALUE;
	g_scenario_verification_data.validation_required = false;
	g_scenario_verification_data.initialized = false;
}

bool cache_file_verify_scenario_name(char const *scenario_name, s_scenario_verification_failure *failure_out_ptr)
{
	match_assert(THIS_FILE, 259, scenario_name);
	match_assert(THIS_FILE, 260, failure_out_ptr);

	csmemset(failure_out_ptr, 0, sizeof(*failure_out_ptr));
	bool known = scenario_has_signature(scenario_name);
	bool valid;
	if (g_downloaded_scenario_signatures.initialized)
	{
		if (!known)
		{
			known = scenario_is_campaign(scenario_name);
		}
		valid = known;
	}
	else
	{
		valid = true;
	}
	if (g_force_scenario_name_failure)
	{
		valid = false;
	}
	if (g_ignore_scenario_failures || g_dump_scenario_signature)
	{
		valid = true;
	}

	if (!valid)
	{
		failure_out_ptr->type = _verification_type_scenario;
		failure_out_ptr->reason = _scenario_verification_unknown_name;
		csstrnzcpy(failure_out_ptr->scenario_name, scenario_name, sizeof(failure_out_ptr->scenario_name));
	}
	return valid;
}

void cache_file_verification_update(void const *data_ptr, long data_size)
{
	match_assert(THIS_FILE, 335, data_ptr);
	match_assert(THIS_FILE, 336, g_scenario_verification_data.initialized);

	if (g_scenario_verification_data.validation_required && !g_scenario_verification_data.secure_api_failure)
	{
		match_assert(THIS_FILE, 341, g_scenario_verification_data.signature_handle!=INVALID_HANDLE_VALUE);
		if (XCalculateSignatureUpdate(g_scenario_verification_data.signature_handle, (byte const *)data_ptr, data_size) != ERROR_SUCCESS)
		{
			cache_file_verification_finish();
			g_scenario_verification_data.secure_api_failure = true;
		}
	}
}

void cache_file_verification_finish()
{
	match_assert(THIS_FILE, 369, g_scenario_verification_data.initialized);

	if (g_scenario_verification_data.validation_required && g_scenario_verification_data.signature_handle != INVALID_HANDLE_VALUE)
	{
		DWORD result = XCalculateSignatureEnd(g_scenario_verification_data.signature_handle, &g_scenario_verification_data.secure_signature);
		g_scenario_verification_data.signature_handle = INVALID_HANDLE_VALUE;
		if (result != ERROR_SUCCESS)
		{
			g_scenario_verification_data.secure_api_failure = true;
		}
	}

	if (g_dump_scenario_signature)
	{
		c_static_string<k_scenario_verification_name_length> signature_string;
		for (long index = 0; index < NUMBEROF(g_scenario_verification_data.secure_signature.data); index++)
		{
			signature_string.append_print("%i, ", g_scenario_verification_data.secure_signature.data[index]);
		}

		error(_error_silent, "{\"%s\", {%s}},", g_scenario_verification_data.scenario_name, signature_string.get_string());
	}
}

bool cache_file_verify_scenario_signature(s_scenario_verification_failure *failure_out_ptr)
{
	bool valid = true;
	match_assert(THIS_FILE, 417, failure_out_ptr);
	match_assert(THIS_FILE, 418, g_scenario_verification_data.initialized);

	csmemset(failure_out_ptr, 0, sizeof(*failure_out_ptr));
	if (g_scenario_verification_data.secure_api_failure)
	{
		valid = false;
	}

	if (g_scenario_verification_data.validation_required && !g_scenario_verification_data.secure_api_failure)
	{
		valid = false;
		match_assert(THIS_FILE, 438, g_scenario_verification_data.signature_handle==INVALID_HANDLE_VALUE);
		s_secure_signature const *stored_signature_ptr = scenario_get_signature(g_scenario_verification_data.scenario_name);
		match_assert(THIS_FILE, 444, stored_signature_ptr);
		if (stored_signature_ptr != NULL)
		{
			valid = csmemcmp(&g_scenario_verification_data.secure_signature, stored_signature_ptr, sizeof(s_secure_signature)) == 0;
		}
	}

	if (g_force_scenario_signature_failure)
	{
		valid = false;
	}
	if (g_ignore_scenario_failures || g_dump_scenario_signature)
	{
		valid = true;
	}

	if (!valid)
	{
		failure_out_ptr->type = _verification_type_scenario;
		csstrnzcpy(failure_out_ptr->scenario_name, g_scenario_verification_data.scenario_name, sizeof(failure_out_ptr->scenario_name));
		if (g_scenario_verification_data.secure_api_failure)
		{
			failure_out_ptr->reason = _scenario_verification_secure_api_failure;
		}
		else
		{
			failure_out_ptr->reason = _scenario_verification_modified;
			csmemcpy(&failure_out_ptr->signature, &g_scenario_verification_data.secure_signature, sizeof(s_secure_signature));
		}
	}
	return valid;
}

bool scenarios_online_signatures_load_downloaded_data(s_online_scenario_signatures const *signature_data)
{
	bool success = false;
	match_assert(THIS_FILE, 519, signature_data);

	if (signature_data && signature_data->count > 0)
	{
		csmemcpy(&g_downloaded_scenario_signatures.data, signature_data, sizeof(*signature_data));
		if (g_downloaded_scenario_signatures.data.count >= k_maximum_online_scenario_signatures)
		{
			g_downloaded_scenario_signatures.data.count = k_maximum_online_scenario_signatures;
		}
		g_downloaded_scenario_signatures.initialized = true;
		success = true;
	}
	return success;
}

void scenarios_online_signatures_reset_downloaded_data()
{
	csmemset(&g_downloaded_scenario_signatures, 0, sizeof(g_downloaded_scenario_signatures));
}

void scenario_dump_scenario_signature_enable()
{
	g_dump_scenario_signature = true;
}

void scenario_force_signature_failure_enable()
{
	g_force_scenario_signature_failure = true;
}

void scenario_force_name_failure_enable()
{
	g_force_scenario_name_failure = true;
}

void scenario_ignore_failures_enable()
{
	g_ignore_scenario_failures = true;
}

void scenario_dump_scenario_signature_disable()
{
	g_dump_scenario_signature = false;
}

void scenario_force_signature_failure_disable()
{
	g_force_scenario_signature_failure = false;
}

void scenario_force_name_failure_disable()
{
	g_force_scenario_name_failure = false;
}

void scenario_ignore_failures_disable()
{
	g_ignore_scenario_failures = false;
}

/* ---------- private code */

static bool scenario_has_signature(char const *scenario_name)
{
	match_assert(THIS_FILE, 557, scenario_name);

	if (g_downloaded_scenario_signatures.initialized)
	{
		for (long index = 0; index < g_downloaded_scenario_signatures.data.count; index++)
		{
			if (!csstricmp(scenario_name, g_downloaded_scenario_signatures.data.scenarios[index].scenario_name))
			{
				return true;
			}
		}
	}
	for (long index = 0; index < NUMBEROF(k_scenario_signatures); index++)
	{
		if (!csstricmp(scenario_name, k_scenario_signatures[index].scenario_name))
		{
			return true;
		}
	}
	return false;
}

s_secure_signature const *scenario_get_signature(char const *scenario_name)
{
	s_secure_signature const *signature_ptr = NULL;
	match_assert(THIS_FILE, 595, scenario_name);
	match_assert(THIS_FILE, 596, g_scenario_verification_data.validation_required);

	if (g_downloaded_scenario_signatures.initialized)
	{
		for (long index = 0; index < g_downloaded_scenario_signatures.data.count; index++)
		{
			if (!csstricmp(scenario_name, g_downloaded_scenario_signatures.data.scenarios[index].scenario_name))
			{
				signature_ptr = &g_downloaded_scenario_signatures.data.scenarios[index].signature;
				break;
			}
		}
	}
	if (!signature_ptr)
	{
		for (long index = 0; index < NUMBEROF(k_scenario_signatures); index++)
		{
			if (!csstricmp(scenario_name, k_scenario_signatures[index].scenario_name))
			{
				signature_ptr = &k_scenario_signatures[index].signature;
				break;
			}
		}
	}
	match_assert(THIS_FILE, 627, signature_ptr);
	return signature_ptr;
}

static bool scenario_is_campaign(char const *scenario_name)
{
	bool campaign = false;
	match_assert(THIS_FILE, 637, scenario_name);

	for (long index = 0; index < NUMBEROF(k_campaign_scenario_names); index++)
	{
		if (!csstricmp(scenario_name, k_campaign_scenario_names[index]))
		{
			campaign = true;
			break;
		}
	}
	return campaign;
}
