/* ---------- headers */

#include "cseries/cseries.h"

/* first: the winsock2.h in it does not like a windows.h before it */
#include "cseries/system_headers.h"

#include "cache/cache_file_verification.h"
#include "cache/cache_files_windows.h"
#include "cseries/cseries_errors.h"
#include "math/crypto_windows.h"
#include "memory/static_arrays.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\cache\\cache_file_verification.cpp"

enum
{
	k_multiplayer_scenario_count = 23,

	/* the resource of the program with a signature for each name in g_multiplayer_map_filename */
	k_multiplayer_map_signatures_resource_id = 500
};

/* ---------- types */

struct s_cache_file_verification_state
{
	HANDLE file_handle;
	bool verified;
};

/* ---------- prototypes */

static long cache_file_scenario_get_map_index(long scenario_index);
static crypto_hash const *cache_file_scenario_get_signature(char const *scenario_name);
static long cache_file_scenario_find(char const *scenario_name);
static DWORD WINAPI cache_file_verification_shared_map_thread(void *parameter);

/* ---------- globals */

static bool g_dump_scenario_signature = true;
static bool g_shared_map_valid = true;

static char const *g_multiplayer_map_filename[] =
{
	"shared.map",
	"ascension.map",
	"burial_mounds.map",
	"colossus.map",
	"cyclotron.map",
	"beavercreek.map",
	"coagulation.map",
	"headlong.map",
	"lockout.map",
	"foundation.map",
	"midship.map",
	"waterworks.map",
	"zanzibar.map",
	"containment.map",
	"warlock.map",
	"deltatap.map",
	"turf.map",
	"backwash.map",
	"dune.map",
	"elongation.map",
	"gemini.map",
	"triplicate.map",
	"needle.map",
	"street_sweeper.map"
};

static long g_multiplayer_map_filename_count = NUMBEROF(g_multiplayer_map_filename);
static char const *g_shared_map_name = "scenarios\\shared\\shared";

/* the multiplayer scenarios have the order of g_multiplayer_map_filename */
static char const *g_scenario_names[] =
{
	"scenarios\\multi\\ascension\\ascension",
	"scenarios\\multi\\burial_mounds\\burial_mounds",
	"scenarios\\multi\\colossus\\colossus",
	"scenarios\\multi\\cyclotron\\cyclotron",
	"scenarios\\multi\\halo\\beavercreek\\beavercreek",
	"scenarios\\multi\\halo\\coagulation\\coagulation",
	"scenarios\\multi\\headlong\\headlong",
	"scenarios\\multi\\lockout\\lockout",
	"scenarios\\multi\\marathon\\foundation\\foundation",
	"scenarios\\multi\\midship\\midship",
	"scenarios\\multi\\waterworks\\waterworks",
	"scenarios\\multi\\zanzibar\\zanzibar",
	"scenarios\\multi\\containment\\containment",
	"scenarios\\multi\\halo\\warlock\\warlock",
	"scenarios\\multi\\deltatap\\deltatap",
	"scenarios\\multi\\turf\\turf",
	"scenarios\\multi\\backwash\\backwash",
	"scenarios\\multi\\dune\\dune",
	"scenarios\\multi\\elongation\\elongation",
	"scenarios\\multi\\marathon\\gemini\\gemini",
	"scenarios\\multi\\triplicate\\triplicate",
	"scenarios\\multi\\needle\\needle",
	"scenarios\\multi\\street_sweeper\\street_sweeper",
	"scenarios\\ui\\mainmenu\\mainmenu",
	"scenarios\\solo\\00a_introduction\\00a_introduction",
	"scenarios\\solo\\01a_tutorial\\01a_tutorial",
	"scenarios\\solo\\01b_spacestation\\01b_spacestation",
	"scenarios\\solo\\03a_oldmombasa\\03a_oldmombasa",
	"scenarios\\solo\\03b_newmombasa\\03b_newmombasa",
	"scenarios\\solo\\04a_gasgiant\\04a_gasgiant",
	"scenarios\\solo\\04b_floodlab\\04b_floodlab",
	"scenarios\\solo\\05a_deltaapproach\\05a_deltaapproach",
	"scenarios\\solo\\05b_deltatowers\\05b_deltatowers",
	"scenarios\\solo\\06a_sentinelwalls\\06a_sentinelwalls",
	"scenarios\\solo\\06b_floodzone\\06b_floodzone",
	"scenarios\\solo\\07a_highcharity\\07a_highcharity",
	"scenarios\\solo\\07b_forerunnership\\07b_forerunnership",
	"scenarios\\solo\\08a_deltacliffs\\08a_deltacliffs",
	"scenarios\\solo\\08b_deltacontrol\\08b_deltacontrol"
};

