/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/banned_players_file.h"
#include "interface/user_interface_banned_players_download.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "memory/data_compress.h"
#include "networking/network_event.h"
#include "networking/network_time.h"
#include "networking/online/online_account_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\user_interface_banned_players_download.cpp"

enum
{
	k_banned_players_download_buffer_max_size = 0x20000,
	k_player_bucket_count = 128,
	k_machine_bucket_count = 32,
	k_download_interval = 6 * 60 * 60 * 1000,
	k_download_retry_interval = 5 * 60 * 1000
};

enum
{
	_banned_machine_match_bit = 0,
	_banned_machine_host_bit
};

/* ---------- types */

struct s_forced_player_ban
{
	bool pending;
	long ban_type;
};

/* ---------- globals */

static wchar_t const *k_player_filename_format = L"multiplayer_banned_player_list%.3i.dat";
static wchar_t const *k_machine_filename_format = L"multiplayer_banned_machine_list%.3i.dat";

static bool g_force_player_redownload[k_number_of_controllers];
static bool g_force_player_download_failure[k_number_of_controllers];
static s_forced_player_ban g_forced_player_bans[k_number_of_controllers];
static bool g_display_player_download_filename;
static bool g_force_player_bucket;
static long g_player_bucket_index;
static bool g_force_machine_redownload;
static bool g_force_machine_download_failure;
static bool g_force_machine_ban;
static dword g_forced_machine_ban_flags;
static bool g_display_machine_download_filename;
static bool g_force_machine_bucket;
static long g_machine_bucket_index;

/* ---------- code */

void c_user_interface_banned_players_download::dispose()
{
	match_assert(THIS_FILE, 130, m_initialized);

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		m_controller_item_data[controller_index].item_interface.dispose();
	}

	m_machine_data.machine_item_data.item_interface.dispose();
	m_initialized = false;
}

bool c_user_interface_banned_players_download::is_valid() const
{
	return m_initialized;
}

bool c_user_interface_banned_players_download::players_ready() const
{
	bool ready = true;
	match_assert(THIS_FILE, 290, is_valid());

	if (online_connection_established())
	{
		for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
			controller_index != k_no_controller;
			controller_index = user_interface_controller_get_next_controller(controller_index))
		{
			if (user_interface_controller_xbox_live_account_signed_in(controller_index) &&
				!user_interface_controller_xbox_live_is_guest_account(controller_index))
			{
				ready = ready && m_controller_item_data[controller_index].download.ready;
			}
		}
	}
	return ready;
}

bool c_user_interface_banned_players_download::machine_ready() const
{
	match_assert(THIS_FILE, 315, is_valid());

	return m_machine_data.machine_item_data.download.ready;
}

real c_user_interface_banned_players_download::get_player_download_progress(e_controller_index controller_index, real *ratio_ptr) const
{
	match_assert(THIS_FILE, 326, is_valid());
	match_assert(THIS_FILE, 327, ratio_ptr);
	match_assert(THIS_FILE, 328, IN_RANGE(controller_index, _controller0, k_number_of_controllers-1));

	/* The storage item writes the ratio; the return value reports whether it did so. */
	return m_controller_item_data[controller_index].item_interface.get_online_progress_ratio(ratio_ptr);
}

dword c_user_interface_banned_players_download::get_ban_flags() const
{
	match_assert(THIS_FILE, 362, is_valid());

	dword ban_flags = 0;
	if (online_connection_established())
	{
		for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
			controller_index != k_no_controller;
			controller_index = user_interface_controller_get_next_controller(controller_index))
		{
			if (user_interface_controller_xbox_live_account_signed_in(controller_index) &&
				!user_interface_controller_xbox_live_is_guest_account(controller_index))
			{
				ban_flags |= user_interface_controller_get_ban_flags(controller_index);
			}
		}
	}
	return ban_flags;
}

bool c_user_interface_banned_players_download::machine_downloading() const
{
	return m_machine_data.machine_item_data.item_interface.download_in_progress();
}

void c_user_interface_banned_players_download::set_simulation_type(long simulation_type)
{
	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		m_controller_item_data[controller_index].item_interface.set_simulation_type(simulation_type);
	}
}

