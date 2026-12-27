/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/threads_windows.h"
#include "networking/tools/http_client.h"
#include "networking/tools/network_debug_dump.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_dns_winsock.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\tools\\network_debug_dump.cpp"

#define k_debug_server_name "bungiedebug01"
#define k_debug_server_url "http://" k_debug_server_name "/cgi-bin/network_debug_dump_cgi.exe"

enum
{
	k_debug_server_port = 80,
	k_debug_server_lookup_interval = 5000,
	k_netdebug_maximum_queued_tasks = 8,
	k_netdebug_maximum_url_length = 2048,
	k_netdebug_maximum_response_size = 2048,
	k_netdebug_maximum_path_length = 260,
	k_netdebug_thread_sleep_milliseconds = 1000
};

enum
{
	_netdebug_task_none = 0,
	_netdebug_task_sessionid_request,
	_netdebug_task_message,
	_netdebug_task_file_upload,
	_netdebug_task_sql_query,
	NUMBER_OF_NETDEBUG_TASK_TYPES
};

/* ---------- types */

struct netdebug_task
{
	word type;
	word pad;
	char custom_directory[k_netdebug_maximum_path_length];
	void (*completion_routine)(void *);
	void *args;
	union
	{
		struct
		{
			char identifier[32];
			char contents[256];
		} message;
		struct
		{
			char catalog_name[32];
			char text[256];
		} sql_query;
		char path[k_netdebug_maximum_path_length];
	} data;
};

struct netdebug_globals
{
	dns_result server;
	transport_address server_address;
	char title[32];
	char build_identifier[32];
	char system_identifier[52];
	char sessionid[32];
	thread *thread_reference;
	mutex *mutex_reference;
	byte initialized;
	byte exit_thread;
	short server_address_index;
	netdebug_task current_task;
	char temporary_file_path[128];
	netdebug_task task_queue[k_netdebug_maximum_queued_tasks];
};

/* ---------- prototypes */

static long netdebug_thread_function(void *input);
static byte netdebug_server_address_resolved(void);
static void netdebug_process_next_task(void);
static byte netdebug_process_sessionid_request(netdebug_task *task);
static byte netdebug_process_message(netdebug_task *task);
static byte netdebug_process_file_upload(netdebug_task *task);
static byte netdebug_process_sql_query(netdebug_task *task);
static byte netdebug_queue_task(netdebug_task *task);
static void netdebug_get_next_task(void);

/* ---------- globals */

static netdebug_globals g_netdebug_globals;

/* ---------- public code */

byte netdebug_initialize(char *title_string, char *build_identifier_string, char *system_identifier_string)
{
	byte success = false;

	match_assert(THIS_FILE, 128, title_string != NULL);
	match_assert(THIS_FILE, 129, build_identifier_string != NULL);
	match_assert(THIS_FILE, 130, system_identifier_string != NULL);

	csmemset(&g_netdebug_globals, 0, sizeof(g_netdebug_globals));
	strncpy(g_netdebug_globals.title, title_string, sizeof(g_netdebug_globals.title));
	g_netdebug_globals.title[sizeof(g_netdebug_globals.title) - 1] = '\0';
	strncpy(g_netdebug_globals.build_identifier, build_identifier_string, sizeof(g_netdebug_globals.build_identifier));
	g_netdebug_globals.build_identifier[sizeof(g_netdebug_globals.build_identifier) - 1] = '\0';
	strncpy(g_netdebug_globals.system_identifier, system_identifier_string, sizeof(g_netdebug_globals.system_identifier));
	g_netdebug_globals.system_identifier[sizeof(g_netdebug_globals.system_identifier) - 1] = '\0';
	g_netdebug_globals.current_task.type = _netdebug_task_sessionid_request;

	g_netdebug_globals.mutex_reference = create_mutex();
	if (g_netdebug_globals.mutex_reference != NULL)
	{
		g_netdebug_globals.thread_reference = create_thread(netdebug_thread_function, NULL, 0);
		if (g_netdebug_globals.thread_reference != NULL)
		{
			g_netdebug_globals.initialized = true;
			success = g_netdebug_globals.initialized;
		}
		else
		{
			error(_error_silent, "failed to create netdebug thread");
		}
	}
	else
	{
		error(_error_silent, "failed to create netdebug mutex");
	}

	return success;
}

