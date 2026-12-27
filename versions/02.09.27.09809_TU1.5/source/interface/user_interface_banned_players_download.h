#ifndef __USER_INTERFACE_BANNED_PLAYERS_DOWNLOAD_H__
#define __USER_INTERFACE_BANNED_PLAYERS_DOWNLOAD_H__
#pragma once

/* ---------- headers */

#include "memory/static_arrays.h"
#include "networking/logic/storage/network_storage_item.h"

#include <stddef.h>

/* ---------- types */

class c_user_interface_banned_players_download
{
public:
	c_user_interface_banned_players_download();
	~c_user_interface_banned_players_download();

	void initialize();
	void dispose();
	void update();
	bool is_valid() const;
	bool players_ready() const;
	bool machine_ready() const;
	real get_player_download_progress(e_controller_index controller_index, real *ratio_ptr) const;
	dword get_ban_flags() const;
	bool players_downloading() const;
	bool machine_downloading() const;
	void set_simulation_type(long simulation_type);
	bool begin_player_download(e_controller_index controller_index);
	bool begin_machine_download(e_controller_index controller_index);

private:
	enum
	{
		k_filename_length = 260
	};

	struct s_download_data
	{
		dword last_download_time;
		dword download_interval;
		bool ready;
		c_static_wchar_string<k_filename_length> filename;
	};

	struct s_item_data
	{
		c_network_storage_item_interface item_interface;
		s_network_storage_item_definition definition;
		s_download_data download;
	};

	struct s_machine_data
	{
		s_item_data machine_item_data;
		unsigned __int64 machine_id;
	};

	typedef char t_item_data_layout[
		sizeof(s_item_data) == 0x26C && offsetof(s_item_data, definition) == 0x3C &&
		offsetof(s_item_data, download) == 0x58 && offsetof(s_download_data, filename) == 0xA ? 1 : -1];
	typedef char t_machine_data_layout[
		offsetof(s_machine_data, machine_id) == 0x270 ? 1 : -1];

	void initialize_item(s_item_data *item_data);
	bool player_downloading(e_controller_index controller_index) const;
	void set_player_download_interval(e_controller_index controller_index, bool succeeded);
	void set_machine_download_interval(bool succeeded);
	long get_bucket_index(unsigned __int64 id, long bucket_count) const;
	void build_player_filename(e_controller_index controller_index);
	void build_machine_filename(unsigned __int64 machine_id);
	bool decompress_download(c_network_storage_item_interface *interface_item, void **buffer, long *size);
	bool process_player_file(e_controller_index controller_index, void const *data_ptr, long size);
	bool process_machine_file(void const *data_ptr, long size);
	void update_player_download(e_controller_index controller_index);
	void update_machine_download();
	bool player_download_completed(c_network_storage_item_interface *interface_item);
	bool machine_download_completed(c_network_storage_item_interface *interface_item);
	static bool player_download_callback(c_network_storage_item_interface *interface_item);
	static bool machine_download_callback(c_network_storage_item_interface *interface_item);

	s_item_data m_controller_item_data[k_number_of_controllers];
	s_machine_data m_machine_data;
	bool m_initialized;
};

typedef char t_user_interface_banned_players_download_size[
	sizeof(c_user_interface_banned_players_download) == 0xC30 ? 1 : -1];

/* ---------- prototypes */

void banhammer_force_redownload(long controller_index);
void banhammer_force_download_failure(long controller_index);
void banhammer_force_cheater(long controller_index, long ban_type);
void banhammer_display_download_filename(bool display);
void banhammer_force_bucket_override(long bucket_index);
void banhammer_machine_force_redownload();
void banhammer_machine_force_download_failure();
void banhammer_machine_force_cheater(long ban_type);
void banhammer_machine_display_download_filename(bool display);
void banhammer_machine_force_bucket_override(long bucket_index);

/* ---------- globals */

extern c_user_interface_banned_players_download g_banned_players_download;

#endif // __USER_INTERFACE_BANNED_PLAYERS_DOWNLOAD_H__