bool c_user_interface_banned_players_download::process_machine_file(void const *data_ptr, long size)
{
	c_banned_players_file file;

	match_assert(THIS_FILE, 613, is_valid());
	match_assert(THIS_FILE, 614, data_ptr);
	match_assert(THIS_FILE, 615, size >= c_banned_players_file::k_banned_player_file_data_size);

	if (size >= c_banned_players_file::k_banned_player_file_data_size)
	{
		file.initialize(data_ptr, size);
		if (file.verify())
		{
			error(_error_silent, "BANHAMMER: Validating account for machine:  %.16I64x", m_machine_data.machine_id);
			dword flags = file.get_ban_flags(m_machine_data.machine_id);

			if (g_force_machine_ban)
			{
				flags = g_forced_machine_ban_flags;
				g_forced_machine_ban_flags = 0;
				g_force_machine_ban = false;

				if (TEST_BIT(flags, _banned_machine_match_bit))
				{
					error(_error_silent, "BANHAMMER: Forcing machine  %.16I64x to be banned from hosting", m_machine_data.machine_id);
				}
			}

			user_interface_networking_set_match_banned(TEST_BIT(flags, _banned_machine_match_bit));
			user_interface_networking_set_host_banned(TEST_BIT(flags, _banned_machine_host_bit));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("ui:banned_machine_file: banned machine list decompressed to invalid format"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("ui:banned_machine_file: banned machine list decompressed to invalid size"));
	}

	/* The machine transfer completes even on a format error. */
	return true;
}

void c_user_interface_banned_players_download::set_player_download_interval(e_controller_index controller_index, bool succeeded)
{
	match_assert(THIS_FILE, 682, is_valid());
	match_assert(THIS_FILE, 683, IN_RANGE(controller_index, _controller0, k_number_of_controllers-1));

	if (succeeded)
	{
		m_controller_item_data[controller_index].download.download_interval = k_download_interval;
	}
	else
	{
		m_controller_item_data[controller_index].download.download_interval = k_download_retry_interval;
	}
}

void c_user_interface_banned_players_download::set_machine_download_interval(bool succeeded)
{
	match_assert(THIS_FILE, 702, is_valid());

	m_machine_data.machine_item_data.download.download_interval = succeeded ? k_download_interval : k_download_retry_interval;
}

bool c_user_interface_banned_players_download::player_downloading(e_controller_index controller_index) const
{
	match_assert(THIS_FILE, 785, is_valid());
	match_assert(THIS_FILE, 786, IN_RANGE(controller_index, _controller0, k_number_of_controllers-1));

	return m_controller_item_data[controller_index].item_interface.download_in_progress();
}

long c_user_interface_banned_players_download::get_bucket_index(unsigned __int64 id, long bucket_count) const
{
	match_assert(THIS_FILE, 799, is_valid());
	match_assert(THIS_FILE, 800, id!=0);

	return (long)(id % bucket_count);
}

void banhammer_force_redownload(long controller_index)
{
	if (IN_RANGE(controller_index, _controller0, k_number_of_controllers-1))
	{
		error(_error_silent, "BANHAMMER: forcing redownload using controller index %i", controller_index);
		g_force_player_redownload[controller_index] = true;
	}
	else
	{
		error(_error_silent, "BANHAMMER: ignoring redownload request for controller index %i (out of range)", controller_index);
	}
}

void banhammer_force_download_failure(long controller_index)
{
	if (IN_RANGE(controller_index, _controller0, k_number_of_controllers-1))
	{
		error(_error_silent, "BANHAMMER: forcing download failure using controller %i", controller_index);
		g_force_player_download_failure[controller_index] = true;
	}
	else
	{
		error(_error_silent, "BANHAMMER: ignoring download failure request for controller %i (out of range)", controller_index);
	}
}

void banhammer_force_cheater(long controller_index, long ban_type)
{
	if (IN_RANGE(controller_index, _controller0, k_number_of_controllers-1) && IN_RANGE(ban_type, 0, 2))
	{
		error(_error_silent, "BANHAMMER: forcing user as cheater using controller index %i", controller_index);
		g_forced_player_bans[controller_index].pending = true;
		g_forced_player_bans[controller_index].ban_type = ban_type;
	}
	else if (!IN_RANGE(controller_index, _controller0, k_number_of_controllers-1))
	{
		error(_error_silent, "BANHAMMER: ignoring cheater request for controller index %i (out of range)", controller_index);
	}
	else
	{
		error(_error_silent, "BANHAMMER: ignoring cheater request for controller index %i, ban type: %i (out of range)", controller_index, ban_type);
	}
}

void banhammer_display_download_filename(bool display)
{
	g_display_player_download_filename = display;
}

void banhammer_force_bucket_override(long bucket_index)
{
	g_force_player_bucket = true;
	g_player_bucket_index = bucket_index;
}

void banhammer_machine_force_redownload()
{
	g_force_machine_redownload = true;
}

void banhammer_machine_force_download_failure()
{
	g_force_machine_download_failure = true;
}

void banhammer_machine_force_cheater(long ban_type)
{
	if (ban_type == _banned_machine_match_bit)
	{
		g_force_machine_ban = true;
		SET_BIT(g_forced_machine_ban_flags, _banned_machine_match_bit, true);
	}
	else if (ban_type == _banned_machine_host_bit)
	{
		g_force_machine_ban = true;
		SET_BIT(g_forced_machine_ban_flags, _banned_machine_host_bit, true);
	}
	else
	{
		error(_error_silent, "BANHAMMER: incorrect ban type specified %i, use 0 for match ban, and 1 for host ban", ban_type);
	}
}

void banhammer_machine_display_download_filename(bool display)
{
	g_display_machine_download_filename = display;
}

void banhammer_machine_force_bucket_override(long bucket_index)
{
	g_force_machine_bucket = true;
	g_machine_bucket_index = bucket_index;
}

c_user_interface_banned_players_download::~c_user_interface_banned_players_download()
{
}

void c_user_interface_banned_players_download::initialize_item(s_item_data *item_data)
{
	item_data->download.filename.clear();
	item_data->download.last_download_time = 0;
	item_data->download.download_interval = k_download_interval;
	item_data->download.ready = false;

	item_data->definition.online_location = _online_storage_location_title;
	item_data->definition.online_filename = item_data->download.filename.get_string();
	item_data->definition.current_version = c_banned_players_file::k_banned_player_file_version;
	item_data->definition.local_directory = NULL;
	item_data->definition.default_data_func = NULL;
	item_data->definition.upload_completed_func = NULL;
	item_data->item_interface.initialize_with_temp_buffer_use(&item_data->definition, k_banned_players_download_buffer_max_size,
		k_data_decompression_scratch_size + c_banned_players_file::k_banned_player_file_data_size);
}

bool c_user_interface_banned_players_download::players_downloading() const
{
	bool downloading = false;
	match_assert(THIS_FILE, 265, is_valid());

	if (online_connection_established())
	{
		for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
			controller_index != k_no_controller;
			controller_index = user_interface_controller_get_next_controller(controller_index))
		{
			if (user_interface_controller_xbox_live_account_signed_in(controller_index) &&
				!user_interface_controller_xbox_live_is_guest_account(controller_index))
			{
				downloading = downloading || player_downloading(controller_index);
			}
		}
	}
	return downloading;
}