void netdebug_dispose(void)
{
	if (g_netdebug_globals.thread_reference != NULL)
	{
		g_netdebug_globals.exit_thread = true;
		while (!thread_has_exited(g_netdebug_globals.thread_reference, NULL))
		{
			process_pause(k_netdebug_thread_sleep_milliseconds);
		}
		dispose_thread(g_netdebug_globals.thread_reference);
	}
	if (g_netdebug_globals.mutex_reference != NULL)
	{
		dispose_mutex(g_netdebug_globals.mutex_reference);
	}
	csmemset(&g_netdebug_globals, 0, sizeof(g_netdebug_globals));
}

void netdebug_report_string(char *custom_directory, char *identifier, void (*completion_routine)(void *), void *args, char *format, ...)
{
	byte success = false;

	match_assert(THIS_FILE, 197, (identifier != NULL) && (identifier[0] != '\0'));
	match_assert(THIS_FILE, 198, (format != NULL) && (format[0] != '\0'));

	if (g_netdebug_globals.initialized && take_mutex(g_netdebug_globals.mutex_reference, true))
	{
		netdebug_task task;
		long result;
		va_list ap;

		task.type = _netdebug_task_message;
		if (custom_directory != NULL && custom_directory[0] != '\0')
		{
			strncpy(task.custom_directory, custom_directory, sizeof(task.custom_directory));
			task.custom_directory[sizeof(task.custom_directory) - 1] = '\0';
		}
		else
		{
			task.custom_directory[0] = '\0';
		}
		task.completion_routine = completion_routine;
		task.args = args;
		strncpy(task.data.message.identifier, identifier, sizeof(task.data.message.identifier));
		task.data.message.identifier[sizeof(task.data.message.identifier) - 1] = '\0';
		va_start(ap, format);
		result = _vsnprintf(task.data.message.contents, sizeof(task.data.message.contents), format, ap);
		task.data.message.contents[sizeof(task.data.message.contents) - 1] = '\0';
		va_end(ap);

		if (result >= 0)
		{
			if (netdebug_queue_task(&task))
			{
				success = true;
			}
			else
			{
				error(_error_silent, "netdebug_report_string() failed to queue task");
			}
		}

		release_mutex(g_netdebug_globals.mutex_reference);
	}

	if (!success && completion_routine != NULL)
	{
		completion_routine(args);
	}
}

void netdebug_upload_file(char const *custom_directory, char const *path, void (*completion_routine)(void *), void *args)
{
	byte success = false;

	match_assert(THIS_FILE, 261, (path != NULL) && (path[0] != '\0'));

	if (g_netdebug_globals.initialized && take_mutex(g_netdebug_globals.mutex_reference, true))
	{
		netdebug_task task;

		task.type = _netdebug_task_file_upload;
		if (custom_directory != NULL && custom_directory[0] != '\0')
		{
			strncpy(task.custom_directory, custom_directory, sizeof(task.custom_directory));
			task.custom_directory[sizeof(task.custom_directory) - 1] = '\0';
		}
		else
		{
			task.custom_directory[0] = '\0';
		}
		task.completion_routine = completion_routine;
		task.args = args;
		strncpy(task.data.path, path, sizeof(task.data.path));
		task.data.path[sizeof(task.data.path) - 1] = '\0';

		if (netdebug_queue_task(&task))
		{
			success = true;
		}
		else
		{
			error(_error_silent, "netdebug_upload_file() failed to queue task");
		}

		release_mutex(g_netdebug_globals.mutex_reference);
	}

	if (!success && completion_routine != NULL)
	{
		completion_routine(args);
	}
}

