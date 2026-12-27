/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/online/online_nat.h"
#include "networking/online/voice_routing.h"
#include "networking/online/voice_xbox.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\online\\voice_routing.cpp"

/* ---------- public code */

c_voice_routing::c_voice_routing()
{
	m_initialized = false;
}

void c_voice_routing::initialize()
{
	match_assert(THIS_FILE, 29, !m_initialized);

	m_repeater_peer_index = NONE;
	m_repeater_usage = _voice_repeater_usage_none;
	m_forced_repeater_peer_index = NONE;
	m_in_game_outgoing_channel_count = k_maximum_voice_peers - 1;
	m_out_of_game_outgoing_channel_count = k_maximum_voice_peers - 1;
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
	if (m_initialized)
	{
		update_repeater_peer_index();
	}
}

void c_voice_routing::get_voice_route_by_player_mask(
	unsigned long player_mask,
	s_voice_route *voice_route)
{
	match_assert(THIS_FILE, 72, voice_route);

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
	match_assert(THIS_FILE, 108, voice_route);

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
			long available_outgoing_voice_channel_count = get_outgoing_channel_count();
			if (available_outgoing_voice_channel_count > 0)
			{
				bool repeater_available = m_repeater_peer_index != NONE && m_repeater_peer_index != voice_get_local_peer_index();
				unsigned long local_peer_connectivity_mask = voice_get_local_peer_connectivity_mask();
				word routed_peer_mask = 0;
				word repeater_peer_mask = 0;
				bool use_voice_repeater = false;

				if (!TEST_FLAG(local_peer_connectivity_mask, m_repeater_peer_index))
				{
					repeater_available = false;
				}

				if (repeater_available)
				{
					if (m_repeater_usage == _voice_repeater_usage_preferred ||
						m_repeater_usage == _voice_repeater_usage_forced)
					{
						use_voice_repeater = true;
						available_outgoing_voice_channel_count = 1;
					}
				}
				else if (m_repeater_usage == _voice_repeater_usage_forced)
				{
					available_outgoing_voice_channel_count = 1;
				}

				if (!use_voice_repeater)
				{
					repeater_peer_mask = (word)(desired_peer_mask & ~local_peer_connectivity_mask);
					desired_peer_mask &= local_peer_connectivity_mask;

					if (repeater_peer_mask != 0)
					{
						use_voice_repeater = true;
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
							m_repeater_peer_index,
							&use_voice_repeater);
					}
				}

				if (repeater_available)
				{
					if (use_voice_repeater)
					{
						match_assert(THIS_FILE, 200, available_outgoing_voice_channel_count > 0);
						SET_FLAG(routed_peer_mask, m_repeater_peer_index, true);
						repeater_peer_mask |= desired_peer_mask;
					}
					else if (TEST_FLAG(desired_peer_mask, m_repeater_peer_index))
					{
						match_assert(THIS_FILE, 211, available_outgoing_voice_channel_count > 0);
						SET_FLAG(routed_peer_mask, m_repeater_peer_index, true);
						match_assert(THIS_FILE, 217, !repeater_peer_mask);
						SET_FLAG(repeater_peer_mask, m_repeater_peer_index, true);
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

long c_voice_routing::get_repeater_peer_index()
{
	long repeater_peer_index = 0;

	if (m_initialized)
	{
		repeater_peer_index = m_repeater_peer_index;
	}

	return repeater_peer_index;
}

void c_voice_routing::set_repeater_usage(
	e_voice_repeater_usage repeater_usage)
{
	if (m_initialized)
	{
		if (repeater_usage >= 0 && repeater_usage < k_voice_repeater_usage_count)
		{
			m_repeater_usage = repeater_usage;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("voice:voice_routing: failed to set repeater usage to invalid value %d", repeater_usage));
		}
	}
}

long c_voice_routing::get_outgoing_channel_count()
{
	long outgoing_channel_count = 0;

	if (m_initialized)
	{
		switch (voice_get_lifecycle())
		{
		case _voice_lifecycle_in_game:
			outgoing_channel_count = m_in_game_outgoing_channel_count;
			break;
		case _voice_lifecycle_out_of_game:
		case _voice_lifecycle_out_of_game_team_only:
			outgoing_channel_count = m_out_of_game_outgoing_channel_count;
			break;
		default:
			outgoing_channel_count = 0;
			break;
		}
	}

	return outgoing_channel_count;
}

void c_voice_routing::set_outgoing_channel_count(
	long in_game_channel_count,
	long out_of_game_channel_count)
{
	if (m_initialized)
	{
		if (in_game_channel_count >= 0 && in_game_channel_count <= k_maximum_voice_peers)
		{
			m_in_game_outgoing_channel_count = in_game_channel_count;
			NETWORK_EVENT(_network_event_level_message, ("voice:routing: set in-game channel count to %u", in_game_channel_count));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("voice:routing: failed to set in-game outgoing channel count to invalid value %d", in_game_channel_count));
		}

		if (out_of_game_channel_count >= 0 && out_of_game_channel_count <= k_maximum_voice_peers)
		{
			m_out_of_game_outgoing_channel_count = out_of_game_channel_count;
			NETWORK_EVENT(_network_event_level_message, ("voice:routing: set out-of-game channel count to %u", out_of_game_channel_count));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("voice:routing: failed to set out-of-game outgoing channel count to invalid value %d", out_of_game_channel_count));
		}
	}
}

