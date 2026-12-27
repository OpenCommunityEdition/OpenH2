/*
NETWORK_STORAGE_ITEM.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cache/texture_cache.h"
#include "game/multiplayer_game_hopper_file.h"
#include "input/controllers.h"
#include "interface/user_interface_banned_players_file.h"
#include "memory/crc.h"
#include "memory/static_arrays.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/logic/storage/network_storage_queue.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_message_of_the_day.h"
#include "tag_files/files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\storage\\network_storage_item.cpp"

/* ---------- public code */

c_network_storage_item_interface::c_network_storage_item_interface()
{
	m_definition = NULL;
	m_state_flags = 0;
	m_type = _network_storage_item_invalid_type;
	m_current_action = 0;
	m_last_action = 0;
	m_last_result = 0;
	m_controller_index = k_no_controller;
	m_queue_id = NONE;
	m_buffer = NULL;
	m_buffer_size = 0;
	m_temp_buffer_size = 0;
	m_temp_buffer_download_size = 0;
	m_temp_buffer_extra_size = 0;
	m_simulation_type = _network_storage_item_simulation_none;
	csmemset(&m_source_xuid, 0, sizeof(s_xuid));
	m_source_xuid.user_flags = 0;
	m_source_xuid.userid = 0xFFFFFFFFFFFFFFFF;
}

c_network_storage_item_interface::c_network_storage_item_interface(
	e_network_storage_item_type type,
	s_network_storage_item_definition *definition,
	s_network_storage_file_header *buffer,
	unsigned long buffer_size)
{
	m_definition = NULL;
	m_state_flags = 0;
	m_type = _network_storage_item_invalid_type;
	m_current_action = 0;
	m_last_action = 0;
	m_last_result = 0;
	m_controller_index = k_no_controller;
	m_queue_id = NONE;
	m_buffer = NULL;
	m_buffer_size = 0;
	m_temp_buffer_size = 0;
	m_temp_buffer_download_size = 0;
	m_temp_buffer_extra_size = 0;
	m_simulation_type = _network_storage_item_simulation_none;
	csmemset(&m_source_xuid, 0, sizeof(s_xuid));
	m_source_xuid.userid = 0xFFFFFFFFFFFFFFFF;
	m_source_xuid.user_flags = 0;

	initialize(type, definition, buffer, buffer_size);
	SET_BIT(m_state_flags, _network_storage_item_state_static, true);
}

c_network_storage_item_interface::c_network_storage_item_interface(
	s_network_storage_item_definition *definition,
	unsigned long download_size,
	unsigned long extra_size)
{
	m_definition = NULL;
	m_state_flags = 0;
	m_type = _network_storage_item_invalid_type;
	m_current_action = 0;
	m_last_action = 0;
	m_last_result = 0;
	m_controller_index = k_no_controller;
	m_queue_id = NONE;
	m_buffer = NULL;
	m_buffer_size = 0;
	m_temp_buffer_size = 0;
	m_temp_buffer_download_size = 0;
	m_temp_buffer_extra_size = 0;
	m_simulation_type = _network_storage_item_simulation_none;
	csmemset(&m_source_xuid, 0, sizeof(s_xuid));
	m_source_xuid.userid = 0xFFFFFFFFFFFFFFFF;
	m_source_xuid.user_flags = 0;

	initialize_with_temp_buffer_use(definition, download_size, extra_size);
	SET_BIT(m_state_flags, _network_storage_item_state_static, true);
}

c_network_storage_item_interface::~c_network_storage_item_interface()
{
	match_assert(THIS_FILE, 102, TEST_BIT(m_state_flags, _network_storage_item_state_static) || m_type == _network_storage_item_invalid_type);
}

void c_network_storage_item_interface::initialize_with_temp_buffer_use(
	s_network_storage_item_definition *definition,
	unsigned long download_size,
	unsigned long extra_size)
{
	initialize(_network_storage_item_temp_buffer, definition, NULL, 0);
	set_temp_buffer_size(download_size, extra_size);
}