void netdebug_submit_sql_query(char *catalog_name, char *sql_query_text, void (*completion_routine)(void *), void *args)
{
	byte success = false;

	match_assert(THIS_FILE, 314, (catalog_name != NULL) && (catalog_name[0] != '\0'));
	match_assert(THIS_FILE, 315, (sql_query_text != NULL) && (sql_query_text[0] != '\0'));

	if (g_netdebug_globals.initialized && take_mutex(g_netdebug_globals.mutex_reference, true))
	{
		netdebug_task task;

		task.type = _netdebug_task_sql_query;
		task.completion_routine = completion_routine;
		task.args = args;
		strncpy(task.data.sql_query.catalog_name, catalog_name, sizeof(task.data.sql_query.catalog_name));
		task.data.sql_query.catalog_name[sizeof(task.data.sql_query.catalog_name) - 1] = '\0';
		strncpy(task.data.sql_query.text, sql_query_text, sizeof(task.data.sql_query.text));
		task.data.sql_query.text[sizeof(task.data.sql_query.text) - 1] = '\0';

		if (netdebug_queue_task(&task))
		{
			success = true;
		}
		else
		{
			error(_error_silent, "netdebug_submit_sql_query() failed to queue task");
		}

		release_mutex(g_netdebug_globals.mutex_reference);
	}

	if (!success && completion_routine != NULL)
	{
		completion_routine(args);
	}
}

/* ---------- private code */

static long netdebug_thread_function(void *input)
{
	while (!g_netdebug_globals.exit_thread)
	{
		if (take_mutex(g_netdebug_globals.mutex_reference, true))
		{
			if (transport_network_available() && netdebug_server_address_resolved())
			{
				if (g_netdebug_globals.current_task.type == _netdebug_task_none)
				{
					netdebug_get_next_task();
				}
				if (g_netdebug_globals.current_task.type != _netdebug_task_none)
				{
					netdebug_process_next_task();
				}
			}
			release_mutex(g_netdebug_globals.mutex_reference);
		}
		else
		{
			error(_error_silent, "netdebug_thread_function() failed to take mutex: thread is exiting...");
			break;
		}
		process_pause(k_netdebug_thread_sleep_milliseconds);
	}

	return 0;
}

static byte netdebug_server_address_resolved(void)
{
	static unsigned long last_lookup_time;
	byte success = false;

	if (transport_address_valid(&g_netdebug_globals.server_address))
	{
		success = true;
	}
	else
	{
		unsigned long time_now = system_milliseconds();
		short index;

		if (last_lookup_time == 0 || time_now - last_lookup_time >= k_debug_server_lookup_interval)
		{
			dns_result *server = &g_netdebug_globals.server;

			last_lookup_time = time_now;
			csstrnzcpy(server->name, k_debug_server_name, sizeof(server->name));
			if (transport_dns_name_to_address(server))
			{
				for (index = 0; index < k_maximum_dns_addresses; index++)
				{
					if (transport_address_valid(&server->addresses[index]))
					{
						server->addresses[index].port = k_debug_server_port;
					}
					else
					{
						server->addresses[index].port = 0;
					}
				}

				g_netdebug_globals.server_address = server->addresses[0];
				success = transport_address_valid(&g_netdebug_globals.server_address);
			}
		}
	}

	return success;
}

static void netdebug_process_next_task(void)
{
	byte success = false;

	switch (g_netdebug_globals.current_task.type)
	{
	case _netdebug_task_none:
		break;
	case _netdebug_task_sessionid_request:
		success = netdebug_process_sessionid_request(&g_netdebug_globals.current_task);
		break;
	case _netdebug_task_message:
		success = netdebug_process_message(&g_netdebug_globals.current_task);
		break;
	case _netdebug_task_file_upload:
		success = netdebug_process_file_upload(&g_netdebug_globals.current_task);
		break;
	case _netdebug_task_sql_query:
		success = netdebug_process_sql_query(&g_netdebug_globals.current_task);
		break;
	default:
		match_assert(THIS_FILE, 462, !"unknown task type");
		break;
	}

	if (success)
	{
		if (g_netdebug_globals.temporary_file_path[0] != '\0')
		{
			remove(g_netdebug_globals.temporary_file_path);
			g_netdebug_globals.temporary_file_path[0] = '\0';
		}
		if (g_netdebug_globals.current_task.completion_routine != NULL)
		{
			g_netdebug_globals.current_task.completion_routine(g_netdebug_globals.current_task.args);
		}
		csmemset(&g_netdebug_globals.current_task, 0, sizeof(g_netdebug_globals.current_task));
		g_netdebug_globals.current_task.type = _netdebug_task_none;
	}
	else
	{
		byte addresses_exhausted = true;
		short i;

		for (i = g_netdebug_globals.server_address_index + 1; i < k_maximum_dns_addresses; i++)
		{
			if (transport_address_valid(&g_netdebug_globals.server.addresses[i]))
			{
				g_netdebug_globals.server_address = g_netdebug_globals.server.addresses[i];
				g_netdebug_globals.server_address_index = i;
				addresses_exhausted = false;
				break;
			}
		}

		if (addresses_exhausted)
		{
			csmemset(&g_netdebug_globals.server_address, 0, sizeof(g_netdebug_globals.server_address));
			g_netdebug_globals.server_address_index = 0;
		}
	}
}