bool c_user_interface_banned_players_download::process_player_file(e_controller_index controller_index, void const *data_ptr, long size)
{
	bool success = false;
	c_banned_players_file file;

	match_assert(THIS_FILE, 544, is_valid());
	match_assert(THIS_FILE, 545, IN_RANGE(controller_index, _controller0, k_number_of_controllers-1));
	match_assert(THIS_FILE, 546, data_ptr);
	match_assert(THIS_FILE, 547, size >= c_banned_players_file::k_banned_player_file_data_size);

	if (size >= c_banned_players_file::k_banned_player_file_data_size)
	{
		file.initialize(data_ptr, size);
		if (file.verify())
		{
			success = true;
			if (user_interface_controller_xbox_live_account_signed_in(controller_index) &&
				!user_interface_controller_xbox_live_is_guest_account(controller_index))
			{
				_XONLINE_USER user = { 0 };
				user_interface_controller_get_xbox_live_account(controller_index, &user);
				error(_error_silent, "BANHAMMER: Validating account for controller index: %i", controller_index);
				dword flags = file.get_ban_flags(user.xuid.userid);

				if (g_forced_player_bans[controller_index].pending)
				{
					flags = FLAG(g_forced_player_bans[controller_index].ban_type);
					g_forced_player_bans[controller_index].pending = false;
					error(_error_silent, "BANHAMMER: Forcing controller %i to be a cheater", controller_index);
				}

				user_interface_controller_set_ban_flags(controller_index, flags);
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("ui:banned_player_file: banned player list decompressed to invalid format"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("ui:banned_player_file: banned player list decompressed to invalid size"));
	}

	return success;
}

void c_user_interface_banned_players_download::build_player_filename(e_controller_index controller_index)
{
	_XONLINE_USER user = { 0 };

	match_assert(THIS_FILE, 727, is_valid());
	match_assert(THIS_FILE, 728, IN_RANGE(controller_index, _controller0, k_number_of_controllers-1));

	user_interface_controller_get_xbox_live_account(controller_index, &user);
	long bucket_index = get_bucket_index(user.xuid.userid, k_player_bucket_count);
	if (g_force_player_bucket)
	{
		error(_error_silent, "BANHAMMER: forcing override for bucket index %i -> %i", bucket_index, g_player_bucket_index);
		bucket_index = g_player_bucket_index;
		g_force_player_bucket = false;
	}

	m_controller_item_data[controller_index].download.filename.print(k_player_filename_format, bucket_index);
}

void c_user_interface_banned_players_download::build_machine_filename(unsigned __int64 machine_id)
{
	match_assert(THIS_FILE, 760, is_valid());

	long bucket_index = get_bucket_index(machine_id, k_machine_bucket_count);
	if (g_force_machine_bucket)
	{
		error(_error_silent, "BANHAMMER: forcing override for bucket index %i -> %i", bucket_index, g_machine_bucket_index);
		/* The Xbox code logs the machine index but formats the player index. */
		bucket_index = g_player_bucket_index;
		g_force_machine_bucket = false;
	}

	m_machine_data.machine_item_data.download.filename.print(k_machine_filename_format, bucket_index);
}

bool c_user_interface_banned_players_download::decompress_download(c_network_storage_item_interface *interface_item, void **buffer, long *size)
{
	bool success = false;
	match_assert(THIS_FILE, 816, interface_item);

	if (interface_item->ready() && interface_item->get_last_result() == _network_storage_queue_task_result_success)
	{
		byte const *compressed_buffer_ptr = interface_item->get_readonly_payload();
		dword compressed_size = interface_item->get_payload_size();
		match_assert(THIS_FILE, 824, compressed_buffer_ptr);

		if (compressed_size > 0 && compressed_size <= k_banned_players_download_buffer_max_size)
		{
			dword decompressed_size = data_decompressed_size(compressed_buffer_ptr, compressed_size);
			if (decompressed_size == c_banned_players_file::k_banned_player_file_data_size)
			{
				s_network_storage_file_header *temp_buffer;
				dword temp_buffer_size;
				if (interface_item->get_temp_buffer(&temp_buffer, &temp_buffer_size))
				{
					dword const scratch_size = k_data_decompression_scratch_size;
					match_assert(THIS_FILE, 849, temp_buffer_size>=k_banned_players_download_buffer_max_size+scratch_size+decompressed_size);

					void *scratch_buffer = offset_pointer(temp_buffer, k_banned_players_download_buffer_max_size);
					void *decompressed_buffer = offset_pointer(temp_buffer, k_banned_players_download_buffer_max_size + scratch_size);
					match_assert(THIS_FILE, 854, offset_pointer(compressed_buffer_ptr, compressed_size)<=scratch_buffer);
					match_assert(THIS_FILE, 855, offset_pointer(scratch_buffer, scratch_size)<=decompressed_buffer);

					if (offset_pointer(compressed_buffer_ptr, compressed_size) <= decompressed_buffer)
					{
						dword actual_size = 0;
						if (runtime_data_decompress(compressed_buffer_ptr, compressed_size, decompressed_buffer, &actual_size,
							decompressed_size, scratch_size, scratch_buffer))
						{
							*buffer = decompressed_buffer;
							*size = actual_size;
							success = true;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, ("ui:banned_player_file: banned player list failed to decompress after download"));
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("ui:banned_player_file: memory overlap in texture cache allocation"));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("ui:banned_player_file: banned player list failed to retrieve temp buffer for decompression"));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"ui:banned_player_file: banned player list error decompressing (compressed size %d, invalid decompressed size %d != expected %d",
					compressed_size, decompressed_size, c_banned_players_file::k_banned_player_file_data_size));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"ui:banned_player_file: banned player list error decompressing (invalid compressed size %d outside (0, %d))",
				compressed_size, k_banned_players_download_buffer_max_size));
		}
	}

	return success;
}

