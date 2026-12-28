/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/threads.h"
#include "main/main.h"
#include "memory/crc.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "networking/tools/http_client.h"
#include "networking/tools/network_debug_dump.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "networking/transport/winsockx.h"
#include "saved_games/game_state.h"
#include "tag_files/files.h"

#include <stdarg.h>
#include <stdlib.h>
#include <time.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\tools\\network_debug_dump.cpp"

enum
{
	k_debug_server_port = 0x5000, /* 80 in network byte order */
	k_netdebug_max_upload_tasks = 10,
	k_netdebug_upload_retries_per_server = 3,
	k_netdebug_max_upload_time_seconds = 1800,
	k_netdebug_thread_stack_size = 0x8000,
	k_netdebug_thread_sleep_milliseconds = 1000,
};

/* ---------- types */

struct s_netdebug_upload_task
{
	bool active;
	char custom_directory[256];
	void (*update_routine)(long, long);
	void (*completion_routine)(void *);
	void *args;
	s_file_reference file_to_upload;
	unsigned long checksum;
};

struct s_netdebug_globals
{
	char title[32];
	char build[32];
	char system_name[160];
	char sessionid[128];
	s_thread_handle thread_handle;
	s_mutex_handle mutex_handle;
	bool initialized;
	s_event_handle exit_thread_event;
	bool prefer_internet;
	c_http_client upload_client;
	short current_task_fail_count;
	s_netdebug_upload_task current_task;
	s_netdebug_upload_task task_queue[k_netdebug_max_upload_tasks];
};

/* ---------- prototypes */

static unsigned long __stdcall netdebug_thread_function(void *input);
static void fix_system_name_if_needed(void);
static void netdebug_process_next_task(void);
static void remove_current_task(void);
static bool netdebug_process_file_upload(s_netdebug_upload_task *task);
static long get_server_index(void);
static void add_http_xbox_upload_info_headers(c_http_client *client, s_netdebug_upload_task *task);
static void get_system_ip_addresses(
	c_static_string<16> *insecure_address_string,
	c_static_string<128> *secure_address_string);
static bool upload_synchronous(
	c_http_client *client,
	long ip_address,
	unsigned short port,
	long max_file_upload_time_seconds,
	s_netdebug_upload_task *task);
static bool netdebug_queue_task(s_netdebug_upload_task *task);
static void netdebug_get_next_task(void);
static void compute_task_file_upload_signatures(s_netdebug_upload_task *task);
static void create_sessionid(void);
static void build_sessionid_time_segment(void);
static void fill_packed_sessionid_filename(char const *filename, c_static_string<256> *sessionid_filename);

/* ---------- globals */

char const *k_session_description_title_string = "title= ";
char const *k_session_description_build_string = "build= ";
char const *k_session_description_system_string = "system name= ";
char const *k_netdebug_session_description_file_location = "d:\\session_description.txt";
char const *k_sessionid_filename_pack_token = "#";
char const *k_debug_server_url = "/upload_server/upload.ashx";

static c_static_string<16> const k_debug_server_ip_list[] =
{
	c_static_string<16>("131.107.36.90"),
	c_static_string<16>("131.107.135.222"),
	c_static_string<16>("131.107.240.46"),
};

s_netdebug_globals g_netdebug_globals = { { 0 } };
volatile bool g_net_debug_thread_has_exited = true;

/* ---------- code */

void netdebug_prefer_internet(
	bool prefer_internet)
{
	g_netdebug_globals.prefer_internet = prefer_internet;
}

