/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_bungienet_user.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_bungienet_user.cpp"

/* ---------- types */

struct s_bungienet_user : public s_network_storage_file_header
{
	e_bungienet_user bungienet_user;
	byte unknown14[0x300];
};

/* ---------- prototypes */

bool bungienet_user_set_default_callback(c_network_storage_item_interface *interface_item);
bool bungienet_user_download_success_callback(c_network_storage_item_interface *interface_item);

/* ---------- globals */

static s_network_storage_item_definition g_bungienet_user_definition =
{
	_online_storage_location_user,
	L"bungienet_user.dat",
	1,
	NULL,
	bungienet_user_set_default_callback,
	NULL,
	bungienet_user_download_success_callback
};

static s_bungienet_user g_bungie_user_payload;

static c_network_storage_item_interface g_bungienet_user_interface(
	_network_storage_item_read_only_buffer,
	&g_bungienet_user_definition,
	&g_bungie_user_payload,
	sizeof(s_bungienet_user));

/* ---------- public code */

inline bool online_user_is_guest(
	_XONLINE_USER const *user)
{
	return (user->xuid.user_flags & XONLINE_USER_GUEST_MASK) != 0;
}

bool bungienet_user_set_default_callback(
	c_network_storage_item_interface *interface_item)
{
	e_controller_index controller_index = k_no_controller;

	match_assert(THIS_FILE, 47, interface_item);
	match_assert(THIS_FILE, 48, interface_item->get_total_maximum_size() == sizeof(s_bungienet_user));
	match_assert(THIS_FILE, 49, interface_item->get_file_header() == &g_bungie_user_payload);

	controller_index = interface_item->get_controller_index();
	user_interface_controller_set_bungienet_user(controller_index, _bungienet_user_none);

	return true;
}

bool bungienet_user_download_success_callback(
	c_network_storage_item_interface *interface_item)
{
	short error = NONE;
	e_controller_index controller_index = k_no_controller;
	e_bungienet_user bungienet_user = _bungienet_user_unknown;

	match_assert(THIS_FILE, 65, interface_item);

	error = interface_item->get_last_result();
	controller_index = interface_item->get_controller_index();

	if (error == _network_storage_queue_task_result_success && g_bungienet_user_interface.ready())
	{
		bungienet_user = g_bungie_user_payload.bungienet_user;

		NETWORK_EVENT(_network_event_level_message, ("logic:storage:bungienet: bungienet user of type %d", bungienet_user));
	}
	else if (error == _network_storage_queue_task_result_file_not_found)
	{
		bungienet_user = _bungienet_user_none;

		NETWORK_EVENT(_network_event_level_message, ("logic:storage:bungienet: not a bungienet user"));
	}
	else
	{
		bungienet_user = _bungienet_user_none;

		NETWORK_EVENT(_network_event_level_error, ("logic:storage:bungienet: unexpected result from storage: %d", error));
	}

	user_interface_controller_set_bungienet_user(controller_index, bungienet_user);

	return true;
}

void bungienet_user_begin_download(
	void)
{
	_XONLINE_USER logged_on_users[k_number_of_controllers];
	s_xuid xuid_copy;
	online_get_logged_on_users(logged_on_users);

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		long logon_result = logged_on_users[controller_index].hr;
		if (online_user_is_valid(&logged_on_users[controller_index]) && logon_result >= 0)
		{
			if (!online_user_is_guest(&logged_on_users[controller_index]))
			{
				e_bungienet_user bungienet_user = user_interface_controller_get_bungienet_user(controller_index);
				if (bungienet_user == _bungienet_user_unknown)
				{
					s_xuid const *xuid = online_user_get_xuid(&logged_on_users[controller_index]);
					if (xuid != NULL)
					{
						short current_action = g_bungienet_user_interface.get_current_action();
						long online_action_flags = 0;
						xuid_copy = *xuid;
						if (current_action == _network_storage_item_idle)
						{
							g_bungienet_user_interface.clear_ready_flag();
							g_bungienet_user_interface.begin_download(controller_index, xuid_copy, online_action_flags);
						}
						else
						{
							NETWORK_EVENT(_network_event_level_warning, (
								"logic:storage:bungienet: failed to begin download as the interface is not idle! %d",
								current_action));
						}
					}
				}
			}
			else
			{
				user_interface_controller_set_bungienet_user(controller_index, _bungienet_user_none);
			}
		}
	}
}

bool bungienet_user_valid(
	long bungienet_user)
{
	bool valid = false;

	valid = (bungienet_user > _bungienet_user_unknown && bungienet_user < k_bungienet_user_count);

	return valid;
}
