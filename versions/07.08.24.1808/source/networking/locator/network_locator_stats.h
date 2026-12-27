#ifndef __NETWORK_LOCATOR_STATS_H__
#define __NETWORK_LOCATOR_STATS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/locator/xlocator_interface.h"

/* ---------- constants */

enum e_locator_property
{
	_locator_property_total_games = 0,
	_locator_property_public_server_games,
	_locator_property_gold_only_server_games,
	_locator_property_peer_hosted_games,
	k_locator_property_count
};

/* ---------- types */

/* the name is ours */
struct s_network_locator_stats
{
	long total_games;
	long public_server_games;
	long gold_only_server_games;
	long peer_hosted_games;
};

/* How many games the locator service knows. An assertion names m_locator_properties; the name of the class and those of its functions are ours. */
class c_network_locator_stats
{
public:
	c_network_locator_stats();

	void initialize();
	void dispose();
	void start();
	void cancel();
	bool query_pending() const;
	void get_results(s_network_locator_stats *results);

private:
	s_xuser_property m_locator_properties[k_locator_property_count];
	bool m_query_pending;
	s_xlive_overlapped m_overlapped;
};

#endif // __NETWORK_LOCATOR_STATS_H__