bool netdebug_initialize(
	char const *title_string,
	char const *build_identifier_string,
	char const *system_identifier_string)
{
	bool success = false;

	match_assert(THIS_FILE, 139, title_string != NULL);
	match_assert(THIS_FILE, 140, build_identifier_string != NULL);
	match_assert(THIS_FILE, 141, system_identifier_string != NULL);

	csstrnzcpy(g_netdebug_globals.title, title_string, NUMBEROF(g_netdebug_globals.title));
	csstrnzcpy(g_netdebug_globals.build, build_identifier_string, NUMBEROF(g_netdebug_globals.build));
	csstrnzcpy(g_netdebug_globals.system_name, system_identifier_string, NUMBEROF(g_netdebug_globals.system_name));
	g_netdebug_globals.current_task.active = false;
	fix_system_name_if_needed();
	create_sessionid();
	main_status("session_id", "%s", g_netdebug_globals.sessionid);

#ifndef OPENH2_NATIVE
	/* port: keep local session information without starting a developer upload thread. */
	g_netdebug_globals.mutex_handle = mutex_create();
	if (mutex_valid(g_netdebug_globals.mutex_handle))
	{
		g_netdebug_globals.exit_thread_event = event_create();
		if (event_valid(g_netdebug_globals.exit_thread_event))
		{
			g_netdebug_globals.thread_handle = thread_create(
				k_netdebug_thread_stack_size,
				netdebug_thread_function,
				NULL);
			if (thread_valid(g_netdebug_globals.thread_handle))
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
			error(_error_silent, "failed to create netdebug exit thread event");
		}
	}
	else
	{
		error(_error_silent, "failed to create netdebug mutex");
	}
#endif

	return success;
}

void netdebug_dispose(
	void)
{
#ifndef OPENH2_NATIVE
	/* port: the native session owns no upload handles. */
	if (thread_valid(g_netdebug_globals.thread_handle))
	{
		event_set(g_netdebug_globals.exit_thread_event);
		while (!g_net_debug_thread_has_exited)
		{
			switch_to_thread();
		}
		thread_dispose(g_netdebug_globals.thread_handle);
	}
	if (mutex_valid(g_netdebug_globals.mutex_handle))
	{
		mutex_dispose(g_netdebug_globals.mutex_handle);
	}
	if (event_valid(g_netdebug_globals.exit_thread_event))
	{
		event_dispose(g_netdebug_globals.exit_thread_event);
	}
#endif
	csmemset(&g_netdebug_globals, 0, sizeof(g_netdebug_globals));
}

char const *netdebug_get_sessionid(
	void)
{
	return g_netdebug_globals.sessionid;
}

char const *netdebug_get_system(
	void)
{
	return g_netdebug_globals.system_name;
}

char const *netdebug_get_build(
	void)
{
	return g_netdebug_globals.build;
}

char const *netdebug_get_title(
	void)
{
	return g_netdebug_globals.title;
}

void netdebug_upload_file(
	char const *custom_directory,
	char const *path,
	void (*update_routine)(long, long),
	void (*completion_routine)(void *),
	void *args)
{
	bool success = false;

	match_assert(THIS_FILE, 249, (path != NULL) && (path[0] != '\0'));

#ifndef OPENH2_NATIVE
	/* port: complete unavailable uploads through the original failure path. */
	if (g_netdebug_globals.initialized)
	{
		c_mutex_lock lock(g_netdebug_globals.mutex_handle);
		s_netdebug_upload_task task = { false };

		task.active = true;
		if (custom_directory != NULL && custom_directory[0] != '\0')
		{
			csstrnzcpy(task.custom_directory, custom_directory, NUMBEROF(task.custom_directory));
		}
		else
		{
			task.custom_directory[0] = '\0';
		}
		task.update_routine = update_routine;
		task.completion_routine = completion_routine;
		task.args = args;
		file_reference_create_from_path(&task.file_to_upload, path, false);
		if (netdebug_queue_task(&task))
		{
			success = true;
		}
		else
		{
			error(_error_silent, "netdebug_upload_file() failed to queue task");
		}
	}
#endif

	if (!success && completion_routine != NULL)
	{
		completion_routine(args);
	}
}

static unsigned long __stdcall netdebug_thread_function(
	void *input)
{
	g_net_debug_thread_has_exited = false;
	do
	{
		if (!g_netdebug_globals.current_task.active)
		{
			c_mutex_lock lock(g_netdebug_globals.mutex_handle);
			netdebug_get_next_task();
		}
		else
		{
			netdebug_process_next_task();
		}
	} while (!event_wait_timeout(g_netdebug_globals.exit_thread_event, k_netdebug_thread_sleep_milliseconds));
	g_net_debug_thread_has_exited = true;

	return 0;
}