bool c_user_interface_banned_players_download::begin_player_download(e_controller_index controller_index)
{
	bool success = false;
	match_assert(THIS_FILE, 158, is_valid());
	match_assert(THIS_FILE, 159, IN_RANGE(controller_index, _controller0, k_number_of_controllers-1));
	match_assert(THIS_FILE, 160, online_connection_established());
	match_assert(THIS_FILE, 161, user_interface_controller_xbox_live_account_signed_in(controller_index));

	if (!user_interface_controller_xbox_live_is_guest_account(controller_index))
	{
		m_controller_item_data[controller_index].download.ready = false;
		build_player_filename(controller_index);
		if (g_display_player_download_filename)
		{
			error(_error_silent, "BANHAMMER: File %i %S", controller_index, m_controller_item_data[controller_index].download.filename.get_string());
		}

		s_xuid xuid = { 0 };
		success = m_controller_item_data[controller_index].item_interface.begin_download(controller_index, xuid,
			FLAG(_network_storage_transmission_no_defaults_on_download_error_bit));
		m_controller_item_data[controller_index].download.last_download_time = network_time_get();
		set_player_download_interval(controller_index, success);
	}
	return success;
}

bool c_user_interface_banned_players_download::begin_machine_download(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 214, is_valid());
	match_assert(THIS_FILE, 215, IN_RANGE(controller_index, _controller0, k_number_of_controllers-1));
	match_assert(THIS_FILE, 216, online_connection_established());

	m_machine_data.machine_item_data.download.ready = false;
	unsigned __int64 machine_id = online_get_machine_id();
	match_assert(THIS_FILE, 227, machine_id!=0);

	build_machine_filename(machine_id);
	m_machine_data.machine_id = machine_id;
	if (g_display_machine_download_filename)
	{
		error(_error_silent, "BANHAMMER MACHINE ID: %.16I64x  File: %S", machine_id, m_machine_data.machine_item_data.download.filename.get_string());
	}

	s_xuid xuid = { 0 };
	bool success = m_machine_data.machine_item_data.item_interface.begin_download(controller_index, xuid,
		FLAG(_network_storage_transmission_no_defaults_on_download_error_bit));
	m_machine_data.machine_item_data.download.last_download_time = network_time_get();
	set_machine_download_interval(success);
	return success;
}

