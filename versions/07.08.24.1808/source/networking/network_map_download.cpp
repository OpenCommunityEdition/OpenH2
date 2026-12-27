/*
NETWORK_MAP_DOWNLOAD.CPP

The leader of a squad on LIVE serves the custom map that is chosen to the members who do not have it.
The assertions and events name the three classes, set_map, idle, read_write_blocks, _state_map_import, m_read_size, m_bytes_in_buffer and m_read_buffer; the other names are ours.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/map_file_validation.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "filesys/pc_file_system.h"
#include "main/map_manager.h"
#include "main/map_repository.h"
#include "math/random_math.h"
#include "networking/delivery/network_stream.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_map_download.h"
#include "networking/online/online_strings.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_security.h"
#include "tag_files/files.h"
#include "text/unicode.h"

#include <windows.h>

/* ---------- constants */

enum
{
	k_network_port_map_download = 1007,

	k_map_download_path_length = 260,
	k_map_download_censored_name_length = 20,
	k_map_download_block_size = 0x20000,
	k_map_download_buffer_count = 2,

	k_map_download_import_progress = 95, /* the rest is for the import */
	k_map_download_complete_progress = 100
};

/* ---------- macros */

#define THIS_FILE "..\\networking\\network_map_download.cpp"

/* ---------- types */

/* what the server sends in front of the map: the first two members, then as much of the name as there is */
#pragma pack(push, 1)
struct s_map_download_header
{
	long get_size() const
	{
		return get_fixed_size() + map_name_length * sizeof(wchar_t);
	}

	static long get_fixed_size()
	{
		return sizeof(unsigned long) + sizeof(word);
	}

	unsigned long file_size;
	word map_name_length;
	wchar_t map_name[k_map_download_path_length];
};
#pragma pack(pop)

/* async_task_add copies 48 bytes, this one is 8 too short */
struct s_map_import_task
{
	wchar_t const *map_path;
	bool volatile *success;
	long unused[8];
};

class c_map_download_server_session
{
public:
	c_map_download_server_session()
	{
		m_stream = NULL;
		m_state = _state_none;
		m_map_path = NULL;
		m_header = NULL;
		m_map_file.handle = INVALID_HANDLE_VALUE;
	}

	~c_map_download_server_session()
	{
		close();
	}

	bool active() const
	{
		return m_state != _state_none;
	}

	void open(c_network_stream *stream, wchar_t const *map_path, s_map_download_header const *header);

	void close()
	{
		if (m_stream != NULL)
		{
			delete m_stream;
			m_stream = NULL;
		}

		m_state = _state_none;
		m_header = NULL;
		m_map_path = NULL;

		if (m_map_file.handle != INVALID_HANDLE_VALUE)
		{
			CloseHandle(m_map_file.handle);
			m_map_file.handle = INVALID_HANDLE_VALUE;
		}
	}

	void idle();

private:
	enum e_state
	{
		_state_none = 0,
		_state_start,
		_state_send_blocks
	};

	bool open_map_file();
	bool start();
	bool send_blocks();
	bool write(void const *buffer, long size);
	bool handle_stream_result(c_network_stream::e_result result);

	c_network_stream *m_stream;
	long m_state;
	wchar_t const *m_map_path;
	s_map_download_header const *m_header;
	s_file_handle m_map_file;
	unsigned long m_file_offset;
	bool m_file_read_complete;
	bool m_network_io_complete;
	long m_async_task_index;
	long m_read_buffer;
	byte m_buffers[k_map_download_buffer_count][k_map_download_block_size];
	long m_bytes_in_buffer[k_map_download_buffer_count];
};

class c_map_download_server
{
public:
	c_map_download_server();
	~c_map_download_server();

	bool started() const
	{
		return m_started;
	}

	bool start();
	void stop(bool close_sessions);
	bool set_map(wchar_t const *map_path);
	void idle();

private:
	wchar_t m_map_path[k_map_download_path_length];
	bool m_map_name_verified;
	s_map_download_header m_header;
	c_network_stream *m_listen_stream;
	bool m_started;
	c_map_download_server_session m_sessions[k_network_maximum_machines_per_session];
};