static long g_shared_map_failure_reason = _cache_file_scenario_verify_failure_read;

static s_cache_file_verification_state g_scenario_verification[k_multiplayer_scenario_count];
static crypto_hash g_shared_map_signature;
static bool g_force_signature_failure;
static bool g_force_name_failure;
static bool g_ignore_failures;
static bool g_shared_map_hash_done;
static crypto_hash const *g_multiplayer_map_signatures;
static long g_multiplayer_scenario_count = g_multiplayer_map_filename_count - 1;

/* ---------- public code */

void cache_file_verification_initialize(void)
{
	HRSRC resource;
	unsigned long scenario_index;

	for (scenario_index = 0; scenario_index < NUMBEROF(g_scenario_verification); scenario_index++)
	{
		g_scenario_verification[scenario_index].file_handle = INVALID_HANDLE_VALUE;
		g_scenario_verification[scenario_index].verified = false;
	}

	/* 10 is RT_RCDATA */
	resource = FindResourceA(NULL, MAKEINTRESOURCEA(k_multiplayer_map_signatures_resource_id), MAKEINTRESOURCEA(10));
	if (resource)
	{
		HGLOBAL data = LoadResource(NULL, resource);

		if (data)
		{
			g_multiplayer_map_signatures = (crypto_hash const *)LockResource(data);
		}
	}

	cache_file_verification_start_shared_map();
}

void cache_file_verification_start_shared_map(void)
{
	CreateThread(NULL, 0, cache_file_verification_shared_map_thread, NULL, 0, NULL);
}

static long cache_file_scenario_get_map_index(long scenario_index)
{
	/* the first one is the shared map */
	long map_index = scenario_index + 1;

	match_assert(THIS_FILE, 102, map_index >= 0 && map_index < NUMBEROF(g_multiplayer_map_filename));

	return map_index;
}