static byte netdebug_process_sessionid_request(netdebug_task *task)
{
	byte success = false;
	char url[k_netdebug_maximum_url_length];
	char reply[k_netdebug_maximum_response_size];
	long reply_size = sizeof(reply);
	byte response_is_text;
	byte upload_rejected;
	http_request_parameters http_parameters;

	strncpy(url, k_debug_server_url "?type=sessionid_request", sizeof(url));
	url[sizeof(url) - 1] = '\0';

	http_parameters.request_type = _http_request_get;
	http_parameters.through_proxy = strstr(k_debug_server_name, "proxy") != NULL;
	http_parameters.address = g_netdebug_globals.server_address;
	http_parameters.host_name = k_debug_server_name;
	http_parameters.url = url;
	http_parameters.mime_header = NULL;
	http_parameters.mime_footer = NULL;
	http_parameters.post_stream = NULL;

	if (http_client_process_request(&http_parameters, reply, &reply_size, &response_is_text, &upload_rejected))
	{
		if (response_is_text)
		{
			char *sessionid = strstr(reply, "SESSIONID=");
			if (sessionid != NULL)
			{
				unsigned long i = strlen("SESSIONID=");

				sessionid += i;
				for (i = 0; i < sizeof(g_netdebug_globals.sessionid) && sessionid[i] != '\0' && !isspace(sessionid[i]); i++)
				{
					g_netdebug_globals.sessionid[i] = sessionid[i];
				}
				if (i < sizeof(g_netdebug_globals.sessionid))
				{
					g_netdebug_globals.sessionid[i] = '\0';
					strncat(g_netdebug_globals.sessionid, g_netdebug_globals.system_identifier, sizeof(g_netdebug_globals.sessionid));
				}
				g_netdebug_globals.sessionid[sizeof(g_netdebug_globals.sessionid) - 1] = '\0';
				success = true;
			}
			else
			{
				error(_error_silent, "http_client_process_request() returned the following in netdebug_process_sessionid_request():");
				error(_error_silent, reply);
			}
		}
		else
		{
			error(_error_silent, "http_client_process_request() returned non-text results in netdebug_process_sessionid_request()");
		}
	}
	else
	{
		error(_error_silent, "http_client_process_request() failed in netdebug_process_sessionid_request()");
	}

	return success;
}

