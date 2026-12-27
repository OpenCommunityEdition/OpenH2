#ifndef __NETWORK_STORAGE_ITEM_H__
#define __NETWORK_STORAGE_ITEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/logic/storage/network_storage_queue.h"
#include "networking/online/online.h"
#include "networking/online/online_storage.h"

/* ---------- constants */

enum e_network_storage_item_type
{
	_network_storage_item_invalid_type = 0,
	_network_storage_item_read_only_buffer,
	_network_storage_item_read_write_buffer,
	_network_storage_item_package_file,
	_network_storage_item_temp_buffer,
	k_total_network_storage_item_types
};

enum e_network_storage_item_online_action_flags
{
	_network_storage_transmission_no_auto_rety_bit = 0,
	_network_storage_transmission_no_defaults_on_download_error_bit,
	k_total_network_storage_item_online_action_flags
};

enum e_network_storage_item_current_action
{
	_network_storage_item_idle = 0,
	_network_storage_item_downloading,
	_network_storage_item_uploading,
	k_network_storage_item_online_status_count
};

enum e_network_storage_item_state_bits
{
	_network_storage_item_state_static = 0,
	_network_storage_item_state_ready_bit,
	_network_storage_item_state_no_file_bit,
	_network_storage_item_state_default_bit,
	_network_storage_item_state_modified_bit,
	k_network_storage_item_state_bit_count
};

enum e_network_storage_item_simulation_type
{
	_network_storage_item_simulation_none = 0,
	_network_storage_item_simulation_download,
	_network_storage_item_simulation_fail,
	k_network_storage_item_simulation_count
};

/* ---------- forward declarations */

class c_network_storage_item_interface;

/* ---------- types */

struct s_network_storage_item_definition
{
	e_online_storage_location online_location;
	wchar_t const *online_filename;
	dword current_version;
	char const *local_directory;
	bool (*default_data_func)(c_network_storage_item_interface *);
	bool (*upload_completed_func)(c_network_storage_item_interface *);
	bool (*download_completed_func)(c_network_storage_item_interface *);
};

class c_network_storage_item_interface
{
public:
	c_network_storage_item_interface();
	c_network_storage_item_interface(e_network_storage_item_type type, s_network_storage_item_definition *definition, s_network_storage_file_header *buffer, dword buffer_size);
	c_network_storage_item_interface(s_network_storage_item_definition *definition, dword download_size, dword extra_size);
	~c_network_storage_item_interface();
	void initialize_with_temp_buffer_use(s_network_storage_item_definition *definition, dword download_size, dword extra_size);
	void initialize(e_network_storage_item_type type, s_network_storage_item_definition *definition, s_network_storage_file_header *buffer, dword buffer_size);
	void dispose();
	void set_temp_buffer_size(dword download_size, dword extra_size);
	bool allocate_temp_buffer(s_network_storage_file_header **buffer, dword *buffer_size);
	bool get_temp_buffer(s_network_storage_file_header **buffer, dword *buffer_size);
	void dispose_temp_buffer();
	void abort_online_task();
	bool valid() const;
	bool ready() const;
	void clear_ready_flag();
	bool locked() const;
	bool is_default() const;
	bool download_in_progress() const;
	bool upload_in_progress() const;
	s_network_storage_item_definition const *get_definition() const;
	word get_state_flags() const;
	short get_type() const;
	word get_online_action_flags() const;
	short get_current_action() const;
	short get_last_action() const;
	short get_last_result() const;
	e_controller_index get_controller_index() const;
	s_xuid get_source_xuid() const;
	long get_queue_id() const;
	e_network_storage_item_simulation_type get_simulation_type() const;
	void set_simulation_type(e_network_storage_item_simulation_type simulation_type);
	long get_online_task_status() const;
	bool get_online_progress_ratio(real *progress_ratio) const;
	bool begin_download(e_controller_index controller_index, s_xuid const *source_xuid, long online_action_flags);
	bool begin_upload(e_controller_index controller_index, s_xuid const *source_xuid, long online_action_flags);
	void notify_task_completed(e_network_storage_queue_task_result result);
	bool use_default_data_proc();
	e_network_storage_queue_task_result validate_buffer_contents(s_network_storage_file_header const *buffer, dword buffer_size);
	dword get_total_maximum_size() const;
	dword get_total_size() const;
	dword get_payload_maximum_size() const;
	dword get_payload_size() const;
	s_network_storage_file_header const *get_file_header() const;
	byte const *get_readonly_payload() const;
	byte *get_readwrite_payload();
	char const *get_local_package_directory() const;
	void fake_successful_download_using_default_proc();
	bool fake_successful_download_using_local_file();

private:
	static void release_texture_cache_memory(void *block, void *user_data);
	void fake_successful_download_settings();

	s_network_storage_item_definition *m_definition;
	word m_state_flags;
	word m_online_action_flags;
	short m_type;
	short m_current_action;
	short m_last_action;
	short m_last_result;
	e_controller_index m_controller_index;
	s_xuid m_source_xuid;
	long m_queue_id;
	s_network_storage_file_header *m_buffer;
	dword m_buffer_size;
	dword m_temp_buffer_size;
	dword m_temp_buffer_download_size;
	dword m_temp_buffer_extra_size;
	e_network_storage_item_simulation_type m_simulation_type;
};

/* ---------- prototypes */

dword generate_checksum_for_network_storage_file(s_network_storage_file_header const *buffer, long buffer_size);
void test_network_storage_simulate(char const *file_type, char const *simulation_type);
bool create_network_storage_buffer_file(char const *file_path, dword version_number, s_network_storage_file_header *file_contents, long file_size);

#endif // __NETWORK_STORAGE_ITEM_H__