void c_network_storage_item_interface::initialize(
	e_network_storage_item_type type,
	s_network_storage_item_definition *definition,
	s_network_storage_file_header *buffer,
	unsigned long buffer_size)
{
	match_assert(THIS_FILE, 120, m_type == _network_storage_item_invalid_type);
	match_assert(THIS_FILE, 121, type != _network_storage_item_invalid_type);
	match_assert(THIS_FILE, 122, definition != NULL);
	match_assert(THIS_FILE, 123, definition->online_filename != NULL);

	if (type == _network_storage_item_package_file)
	{
		match_assert(THIS_FILE, 128, definition->local_directory != NULL);
		match_assert(THIS_FILE, 129, buffer == NULL);
		match_assert(THIS_FILE, 130, buffer_size == 0);
	}
	else
	{
		match_assert(THIS_FILE, 134, definition->local_directory == NULL);
		match_assert(THIS_FILE, 135, type==_network_storage_item_temp_buffer || buffer != NULL);
		match_assert(THIS_FILE, 136, type==_network_storage_item_temp_buffer || buffer_size > sizeof(s_network_storage_file_header));
	}

	m_definition = definition;
	m_state_flags = 0;
	m_type = (short)type;
	m_current_action = 0;
	m_last_action = 0;
	m_last_result = 0;
	m_controller_index = k_no_controller;
	m_queue_id = NONE;
	m_buffer = buffer;
	m_buffer_size = buffer_size;
	m_temp_buffer_size = 0;
	m_temp_buffer_download_size = 0;
	m_temp_buffer_extra_size = 0;
	csmemset(&m_source_xuid, 0, sizeof(s_xuid));
	m_source_xuid.userid = 0xFFFFFFFFFFFFFFFF;
	m_source_xuid.user_flags = 0;
}

void c_network_storage_item_interface::dispose()
{
	match_assert(THIS_FILE, 160, valid());

	abort_online_task();

	m_definition = NULL;
	m_state_flags = 0;
	m_type = _network_storage_item_invalid_type;
	m_current_action = 0;
	m_last_action = 0;
	m_last_result = 0;
	m_controller_index = k_no_controller;
	m_queue_id = NONE;
	m_buffer = NULL;
	m_buffer_size = 0;
	m_temp_buffer_size = 0;
	m_temp_buffer_download_size = 0;
	m_temp_buffer_extra_size = 0;
	csmemset(&m_source_xuid, 0, sizeof(s_xuid));
	m_source_xuid.userid = 0xFFFFFFFFFFFFFFFF;
	m_source_xuid.user_flags = 0;
}

void c_network_storage_item_interface::set_temp_buffer_size(unsigned long download_size, unsigned long extra_size)
{
	match_assert(THIS_FILE, 189, valid());
	match_assert(THIS_FILE, 190, m_type == _network_storage_item_temp_buffer);
	match_assert(THIS_FILE, 191, m_buffer == NULL);
	match_assert(THIS_FILE, 192, download_size>=sizeof(s_network_storage_file_header));

	m_temp_buffer_size = download_size + extra_size;
	m_temp_buffer_download_size = download_size;
	m_temp_buffer_extra_size = extra_size;
}

bool c_network_storage_item_interface::allocate_temp_buffer(s_network_storage_file_header **buffer, unsigned long *buffer_size)
{
	match_assert(THIS_FILE, 201, valid());
	match_assert(THIS_FILE, 202, m_type == _network_storage_item_temp_buffer);

	bool result = false;

	if (m_temp_buffer_size >= sizeof(s_network_storage_file_header) && m_buffer == NULL)
	{
		m_buffer = (s_network_storage_file_header *)texture_cache_malloc(
			m_temp_buffer_size,
			_texture_cache_allocation_most_reliable,
			THIS_FILE,
			210,
			this,
			NULL,
			release_texture_cache_memory);

		if (m_buffer != NULL)
		{
			match_assert(THIS_FILE, 214, m_temp_buffer_download_size<=m_temp_buffer_size);
			match_assert(THIS_FILE, 215, m_temp_buffer_download_size>=sizeof(s_network_storage_file_header));

			m_buffer_size = m_temp_buffer_download_size;
			result = true;

			if (buffer != NULL)
			{
				*buffer = m_buffer;
			}
			if (buffer_size != NULL)
			{
				*buffer_size = m_temp_buffer_size;
			}
		}
	}

	return result;
}

bool c_network_storage_item_interface::get_temp_buffer(s_network_storage_file_header **buffer, unsigned long *buffer_size) const
{
	match_assert(THIS_FILE, 239, valid());
	match_assert(THIS_FILE, 240, m_type == _network_storage_item_temp_buffer);

	bool result = false;

	if (m_buffer != NULL)
	{
		if (buffer != NULL)
		{
			*buffer = m_buffer;
		}
		if (buffer_size != NULL)
		{
			*buffer_size = m_temp_buffer_size;
		}

		result = true;
	}

	return result;
}

