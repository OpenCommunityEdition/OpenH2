#include "mcc/vista.h"

/*
NETWORK_STORAGE_ITEM.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cache/texture_cache.h"
#include "input/controllers.h"
#include "memory/crc.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/logic/storage/network_storage_queue.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_message_of_the_day.h"
#include "tag_files/files.h"
#include "text/unicode.h"

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\storage\\network_storage_item.cpp"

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
	csmemset(&m_source_xuid, 0, sizeof(m_source_xuid));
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
	csmemset(&m_source_xuid, 0, sizeof(m_source_xuid));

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
	csmemset(&m_source_xuid, 0, sizeof(m_source_xuid));

	initialize_with_temp_buffer_use(definition, download_size, extra_size);
	SET_BIT(m_state_flags, _network_storage_item_state_static, true);
}

c_network_storage_item_interface::~c_network_storage_item_interface()
{
	match_assert(THIS_FILE, 96, TEST_BIT(m_state_flags, _network_storage_item_state_static) || m_type == _network_storage_item_invalid_type);
}

void c_network_storage_item_interface::initialize_with_temp_buffer_use(
	s_network_storage_item_definition *definition,
	unsigned long download_size,
	unsigned long extra_size)
{
	initialize(_network_storage_item_temp_buffer, definition, NULL, 0);
	set_temp_buffer_size(download_size, extra_size);
}

void c_network_storage_item_interface::set_temp_buffer_size(
	unsigned long download_size,
	unsigned long extra_size)
{
	match_assert(THIS_FILE, 179, valid());
	match_assert(THIS_FILE, 180, m_type == _network_storage_item_temp_buffer);
	match_assert(THIS_FILE, 181, m_buffer == NULL);
	match_assert(THIS_FILE, 182, download_size>=sizeof(s_network_storage_file_header));

	m_temp_buffer_size = download_size + extra_size;
	m_temp_buffer_download_size = download_size;
	m_temp_buffer_extra_size = extra_size;
}

bool c_network_storage_item_interface::get_temp_buffer(s_network_storage_file_header **buffer, unsigned long *buffer_size)
{
	match_assert(THIS_FILE, 229, valid());
	match_assert(THIS_FILE, 230, m_type == _network_storage_item_temp_buffer);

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

__declspec(noinline) void c_network_storage_item_interface::dispose_temp_buffer()
{
	match_assert(THIS_FILE, 252, valid());
	match_assert(THIS_FILE, 253, m_type == _network_storage_item_temp_buffer);

	if (m_buffer != NULL)
	{
		texture_cache_free(m_buffer, THIS_FILE, 257);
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

bool c_network_storage_item_interface::locked() const
{
	return m_current_action != _network_storage_item_idle || !valid();
}

bool c_network_storage_item_interface::is_default() const
{
	return ready() && TEST_BIT(m_state_flags, _network_storage_item_state_default_bit);
}

bool c_network_storage_item_interface::download_in_progress() const
{
	match_assert(THIS_FILE, 298, valid());
	return m_current_action == _network_storage_item_downloading;
}

bool c_network_storage_item_interface::upload_in_progress() const
{
	match_assert(THIS_FILE, 304, valid());
	return m_current_action == _network_storage_item_uploading;
}

s_network_storage_item_definition const *c_network_storage_item_interface::get_definition() const
{
	match_assert(THIS_FILE, 310, valid());
	return m_definition;
}

word c_network_storage_item_interface::get_state_flags() const
{
	match_assert(THIS_FILE, 316, valid());
	return m_state_flags;
}

short c_network_storage_item_interface::get_type() const
{
	match_assert(THIS_FILE, 322, valid());
	return m_type;
}

word c_network_storage_item_interface::get_online_action_flags() const
{
	match_assert(THIS_FILE, 328, valid());
	return m_online_action_flags;
}

short c_network_storage_item_interface::get_current_action() const
{
	match_assert(THIS_FILE, 334, valid());
	return m_current_action;
}

short c_network_storage_item_interface::get_last_action() const
{
	match_assert(THIS_FILE, 340, valid());
	return m_last_action;
}

short c_network_storage_item_interface::get_last_result() const
{
	match_assert(THIS_FILE, 346, valid());
	return m_last_result;
}

e_controller_index c_network_storage_item_interface::get_controller_index() const
{
	match_assert(THIS_FILE, 352, valid());
	return m_controller_index;
}

s_xuid c_network_storage_item_interface::get_source_xuid() const
{
	match_assert(THIS_FILE, 358, valid());
	return m_source_xuid;
}

long c_network_storage_item_interface::get_queue_id() const
{
	match_assert(THIS_FILE, 364, valid());
	return m_queue_id;
}

void c_network_storage_item_interface::set_simulation_type(e_network_storage_item_simulation_type simulation_type)
{
	match_assert(THIS_FILE, 376, simulation_type >= _network_storage_item_simulation_none && simulation_type < k_network_storage_item_simulation_count);
	m_simulation_type = simulation_type;
}

long c_network_storage_item_interface::get_online_task_status() const
{
	match_assert(THIS_FILE, 386, valid());

	long online_task_status = 0;

	if (m_queue_id != NONE)
	{
		online_task_status = network_storage_queue_get_item_status(m_queue_id);
	}

	return online_task_status;
}

bool c_network_storage_item_interface::get_online_progress_ratio(real *progress_ratio) const
{
	match_assert(THIS_FILE, 400, valid());
	match_assert(THIS_FILE, 401, progress_ratio);

	bool result = false;

	if (m_queue_id != NONE)
	{
		result = network_storage_queue_get_item_progress(m_queue_id, progress_ratio);
	}

	return result;
}

bool c_network_storage_item_interface::use_default_data_proc()
{
	match_assert(THIS_FILE, 697, valid());

	bool result = false;

	if (m_definition != NULL && m_definition->default_data_func != NULL)
	{
		result = m_definition->default_data_func(this);
		SET_BIT(m_state_flags, _network_storage_item_state_ready_bit, result);
		SET_BIT(m_state_flags, _network_storage_item_state_default_bit, result);
	}

	return result;
}

unsigned long c_network_storage_item_interface::get_total_maximum_size() const
{
	match_assert(THIS_FILE, 794, valid());
	match_assert(THIS_FILE, 795, m_buffer);
	match_assert(THIS_FILE, 796, m_buffer_size>sizeof(s_network_storage_file_header));

	return m_buffer_size;
}

unsigned long c_network_storage_item_interface::get_total_size() const
{
	match_assert(THIS_FILE, 804, valid());
	match_assert(THIS_FILE, 805, ready());
	match_assert(THIS_FILE, 806, m_buffer);
	match_assert(THIS_FILE, 807, m_buffer->network_storage_total_size>=sizeof(s_network_storage_file_header));
	match_assert(THIS_FILE, 808, m_buffer->network_storage_total_size<=get_total_maximum_size());

	return m_buffer->network_storage_total_size;
}

unsigned long c_network_storage_item_interface::get_payload_maximum_size() const
{
	match_assert(THIS_FILE, 816, valid());
	match_assert(THIS_FILE, 817, m_buffer);
	match_assert(THIS_FILE, 818, m_buffer_size>sizeof(s_network_storage_file_header));

	return m_buffer_size - sizeof(s_network_storage_file_header);
}

unsigned long c_network_storage_item_interface::get_payload_size() const
{
	match_assert(THIS_FILE, 826, valid());
	match_assert(THIS_FILE, 827, ready());
	match_assert(THIS_FILE, 828, m_buffer);
	match_assert(THIS_FILE, 829, m_buffer->network_storage_total_size>=sizeof(s_network_storage_file_header));
	match_assert(THIS_FILE, 830, m_buffer->network_storage_total_size<=get_total_maximum_size());

	return m_buffer->network_storage_total_size - sizeof(s_network_storage_file_header);
}

s_network_storage_file_header const *c_network_storage_item_interface::get_file_header() const
{
	match_assert(THIS_FILE, 837, valid());
	match_assert(THIS_FILE, 838, m_buffer);

	return m_buffer;
}

byte const *c_network_storage_item_interface::get_readonly_payload() const
{
	match_assert(THIS_FILE, 845, valid());

	byte const *result = NULL;

	if (m_buffer != NULL && m_buffer_size > sizeof(s_network_storage_file_header))
	{
		result = (byte const *)m_buffer + sizeof(s_network_storage_file_header);
	}

	return result;
}

byte *c_network_storage_item_interface::get_readwrite_payload()
{
	match_assert(THIS_FILE, 857, valid());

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
	match_assert(THIS_FILE, 876, valid());
	match_assert(THIS_FILE, 877, m_type == _network_storage_item_package_file);
	match_assert(THIS_FILE, 878, m_definition);
	match_assert(THIS_FILE, 879, m_definition->local_directory != NULL);

	return m_definition->local_directory;
}

void c_network_storage_item_interface::release_texture_cache_memory(void *block, void *user_data)
{
	c_network_storage_item_interface *storage_item = (c_network_storage_item_interface *)user_data;

	match_assert(THIS_FILE, 985, block!=NULL);
	match_assert(THIS_FILE, 986, user_data!=NULL);
	match_assert(THIS_FILE, 988, storage_item->valid());
	match_assert(THIS_FILE, 989, storage_item->m_buffer==block);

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

void test_network_storage_simulate(
	char const *file_type,
	char const *simulation_type)
{
	c_static_string<64> file_type_string(file_type);
	c_static_string<64> simulation_type_string(simulation_type);
	e_network_storage_item_simulation_type type = _network_storage_item_simulation_none;

	if (simulation_type_string.is_equal("none"))
	{
		type = _network_storage_item_simulation_none;
	}
	else if (simulation_type_string.is_equal("download"))
	{
		type = _network_storage_item_simulation_download;
	}
	else if (simulation_type_string.is_equal("fail"))
	{
		type = _network_storage_item_simulation_fail;
	}
	else
	{
		error(_error_silent, "Unknown simulation type '%s'.  Valid types are: none, download and fail.", simulation_type_string.get_string());
	}

	if (file_type_string.is_equal("motd"))
	{
		message_of_the_day_set_simulation_type(type);
	}
	else if (file_type_string.is_equal("network"))
	{
		network_configuration_set_simulation_type(type);
	}
	else
	{
		error(_error_silent, "Unknown file type '%s'.  Valid types are hopper, motd and network.", file_type_string.get_string());
	}
}

void c_network_storage_item_interface::initialize(
	e_network_storage_item_type type,
	s_network_storage_item_definition *definition,
	s_network_storage_file_header *buffer,
	unsigned long buffer_size)
{
	match_assert(THIS_FILE, 114, m_type == _network_storage_item_invalid_type);
	match_assert(THIS_FILE, 115, type != _network_storage_item_invalid_type);
	match_assert(THIS_FILE, 116, definition != NULL);
	match_assert(THIS_FILE, 117, definition->online_filename != NULL);

	if (type == _network_storage_item_package_file)
	{
		match_assert(THIS_FILE, 122, definition->local_directory != NULL);
		match_assert(THIS_FILE, 123, buffer == NULL);
		match_assert(THIS_FILE, 124, buffer_size == 0);
	}
	else
	{
		match_assert(THIS_FILE, 128, definition->local_directory == NULL);
		match_assert(THIS_FILE, 129, type==_network_storage_item_temp_buffer || buffer != NULL);
		match_assert(THIS_FILE, 130, type==_network_storage_item_temp_buffer || buffer_size > sizeof(s_network_storage_file_header));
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
	memset(&m_source_xuid, 0, sizeof(m_source_xuid));
}

void c_network_storage_item_interface::dispose()
{
	match_assert(THIS_FILE, 152, valid());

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
	memset(&m_source_xuid, 0, sizeof(m_source_xuid));
}
