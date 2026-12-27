#ifndef __NETWORK_LOCATOR_AGGREGATOR_H__
#define __NETWORK_LOCATOR_AGGREGATOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/locator/network_locator_search.h"

/* ---------- constants */

/* the searches in the order in which they run; the names are ours */
enum e_network_search_type
{
	_network_search_type_friends = 0,
	_network_search_type_favorites,
	_network_search_type_own_servers,
	_network_search_type_own_region,
	_network_search_type_all,
	k_network_search_type_count
};

/* ---------- types */

/* Runs one search after the other until enough servers are found. The events call it "aggregator"; the name of the class and those of its functions are ours. */
class c_network_locator_aggregator
{
public:
	c_network_locator_aggregator();

	void initialize();
	void dispose();
	bool search_active() const;
	void start(s_network_search_criteria const *criteria);
	void cancel();
	long get_results(s_available_session *sessions, unsigned long maximum_session_count);

private:
	enum
	{
		k_maximum_favorites = 100,
		k_maximum_friend_sessions = 100
	};

	bool start_next_search();

	unsigned long m_favorite_count;
	unsigned long m_friend_session_count;
	unsigned __int64 m_favorites[k_maximum_favorites];
	unsigned __int64 m_friend_sessions[k_maximum_friend_sessions];
	long m_search_type;
	c_network_locator_search m_search;
	bool m_criteria_valid;
	s_network_search_criteria m_criteria;
};

#endif // __NETWORK_LOCATOR_AGGREGATOR_H__