static void fix_system_name_if_needed(
	void)
{
	if (strncmp(g_netdebug_globals.system_name, "unknown_system", sizeof(g_netdebug_globals.system_name)) == 0)
	{
		XNADDR xnaddr = { 0 };

		XNetGetTitleXnAddr(&xnaddr);
		csnzprintf(
			g_netdebug_globals.system_name,
			sizeof(g_netdebug_globals.system_name),
			"%02X%02X%02X%02X%02X%02X",
			xnaddr.abEnet[0],
			xnaddr.abEnet[1],
			xnaddr.abEnet[2],
			xnaddr.abEnet[3],
			xnaddr.abEnet[4],
			xnaddr.abEnet[5]);
	}
}

static void netdebug_process_next_task(
	void)
{
	match_assert(THIS_FILE, 384, g_netdebug_globals.current_task.active);

	if (netdebug_process_file_upload(&g_netdebug_globals.current_task))
	{
		remove_current_task();
	}
	else
	{
		g_netdebug_globals.current_task_fail_count++;
		if (g_netdebug_globals.current_task_fail_count >= k_netdebug_upload_retries_per_server * NUMBEROF(k_debug_server_ip_list))
		{
			error(_error_silent, "netdebug fail threshold exceeded, removing task from queue");
			remove_current_task();
		}
	}
}

static void remove_current_task(
	void)
{
	if (g_netdebug_globals.current_task.completion_routine != NULL)
	{
		g_netdebug_globals.current_task.completion_routine(g_netdebug_globals.current_task.args);
	}
	csmemset(&g_netdebug_globals.current_task, 0, sizeof(g_netdebug_globals.current_task));
}

static bool netdebug_process_file_upload(
	s_netdebug_upload_task *task)
{
	bool success = false;

	match_assert(THIS_FILE, 424, task);

	unsigned long error_code = 0;
	if (file_open(&task->file_to_upload, FLAG(_permission_read_bit), &error_code))
	{
		long server_index = get_server_index();
		match_assert(THIS_FILE, 430, server_index < NUMBEROF(k_debug_server_ip_list));

		unsigned long ip_address = inet_addr(k_debug_server_ip_list[server_index].get_string());
		unsigned short port = k_debug_server_port;
		char filename_temp[256];
		file_reference_get_filename(&task->file_to_upload, filename_temp);
		c_static_string<256> sessionid_filename;
		fill_packed_sessionid_filename(filename_temp, &sessionid_filename);
		add_http_xbox_upload_info_headers(&g_netdebug_globals.upload_client, task);
		g_netdebug_globals.upload_client.submit_file(
			&task->file_to_upload,
			sessionid_filename.get_string(),
			"application/x-halo2upload");
		if (upload_synchronous(
			&g_netdebug_globals.upload_client,
			ip_address,
			port,
			k_netdebug_max_upload_time_seconds,
			task))
		{
			success = true;
		}
		else
		{
			error(
				_error_silent,
				"netdebug_process_file_upload: upload failed to '%s'.",
				k_debug_server_ip_list[server_index].get_string());
		}
		file_close(&task->file_to_upload);
	}
	else
	{
		char filename_temp[256];
		file_reference_get_filename(&task->file_to_upload, filename_temp);
		error(
			_error_silent,
			"netdebug_process_file_upload() failed to open file '%s' for uploading",
			filename_temp);
	}

	return success;
}

static long get_server_index(
	void)
{
	long server_index = g_netdebug_globals.current_task_fail_count / k_netdebug_upload_retries_per_server;

	if (g_netdebug_globals.prefer_internet)
	{
		server_index = (unsigned long)(server_index + 1) % NUMBEROF(k_debug_server_ip_list);
	}

	return server_index;
}

static void add_http_xbox_upload_info_headers(
	c_http_client *client,
	s_netdebug_upload_task *task)
{
	match_assert(THIS_FILE, 486, client);
	match_assert(THIS_FILE, 487, task);

	char const *game_state_test_option = game_state_get_test_option_string();
	c_static_string<16> insecure_ip_string;
	c_static_string<128> secure_ip_string;
	long const k_long_string_max_length = 33;
	c_static_string<k_long_string_max_length> digest_string;

	get_system_ip_addresses(&insecure_ip_string, &secure_ip_string);
	client->clear_headers();
	digest_string.print("%u", task->checksum);
	client->add_header("digest", digest_string.get_string());
	client->add_header("title", g_netdebug_globals.title);
	client->add_header("build", g_netdebug_globals.build);
	client->add_header("systemid", g_netdebug_globals.system_name);
	client->add_header("sessionid", g_netdebug_globals.sessionid);
	client->add_header("test_option", game_state_test_option != NULL ? game_state_test_option : "none");
	client->add_header("insecure_ip", insecure_ip_string.get_string());
	client->add_header("secure_ip", secure_ip_string.get_string());
}

