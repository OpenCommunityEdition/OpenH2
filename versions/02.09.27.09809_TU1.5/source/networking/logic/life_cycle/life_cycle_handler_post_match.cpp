/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_handler_post_match.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/network_event.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters_session.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\life_cycle\\life_cycle_handler_post_match.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_post_match::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	bool requires_group_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_post_match,
		requires_squad_session,
		requires_group_session);
}

void c_life_cycle_state_handler_post_match::dispose()
{
	c_life_cycle_state_handler::dispose();
}

bool c_life_cycle_state_handler_post_match::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *group_session = manager->get_group_session();
	c_network_session *squad_session = manager->get_active_squad_session();

	handled = c_life_cycle_state_handler::update();
	if (!handled && !manager->is_state_change_pending())
	{
		if (group_session->session_mode() == _network_session_mode_post_game &&
			(squad_session->session_mode() == _network_session_mode_matchmaking_slave || squad_session->session_mode() == _network_session_mode_matchmaking_ready))
		{
			if (group_session->established() && squad_session->is_host())
			{
				long host_peer_index;
				s_network_session_membership const *remote_group_membership = group_session->get_session_membership(NULL, &host_peer_index);
				s_network_session_remote_session_join_data join_data;
				csmemset(&join_data, 0, sizeof(join_data));
				join_data.session_class = _network_session_class_xbox_live;
				group_session->get_secure_key(&join_data.session_id, &join_data.session_key, NULL, (long *)&join_data.platform);
				join_data.host_secure_address = remote_group_membership->peers[host_peer_index].secure_address;

				s_network_session_remote_session_join_data existing_join_data;
				if (!squad_session->get_remote_session_join_data(&existing_join_data) ||
					csmemcmp(&existing_join_data, &join_data, sizeof(join_data)) != 0)
				{
					squad_session->host_parameters_set_remote_join_data(&join_data);
				}
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"lifecycle:post-match: postgame finished (squad/group mode %s/%s), leaving group",
				squad_session->get_mode_string(),
				group_session->get_mode_string()));
			group_session->leave_session();
			handled = true;
		}
	}

	return handled;
}

void c_life_cycle_state_handler_post_match::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 88, entry_data_size==0);
	match_assert(THIS_FILE, 89, entry_data==NULL);
	c_life_cycle_state_handler::enter(from, 0, NULL);
}

void c_life_cycle_state_handler_post_match::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
}