void c_network_storage_item_interface::dispose_temp_buffer()
{
	match_assert(THIS_FILE, 262, valid());
	match_assert(THIS_FILE, 263, m_type == _network_storage_item_temp_buffer);

	if (m_buffer != NULL)
	{
		texture_cache_free(m_buffer, THIS_FILE, 267);
		m_buffer = NULL;
		m_buffer_size = 0;
	}
}

void c_network_storage_item_interface::abort_online_task()
{
	if (valid() && m_queue_id != NONE)
	{
		network_storage_queue_stop_task(m_queue_id);
	}
}

bool c_network_storage_item_interface::valid() const
{
	return m_type != _network_storage_item_invalid_type;
}

bool c_network_storage_item_interface::ready() const
{
	return valid() && TEST_BIT(m_state_flags, _network_storage_item_state_ready_bit);
}

void c_network_storage_item_interface::clear_ready_flag()
{
	SET_BIT(m_state_flags, _network_storage_item_state_ready_bit, false);
}

bool c_network_storage_item_interface::locked() const
{
	return m_current_action != _network_storage_item_idle || !valid();
}

bool c_network_storage_item_interface::using_default_data() const
{
	return ready() && TEST_BIT(m_state_flags, _network_storage_item_state_default_bit);
}

bool c_network_storage_item_interface::download_in_progress() const
{
	match_assert(THIS_FILE, 308, valid());
	return m_current_action == _network_storage_item_downloading;
}

bool c_network_storage_item_interface::upload_in_progress() const
{
	match_assert(THIS_FILE, 314, valid());
	return m_current_action == _network_storage_item_uploading;
}

s_network_storage_item_definition const *c_network_storage_item_interface::get_definition() const
{
	match_assert(THIS_FILE, 320, valid());
	return m_definition;
}

word c_network_storage_item_interface::get_state_flags() const
{
	match_assert(THIS_FILE, 326, valid());
	return m_state_flags;
}

short c_network_storage_item_interface::get_type() const
{
	match_assert(THIS_FILE, 332, valid());
	return m_type;
}

word c_network_storage_item_interface::get_online_action_flags() const
{
	match_assert(THIS_FILE, 338, valid());
	return m_online_action_flags;
}

short c_network_storage_item_interface::get_current_action() const
{
	match_assert(THIS_FILE, 344, valid());
	return m_current_action;
}

short c_network_storage_item_interface::get_last_action() const
{
	match_assert(THIS_FILE, 350, valid());
	return m_last_action;
}

short c_network_storage_item_interface::get_last_result() const
{
	match_assert(THIS_FILE, 356, valid());
	return m_last_result;
}

e_controller_index c_network_storage_item_interface::get_controller_index() const
{
	match_assert(THIS_FILE, 362, valid());
	return m_controller_index;
}

s_xuid c_network_storage_item_interface::get_source_xuid() const
{
	match_assert(THIS_FILE, 368, valid());
	return m_source_xuid;
}

long c_network_storage_item_interface::get_queue_id() const
{
	match_assert(THIS_FILE, 374, valid());
	return m_queue_id;
}

long c_network_storage_item_interface::get_simulation_type() const
{
	return m_simulation_type;
}

void c_network_storage_item_interface::set_simulation_type(long simulation_type)
{
	match_assert(THIS_FILE, 386, simulation_type >= _network_storage_item_simulation_none && simulation_type < k_network_storage_item_simulation_count);
	m_simulation_type = simulation_type;
}

long c_network_storage_item_interface::get_online_task_status() const
{
	match_assert(THIS_FILE, 396, valid());

	long online_task_status = 0;

	if (m_queue_id != NONE)
	{
		online_task_status = network_storage_queue_get_item_status(m_queue_id);
	}

	return online_task_status;
}

bool c_network_storage_item_interface::get_online_progress_ratio(real *progress_ratio) const
{
	match_assert(THIS_FILE, 410, valid());
	match_assert(THIS_FILE, 411, progress_ratio);

	bool result = false;

	if (m_queue_id != NONE)
	{
		result = network_storage_queue_get_item_progress(m_queue_id, progress_ratio);
	}

	return result;
}