class c_map_download_client
{
public:
	c_map_download_client()
	{
		m_state = _state_none;
		m_result = _map_download_result_success;
		m_stream = NULL;
		csmemset(&m_header, 0, sizeof(m_header));
		csmemset(m_map_path, 0, sizeof(m_map_path));
		m_flags = 0;
		m_network_io_complete = true;
		m_map_file.handle = INVALID_HANDLE_VALUE;
		m_async_success = true;
		m_async_done = true;
		m_read_buffer = 0;
		csmemset(m_buffers, 0, sizeof(m_buffers));
		m_bytes_written = 0;
		m_async_bytes_written = 0;
		m_read_size = 0;
		m_bytes_in_buffer[0] = 0;
		m_bytes_in_buffer[1] = 0;
		m_map_file_created = false;
		m_thread = NULL;
		m_thread_result = _map_download_result_success;
	}

	~c_map_download_client();

	bool active() const
	{
		return m_state != _state_none;
	}

	e_map_download_result get_result() const
	{
		return m_result;
	}

	void clear_result()
	{
		if (m_state == _state_none)
		{
			m_result = _map_download_result_success;
		}
	}

	void start(unsigned long flags);
	void close(e_map_download_result result);
	void idle();
	long get_progress() const;

private:
	enum e_state
	{
		_state_none = 0,
		_state_connect,
		_state_wait_for_connection,
		_state_read_header,
		_state_read_map_name,
		_state_set_file_size,
		_state_read_write_blocks,
		_state_map_import
	};

	static unsigned long __stdcall read_write_thread(void *client);

	bool can_continue(e_map_download_result result) const
	{
		return result == _map_download_result_in_progress || result == _map_download_result_success;
	}

	__forceinline void reset()
	{
		m_state = _state_none;
		csmemset(&m_header, 0, sizeof(m_header));
		csmemset(m_map_path, 0, sizeof(m_map_path));
		m_flags = 0;
		m_network_io_complete = true;
		m_map_file.handle = INVALID_HANDLE_VALUE;
		m_async_success = true;
		m_async_done = true;
		m_read_buffer = 0;
		csmemset(m_buffers, 0, sizeof(m_buffers));
		m_bytes_written = 0;
		m_async_bytes_written = 0;
		m_read_size = 0;
		m_bytes_in_buffer[0] = 0;
		m_bytes_in_buffer[1] = 0;
		m_map_file_created = false;
		m_thread = NULL;
		m_thread_result = _map_download_result_success;
	}

	e_map_download_result connect();
	e_map_download_result wait_for_connection();
	e_map_download_result begin_reading_header();
	e_map_download_result read_header();
	e_map_download_result read_map_name();
	e_map_download_result set_file_size();
	e_map_download_result read_write_blocks();
	e_map_download_result begin_import();
	e_map_download_result import();
	void read_write_loop();

	long get_next_read_size() const;
	e_map_download_result read(void *buffer, long size);
	e_map_download_result handle_stream_result(c_network_stream::e_result result);

	unsigned long m_flags;
	long m_state;
	e_map_download_result m_result;
	c_network_stream *m_stream;
	s_map_download_header m_header;
	wchar_t m_map_path[k_map_download_path_length];
	bool m_network_io_complete;
	s_file_handle m_map_file;
	bool m_async_success;
	bool m_async_done;
	long m_read_buffer;
	byte m_buffers[k_map_download_buffer_count][k_map_download_block_size];
	long m_bytes_written;
	long m_bytes_left;
	long m_async_bytes_written;
	long m_read_size;
	long m_bytes_in_buffer[k_map_download_buffer_count];
	bool m_map_file_created;
	unsigned long m_start_time;
	HANDLE m_thread;
	e_map_download_result m_thread_result;
};

/* ---------- prototypes */

static e_async_completion map_import_callback(s_async_task *async_task);
static e_map_download_result map_import_begin(wchar_t const *map_path, e_async_category category, e_async_priority priority, bool volatile *success, bool volatile *done);

/* ---------- globals */

static c_map_download_server g_map_download_server;
static c_map_download_client g_map_download_client;

/* ---------- public code */

bool network_map_download_server_start(void)
{
	return g_map_download_server.start();
}

bool network_map_download_server_started(void)
{
	return g_map_download_server.started();
}

void network_map_download_server_stop(bool close_sessions)
{
	g_map_download_server.stop(close_sessions);
}

bool network_map_download_server_set_map(wchar_t const *map_path)
{
	return g_map_download_server.set_map(map_path);
}

void network_map_download_start(unsigned long flags)
{
	g_map_download_client.start(flags);
}

void network_map_download_cancel(void)
{
	g_map_download_client.close(_map_download_result_cancelled);
}

long network_map_download_get_status(void)
{
	return g_map_download_client.get_result();
}