static void get_system_ip_addresses(
	c_static_string<16> *insecure_address_string,
	c_static_string<128> *secure_address_string)
{
	transport_address insecure_address = { 0 };
	s_transport_secure_address secure_address = { { 0 } };

	match_assert(THIS_FILE, 323, insecure_address_string);
	match_assert(THIS_FILE, 324, secure_address_string);

	insecure_address_string->set("0.0.0.0");
	secure_address_string->set("0.0.0.0");
	if (transport_secure_address_get(&secure_address, &insecure_address))
	{
		char secure_address_buffer[128] = { 0 };

		transport_secure_address_to_string(
			&secure_address,
			secure_address_buffer,
			sizeof(secure_address_buffer),
			true,
			true);
		secure_address_string->set(secure_address_buffer);
		insecure_address_string->print(
			"%hd.%hd.%hd.%hd",
			(insecure_address.address.ipv4_address >> 24) & 0xff,
			(insecure_address.address.ipv4_address >> 16) & 0xff,
			(insecure_address.address.ipv4_address >> 8) & 0xff,
			insecure_address.address.ipv4_address & 0xff);
	}
}

static bool upload_synchronous(
	c_http_client *client,
	long ip_address,
	unsigned short port,
	long max_file_upload_time_seconds,
	s_netdebug_upload_task *task)
{
	bool success = false;
	bool connected;

	match_assert(THIS_FILE, 525, client);
	match_assert(THIS_FILE, 526, task);

	if (transport_available())
	{
		if (client->start(ip_address, port, k_debug_server_url, true))
		{
			bool upload_completed = false;
			unsigned long timeout_time = system_milliseconds() + (unsigned long)max_file_upload_time_seconds * 1000;

			connected = false;

			while (!upload_completed && system_milliseconds() < timeout_time)
			{
				if (client->do_work(&upload_completed))
				{
					if (task->update_routine != NULL)
					{
						task->update_routine(client->get_upload_position(), client->get_upload_length());
					}
					if (upload_completed)
					{
						success = true;
					}
					if (client->is_connected())
					{
						connected = true;
					}
				}
				else
				{
					if (connected)
					{
						NETWORK_EVENT(_network_event_level_warning, (
							"network_debug_dump: Upload failed in progress to 0x%08x.",
							ip_address));
					}
					client->stop();
					break;
				}
				sleep(0);
			}
		}
	}

	return success;
}

static bool netdebug_queue_task(
	s_netdebug_upload_task *task)
{
	bool success = false;

	match_assert(THIS_FILE, 581, task);

	for (long task_index = 0; task_index < (long)NUMBEROF(g_netdebug_globals.task_queue); task_index++)
	{
		if (!g_netdebug_globals.task_queue[task_index].active)
		{
			csmemcpy(&g_netdebug_globals.task_queue[task_index], task, sizeof(*task));
			success = true;
			break;
		}
	}

	return success;
}

static void netdebug_get_next_task(
	void)
{
	if (!g_netdebug_globals.current_task.active)
	{
		for (long task_index = 0; task_index < (long)NUMBEROF(g_netdebug_globals.task_queue); task_index++)
		{
			if (g_netdebug_globals.task_queue[task_index].active)
			{
				csmemcpy(&g_netdebug_globals.current_task, &g_netdebug_globals.task_queue[task_index], sizeof(g_netdebug_globals.current_task));
				g_netdebug_globals.current_task_fail_count = 0;
				csmemset(&g_netdebug_globals.task_queue[task_index], 0, sizeof(g_netdebug_globals.task_queue[task_index]));
				g_netdebug_globals.task_queue[task_index].active = false;
				break;
			}
		}
		if (g_netdebug_globals.current_task.active)
		{
			compute_task_file_upload_signatures(&g_netdebug_globals.current_task);
		}
	}
}

