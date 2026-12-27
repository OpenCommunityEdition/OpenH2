/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "networking/network_event.h"
#include "networking/online/voice_engine_xbox.h"
#include "networking/online/voice_routing.h"
#include "networking/online/voice_xbox.h"
#include "networking/session/network_session_membership.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\voice_routing.cpp"

/* ---------- public code */

c_voice_routing::c_voice_routing()
{
	m_initialized = false;
}

void c_voice_routing::initialize()
{
	match_assert(THIS_FILE, 46, !m_initialized);

	m_initialized = true;
}

void c_voice_routing::dispose()
{
	if (m_initialized)
	{
		m_initialized = false;
	}
}

void c_voice_routing::update()
{
}

void c_voice_routing::get_voice_route_by_player_mask(
	unsigned long player_mask,
	s_voice_route *voice_route)
{
	match_assert(THIS_FILE, 78, voice_route);

	voice_route->repeater_peer_mask = 0;
	voice_route->routed_peer_mask = 0;

	if (m_initialized)
	{
		if (!player_mask)
		{
			NETWORK_EVENT(_network_event_level_error, ("voice:voice_routing: attempting to build a voice route for an invalid player mask"));
		}
		else
		{
			unsigned long desired_peer_mask = get_desired_peer_mask_by_player_mask(player_mask);
			if (!desired_peer_mask)
			{
				NETWORK_EVENT(_network_event_level_warning, ("voice:voice_routing: failed to build route for player mask %d", player_mask));
			}
			else
			{
				get_voice_route_by_peer_mask(desired_peer_mask, voice_route);
			}
		}
	}
}

void c_voice_routing::get_voice_route_by_peer_mask(
	unsigned long desired_peer_mask,
	s_voice_route *voice_route)
{
	match_assert(THIS_FILE, 114, voice_route);

	voice_route->repeater_peer_mask = 0;
	voice_route->routed_peer_mask = 0;

	if (m_initialized)
	{
		if (!desired_peer_mask)
		{
			NETWORK_EVENT(_network_event_level_warning, ("voice:voice_routing: invalid peer_mask, no route for you!"));
		}
		else
		{
			long available_outgoing_voice_channel_count = voice_get_outgoing_channel_count();
			if (available_outgoing_voice_channel_count > 0)
			{
				bool repeater_available = voice_repeater_available();
				long repeater_peer_index = voice_get_repeater_peer_index();
				e_voice_repeater_usage repeater_usage = voice_get_repeater_use();
				unsigned long local_peer_connectivity_mask = voice_get_local_peer_connectivity_mask();
				word routed_peer_mask = 0;
				word repeater_peer_mask = 0;
				bool use_voice_repeater = false;

				if (!TEST_FLAG(local_peer_connectivity_mask, repeater_peer_index))
				{
					repeater_available = false;
				}

				if (repeater_available)
				{
					if (repeater_usage == _voice_repeater_usage_preferred ||
						repeater_usage == _voice_repeater_usage_forced)
					{
						use_voice_repeater = true;
						available_outgoing_voice_channel_count = 1;
					}
				}
				else if (repeater_usage == _voice_repeater_usage_forced)
				{
					available_outgoing_voice_channel_count = 1;
				}

				if (!use_voice_repeater)
				{
					e_voice_session voice_session = voice_get_session();
					repeater_peer_mask = (word)(desired_peer_mask & ~local_peer_connectivity_mask);
					desired_peer_mask &= local_peer_connectivity_mask;

					if (repeater_peer_mask != 0)
					{
						use_voice_repeater = true;
					}

					if (voice_session == _voice_session_group_chat)
					{
						unsigned long squad_peer_mask = voice_get_squad_session_peer_mask_by_group_session();
						consume_voice_channels_by_desired_peer_mask(
							&desired_peer_mask,
							squad_peer_mask,
							&routed_peer_mask,
							&available_outgoing_voice_channel_count,
							repeater_available,
							repeater_peer_index,
							&use_voice_repeater);
					}

					if (available_outgoing_voice_channel_count == 1 &&
						repeater_available &&
						use_voice_repeater)
					{
					}
					else
					{
						consume_voice_channels_by_desired_peer_mask(
							&desired_peer_mask,
							0xffffffff,
							&routed_peer_mask,
							&available_outgoing_voice_channel_count,
							repeater_available,
							repeater_peer_index,
							&use_voice_repeater);
					}
				}

				if (repeater_available)
				{
					if (use_voice_repeater)
					{
						match_assert(THIS_FILE, 225, available_outgoing_voice_channel_count > 0);
						SET_FLAG(routed_peer_mask, repeater_peer_index, true);
						repeater_peer_mask |= desired_peer_mask;
					}
					else if (TEST_FLAG(desired_peer_mask, repeater_peer_index))
					{
						match_assert(THIS_FILE, 236, available_outgoing_voice_channel_count > 0);
						SET_FLAG(routed_peer_mask, repeater_peer_index, true);
						match_assert(THIS_FILE, 242, !repeater_peer_mask);
						SET_FLAG(repeater_peer_mask, repeater_peer_index, true);
					}
				}
				else
				{
					repeater_peer_mask = 0;
				}

				voice_route->routed_peer_mask = routed_peer_mask;
				voice_route->repeater_peer_mask = repeater_peer_mask;
			}
		}
	}
}

