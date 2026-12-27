/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "math/random_math.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_error.h"
#include "networking/online/online_lsp_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/winsockx.h"
#include <stdarg.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_lsp_xbox.cpp"

enum
{
	k_lsp_service_id = 0x4D530064,
	k_lsp_query_service_id = 0xAAAA,
	k_lsp_query_procedure_index = 1,
	k_max_result_count = 8
};

/* the columns of the query */
enum
{
	_lsp_attribute_entity_id = X_ATTRIBUTE_DATATYPE_INTEGER,
	_lsp_attribute_address = 0x80200001,
	_lsp_attribute_key_id = 0x80200002,
	_lsp_attribute_key = 0x80200003
};

enum
{
	E_FAIL = 0x80004005
};

/* ---------- macros */

#define VALID_HANDLE(handle) ((handle) != NULL && (handle) != (void *)NONE)

/* ---------- types */

#pragma pack(push, 1)
struct query_result
{
	byte entity_id[8];
	word address_length;
	XNADDR address;
	word key_id_length;
	XNKID key_id;
	word key_length;
	XNKEY key;
};
#pragma pack(pop)

struct s_online_lsp_globals
{
	bool lsp_active;
	long query_search_task_index;
	query_result server_addresses[k_max_result_count];
	dword server_address_count;
	long active_server_index;
	in_addr active_in_addr;
	long number_of_keys_registered;
};

/* ---------- prototypes */

extern "C"
{
	long __stdcall XOnlineQuerySearch(
		dword service_id,
		dword procedure_index,
		dword num_free_params,
		dword num_results,
		dword num_specs,
		_XONLINE_ATTRIBUTE_SPEC *attribute_specs,
		dword results_len,
		void *results,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineQuerySearchGetResults(
		void *task_handle,
		dword *total_results,
		dword *result_count,
		dword *buffer_size,
		query_result *results);
	int __stdcall XNetTsAddrToInAddr(XNADDR const *addr, dword service_id, XNKID const *key_id, in_addr *out_addr);
}

static long begin_query_search(void);
static void query_search_completed(s_online_task *task);
static void shuffle_query_results(query_result *results, dword count);
static bool register_ip_and_key(query_result *result, in_addr *out_addr);
static void unregister_ip_and_key(query_result *result);
static void unregister_active_ip_and_key_if_needed(void);
static void query_setup_attributes(_XONLINE_ATTRIBUTE_SPEC *attribute_specs, dword attribute_spec_count);
static void append_query_info_to_string(c_static_string<4096> *string, query_result *result);

/* ---------- globals */

s_online_lsp_globals online_lsp_globals;

/* ---------- public code */

void online_lsp_initialize(void)
{
	csmemset(&online_lsp_globals, 0, sizeof(online_lsp_globals));
	online_lsp_globals.query_search_task_index = NONE;
	online_lsp_globals.active_server_index = NONE;
}

void online_lsp_dispose(void)
{
	online_lsp_deactivate();
}

bool online_lsp_service_available(void)
{
	return online_connection_established() && online_service_granted(k_lsp_service_id);
}

void online_lsp_begin_search(void)
{
	match_assert(THIS_FILE, 134, online_lsp_service_available());

	online_lsp_globals.query_search_task_index = begin_query_search();
	unregister_active_ip_and_key_if_needed();
	online_lsp_globals.lsp_active = false;
}

void online_lsp_search_update(void)
{
	s_online_task *task = online_task_try_and_get(online_lsp_globals.query_search_task_index);

	if (task != NULL)
	{
		match_assert(THIS_FILE, 153, task->type==_online_task_query_search);
		match_assert(THIS_FILE, 154, VALID_HANDLE(task->handle));

		if (TEST_BIT(task->flags, _online_task_complete_bit))
		{
			query_search_completed(task);
		}
	}
}

bool online_lsp_is_searching(void)
{
	bool searching = false;

	if (online_lsp_globals.query_search_task_index != NONE)
	{
		searching = true;
	}

	return searching;
}

bool online_lsp_is_active(void)
{
	return online_lsp_globals.lsp_active;
}

void online_lsp_deactivate(void)
{
	unregister_active_ip_and_key_if_needed();

	if (online_lsp_globals.query_search_task_index != NONE)
	{
		online_task_dispose(online_lsp_globals.query_search_task_index);
		online_lsp_globals.query_search_task_index = NONE;
	}

	online_lsp_globals.lsp_active = false;
}

dword online_lsp_get_server_count(void)
{
	return online_lsp_globals.server_address_count;
}

bool online_lsp_retrieve_and_activate_server(int server_index, dword *ip_address_out)
{
	bool success = false;

	match_assert(THIS_FILE, 212, IN_RANGE(server_index, 0, (int)online_lsp_globals.server_address_count-1));
	match_assert(THIS_FILE, 213, online_lsp_globals.lsp_active);

	if (online_lsp_globals.active_server_index == server_index)
	{
		match_assert(THIS_FILE, 217, online_lsp_globals.number_of_keys_registered == 1);
		*ip_address_out = online_lsp_globals.active_in_addr.S_un.S_addr;
		success = true;
	}
	else
	{
		in_addr ip_address = { 0 };

		if (online_lsp_globals.active_server_index == NONE)
		{
			match_assert(THIS_FILE, 227, online_lsp_globals.number_of_keys_registered == 0);
		}
		else
		{
			match_assert(THIS_FILE, 231, online_lsp_globals.number_of_keys_registered == 1);
		}

		unregister_active_ip_and_key_if_needed();

		if (register_ip_and_key(&online_lsp_globals.server_addresses[server_index], &ip_address))
		{
			*ip_address_out = ip_address.S_un.S_addr;
			online_lsp_globals.active_server_index = server_index;
			online_lsp_globals.active_in_addr.S_un.S_addr = *ip_address_out;
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: register_ip_and_key() failed in online_lsp_retrieve_and_activate_server()"));
		}
	}

	return success;
}

dword online_lsp_get_activated_ip_address(void)
{
	dword ip_address = 0;

	if (online_lsp_globals.active_server_index != NONE)
	{
		ip_address = online_lsp_globals.active_in_addr.S_un.S_addr;
	}

	return ip_address;
}

/* ---------- private code */

static long begin_query_search(void)
{
	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 273, !online_lsp_is_searching());

	if (online_task != NULL)
	{
		const dword attribute_spec_count = 4;
		_XONLINE_ATTRIBUTE_SPEC specs[attribute_spec_count];
		long hr;

		query_setup_attributes(specs, attribute_spec_count);

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineQuerySearch", 283);
		hr = XOnlineQuerySearch(
			k_lsp_query_service_id,
			k_lsp_query_procedure_index,
			0,
			k_max_result_count,
			attribute_spec_count,
			specs,
			0,
			NULL,
			NULL,
			&online_task->handle);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			online_task_setup(online_task, _online_task_query_search, FLAG(_online_task_active_bit), k_no_controller);

			NETWORK_EVENT(_network_event_level_message, ("online:stats: XOnlineQuerySearch task initialized successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineQuerySearch() failed w/ error %s", online_error_get_string(hr)));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:stats: failed to allocate task resources for XOnlineQuerySearch"));
	}

	return task_index;
}