static void compute_task_file_upload_signatures(
	s_netdebug_upload_task *task)
{
	unsigned long file_error_code = 0;
	bool success = true;

	match_assert(THIS_FILE, 602, task && task->active);

	if (file_open(&task->file_to_upload, FLAG(_permission_read_bit), &file_error_code))
	{
		unsigned long bytes_read = 0;
		unsigned long bytes_left_to_read = 0;
		byte signature_file_buffer[1024];

		file_get_size(&task->file_to_upload, &bytes_left_to_read);
		crc_new(&task->checksum);
		while (success && bytes_left_to_read > 0)
		{
			bytes_read = MIN(bytes_left_to_read, sizeof(signature_file_buffer));
			success = file_read(&task->file_to_upload, bytes_read, true, signature_file_buffer);
			if (success)
			{
				crc_checksum_buffer(&task->checksum, signature_file_buffer, (long)bytes_read);
				bytes_left_to_read -= bytes_read;
			}
		}
		if (!success)
		{
			task->checksum = 0;
		}
		file_close(&task->file_to_upload);
	}
}

static void create_sessionid(
	void)
{
	build_sessionid_time_segment();
	csstrnzcat(g_netdebug_globals.sessionid, g_netdebug_globals.system_name, sizeof(g_netdebug_globals.sessionid));
}

