/* Searches among the servers of friends and favorites first and among all others last. No assertion of the program names this file: its name is a guess. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_guide.h"
#include "networking/locator/network_locator_aggregator.h"
#include "networking/network_event.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/transport/transport_security.h"

/* ---------- code */

c_network_locator_aggregator::c_network_locator_aggregator()
{
}

void c_network_locator_aggregator::initialize()
{
	m_favorite_count = 0;
	m_friend_session_count = 0;
	m_search_type = NONE;
	m_criteria_valid = false;
	csmemset(m_favorites, 0, sizeof(m_favorites));
	csmemset(m_friend_sessions, 0, sizeof(m_friend_sessions));
	csmemset(&m_criteria, 0, sizeof(m_criteria));
	m_search.initialize();
}

void c_network_locator_aggregator::dispose()
{
	m_search.dispose();
}

bool c_network_locator_aggregator::search_active() const
{
	return m_search.search_active();
}

void c_network_locator_aggregator::start(
	s_network_search_criteria const *criteria)
{
	cancel();

	if (criteria != NULL)
	{
		m_criteria_valid = true;
		csmemcpy(&m_criteria, criteria, sizeof(m_criteria));
	}

	if (!user_interface_guide_get()->has_user_created_content_privilege())
	{
		m_criteria.map_origin = _network_search_map_origin_built_in;
	}

	start_next_search();
}

void c_network_locator_aggregator::cancel()
{
	m_search.cancel();
	initialize();
}

long c_network_locator_aggregator::get_results(
	s_available_session *sessions,
	unsigned long maximum_session_count)
{
	long session_count = m_search.get_results(sessions, maximum_session_count);

	if (!m_search.search_active() && !start_next_search())
	{
		cancel();
	}

	return session_count;
}

bool c_network_locator_aggregator::start_next_search()
{
	bool favorites_only = m_criteria_valid ? TEST_BIT(m_criteria.flags, _network_search_criteria_favorites_only_bit) : false;
	bool search_started = false;

	while (!search_started && m_search_type < k_network_search_type_count - 1)
	{
		m_search_type++;
		NETWORK_EVENT(_network_event_level_message, ("network search:aggregator: starting search type %d", m_search_type));

		switch (m_search_type)
		{
		case _network_search_type_friends:
			if (!favorites_only)
			{
				c_panorama_friends *friends = panorama_friends_get();
				m_friend_session_count = friends->get_friend_sessions((s_transport_secure_identifier *)m_friend_sessions, k_maximum_friend_sessions);
				if (m_friend_session_count > 0)
				{
					m_search.start(false, &m_criteria, m_friend_sessions, m_friend_session_count, NULL, 0, false, false);
					search_started = true;
				}
			}
			break;
		case _network_search_type_favorites:
			{
				c_panorama_favorites *favorites = panorama_favorites_get();
				m_favorite_count = favorites->get_favorites(m_favorites, k_maximum_favorites);
				if (m_favorite_count > 0)
				{
					m_search.start(false, &m_criteria, NULL, 0, m_favorites, m_favorite_count, false, false);
					search_started = true;
				}
			}
			break;
		case _network_search_type_own_servers:
			m_search.start(true, &m_criteria, NULL, 0, NULL, 0, false, false);
			search_started = true;
			break;
		case _network_search_type_own_region:
			if (!favorites_only)
			{
				m_search.start(false, &m_criteria, NULL, 0, NULL, 0, false, true);
				search_started = true;
			}
			break;
		case _network_search_type_all:
			if (!favorites_only)
			{
				m_search.start(false, &m_criteria, NULL, 0, NULL, 0, false, false);
				search_started = true;
			}
			break;
		}
	}

	return search_started;
}