void c_voice_routing::consume_voice_channels_by_desired_peer_mask(
	unsigned long *desired_peer_mask,
	unsigned long peer_mask,
	word *routed_peer_mask,
	long *available_outgoing_voice_channel_count,
	bool repeater_available,
	long repeater_peer_index,
	bool *use_voice_repeater)
{
	match_assert(THIS_FILE, 275, desired_peer_mask);
	match_assert(THIS_FILE, 276, routed_peer_mask);
	match_assert(THIS_FILE, 277, available_outgoing_voice_channel_count);
	match_assert(THIS_FILE, 278, use_voice_repeater);

	if (repeater_available)
	{
		match_assert(THIS_FILE, 282, repeater_peer_index != NONE);
	}

	for (long peer_index = 0; peer_index < k_maximum_voice_peers; peer_index++)
	{
		if (TEST_FLAG(*desired_peer_mask, peer_index) &&
			TEST_FLAG(peer_mask, peer_index) &&
			*available_outgoing_voice_channel_count > 0)
		{
			if (repeater_available && repeater_peer_index == peer_index)
			{
				continue;
			}

			if (*available_outgoing_voice_channel_count == 1 && repeater_available)
			{
				bool more_than_one_peer = FLAG(peer_index) != *desired_peer_mask;
				*use_voice_repeater = *use_voice_repeater || more_than_one_peer;
				if (*use_voice_repeater)
				{
					break;
				}
			}

			SET_FLAG(*routed_peer_mask, peer_index, true);
			SET_FLAG(*desired_peer_mask, peer_index, false);
			(*available_outgoing_voice_channel_count)--;
		}
	}
}

unsigned long c_voice_routing::get_desired_peer_mask_by_player_mask(
	unsigned long desired_player_mask)
{
	unsigned long desired_peer_mask = 0;
	s_network_session_player const *session_players = voice_get_session_players();
	unsigned long player_mask = voice_get_player_mask();
	long local_peer_index = voice_get_local_peer_index();

	match_assert(THIS_FILE, 341, m_initialized);

	if (!session_players)
	{
		NETWORK_EVENT(_network_event_level_warning, ("voice:voice_routing: unable to get session players, cannot route voice"));
	}
	else if (!player_mask)
	{
		NETWORK_EVENT(_network_event_level_warning, ("voice:voice_routing: no valid session players, cannot route voice"));
	}
	else if (local_peer_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("voice:voice_routing: invalid local peer index, cannot route voice"));
	}
	else
	{
		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			if (TEST_FLAG(desired_player_mask, player_index))
			{
				if (!TEST_FLAG(player_mask, player_index))
				{
					NETWORK_EVENT(_network_event_level_warning, ("voice:voice_routing: desired player index %d is not valid", player_index));
				}
				else if (session_players[player_index].peer_index != local_peer_index &&
					session_players[player_index].peer_index != NONE)
				{
					SET_FLAG(desired_peer_mask, session_players[player_index].peer_index, true);
				}
			}
		}
	}

	return desired_peer_mask;
}