void network_map_download_clear_status(void)
{
	g_map_download_client.clear_result();
}

long network_map_download_get_progress(void)
{
	return g_map_download_client.get_progress();
}

void network_map_download_update(void)
{
	bool serve_map = false;

	if (network_life_cycle_get_state() == _life_cycle_state_pre_game)
	{
		c_network_session *session;

		if (network_life_cycle_in_squad_session(&session) && session != NULL)
		{
			if (session->is_leader() && session->session_class() == _network_session_class_xbox_live)
			{
				wchar_t map_path[256];

				if (session->get_map_file_path(map_path, NUMBEROF(map_path)) && wcscmp(map_path, L"") != 0 && g_map_download_server.set_map(map_path))
				{
					serve_map = true;
				}
			}
		}
	}

	if (serve_map != g_map_download_server.started())
	{
		if (serve_map)
		{
			g_map_download_server.start();
		}
		else
		{
			g_map_download_server.stop(true);
		}
	}

	if (g_map_download_server.started())
	{
		g_map_download_server.idle();
	}

	if (g_map_download_client.active())
	{
		g_map_download_client.idle();
	}
}

/* ---------- private code: c_map_download_server */

c_map_download_server::c_map_download_server() :
	m_map_name_verified(false),
	m_listen_stream(NULL),
	m_started(false)
{
	csmemset(&m_header, 0, sizeof(m_header));
	csmemset(m_map_path, 0, sizeof(m_map_path));
}

c_map_download_server::~c_map_download_server()
{
	stop(true);
	delete m_listen_stream;
}

bool c_map_download_server::start()
{
	bool success = false;
	bool stream_exists = true;

	if (m_listen_stream == NULL)
	{
		m_listen_stream = new c_network_stream(k_network_port_map_download);
		stream_exists = m_listen_stream != NULL;
	}

	if (stream_exists && m_listen_stream->open_server_side())
	{
		success = true;
		m_started = true;
	}
	else
	{
		error(_error_silent, "c_map_download_server: could not start listening on map download port");
	}

	return success;
}

void c_map_download_server::stop(bool close_sessions)
{
	if (close_sessions)
	{
		for (long session_index = 0; session_index < NUMBEROF(m_sessions); session_index++)
		{
			m_sessions[session_index].close();
		}
	}

	NETWORK_EVENT(_network_event_level_message, ("c_map_download_server: closing listen stream b/c of stop"));

	if (m_listen_stream != NULL)
	{
		m_listen_stream->close();
	}
	m_started = false;
}

bool c_map_download_server::set_map(wchar_t const *map_path)
{
	bool success = true;

	if (wcscmp(map_path, m_map_path) != 0)
	{
		if (wcsncpy_s(m_map_path, NUMBEROF(m_map_path), map_path, _TRUNCATE) != 0)
		{
			error(_error_silent, "c_map_download_server::set_map: map name too long");
			success = false;
		}

		if (success)
		{
			wchar_t const *map_name = wcsrchr((wchar_t const *)m_map_path, L'\\');
			if (map_name == NULL)
			{
				map_name = m_map_path;
			}
			else
			{
				map_name++;
			}

			if (wcscpy_s(m_header.map_name, NUMBEROF(m_header.map_name), map_name) != 0)
			{
				error(_error_silent, "c_map_download_server::set_map: map name too long");
				success = false;
			}
		}

		if (success)
		{
			WIN32_FILE_ATTRIBUTE_DATA attributes;

			m_header.map_name_length = (word)(wcslen(m_header.map_name) + 1);
			if (GetFileAttributesExW(map_path, GetFileExInfoStandard, &attributes))
			{
				if (attributes.nFileSizeHigh == 0)
				{
					m_header.file_size = attributes.nFileSizeLow;
				}
				else
				{
					error(_error_silent, "c_map_download_server::set_map: map file is >4G");
					success = false;
				}
			}
			else
			{
				error(_error_silent, "c_map_download_server: could not get attributes of map file");
				success = false;
			}
		}

		if (success)
		{
			m_map_name_verified = false;

			for (long session_index = 0; session_index < NUMBEROF(m_sessions); session_index++)
			{
				NETWORK_EVENT(_network_event_level_message, ("map_download_server: closing all sessions because map closed"));
				m_sessions[session_index].close();
			}
		}
	}

	return success;
}