bool c_network_storage_item_interface::begin_download(e_controller_index controller_index, s_xuid source_xuid, long online_action_flags)
{
	bool success = false;

	match_assert(THIS_FILE, 431, valid());
	match_assert(THIS_FILE, 432, controller_index>=0);
	match_assert(THIS_FILE, 433, controller_index<k_number_of_controllers);

	if (get_current_action() == _network_storage_item_idle)
	{
		match_assert(THIS_FILE, 439, m_queue_id == NONE);

		m_controller_index = controller_index;
		m_source_xuid = source_xuid;
		m_online_action_flags = (word)online_action_flags;

		if (fake_successful_download_using_local_file())
		{
			success = true;
		}
		else if (ready() && !TEST_BIT(m_state_flags, _network_storage_item_state_default_bit))
		{
			success = true;
			NETWORK_EVENT(_network_event_level_error, ("logic:storage: '%S' skipping redundant download request", m_definition->online_filename));
		}
		else
		{
			m_queue_id = network_storage_queue_download_item(this, m_buffer, m_buffer_size);
			if (m_queue_id != NONE)
			{
				m_current_action = _network_storage_item_downloading;
				if (m_type != _network_storage_item_temp_buffer)
				{
					SET_BIT(m_state_flags, _network_storage_item_state_ready_bit, false);
					NETWORK_EVENT(_network_event_level_message, ("logic:storage: '%S' initiated download to persistent buffer", m_definition->online_filename));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("logic:storage: '%S' initiated download to temporary buffer", m_definition->online_filename));
				}
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:storage: '%S' failed to initiate download", m_definition->online_filename));
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("logic:storage: '%S' tried to initiate download while state %d was not idle", m_definition->online_filename, get_current_action()));
	}

	return success;
}