static void query_search_completed(s_online_task *task)
{
	dword total_results = 0;
	dword results_len = sizeof(online_lsp_globals.server_addresses);
	long result;

	if (online_lsp_service_available())
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineQuerySearchGetResults", 348);
		result = XOnlineQuerySearchGetResults(
			task->handle,
			&total_results,
			&online_lsp_globals.server_address_count,
			&results_len,
			online_lsp_globals.server_addresses);
		xbox_memory_consumer_end();
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineQuerySearchGetResults() not called because we are not connected to Live"));

		result = E_FAIL;
	}

	online_task_dispose(online_lsp_globals.query_search_task_index);
	online_lsp_globals.query_search_task_index = NONE;

	if (result >= 0)
	{
		match_assert(THIS_FILE, 370, IN_RANGE(online_lsp_globals.server_address_count, 0, k_max_result_count));

		if (total_results >= k_max_result_count)
		{
			NETWORK_EVENT(_network_event_level_error, (
				"Exceeded the number of allowed servers in our datacenter (%d/%d.)  Increase k_max_result_count.",
				total_results,
				k_max_result_count));
		}

		if (online_lsp_globals.server_address_count > 0)
		{
			c_static_string<4096> debug_string;
			debug_string.print("online:stats: XOnlineQuerySearchGetResults succeeded with %d servers: ", online_lsp_globals.server_address_count);

			for (dword index = 0; index < online_lsp_globals.server_address_count; index++)
			{
				debug_string.append_print("|Server %d)  ", index);
				append_query_info_to_string(&debug_string, &online_lsp_globals.server_addresses[index]);
				debug_string.append_print("|  ");
			}

			NETWORK_EVENT(_network_event_level_message, ("%s", debug_string.get_string()));

			online_lsp_globals.lsp_active = true;
			shuffle_query_results(online_lsp_globals.server_addresses, online_lsp_globals.server_address_count);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("online:stats: XOnlineQuerySearchGetResults returned 0 servers."));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineQuerySearchGetResults() failed w/ error %s", online_error_get_string(result)));
	}
}

static void shuffle_query_results(query_result *results, dword count)
{
	for (dword index = 0; index < count - 1; index++)
	{
		long swap_index = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 329, (short)index, (short)count);
		query_result temp = results[index];
		results[index] = results[swap_index];
		results[swap_index] = temp;
	}
}