static byte netdebug_process_message(netdebug_task *task)
{
	byte success = false;
	char url[k_netdebug_maximum_url_length];
	char encoded_url[k_netdebug_maximum_url_length];
	char reply[k_netdebug_maximum_response_size];
	long reply_size = sizeof(reply);
	byte response_is_text;
	byte upload_rejected;
	http_request_parameters http_parameters;

	if (task->custom_directory[0] != '\0')
	{
		_snprintf(
			url,
			sizeof(url),
			k_debug_server_url "?type=message&title=%s&build=%s&systemid=%s&sessionid=%s&custom_directory=%s&message_identifier=%s&message_contents=%s",
			g_netdebug_globals.title,
			g_netdebug_globals.build_identifier,
			g_netdebug_globals.system_identifier,
			g_netdebug_globals.sessionid,
			task->custom_directory,
			task->data.message.identifier,
			task->data.message.contents);
	}
	else
	{
		_snprintf(
			url,
			sizeof(url),
			k_debug_server_url "?type=message&title=%s&build=%s&systemid=%s&sessionid=%s&message_identifier=%s&message_contents=%s",
			g_netdebug_globals.title,
			g_netdebug_globals.build_identifier,
			g_netdebug_globals.system_identifier,
			g_netdebug_globals.sessionid,
			task->data.message.identifier,
			task->data.message.contents);
	}
	url[sizeof(url) - 1] = '\0';
	http_url_encode(url, encoded_url, sizeof(encoded_url));

	http_parameters.request_type = _http_request_get;
	http_parameters.through_proxy = strstr(k_debug_server_name, "proxy") != NULL;
	http_parameters.address = g_netdebug_globals.server_address;
	http_parameters.host_name = k_debug_server_name;
	http_parameters.url = encoded_url;
	http_parameters.mime_header = NULL;
	http_parameters.mime_footer = NULL;
	http_parameters.post_stream = NULL;

	if (http_client_process_request(&http_parameters, reply, &reply_size, &response_is_text, &upload_rejected))
	{
		if (response_is_text)
		{
			if (reply_size > 0 && strncmp(reply, "DONE", strlen("DONE")) == 0)
			{
				success = true;
			}
			else
			{
				error(_error_silent, "http_client_process_request() returned the following in netdebug_process_message():");
				error(_error_silent, reply);
			}
		}
		else
		{
			error(_error_silent, "http_client_process_request() returned non-text results in netdebug_process_message()");
		}
	}
	else
	{
		error(_error_silent, "http_client_process_request() failed in netdebug_process_message()");
	}

	return success;
}

static byte netdebug_process_file_upload(netdebug_task *task)
{
	byte success = false;
	char *mime_footer = "\r\n--BuNgIeInTeRnEtXpLoDeR--\r\n";
	char *path_component;
	byte body_is_text;
	byte request_rejected;
	char content_header[k_netdebug_maximum_url_length];
	char response[k_netdebug_maximum_response_size];
	long reply_size = sizeof(response);
	http_request_parameters parameters;
	FILE *stream;
	char *server_filename = task->data.path;

	path_component = server_filename;
	while ((path_component = strchr(path_component, '\\')) != NULL)
	{
		path_component++;
		server_filename = path_component;
	}

	stream = fopen(task->data.path, "rb");
	if (stream != NULL)
	{
		if (task->custom_directory[0] != '\0')
		{
			_snprintf(
				content_header,
				sizeof(content_header),
				"--BuNgIeInTeRnEtXpLoDeR\r\nContent-Disposition: form-data; name=\"upload\"; custom_directory=\"%s\"; filename=\"%s\"; title=\"%s\"; build=\"%s\"; systemid=\"%s\"; sessionid=\"%s\"\r\nContent-Type: application/x-bungie\r\nContent-Transfer-Encoding: binary\r\n\r\n",
				task->custom_directory,
				server_filename,
				g_netdebug_globals.title,
				g_netdebug_globals.build_identifier,
				g_netdebug_globals.system_identifier,
				g_netdebug_globals.sessionid);
		}
		else
		{
			_snprintf(
				content_header,
				sizeof(content_header),
				"--BuNgIeInTeRnEtXpLoDeR\r\nContent-Disposition: form-data; name=\"upload\"; filename=\"%s\"; title=\"%s\"; build=\"%s\"; systemid=\"%s\"; sessionid=\"%s\"\r\nContent-Type: application/x-bungie\r\nContent-Transfer-Encoding: binary\r\n\r\n",
				server_filename,
				g_netdebug_globals.title,
				g_netdebug_globals.build_identifier,
				g_netdebug_globals.system_identifier,
				g_netdebug_globals.sessionid);
		}
		content_header[sizeof(content_header) - 1] = '\0';

		parameters.request_type = _http_request_post;
		parameters.through_proxy = strstr(k_debug_server_name, "proxy") != NULL;
		parameters.address = g_netdebug_globals.server_address;
		parameters.host_name = k_debug_server_name;
		parameters.url = k_debug_server_url;
		parameters.mime_header = content_header;
		parameters.mime_footer = mime_footer;
		parameters.post_stream = stream;

		response[0] = '\0';
		if (http_client_process_request(&parameters, response, &reply_size, &body_is_text, &request_rejected))
		{
			if (body_is_text)
			{
				if (reply_size > 0 && strncmp(response, "DONE", strlen("DONE")) == 0)
				{
					success = true;
				}
				else
				{
					error(_error_silent, "http_client_process_request() returned the following in netdebug_process_file_upload():");
					error(_error_silent, response);
				}
			}
			else
			{
				error(_error_silent, "http_client_process_request() returned non-text results in netdebug_process_file_upload()");
			}
		}
		else if (request_rejected)
		{
			error(_error_silent, "upload of file '%s' was rejected by the server (file is probably too big)", task->data.path);
			success = true;
		}
		else
		{
			error(_error_silent, "http_client_process_request() failed in netdebug_process_file_upload()");
		}

		fclose(stream);
	}
	else
	{
		error(_error_silent, "netdebug_process_file_upload() failed to open file '%s' for uploading", task->data.path);
	}

	return success;
}