bool c_network_storage_item_interface::begin_upload(e_controller_index controller_index, s_xuid source_xuid, long online_action_flags)
{
	bool success = false;

	match_assert(THIS_FILE, 502, valid());
	match_assert(THIS_FILE, 503, controller_index>=0);
	match_assert(THIS_FILE, 504, controller_index<k_number_of_controllers);

	if (get_current_action() == _network_storage_item_idle)
	{
		match_assert(THIS_FILE, 510, m_queue_id == NONE);

		m_controller_index = controller_index;
		m_source_xuid = source_xuid;
		m_online_action_flags = (word)online_action_flags;

		m_queue_id = network_storage_queue_upload_item(this, m_buffer, m_buffer_size);
		if (m_queue_id != NONE)
		{
			m_current_action = _network_storage_item_uploading;
			NETWORK_EVENT(_network_event_level_message, ("logic:storage: '%S' initiated upload", m_definition->online_filename));
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:storage: '%S' failed to initiate upload", m_definition->online_filename));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("logic:storage: '%S' tried to initiate upload while state %d was not idle", m_definition->online_filename, get_current_action()));
	}

	return success;
}

void c_network_storage_item_interface::notify_task_completed(e_network_storage_queue_task_result result)
{
	static long x_download_warning_count = 0;

	match_assert(THIS_FILE, 543, valid());
	match_assert(THIS_FILE, 545, m_current_action != _network_storage_item_idle);

	bool success = false;
	if (m_simulation_type == _network_storage_item_simulation_fail)
	{
		SET_BIT(m_online_action_flags, _network_storage_transmission_no_auto_rety_bit, true);
		result = _network_storage_queue_task_result_communication_failed;
	}

	m_last_action = m_current_action;
	m_last_result = (short)result;
	m_current_action = _network_storage_item_idle;
	m_queue_id = NONE;

	unsigned long previous_flags = m_state_flags;

	if (result == _network_storage_queue_task_result_success)
	{
		success = true;
		if (m_last_action == _network_storage_item_uploading)
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:storage: '%S' upload success", m_definition->online_filename));
			SET_BIT(m_state_flags, _network_storage_item_state_modified_bit, false);
			SET_BIT(m_state_flags, _network_storage_item_state_no_file_bit, false);
		}
		else if (m_last_action == _network_storage_item_downloading)
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:storage: '%S' download success", m_definition->online_filename));
			SET_BIT(m_state_flags, _network_storage_item_state_default_bit, false);
			SET_BIT(m_state_flags, _network_storage_item_state_no_file_bit, false);
			SET_BIT(m_state_flags, _network_storage_item_state_modified_bit, false);
			SET_BIT(m_state_flags, _network_storage_item_state_ready_bit, true);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:storage: '%S' unknown success result in state %d", m_definition->online_filename, m_last_action));
		}
	}
	else
	{
		if (m_last_action == _network_storage_item_downloading && result == _network_storage_queue_task_result_file_not_found)
		{
			NETWORK_EVENT(_network_event_level_warning, ("logic:storage: '%S' download file not found", m_definition->online_filename));
			SET_BIT(m_state_flags, _network_storage_item_state_no_file_bit, true);
		}
		if (result == _network_storage_queue_task_result_communication_failed &&
			!TEST_BIT(m_online_action_flags, _network_storage_transmission_no_auto_rety_bit))
		{
			if (m_last_action == _network_storage_item_downloading)
			{
				NETWORK_EVENT(_network_event_level_warning, ("logic:storage: '%S' download communication failed, retrying", m_definition->online_filename));
				begin_download(m_controller_index, m_source_xuid, m_online_action_flags);
			}
			else if (m_last_action == _network_storage_item_uploading)
			{
				NETWORK_EVENT(_network_event_level_warning, ("logic:storage: '%S' upload communication failed, retrying", m_definition->online_filename));
				begin_upload(m_controller_index, m_source_xuid, m_online_action_flags);
			}
		}
	}

	if (m_definition != NULL)
	{
		previous_flags |= m_state_flags & FLAG(_network_storage_item_state_no_file_bit);
		if (m_last_action == _network_storage_item_uploading)
		{
			if (m_definition->upload_completed_func != NULL && !m_definition->upload_completed_func(this))
			{
				m_state_flags = (word)previous_flags;
				success = false;
			}
		}
		else if (m_last_action == _network_storage_item_downloading)
		{
			if (m_definition->download_completed_func != NULL && !m_definition->download_completed_func(this))
			{
				m_state_flags = (word)previous_flags;
				success = false;
			}
		}
	}

	if (!success && !TEST_BIT(m_online_action_flags, _network_storage_transmission_no_defaults_on_download_error_bit))
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:storage: '%S' failure, attempting reverting to default data", m_definition->online_filename));

		if (!use_default_data_proc())
		{
			if (m_last_action == _network_storage_item_downloading)
			{
				if (x_download_warning_count++ < 5)
				{
					NETWORK_EVENT(_network_event_level_warning, ("logic:storage: '%S' failed building defaults, retrying", m_definition->online_filename));
				}
				begin_download(m_controller_index, m_source_xuid, m_online_action_flags);
			}
			else if (m_last_action == _network_storage_item_uploading)
			{
				if (x_download_warning_count++ < 5)
				{
					NETWORK_EVENT(_network_event_level_warning, ("logic:storage: '%S' failed building defaults, retrying", m_definition->online_filename));
				}
				begin_upload(m_controller_index, m_source_xuid, m_online_action_flags);
			}
			else
			{
				/* an original bug: this compares the counter with itself, not with 5 as above, so the error is never reported */
				if (x_download_warning_count++ < x_download_warning_count)
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:storage: '%S' failed building defaults, last action in bad state %d", m_definition->online_filename, m_last_action));
				}
			}
		}
	}
}

bool c_network_storage_item_interface::use_default_data_proc()
{
	match_assert(THIS_FILE, 706, valid());

	bool result = false;

	if (m_definition != NULL && m_definition->default_data_func != NULL)
	{
		result = m_definition->default_data_func(this);
		SET_BIT(m_state_flags, _network_storage_item_state_ready_bit, result);
		SET_BIT(m_state_flags, _network_storage_item_state_default_bit, result);
	}

	return result;
}