bool c_user_interface_banned_players_download::player_download_completed(c_network_storage_item_interface *interface_item)
{
	bool success = false;
	void *buffer = NULL;
	long size = 0;

	match_assert(THIS_FILE, 395, is_valid());
	match_assert(THIS_FILE, 396, interface_item);

	e_controller_index controller_index = interface_item->get_controller_index();
	match_assert(THIS_FILE, 400, IN_RANGE(controller_index, _controller0, k_number_of_controllers-1));
	match_assert(THIS_FILE, 401, interface_item==&m_controller_item_data[controller_index].item_interface);

	if (decompress_download(interface_item, &buffer, &size))
	{
		match_assert(THIS_FILE, 405, buffer!=NULL);
		match_assert(THIS_FILE, 406, size>0);
		success = process_player_file(controller_index, buffer, size);
	}

	if (g_force_player_download_failure[controller_index])
	{
		error(_error_silent, "BANHAMMER: Forcing download failure for %i", controller_index);
		g_force_player_download_failure[controller_index] = false;
		success = false;
	}

	set_player_download_interval(controller_index, success);
	interface_item->clear_ready_flag();
	m_controller_item_data[controller_index].download.ready = success;
	if (!success)
	{
		error(_error_silent, "File for controller %i, with name %S failed to download", controller_index,
			m_controller_item_data[controller_index].definition.online_filename);
	}
	return success;
}