static bool register_ip_and_key(query_result *result, in_addr *out_addr)
{
	bool success = false;
	int error = 0;

	match_assert(THIS_FILE, 415, online_lsp_globals.number_of_keys_registered == 0);

	error = XNetRegisterKey(&result->key_id, &result->key);

	if (error == 0)
	{
		online_lsp_globals.number_of_keys_registered++;

		error = XNetTsAddrToInAddr(&result->address, k_lsp_service_id, &result->key_id, out_addr);

		if (error == 0)
		{
			success = true;
		}
		else
		{
			c_static_string<4096> message;

			unregister_ip_and_key(result);

			message.print(
				"XNetTsAddrToInAddr() failed in register_ip_and_key() with error code %s.  ",
				online_error_get_string(error));
			append_query_info_to_string(&message, result);

			NETWORK_EVENT(_network_event_level_error, ("%s", message.get_string()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"XNetRegisterKey() failed in register_ip_and_key() with error code %s",
			online_error_get_string(error)));
	}

	return success;
}

static void unregister_ip_and_key(query_result *result)
{
	int error = 0;

	match_assert(THIS_FILE, 454, online_lsp_globals.number_of_keys_registered == 1);

	if (online_lsp_globals.active_in_addr.S_un.S_addr != 0)
	{
		in_addr ip_address = { 0 };
		ip_address.S_un.S_addr = online_lsp_globals.active_in_addr.S_un.S_addr;

		error = XNetUnregisterInAddr(ip_address);

		if (error != 0)
		{
			NETWORK_EVENT(_network_event_level_error, (
				"XNetUnregisterInAddr() failed in unregister_ip_and_key() with error code %s.",
				online_error_get_string(error)));
		}

		online_lsp_globals.active_in_addr.S_un.S_addr = 0;
	}

	error = XNetUnregisterKey(&result->key_id);

	if (error != 0)
	{
		NETWORK_EVENT(_network_event_level_error, (
			"XNetUnregisterKey() failed in unregister_ip_and_key() with error code %s.  We just leaked a key!",
			online_error_get_string(error)));
	}

	online_lsp_globals.number_of_keys_registered--;
}

static void unregister_active_ip_and_key_if_needed(void)
{
	if (online_lsp_globals.active_server_index != NONE)
	{
		match_assert(THIS_FILE, 489, online_lsp_globals.number_of_keys_registered == 1);

		unregister_ip_and_key(&online_lsp_globals.server_addresses[online_lsp_globals.active_server_index]);
		online_lsp_globals.active_server_index = NONE;
		online_lsp_globals.active_in_addr.S_un.S_addr = 0;
	}

	match_assert(THIS_FILE, 497, online_lsp_globals.number_of_keys_registered == 0);
}

static void query_setup_attributes(_XONLINE_ATTRIBUTE_SPEC *attribute_specs, dword attribute_spec_count)
{
	match_assert(THIS_FILE, 506, attribute_spec_count == 4);

	attribute_specs[0].type = _lsp_attribute_entity_id;
	attribute_specs[0].length = 0;

	attribute_specs[1].type = _lsp_attribute_address;
	attribute_specs[1].length = sizeof(XNADDR);

	attribute_specs[2].type = _lsp_attribute_key_id;
	attribute_specs[2].length = sizeof(XNKID);

	attribute_specs[3].type = _lsp_attribute_key;
	attribute_specs[3].length = sizeof(XNKEY);
}

static void append_query_info_to_string(c_static_string<4096> *string, query_result *result)
{
	string->append_print("SessionID: ");
	for (dword index = 0; index < sizeof(result->key_id.ab); index++)
	{
		string->append_print("%02X", result->key_id.ab[index]);
	}

	string->append_print(
		".  TsAddr: ina %08X, inaOnline %08X, wPortOnline %08X, abEnet ",
		result->address.ina.S_un.S_addr,
		result->address.inaOnline.S_un.S_addr,
		result->address.wPortOnline);
	for (dword index = 0; index < sizeof(result->address.abEnet); index++)
	{
		string->append_print("%02X", result->address.abEnet[index]);
	}

	string->append_print(", abOnline ");
	for (dword index = 0; index < sizeof(result->address.abOnline); index++)
	{
		string->append_print("%02X", result->address.abOnline[index]);
	}

	string->append_print(".  KEK: ");
	for (dword index = 0; index < sizeof(result->key.ab); index++)
	{
		string->append_print("%02X", result->key.ab[index]);
	}

	string->append_print(".  EntitiyID: ");
	for (dword index = 0; index < sizeof(result->entity_id); index++)
	{
		string->append_print("%02X", result->entity_id[index]);
	}

	string->append_print(".");
}