static DWORD WINAPI cache_file_verification_shared_map_thread(void *parameter)
{
	HANDLE file_handle;
	BOOL success;

	{
		c_static_string<256> path;

		canonicalize_map_path(g_shared_map_name, &path);
		file_handle = CreateFileA(path.get_string(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
		success = file_handle != INVALID_HANDLE_VALUE;
	}

	if (success)
	{
		success = crypto_hash_file_handle(&file_handle, &g_shared_map_signature);
	}

	if (success)
	{
		if (g_dump_scenario_signature)
		{
			c_static_string<260> signature_string;
			char buffer[260];
			unsigned long byte_index;

			for (byte_index = 0; byte_index < sizeof(g_shared_map_signature); byte_index++)
			{
				signature_string.append_print("%i, ", (char)g_shared_map_signature.data[byte_index]);
			}

			sprintf_s(buffer, sizeof(buffer), "{ \"scenario\\shared\\shared.map\", { %s },", signature_string.get_string());
			OutputDebugStringA(buffer);
			g_shared_map_valid = true;
		}
		else if (g_multiplayer_map_signatures && crypto_hashes_equal(g_multiplayer_map_signatures, &g_shared_map_signature))
		{
			g_shared_map_valid = true;
		}
		else
		{
			g_shared_map_failure_reason = _cache_file_scenario_verify_failure_signature;
			g_shared_map_valid = false;
		}
	}
	else
	{
		g_shared_map_failure_reason = _cache_file_scenario_verify_failure_read;
		g_shared_map_valid = false;
	}

	if (g_ignore_failures)
	{
		g_shared_map_valid = true;
	}

	g_shared_map_hash_done = true;

	return 0;
}

void *cache_file_scenario_verify_get_file_handle(char const *scenario_name)
{
	HANDLE file_handle;
	long scenario_index = cache_file_scenario_find(scenario_name);

	if (scenario_index >= 0 && scenario_index < NUMBEROF(g_scenario_verification))
	{
		if (g_scenario_verification[scenario_index].file_handle == INVALID_HANDLE_VALUE)
		{
			c_static_string<256> path;

			canonicalize_map_path(g_scenario_names[scenario_index], &path);
			g_scenario_verification[scenario_index].file_handle = CreateFileA(path.get_string(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);

			if (g_scenario_verification[scenario_index].file_handle == INVALID_HANDLE_VALUE)
			{
				error(_error_silent, "cache: cache_file_scenario_verify_get_file_handle:1: CreateFileA \"%s\" failed (%d)", path.get_string(), GetLastError());
			}
		}

		file_handle = g_scenario_verification[scenario_index].file_handle;
	}
	else
	{
		c_static_string<256> path;

		canonicalize_map_path(scenario_name, &path);
		file_handle = CreateFileA(path.get_string(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);

		if (file_handle == INVALID_HANDLE_VALUE)
		{
			error(_error_silent, "cache: cache_file_scenario_verify_get_file_handle:2: CreateFileA \"%s\" failed (%d)", path.get_string(), GetLastError());
		}
	}

	return file_handle;
}

/* The handles of the multiplayer maps stay open, so that nobody can change the files after their signature was verified. */
void cache_file_scenario_verify_close_file_handle(void *file_handle)
{
	bool close = true;

	if (file_handle != INVALID_HANDLE_VALUE)
	{
		unsigned long scenario_index;

		for (scenario_index = 0; close && scenario_index < NUMBEROF(g_scenario_verification); scenario_index++)
		{
			if (g_scenario_verification[scenario_index].file_handle == file_handle)
			{
				close = false;
			}
		}

		if (close)
		{
			CloseHandle(file_handle);
		}
	}
}

bool cache_file_scenario_verify_name(char const *scenario_name, s_cache_file_scenario_verify_failure *failure_out_ptr)
{
	bool success;

	match_assert(THIS_FILE, 300, scenario_name);
	match_assert(THIS_FILE, 301, failure_out_ptr);

	csmemset(failure_out_ptr, 0, sizeof(*failure_out_ptr));

	success = cache_file_scenario_find(scenario_name) != NONE;

	if (g_force_name_failure)
	{
		success = false;
	}

	if (g_ignore_failures || g_dump_scenario_signature)
	{
		success = true;
	}

	if (!success)
	{
		failure_out_ptr->type = 0;
		failure_out_ptr->reason = _cache_file_scenario_verify_failure_name;
		csstrnzcpy(failure_out_ptr->scenario_name, scenario_name, sizeof(failure_out_ptr->scenario_name));
	}

	return success;
}

bool cache_file_scenario_verify_signature_needed(char const *scenario_name)
{
	bool needed = false;
	long scenario_index;

	match_assert(THIS_FILE, 346, scenario_name);

	scenario_index = cache_file_scenario_find(scenario_name);
	if (scenario_index != NONE)
	{
		if (scenario_index >= 0 && scenario_index < g_multiplayer_scenario_count && !g_scenario_verification[scenario_index].verified)
		{
			needed = true;
		}
	}

	return needed;
}

bool cache_file_scenario_verify_signature(char const *scenario_name, crypto_hash const *signature, s_cache_file_scenario_verify_failure *failure_out_ptr)
{
	bool success = true;

	match_assert(THIS_FILE, 378, failure_out_ptr);

	csmemset(failure_out_ptr, 0, sizeof(*failure_out_ptr));

	if (cache_file_scenario_verify_signature_needed(scenario_name))
	{
		crypto_hash const *expected_signature;

		success = false;
		expected_signature = cache_file_scenario_get_signature(scenario_name);
		if (expected_signature)
		{
			success = crypto_hashes_equal(signature, expected_signature);
		}
	}

	if (g_dump_scenario_signature)
	{
		c_static_string<260> signature_string;
		unsigned long byte_index;

		for (byte_index = 0; byte_index < sizeof(*signature); byte_index++)
		{
			signature_string.append_print("%i, ", (char)signature->data[byte_index]);
		}

		error(_error_silent, "{\"%s\", {%s}},", scenario_name, signature_string.get_string());
	}

	if (g_force_signature_failure)
	{
		success = false;
	}

	if (g_ignore_failures || g_dump_scenario_signature)
	{
		success = true;
	}

	if (!success)
	{
		failure_out_ptr->type = 0;
		csstrnzcpy(failure_out_ptr->scenario_name, scenario_name, sizeof(failure_out_ptr->scenario_name));
		failure_out_ptr->reason = _cache_file_scenario_verify_failure_signature;
		csmemcpy(&failure_out_ptr->signature, signature, sizeof(failure_out_ptr->signature));
	}
	else
	{
		long scenario_index = cache_file_scenario_find(scenario_name);

		if (scenario_index != NONE)
		{
			g_scenario_verification[scenario_index].verified = true;
		}
	}

	return success;
}

bool cache_file_verification_shared_map_done(void)
{
	return g_shared_map_hash_done;
}

bool cache_file_verification_shared_map_verify(s_cache_file_scenario_verify_failure *failure_out_ptr)
{
	match_assert(THIS_FILE, 472, g_shared_map_hash_done);

	if (!g_shared_map_valid)
	{
		csmemset(failure_out_ptr, 0, sizeof(*failure_out_ptr));
		failure_out_ptr->type = 0;
		failure_out_ptr->reason = g_shared_map_failure_reason;
		strcpy_s(failure_out_ptr->scenario_name, sizeof(failure_out_ptr->scenario_name), g_shared_map_name);
		csmemcpy(&failure_out_ptr->signature, &g_shared_map_signature, sizeof(failure_out_ptr->signature));
	}

	return g_shared_map_valid;
}

static crypto_hash const *cache_file_scenario_get_signature(char const *scenario_name)
{
	crypto_hash const *signature = NULL;
	long scenario_index;

	match_assert(THIS_FILE, 493, scenario_name);

	scenario_index = cache_file_scenario_find(scenario_name);
	if (scenario_index != NONE && g_multiplayer_map_signatures)
	{
		signature = &g_multiplayer_map_signatures[cache_file_scenario_get_map_index(scenario_index)];
	}

	return signature;
}

static long cache_file_scenario_find(char const *scenario_name)
{
	long result = NONE;
	unsigned long scenario_index;

	match_assert(THIS_FILE, 518, scenario_name);

	for (scenario_index = 0; scenario_index < NUMBEROF(g_scenario_names); scenario_index++)
	{
		if (csstricmp(scenario_name, g_scenario_names[scenario_index]) == 0)
		{
			result = scenario_index;
			break;
		}
	}

	return result;
}

void scenario_dump_scenario_signature_enable(void)
{
	g_dump_scenario_signature = true;
}

void scenario_force_signature_failure_enable(void)
{
	g_force_signature_failure = true;
}

void scenario_force_name_failure_enable(void)
{
	g_force_name_failure = true;
}

void scenario_ignore_failures_enable(void)
{
	g_ignore_failures = true;
}

void scenario_dump_scenario_signature_disable(void)
{
	g_dump_scenario_signature = false;
}

void scenario_force_signature_failure_disable(void)
{
	g_force_signature_failure = false;
}

void scenario_force_name_failure_disable(void)
{
	g_force_name_failure = false;
}

void scenario_ignore_failures_disable(void)
{
	g_ignore_failures = false;
}