static byte netdebug_process_sql_query(netdebug_task *task)
{
	byte success = false;
	char url[k_netdebug_maximum_url_length];
	char encoded_url[k_netdebug_maximum_url_length];
	char reply[k_netdebug_maximum_response_size];
	long reply_size = sizeof(reply);
	byte response_is_text;
	byte upload_rejected;
	http_request_parameters http_parameters;

	_snprintf(
		url,
		sizeof(url),
		k_debug_server_url "?type=sql&title=%s&build=%s&systemid=%s&sessionid=%s&catalog=%s&query=%s",
		g_netdebug_globals.title,
		g_netdebug_globals.build_identifier,
		g_netdebug_globals.system_identifier,
		g_netdebug_globals.sessionid,
		task->data.sql_query.catalog_name,
		task->data.sql_query.text);
	url[sizeof(url) - 1] = '\0';
	http_url_encode(url, encoded_url, sizeof(encoded_url));

	http_parameters.request_type = _http_request_get;
	http_parameters.through_proxy = strstr(k_debug_server_name, "proxy") != NULL;
	http_parameters.address = g_netdebug_globals.server_address;
	http_parameters.host_name = k_debug_server_name;
	http_parameters.url = encoded_url;
	http_parameters.mime_header = NULL;
	http_parameters.mime_footer = NULL;
	http_parameters.post_stream = NULL;

	if (http_client_process_request(&http_parameters, reply, &reply_size, &response_is_text, &upload_rejected))
	{
		if (response_is_text)
		{
			if (reply_size > 0 && strncmp(reply, "DONE", strlen("DONE")) == 0)
			{
				success = true;
			}
			else
			{
				error(_error_silent, "http_client_process_request() returned the following in netdebug_process_sql_query():");
				error(_error_silent, reply);
			}
		}
		else
		{
			error(_error_silent, "http_client_process_request() returned non-text results in netdebug_process_sql_query()");
		}
	}
	else
	{
		error(_error_silent, "http_client_process_request() failed in netdebug_process_sql_query()");
	}

	return success;
}

static byte netdebug_queue_task(netdebug_task *task)
{
	byte success = false;

	for (long i = 0; i < k_netdebug_maximum_queued_tasks; i++)
	{
		if (g_netdebug_globals.task_queue[i].type == _netdebug_task_none)
		{
			csmemcpy(&g_netdebug_globals.task_queue[i], task, sizeof(g_netdebug_globals.task_queue[i]));
			success = true;
			break;
		}
	}

	return success;
}

static void netdebug_get_next_task(void)
{
	if (g_netdebug_globals.current_task.type == _netdebug_task_none)
	{
		long i;

		for (i = 0; i < k_netdebug_maximum_queued_tasks; i++)
		{
			if (g_netdebug_globals.task_queue[i].type != _netdebug_task_none)
			{
				csmemcpy(&g_netdebug_globals.current_task, &g_netdebug_globals.task_queue[i], sizeof(g_netdebug_globals.current_task));
				g_netdebug_globals.task_queue[i].type = _netdebug_task_none;
				break;
			}
		}
	}
}