void c_map_download_server::idle()
{
	if (m_started)
	{
		if (!m_map_name_verified && m_header.map_name[0] != L'\0')
		{
			bool acceptable;

			if (online_string_verify(m_header.map_name, &acceptable))
			{
				if (!acceptable)
				{
					for (long character_index = 0; character_index < k_map_download_censored_name_length; character_index++)
					{
						m_header.map_name[character_index] = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 319, L'A', L'Z' + 1);
					}
					m_header.map_name[k_map_download_censored_name_length] = L'\0';
					wcscat_s(m_header.map_name, NUMBEROF(m_header.map_name), L".map");
					m_header.map_name_length = (word)(wcslen(m_header.map_name) + 1);
				}
				m_map_name_verified = true;
			}
		}

		c_network_stream *stream = m_listen_stream->accept();
		if (stream != NULL)
		{
			unsigned long session_index;

			NETWORK_EVENT(_network_event_level_message, ("c_map_download_server: incoming session accepted"));

			for (session_index = 0; session_index < NUMBEROF(m_sessions); session_index++)
			{
				if (!m_sessions[session_index].active())
				{
					break;
				}
			}

			if (session_index == NUMBEROF(m_sessions))
			{
				match_vassert(THIS_FILE, 348, false, "c_map_download_server: ran out of sessions? shouldn't be possible.");
				delete stream;
			}
			else if (m_header.map_name[0] != L'\0' && m_map_name_verified)
			{
				m_sessions[session_index].open(stream, m_map_path, &m_header);
			}
			else
			{
				error(_error_silent, "c_map_download_server: over-eager client connected before we had a map set.");
				delete stream;
			}
		}
	}

	for (long session_index = 0; session_index < NUMBEROF(m_sessions); session_index++)
	{
		m_sessions[session_index].idle();
	}
}

/* ---------- private code: c_map_download_server_session */

void c_map_download_server_session::open(c_network_stream *stream, wchar_t const *map_path, s_map_download_header const *header)
{
	match_assert(THIS_FILE, 480, header);

	close();

	m_stream = stream;
	m_state = _state_start;
	m_map_path = map_path;
	m_header = header;

	if (!start())
	{
		close();
	}
}

void c_map_download_server_session::idle()
{
	bool success = false;

	switch (m_state)
	{
	case _state_none:
		success = true;
		break;

	case _state_start:
		success = start();
		break;

	case _state_send_blocks:
		success = send_blocks();
		break;
	}

	if (!success)
	{
		close();
	}
}