e_network_storage_queue_task_result c_network_storage_item_interface::validate_buffer_contents(
	s_network_storage_file_header const *buffer,
	unsigned long buffer_size)
{
	match_assert(THIS_FILE, 729, valid());
	match_assert(THIS_FILE, 730, buffer);
	match_assert(THIS_FILE, 656, buffer_size>=0);

	e_network_storage_queue_task_result result_code = _network_storage_queue_task_result_success;
	unsigned long crc_result = 0;

	if (buffer_size < sizeof(s_network_storage_file_header))
	{
		NETWORK_EVENT(_network_event_level_warning, ("logic:storage: %S validation failed: header is missing (file size %d < header size %d)", m_definition->online_filename, buffer_size, sizeof(s_network_storage_file_header)));
		result_code = _network_storage_queue_task_result_header_invalid;
	}
	else if (buffer->network_storage_total_size != buffer_size)
	{
		NETWORK_EVENT(_network_event_level_warning, ("logic:storage: %S validation failed: header invalid (header size %d != data size %d)", m_definition->online_filename, buffer->network_storage_total_size, buffer_size));
		result_code = _network_storage_queue_task_result_header_invalid;
	}
	else if (buffer->network_storage_total_size != m_buffer_size && m_type != _network_storage_item_temp_buffer)
	{
		NETWORK_EVENT(_network_event_level_warning, ("logic:storage: %S validation failed: size mismatch, size %d != expected size %d", m_definition->online_filename, buffer->network_storage_total_size, m_buffer_size));
		result_code = _network_storage_queue_task_result_buffer_size_mismatch;
	}
	else if (buffer->network_storage_total_size > m_buffer_size && m_type == _network_storage_item_temp_buffer)
	{
		NETWORK_EVENT(_network_event_level_warning, ("logic:storage: %S validation failed: size too great, size %d != maximum size %d", m_definition->online_filename, buffer->network_storage_total_size, m_buffer_size));
		result_code = _network_storage_queue_task_result_buffer_size_mismatch;
	}
	else if (buffer->network_storage_version_number < m_definition->current_version)
	{
		NETWORK_EVENT(_network_event_level_warning, ("logic:storage: %S validation failed: old version, %d < %d", m_definition->online_filename, buffer->network_storage_version_number, m_definition->current_version));
		result_code = _network_storage_queue_task_result_old_version;
	}
	else if (buffer->network_storage_version_number > m_definition->current_version)
	{
		NETWORK_EVENT(_network_event_level_warning, ("logic:storage: %S validation failed: unknown new version, %d > %d", m_definition->online_filename, buffer->network_storage_version_number, m_definition->current_version));
		result_code = _network_storage_queue_task_result_new_version;
	}
	else
	{
		crc_result = generate_checksum_for_network_storage_file(buffer, buffer_size);
		if (crc_result != buffer->network_storage_crc_value)
		{
			NETWORK_EVENT(_network_event_level_warning, ("logic:storage: %S validation failed: crc failed, 0x%08X!=0x%08X", m_definition->online_filename, crc_result, buffer->network_storage_crc_value));
			result_code = _network_storage_queue_task_result_crc_failed;
		}
	}

	if (result_code == _network_storage_queue_task_result_success)
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:storage: '%S' validation success, size %d version %d crc 0x%08X", m_definition->online_filename, buffer->network_storage_total_size, buffer->network_storage_version_number, crc_result));
	}

	return result_code;
}

unsigned long c_network_storage_item_interface::get_total_maximum_size() const
{
	match_assert(THIS_FILE, 803, valid());
	match_assert(THIS_FILE, 804, m_buffer);
	match_assert(THIS_FILE, 805, m_buffer_size>sizeof(s_network_storage_file_header));

	return m_buffer_size;
}

unsigned long c_network_storage_item_interface::get_total_size() const
{
	match_assert(THIS_FILE, 813, valid());
	match_assert(THIS_FILE, 814, ready());
	match_assert(THIS_FILE, 815, m_buffer);
	match_assert(THIS_FILE, 816, m_buffer->network_storage_total_size>=sizeof(s_network_storage_file_header));
	match_assert(THIS_FILE, 817, m_buffer->network_storage_total_size<=get_total_maximum_size());

	return m_buffer->network_storage_total_size;
}

unsigned long c_network_storage_item_interface::get_payload_maximum_size() const
{
	match_assert(THIS_FILE, 825, valid());
	match_assert(THIS_FILE, 826, m_buffer);
	match_assert(THIS_FILE, 827, m_buffer_size>sizeof(s_network_storage_file_header));

	return m_buffer_size - sizeof(s_network_storage_file_header);
}

unsigned long c_network_storage_item_interface::get_payload_size() const
{
	match_assert(THIS_FILE, 835, valid());
	match_assert(THIS_FILE, 836, ready());
	match_assert(THIS_FILE, 837, m_buffer);
	match_assert(THIS_FILE, 838, m_buffer->network_storage_total_size>=sizeof(s_network_storage_file_header));
	match_assert(THIS_FILE, 839, m_buffer->network_storage_total_size<=get_total_maximum_size());

	return m_buffer->network_storage_total_size - sizeof(s_network_storage_file_header);
}