/* ---------- private code */

void c_voice_routing::update_repeater_peer_index()
{
	c_network_session *session;

	m_repeater_peer_index = NONE;

	match_assert(THIS_FILE, 331, m_initialized);

	session = NULL;
	if (voice_get_active_session(&session))
	{
		s_network_session_membership const *membership = voice_get_active_session_membership();
		long peer_index = voice_get_local_peer_index();
		long host_peer_index = voice_get_host_peer_index();

		if (membership != NULL && peer_index != NONE && host_peer_index != NONE)
		{
			if (peer_index == host_peer_index)
			{
				long best_repeater_peer_index = NONE;
				long best_upstream_bandwidth = 0;

				for (long candidate_peer_index = 0; candidate_peer_index < membership->peer_count; candidate_peer_index++)
				{
					s_network_session_peer const *peer = &membership->peers[candidate_peer_index];
					if (peer_index != candidate_peer_index &&
						peer->properties.nat_type != _online_nat_type_strict &&
						peer->properties.estimated_downstream_bandwidth_bps >= g_network_configuration.bandwidth.minimum_voice_repeater_downstream_bandwidth_bps &&
						peer->properties.estimated_upstream_bandwidth_bps >= g_network_configuration.bandwidth.minimum_voice_repeater_upstream_bandwidth_bps &&
						peer->properties.connectivity.connectivity_mask == MASK(membership->peer_count) &&
						peer->properties.estimated_upstream_bandwidth_bps > best_upstream_bandwidth)
					{
						best_repeater_peer_index = candidate_peer_index;
						best_upstream_bandwidth = peer->properties.estimated_upstream_bandwidth_bps;
					}
				}

				if (best_repeater_peer_index == NONE && !voice_lifecycle_in_game())
				{
					best_repeater_peer_index = peer_index;
				}

				if (m_forced_repeater_peer_index != NONE)
				{
					best_repeater_peer_index = m_forced_repeater_peer_index;
				}

				if (session->get_voice_repeater_peer_index() != best_repeater_peer_index)
				{
					session->host_parameters_set_voice_repeater_index(best_repeater_peer_index);
				}

				m_repeater_peer_index = best_repeater_peer_index;
			}
			else
			{
				m_repeater_peer_index = session->get_voice_repeater_peer_index();
			}
		}
	}
}

/* ---------- public code */

void c_voice_routing::set_forced_repeater_peer_index(
	long peer_index)
{
	if (m_initialized)
	{
		m_forced_repeater_peer_index = peer_index;
	}
}

/* ---------- private code */

void c_voice_routing::consume_voice_channels_by_desired_peer_mask(
	unsigned long *desired_peer_mask,
	unsigned long peer_mask,
	word *routed_peer_mask,
	long *available_outgoing_voice_channel_count,
	bool repeater_available,
	long repeater_peer_index,
	bool *use_voice_repeater)
{
	match_assert(THIS_FILE, 427, desired_peer_mask);
	match_assert(THIS_FILE, 428, routed_peer_mask);
	match_assert(THIS_FILE, 429, available_outgoing_voice_channel_count);
	match_assert(THIS_FILE, 430, use_voice_repeater);

	if (repeater_available)
	{
		match_assert(THIS_FILE, 434, repeater_peer_index != NONE);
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

	match_assert(THIS_FILE, 493, m_initialized);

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