bool c_map_download_server_session::open_map_file()
{
	bool success;

	m_map_file.handle = CreateFileW(m_map_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
	success = m_map_file.handle != INVALID_HANDLE_VALUE;
	if (!success)
	{
		NETWORK_EVENT(_network_event_level_message, ("c_map_download_server_session: could not open map file %S for read", m_map_path));
	}

	return success;
}

bool c_map_download_server_session::start()
{
	bool success = open_map_file() && write(m_header, m_header->get_size());

	if (success)
	{
		m_read_buffer = 0;
		m_file_offset = 0;
		m_bytes_in_buffer[0] = 0;
		m_bytes_in_buffer[1] = 0;

		m_async_task_index = async_read_position(
			m_map_file,
			m_buffers[0],
			k_map_download_block_size,
			0,
			_async_category_background_copy,
			_async_priority_important_non_blocking,
			&m_bytes_in_buffer[0],
			&m_file_read_complete);
		success = m_async_task_index != NONE;

		if (!success)
		{
			NETWORK_EVENT(_network_event_level_message, ("c_map_download_server_session: could not kick off async read of map file"));
		}
		else
		{
			m_state = _state_send_blocks;
		}
	}

	return success;
}

bool c_map_download_server_session::send_blocks()
{
	bool success = true;

	if (!m_network_io_complete)
	{
		success = handle_stream_result(m_stream->poll_io(c_network_stream::_operation_write));
	}

	if (success && m_file_read_complete && m_network_io_complete)
	{
		m_file_offset += m_bytes_in_buffer[m_read_buffer];

		if (m_bytes_in_buffer[0] == 0 && m_bytes_in_buffer[1] == 0)
		{
			NETWORK_EVENT(_network_event_level_message, ("c_map_download_server_session: finished sending map"));
			close();
		}
		else
		{
			match_assert(THIS_FILE, 671, m_bytes_in_buffer[m_read_buffer]);

			success = success && write(m_buffers[m_read_buffer], m_bytes_in_buffer[m_read_buffer]);
			m_bytes_in_buffer[m_read_buffer] = 0;

			if (success)
			{
				m_read_buffer = 1 - m_read_buffer;
				m_async_task_index = async_read_position(
					m_map_file,
					m_buffers[m_read_buffer],
					k_map_download_block_size,
					m_file_offset,
					_async_category_background_copy,
					_async_priority_important_non_blocking,
					&m_bytes_in_buffer[m_read_buffer],
					&m_file_read_complete);
				success = m_async_task_index != NONE;
			}

			if (!success)
			{
				NETWORK_EVENT(_network_event_level_message, ("c_map_download_server_session: could not kick off async read of map file"));
			}
		}
	}

	return success;
}

bool c_map_download_server_session::write(void const *buffer, long size)
{
	m_network_io_complete = false;

	return handle_stream_result(m_stream->start_io(c_network_stream::_operation_write, (void *)buffer, size));
}

bool c_map_download_server_session::handle_stream_result(c_network_stream::e_result result)
{
	bool success = true;

	if (!m_network_io_complete)
	{
		switch (result)
		{
		case c_network_stream::_result_invalid:
		case c_network_stream::_result_error:
			NETWORK_EVENT(_network_event_level_message, ("c_map_download_server_session: connection to client lost"));
			success = false;
			break;

		case c_network_stream::_result_pending:
			break;

		case c_network_stream::_result_complete:
			NETWORK_EVENT(_network_event_level_message, ("c_map_download_server_session: network io complete"));
			m_network_io_complete = true;
			break;

		default:
			match_vassert(THIS_FILE, 747, false, "c_map_download_server_session: unexpected return code from network stream");
			success = false;
			break;
		}

		if (!success)
		{
			NETWORK_EVENT(_network_event_level_message, ("c_map_download_server_session: closing session"));
			close();
		}
	}

	return success;
}

/* ---------- private code: c_map_download_client */

c_map_download_client::~c_map_download_client()
{
	close(_map_download_result_success);
	delete m_stream;
}

void c_map_download_client::start(unsigned long flags)
{
	close(_map_download_result_in_progress);

	if (m_stream == NULL)
	{
		m_stream = new c_network_stream(k_network_port_map_download);
	}

	if (m_stream != NULL)
	{
		m_start_time = GetTickCount();
		m_state = _state_connect;
		m_flags = flags;
		idle();
	}
}

void c_map_download_client::close(e_map_download_result result)
{
	NETWORK_EVENT(_network_event_level_message, ("c_map_download_client: close(%d) state(%d)", result, m_state));

	m_result = result;

	if (m_map_file.handle != INVALID_HANDLE_VALUE)
	{
		CloseHandle(m_map_file.handle);
		m_map_file.handle = INVALID_HANDLE_VALUE;
	}

	if (m_stream != NULL)
	{
		m_stream->close();
	}

	if (!can_continue(result) && m_map_file_created)
	{
		DeleteFileW(m_map_path);
	}

	reset();
}

void c_map_download_client::idle()
{
	e_map_download_result result = _map_download_result_internal_error;

	switch (m_state)
	{
	case _state_none:
		break;

	case _state_connect:
		result = connect();
		break;

	case _state_wait_for_connection:
		result = wait_for_connection();
		break;

	case _state_read_header:
		result = read_header();
		break;

	case _state_read_map_name:
		result = read_map_name();
		break;

	case _state_set_file_size:
		result = set_file_size();
		break;

	case _state_read_write_blocks:
		result = read_write_blocks();
		break;

	case _state_map_import:
		result = import();
		break;

	default:
		match_vassert(THIS_FILE, 916, false, "c_map_download_client: unknown _state in idle()");
		break;
	}

	if (result != _map_download_result_in_progress)
	{
		close(result);
	}
}

long c_map_download_client::get_progress() const
{
	if (m_state == _state_none)
	{
		return k_map_download_complete_progress;
	}

	if (m_state <= _state_read_write_blocks)
	{
		if (m_header.file_size == 0)
		{
			return 0;
		}

		return (long)((unsigned __int64)m_bytes_written * k_map_download_import_progress / m_header.file_size);
	}

	match_assert(THIS_FILE, 959, m_state == _state_map_import);

	return k_map_download_import_progress;
}

e_map_download_result c_map_download_client::connect()
{
	e_map_download_result result = _map_download_result_in_progress;
	c_network_session *session;

	if (network_life_cycle_in_session(&session) && session->established())
	{
		s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);
		long leader_peer_index;
		long key_slot;
		long key_platform;
		transport_address address;

		match_assert(THIS_FILE, 1013, membership);

		bool leader_known = network_squad_session_get_membership(NULL, NULL, NULL, &leader_peer_index, NULL, NULL, NULL, NULL, NULL);
		s_transport_secure_address const *leader_address = &membership->peers[leader_peer_index].secure_address;

		if (leader_known &&
			session->get_secure_key(NULL, NULL, &key_slot, &key_platform) &&
			transport_secure_address_decode(key_slot, key_platform, leader_address, k_network_port_map_download, &address))
		{
			if (!m_stream->open_client_side(&address))
			{
				error(_error_silent, "c_map_download_client: could not open connection to server");
				result = _map_download_result_connection_lost;
			}
			else
			{
				m_state = _state_wait_for_connection;
			}
		}
		else
		{
			error(_error_silent, "c_map_download_client: could not find host's secure address");
			result = _map_download_result_connection_lost;
		}
	}

	return result;
}