s_network_storage_file_header const *c_network_storage_item_interface::get_file_header() const
{
	match_assert(THIS_FILE, 846, valid());
	match_assert(THIS_FILE, 847, m_buffer);

	return m_buffer;
}

byte const *c_network_storage_item_interface::get_readonly_payload() const
{
	match_assert(THIS_FILE, 854, valid());

	byte const *result = NULL;

	if (m_buffer != NULL && m_buffer_size > sizeof(s_network_storage_file_header))
	{
		result = (byte const *)m_buffer + sizeof(s_network_storage_file_header);
	}

	return result;
}

byte *c_network_storage_item_interface::get_readwrite_payload()
{
	match_assert(THIS_FILE, 866, valid());

	byte *result = NULL;

	if (m_buffer != NULL && m_buffer_size > sizeof(s_network_storage_file_header) && !locked())
	{
		SET_BIT(m_state_flags, _network_storage_item_state_modified_bit, true);
		result = (byte *)m_buffer + sizeof(s_network_storage_file_header);
	}

	return result;
}

char const *c_network_storage_item_interface::get_local_package_directory() const
{
	match_assert(THIS_FILE, 885, valid());
	match_assert(THIS_FILE, 886, m_type == _network_storage_item_package_file);
	match_assert(THIS_FILE, 887, m_definition);
	match_assert(THIS_FILE, 888, m_definition->local_directory != NULL);

	return m_definition->local_directory;
}

unsigned long generate_checksum_for_network_storage_file(s_network_storage_file_header const *buffer, long buffer_size)
{
	match_assert(THIS_FILE, 921, buffer_size > sizeof(s_network_storage_file_header));
	match_assert(THIS_FILE, 922, buffer);

	long crc_byte_count = buffer_size - sizeof(buffer->network_storage_crc_value);
	byte const *crc_buffer = (byte const *)buffer;
	crc_buffer += sizeof(buffer->network_storage_crc_value);

	unsigned long crc_result = 0;
	crc_new(&crc_result);
	crc_checksum_buffer(&crc_result, crc_buffer, crc_byte_count);

	return crc_result;
}

bool create_network_storage_buffer_file(
	char const *file_path,
	unsigned long version_number,
	s_network_storage_file_header *file_contents,
	long file_size)
{
	match_assert(THIS_FILE, 943, file_size>0);
	match_assert(THIS_FILE, 944, file_contents);

	bool result = false;

	file_contents->network_storage_total_size = file_size;
	file_contents->network_storage_version_number = version_number;
	file_contents->network_storage_crc_value = generate_checksum_for_network_storage_file(file_contents, file_size);

	s_file_reference output_file;
	file_reference_create_from_path(&output_file, file_path, false);
	file_create_parent_directories_if_not_present(&output_file);
	if (file_create(&output_file))
	{
		unsigned long error_code;
		if (file_open(&output_file, FLAG(_permission_write_bit), &error_code))
		{
			result = file_write(&output_file, file_size, file_contents);
			if (!file_close(&output_file))
			{
				error(_error_silent, "unable to close file: %s", file_path);
			}
		}
		else
		{
			error(_error_silent, "unable to open file: %s", file_path);
		}
	}
	else
	{
		error(_error_silent, "unable to create file: %s", file_path);
	}

	return result;
}

void c_network_storage_item_interface::release_texture_cache_memory(void *block, void *user_data)
{
	c_network_storage_item_interface *storage_item = (c_network_storage_item_interface *)user_data;

	match_assert(THIS_FILE, 994, block!=NULL);
	match_assert(THIS_FILE, 995, user_data!=NULL);
	match_assert(THIS_FILE, 997, storage_item->valid());
	match_assert(THIS_FILE, 998, storage_item->m_buffer==block);

	storage_item->abort_online_task();
	storage_item->dispose_temp_buffer();
}

void c_network_storage_item_interface::fake_successful_download_settings()
{
	SET_BIT(m_state_flags, _network_storage_item_state_default_bit, false);
	SET_BIT(m_state_flags, _network_storage_item_state_no_file_bit, false);
	SET_BIT(m_state_flags, _network_storage_item_state_modified_bit, false);
	SET_BIT(m_state_flags, _network_storage_item_state_ready_bit, true);
}