static void build_sessionid_time_segment(
	void)
{
	time_t now = time(NULL);
	char *ctime_string = ctime(&now);

	if (ctime_string != NULL && strlen(ctime_string) == 25)
	{
		char *month = NULL;

		month = ctime_string + 4;
		if (month[0] == 'J' && month[1] == 'a' && month[2] == 'n')
		{
			month[0] = '_';
			month[1] = '0';
			month[2] = '1';
		}
		else if (month[0] == 'F' && month[1] == 'e' && month[2] == 'b')
		{
			month[0] = '_';
			month[1] = '0';
			month[2] = '2';
		}
		else if (month[0] == 'M' && month[1] == 'a' && month[2] == 'r')
		{
			month[0] = '_';
			month[1] = '0';
			month[2] = '3';
		}
		else if (month[0] == 'A' && month[1] == 'p' && month[2] == 'r')
		{
			month[0] = '_';
			month[1] = '0';
			month[2] = '4';
		}
		else if (month[0] == 'M' && month[1] == 'a' && month[2] == 'y')
		{
			month[0] = '_';
			month[1] = '0';
			month[2] = '5';
		}
		else if (month[0] == 'J' && month[1] == 'u' && month[2] == 'n')
		{
			month[0] = '_';
			month[1] = '0';
			month[2] = '6';
		}
		else if (month[0] == 'J' && month[1] == 'u' && month[2] == 'l')
		{
			month[0] = '_';
			month[1] = '0';
			month[2] = '7';
		}
		else if (month[0] == 'A' && month[1] == 'u' && month[2] == 'g')
		{
			month[0] = '_';
			month[1] = '0';
			month[2] = '8';
		}
		else if (month[0] == 'S' && month[1] == 'e' && month[2] == 'p')
		{
			month[0] = '_';
			month[1] = '0';
			month[2] = '9';
		}
		else if (month[0] == 'O' && month[1] == 'c' && month[2] == 't')
		{
			month[0] = '_';
			month[1] = '1';
			month[2] = '0';
		}
		else if (month[0] == 'N' && month[1] == 'o' && month[2] == 'v')
		{
			month[0] = '_';
			month[1] = '1';
			month[2] = '1';
		}
		else if (month[0] == 'D' && month[1] == 'e' && month[2] == 'c')
		{
			month[0] = '_';
			month[1] = '1';
			month[2] = '2';
		}
		g_netdebug_globals.sessionid[0] = ctime_string[0];
		g_netdebug_globals.sessionid[1] = ctime_string[1];
		g_netdebug_globals.sessionid[2] = ctime_string[3];
		g_netdebug_globals.sessionid[3] = ctime_string[4];
		g_netdebug_globals.sessionid[4] = ctime_string[5];
		g_netdebug_globals.sessionid[5] = ctime_string[6];
		g_netdebug_globals.sessionid[6] = ctime_string[8];
		g_netdebug_globals.sessionid[7] = ctime_string[9];
		g_netdebug_globals.sessionid[8] = ctime_string[20];
		g_netdebug_globals.sessionid[9] = ctime_string[21];
		g_netdebug_globals.sessionid[10] = ctime_string[22];
		g_netdebug_globals.sessionid[11] = ctime_string[23];
		g_netdebug_globals.sessionid[12] = '_';
		g_netdebug_globals.sessionid[13] = ctime_string[11];
		g_netdebug_globals.sessionid[14] = ctime_string[12];
		g_netdebug_globals.sessionid[15] = ctime_string[14];
		g_netdebug_globals.sessionid[16] = ctime_string[15];
		g_netdebug_globals.sessionid[17] = ctime_string[17];
		g_netdebug_globals.sessionid[18] = ctime_string[18];
		g_netdebug_globals.sessionid[19] = '\0';
		if (g_netdebug_globals.sessionid[2] == ' ')
		{
			if (g_netdebug_globals.sessionid[0] == 'S' && g_netdebug_globals.sessionid[1] == 'u')
			{
				g_netdebug_globals.sessionid[2] = 'n';
			}
			else if (g_netdebug_globals.sessionid[0] == 'M' && g_netdebug_globals.sessionid[1] == 'o')
			{
				g_netdebug_globals.sessionid[2] = 'n';
			}
			else if (g_netdebug_globals.sessionid[0] == 'T' && g_netdebug_globals.sessionid[1] == 'u')
			{
				g_netdebug_globals.sessionid[2] = 'e';
			}
			else if (g_netdebug_globals.sessionid[0] == 'W' && g_netdebug_globals.sessionid[1] == 'e')
			{
				g_netdebug_globals.sessionid[2] = 'd';
			}
			else if (g_netdebug_globals.sessionid[0] == 'T' && g_netdebug_globals.sessionid[1] == 'h')
			{
				g_netdebug_globals.sessionid[2] = 'u';
			}
			else if (g_netdebug_globals.sessionid[0] == 'F' && g_netdebug_globals.sessionid[1] == 'r')
			{
				g_netdebug_globals.sessionid[2] = 'i';
			}
			else if (g_netdebug_globals.sessionid[0] == 'S' && g_netdebug_globals.sessionid[1] == 'a')
			{
				g_netdebug_globals.sessionid[2] = 't';
			}
		}
	}
	else
	{
		unsigned int hour = (unsigned int)rand() % 24;
		unsigned int minute = (unsigned int)rand() % 60;
		unsigned int second = (unsigned int)rand() % 60;

		csnzprintf(
			g_netdebug_globals.sessionid,
			sizeof(g_netdebug_globals.sessionid),
			"Fri_12311999_%02d%02d%02d",
			hour,
			minute,
			second);
		NETWORK_EVENT(_network_event_level_error, (
			"network_debug_dump: session ID time code was invalid [%s], built a fake one [%s]",
			ctime_string == NULL ? "NULL" : ctime_string,
			g_netdebug_globals.sessionid));
	}
}

void create_session_description(
	void)
{
	bool is_open = false;
	c_static_string<512> session_buffer;
	s_file_reference file;
	unsigned long file_error_code = 0;

	file_reference_create_from_path(&file, k_netdebug_session_description_file_location, false);
	if (!file_exists(&file))
	{
		file_create(&file);
	}
	is_open = file_open(&file, FLAG(_permission_write_bit), &file_error_code);
	if (is_open)
	{
		session_buffer.print("%s%s\r\n", k_session_description_title_string, g_netdebug_globals.title);
		session_buffer.append_print("%s%s\r\n", k_session_description_build_string, g_netdebug_globals.build);
		session_buffer.append_print("%s%s\r\n", k_session_description_system_string, g_netdebug_globals.system_name);
		is_open = file_write(&file, (unsigned long)session_buffer.length(), session_buffer.get_string());
		file_close(&file);
	}
}

static void fill_packed_sessionid_filename(
	char const *filename,
	c_static_string<256> *sessionid_filename)
{
	match_assert(THIS_FILE, 794, filename);
	match_assert(THIS_FILE, 795, sessionid_filename);

	sessionid_filename->print("%s%s%s", g_netdebug_globals.sessionid, k_sessionid_filename_pack_token, filename);
}