e_map_download_result c_map_download_client::wait_for_connection()
{
	e_map_download_result result = _map_download_result_in_progress;
	c_network_stream::e_result stream_result = m_stream->ready_for_io();

	switch (stream_result)
	{
	case c_network_stream::_result_pending:
		break;

	case c_network_stream::_result_complete:
		NETWORK_EVENT(_network_event_level_message, ("c_map_download_client: succesfully connected to server"));
		result = read(&m_header, s_map_download_header::get_fixed_size());
		if (can_continue(result))
		{
			m_state = _state_read_header;
		}
		break;

	default:
		error(_error_silent, "c_map_download_client: got error %d back waiting for connect to server", stream_result);
		result = _map_download_result_internal_error;
		break;
	}

	return result;
}

e_map_download_result c_map_download_client::begin_reading_header()
{
	e_map_download_result result = read(&m_header, (word)s_map_download_header::get_fixed_size());

	if (can_continue(result))
	{
		m_state = _state_read_header;
	}

	return result;
}

e_map_download_result c_map_download_client::read_header()
{
	e_map_download_result result = _map_download_result_in_progress;

	if (!m_network_io_complete)
	{
		result = handle_stream_result(m_stream->poll_io(c_network_stream::_operation_read));
	}

	if (can_continue(result) && m_network_io_complete)
	{
		if (m_header.map_name_length != 0 && m_header.map_name_length >= NUMBEROF(m_header.map_name))
		{
			error(_error_silent, "c_map_download_client: validation: got back map name that is too long");
			result = _map_download_result_connection_lost;
		}
		else
		{
			result = read(m_header.map_name, m_header.map_name_length * sizeof(wchar_t));
			m_state = _state_read_map_name;
		}
	}

	return result;
}

e_map_download_result c_map_download_client::read_map_name()
{
	e_map_download_result result = _map_download_result_in_progress;
	long path_length = 0;

	if (!m_network_io_complete)
	{
		result = handle_stream_result(m_stream->poll_io(c_network_stream::_operation_read));
	}

	if (can_continue(result) && m_network_io_complete)
	{
		m_header.map_name[m_header.map_name_length] = L'\0';

		if (!pc_file_system_get_path(_file_type_maps, L"", m_map_path, true))
		{
			error(_error_silent, "c_map_download_client: filesys failed to give us a place to put the map");
			result = _map_download_result_path_error;
		}

		if (can_continue(result))
		{
			path_length = wcslen(m_map_path);
			if (path_length == 0)
			{
				error(_error_silent, "c_map_download_client: received zero-length map path");
				result = _map_download_result_path_error;
			}
		}

		if (can_continue(result) && m_map_path[path_length - 1] != L'\\')
		{
			if (wcscat_s(m_map_path, NUMBEROF(m_map_path), L"\\") != 0)
			{
				error(_error_silent, "c_map_download_client: string too long building map name");
				result = _map_download_result_path_error;
			}
		}

		if (can_continue(result))
		{
			if (wcscat_s(m_map_path, NUMBEROF(m_map_path), m_header.map_name) != 0)
			{
				error(_error_silent, "c_map_download_client: string too long building map name");
				result = _map_download_result_path_error;
			}
		}

		if (can_continue(result))
		{
			m_map_file.handle = CreateFileW(
				m_map_path,
				GENERIC_WRITE,
				0,
				NULL,
				TEST_FLAG(m_flags, _map_download_overwrite_bit) ? CREATE_ALWAYS : CREATE_NEW,
				FILE_FLAG_SEQUENTIAL_SCAN,
				NULL);
			if (m_map_file.handle == INVALID_HANDLE_VALUE)
			{
				if (GetLastError() == ERROR_FILE_EXISTS)
				{
					error(_error_silent, "c_map_download_client: map file already exists on client machine (different version?)");
					result = _map_download_result_file_exists;
				}
				else
				{
					error(_error_silent, "c_map_download_client: error %d trying to CreateFile on the map", GetLastError());
					result = _map_download_result_file_error;
				}
			}
		}

		if (can_continue(result))
		{
			m_map_file_created = true;
			if (async_set_file_size(m_map_file, m_header.file_size, _async_category_background_copy, _async_priority_important_non_blocking, &m_async_success, &m_async_done) == NONE)
			{
				error(_error_silent, "c_map_download_client: couldn't kick off async set file size");
				result = _map_download_result_file_error;
			}
		}

		if (can_continue(result))
		{
			m_state = _state_set_file_size;
		}
	}

	return result;
}