void c_network_storage_item_interface::fake_successful_download_using_default_proc()
{
	match_assert(THIS_FILE, 1018, valid());
	match_assert(THIS_FILE, 1019, m_definition!=NULL);
	match_assert(THIS_FILE, 1020, m_definition->online_filename!=NULL);

	if (use_default_data_proc())
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:storage: using default data for '%S' file", m_definition->online_filename));
		fake_successful_download_settings();
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:storage: no default data available for '%S' file", m_definition->online_filename));
	}
}

bool c_network_storage_item_interface::fake_successful_download_using_local_file()
{
	match_assert(THIS_FILE, 1036, valid());

	bool result = false;
	long const k_max_local_filename = 64;
	char const *k_local_folder_name = "network_storage_files";

	if (m_definition != NULL)
	{
		if (m_type == _network_storage_item_temp_buffer)
		{
			allocate_temp_buffer(NULL, NULL);
		}

		if (m_buffer != NULL && m_buffer_size > 0)
		{
			if (m_definition->online_filename != NULL)
			{
				unsigned int string_length = ustrlen(m_definition->online_filename);
				if (string_length > 0 && string_length < k_max_local_filename)
				{
					char local_filename[k_max_local_filename];
					wchar_string_to_ascii_string(m_definition->online_filename, local_filename, k_max_local_filename);

					s_file_reference file_reference;
					file_reference_create(&file_reference, _file_reference_application_relative);
					file_reference_add_directory(&file_reference, k_local_folder_name);
					file_reference_set_name(&file_reference, local_filename);

					unsigned long error_code = 0;
					if (file_open(&file_reference, FLAG(_permission_read_bit) | FLAG(_file_open_silent_bit), &error_code))
					{
						bool file_inhaled = false;
						unsigned long file_size = 0;
						if (file_get_size(&file_reference, &file_size) && file_size <= m_buffer_size)
						{
							if (file_read(&file_reference, file_size, true, m_buffer))
							{
								file_inhaled = true;
							}
						}

						file_close(&file_reference);

						if (file_inhaled)
						{
							NETWORK_EVENT(_network_event_level_message, ("logic:storage: using local storage file '%s/%s' (%d bytes)", k_local_folder_name, local_filename, file_size));
							fake_successful_download_settings();

							e_network_storage_queue_task_result result_code = _network_storage_queue_task_result_success;
							result_code = validate_buffer_contents(m_buffer, file_size);
							m_current_action = _network_storage_item_downloading;
							notify_task_completed(result_code);
							result = true;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, ("logic:storage: failed to use local storage file '%s/%s' (%d bytes, buffer %d bytes)", k_local_folder_name, local_filename, file_size, m_buffer_size));
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_verbose, ("logic:storage: local storage file '%s/%s' does not exist", k_local_folder_name, local_filename));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:storage: bad unicode filename for local storage file '%s/%ls'", k_local_folder_name, m_definition->online_filename));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:storage: local storage file has no unicode filename"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:storage: failed to allocate temp buffer to use fake local storage file '%s/%ls'", k_local_folder_name, m_definition->online_filename));
		}

		if (m_type == _network_storage_item_temp_buffer)
		{
			abort_online_task();
			dispose_temp_buffer();
		}
	}

	return result;
}

void test_network_storage_simulate(char const *file, char const *type)
{
	c_static_string<64> file_name(file);
	c_static_string<64> simulation_name(type);
	long simulation_type = _network_storage_item_simulation_none;

	if (!simulation_name.is_equal("none"))
	{
		if (simulation_name.is_equal("download"))
		{
			simulation_type = _network_storage_item_simulation_download;
		}
		else if (simulation_name.is_equal("fail"))
		{
			simulation_type = _network_storage_item_simulation_fail;
		}
		else
		{
			error(_error_silent, "Unknown simulation type '%s'.  Valid types are: none, download and fail.", simulation_name.get_string());
		}
	}

	if (file_name.is_equal("hopper"))
	{
		multiplayer_game_hopper_file_set_simulation_type(simulation_type);
	}
	else if (file_name.is_equal("ban"))
	{
		user_interface_banned_players_set_simulation_type(simulation_type);
	}
	else if (file_name.is_equal("motd"))
	{
		message_of_the_day_set_simulation_type(simulation_type);
	}
	else if (file_name.is_equal("network"))
	{
		network_configuration_set_simulation_type(simulation_type);
	}
	else
	{
		error(_error_silent, "Unknown file type '%s'.  Valid types are hopper, ban, motd and network.", file_name.get_string());
	}
}