bool c_user_interface_banned_players_download::machine_download_completed(c_network_storage_item_interface *interface_item)
{
	bool success = false;
	void *buffer = NULL;
	long size = 0;

	match_assert(THIS_FILE, 446, is_valid());
	match_assert(THIS_FILE, 447, interface_item);
	match_assert(THIS_FILE, 448, interface_item==&m_machine_data.machine_item_data.item_interface);

	if (decompress_download(interface_item, &buffer, &size))
	{
		match_assert(THIS_FILE, 452, buffer!=NULL);
		match_assert(THIS_FILE, 453, size>0);
		success = process_machine_file(buffer, size);
	}

	if (g_force_machine_download_failure)
	{
		error(_error_silent, "BANHAMMER: Forcing download failure for machine file");
		g_force_machine_download_failure = false;
		success = false;
	}

	set_machine_download_interval(success);
	interface_item->clear_ready_flag();
	m_machine_data.machine_item_data.download.ready = success;
	if (!success)
	{
		error(_error_silent, "File machine banhammer with name %S failed to download", m_machine_data.machine_item_data.definition.online_filename);
	}
	return success;
}

void c_user_interface_banned_players_download::update_player_download(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 507, is_valid());
	match_assert(THIS_FILE, 508, IN_RANGE(controller_index, _controller0, k_number_of_controllers-1));

	bool expired = (dword)network_time_since(m_controller_item_data[controller_index].download.last_download_time) >
		m_controller_item_data[controller_index].download.download_interval;
	if (g_force_player_redownload[controller_index])
	{
		expired = true;
		g_force_player_redownload[controller_index] = false;
	}
	if (expired && !player_downloading(controller_index))
	{
		begin_player_download(controller_index);
	}
}

void c_user_interface_banned_players_download::update_machine_download()
{
	match_assert(THIS_FILE, 905, is_valid());

	bool expired = (dword)network_time_since(m_machine_data.machine_item_data.download.last_download_time) >
		m_machine_data.machine_item_data.download.download_interval;
	if (g_force_machine_redownload)
	{
		expired = true;
		g_force_machine_redownload = false;
	}
	if (expired && !machine_downloading())
	{
		_XONLINE_USER logged_on_users[k_number_of_controllers];
		online_get_logged_on_users(logged_on_users);
		e_controller_index main_controller = user_interface_controller_get_primary_xbox_live_controller_signed_in(logged_on_users);
		match_assert(THIS_FILE, 930, IN_RANGE(main_controller, _controller0, k_number_of_controllers-1));
		begin_machine_download(main_controller);
	}
}

bool c_user_interface_banned_players_download::player_download_callback(c_network_storage_item_interface *interface_item)
{
	match_assert(THIS_FILE, 1085, interface_item);

	return g_banned_players_download.player_download_completed(interface_item);
}

bool c_user_interface_banned_players_download::machine_download_callback(c_network_storage_item_interface *interface_item)
{
	match_assert(THIS_FILE, 1097, interface_item);

	return g_banned_players_download.machine_download_completed(interface_item);
}

c_user_interface_banned_players_download::c_user_interface_banned_players_download()
{
	m_initialized = false;
}

void c_user_interface_banned_players_download::initialize()
{
	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		initialize_item(&m_controller_item_data[controller_index]);
		m_controller_item_data[controller_index].definition.download_completed_func = player_download_callback;
	}

	initialize_item(&m_machine_data.machine_item_data);
	m_machine_data.machine_item_data.definition.download_completed_func = machine_download_callback;
	m_initialized = true;
}

void c_user_interface_banned_players_download::update()
{
	match_assert(THIS_FILE, 336, is_valid());

	if (online_connection_established())
	{
		for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
			controller_index != k_no_controller;
			controller_index = user_interface_controller_get_next_controller(controller_index))
		{
			if (user_interface_controller_xbox_live_account_signed_in(controller_index) &&
				!user_interface_controller_xbox_live_is_guest_account(controller_index))
			{
				update_player_download(controller_index);
			}
		}
		update_machine_download();
	}
}