e_map_download_result c_map_download_client::set_file_size()
{
	e_map_download_result result = _map_download_result_in_progress;

	if (m_async_done)
	{
		if (m_async_success)
		{
			if (SetFilePointer(m_map_file.handle, 0, NULL, FILE_BEGIN) != 0)
			{
				error(_error_silent, "c_map_download_client: couldn't seek back to the beginning of the map");
				result = _map_download_result_file_error;
			}
			else
			{
				m_thread_result = _map_download_result_in_progress;
				m_thread = CreateThread(NULL, 0, read_write_thread, this, 0, NULL);
				if (m_thread == NULL)
				{
					result = _map_download_result_internal_error;
				}
				else
				{
					m_state = _state_read_write_blocks;
				}
			}
		}
		else
		{
			result = _map_download_result_file_error;
		}
	}

	return result;
}

e_map_download_result c_map_download_client::read_write_blocks()
{
	e_map_download_result result = m_thread_result;

	if (result != _map_download_result_in_progress)
	{
		NETWORK_EVENT(_network_event_level_message, ("c_map_download_client::read_write_blocks: thread reported reason %u", result));

		CloseHandle(m_thread);
		m_thread = NULL;

		if (result == _map_download_result_success)
		{
			result = begin_import();
		}
	}

	return result;
}

e_map_download_result c_map_download_client::begin_import()
{
	CloseHandle(m_map_file.handle);
	m_map_file.handle = INVALID_HANDLE_VALUE;

	e_map_download_result result = map_import_begin(m_map_path, _async_category_background_copy, _async_priority_important_non_blocking, &m_async_success, &m_async_done);

	if (can_continue(result))
	{
		m_state = _state_map_import;
	}

	return result;
}

e_map_download_result c_map_download_client::import()
{
	e_map_download_result result = _map_download_result_in_progress;

	if (m_async_done)
	{
		result = m_async_success ? _map_download_result_success : _map_download_result_map_invalid;
	}

	return result;
}

e_map_download_result c_map_download_client::read(void *buffer, long size)
{
	m_network_io_complete = false;

	return handle_stream_result(m_stream->start_io(c_network_stream::_operation_read, buffer, size));
}

e_map_download_result c_map_download_client::handle_stream_result(c_network_stream::e_result stream_result)
{
	e_map_download_result result = _map_download_result_in_progress;

	switch (stream_result)
	{
	case c_network_stream::_result_pending:
		break;

	case c_network_stream::_result_complete:
		m_network_io_complete = true;
		break;

	default:
		error(_error_silent, "c_map_download_client: unexpected return code %d from network stream", stream_result);
		result = _map_download_result_connection_lost;
		break;
	}

	return result;
}

long c_map_download_client::get_next_read_size() const
{
	return MIN(m_bytes_left, k_map_download_block_size);
}

unsigned long __stdcall c_map_download_client::read_write_thread(void *client)
{
	((c_map_download_client *)client)->read_write_loop();

	return 0;
}

/* One buffer is filled from the network while the other one is written to the file. */
void c_map_download_client::read_write_loop()
{
	m_read_buffer = 0;
	m_bytes_written = 0;
	m_bytes_in_buffer[1] = 0;
	m_bytes_in_buffer[0] = 0;
	m_bytes_left = m_header.file_size;

	m_read_size = get_next_read_size();
	match_assert(THIS_FILE, 1492, m_read_size);
	m_thread_result = read(m_buffers[m_read_buffer], m_read_size);
	m_bytes_left -= m_read_size;

	while (can_continue(m_thread_result))
	{
		if (!m_network_io_complete)
		{
			m_thread_result = handle_stream_result(m_stream->poll_io(c_network_stream::_operation_read));
		}

		if (can_continue(m_thread_result) && m_async_done && m_network_io_complete)
		{
			if (m_read_size != 0)
			{
				m_bytes_in_buffer[m_read_buffer] = m_read_size;
			}

			if (m_bytes_in_buffer[0] == 0 && m_bytes_in_buffer[1] == 0)
			{
				unsigned long seconds = (GetTickCount() - m_start_time) / 1000;

				NETWORK_EVENT(_network_event_level_message, ("c_map_download_client: download took %u seconds", seconds));
				m_stream->close();
				m_thread_result = _map_download_result_success;
				break;
			}

			if (m_bytes_in_buffer[1 - m_read_buffer] != m_async_bytes_written)
			{
				match_vassert(THIS_FILE, 1534, false, "c_map_download_client: network read returned us wrong byte count");
				m_thread_result = _map_download_result_internal_error;
			}

			if (can_continue(m_thread_result))
			{
				m_bytes_written += m_async_bytes_written;
				m_bytes_in_buffer[1 - m_read_buffer] = 0;
				m_read_buffer = 1 - m_read_buffer;

				m_read_size = get_next_read_size();
				if (m_read_size != 0)
				{
					m_thread_result = read(m_buffers[m_read_buffer], m_read_size);
					m_bytes_left -= m_read_size;
					NETWORK_EVENT(_network_event_level_message, ("c_map_download_client: bytes left to read %u", m_bytes_left));

					unsigned long milliseconds = GetTickCount() - m_start_time;
					unsigned long bytes_read = m_header.file_size - m_bytes_left;
					real average = (real)bytes_read / (real)milliseconds;
					average = average * 60.0 * 1000.0 / (1024.0 * 1024.0);
					NETWORK_EVENT(_network_event_level_message, ("c_map_download_client: averaging %f meg/min", average));
				}
			}

			if (can_continue(m_thread_result) && m_bytes_in_buffer[1 - m_read_buffer] != 0)
			{
				s_file_handle file = m_map_file;
				if (async_write_position(
					file,
					m_buffers[1 - m_read_buffer],
					m_bytes_in_buffer[1 - m_read_buffer],
					m_bytes_written,
					_async_category_background_copy,
					_async_priority_important_non_blocking,
					&m_async_bytes_written,
					&m_async_done) == NONE)
				{
					error(_error_silent, "c_map_download_client: failed to kick off async write");
					m_thread_result = _map_download_result_file_error;
				}
			}
		}
	}
}

/* ---------- private code: the import */

static e_async_completion map_import_callback(s_async_task *async_task)
{
	s_map_import_task *task = (s_map_import_task *)async_task;
	wchar_t const *map_name = wcsrchr(task->map_path, L'\\');

	if (map_name == NULL)
	{
		match_vassert(THIS_FILE, 1381, false, "c_map_download_client: expecting fully qualified path for map");
		map_name = task->map_path;
	}
	else
	{
		map_name++;
	}

	map_descriptor map = { 0 };
	ustrnzcpy(map.name, map_name, NUMBEROF(map.name));
	ustrnzcpy(map.file_path, task->map_path, NUMBEROF(map.file_path));

	*task->success = validate_map_file(&map);
	if (!*task->success)
	{
		error(_error_silent, "c_map_download_client: map failed validation");
	}

	*task->success = *task->success && g_map_manager.replace_map(&map);
	if (!*task->success)
	{
		error(_error_silent, "c_map_download_client: failed to import map");
	}

	return _async_completion_done;
}

static e_map_download_result map_import_begin(
	wchar_t const *map_path,
	e_async_category category,
	e_async_priority priority,
	bool volatile *success,
	bool volatile *done)
{
	s_map_import_task task;

	csmemset(&task, 0, sizeof(task));
	task.map_path = map_path;
	task.success = success;

	long task_index = async_task_add(priority, (s_async_task *)&task, category, map_import_callback, done);
	if (task_index == NONE)
	{
		error(_error_silent, "c_map_download_client: could not kick off async task to validate/import map");
	}

	return task_index == NONE ? _map_download_result_internal_error : _map_download_result_in_progress;
}
