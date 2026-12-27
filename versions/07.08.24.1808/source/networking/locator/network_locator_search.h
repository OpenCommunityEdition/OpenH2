#ifndef __NETWORK_LOCATOR_SEARCH_H__
#define __NETWORK_LOCATOR_SEARCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/locator/xlocator_interface.h"
#include "networking/network_game_definitions.h"

/* ---------- constants */

/* s_network_search_criteria::flags; the names are ours */
enum e_network_search_criteria_flags
{
	_network_search_criteria_map_bit = 0,
	_network_search_criteria_game_engine_bit,
	_network_search_criteria_variant_name_bit,
	_network_search_criteria_no_public_servers_bit,
	_network_search_criteria_server_hosting_bit,
	_network_search_criteria_maximum_slots_bit,
	_network_search_criteria_favorites_only_bit,
	_network_search_criteria_session_description_bit,
	_network_search_criteria_full_games_bit,
	k_network_search_criteria_flag_count
};

enum e_network_search_map_origin
{
	_network_search_map_origin_any = 0,
	_network_search_map_origin_custom,
	_network_search_map_origin_built_in
};

enum e_network_search_server_hosting
{
	_network_search_server_hosting_any = 0,
	_network_search_server_hosting_dedicated,
	_network_search_server_hosting_peer
};

/* ---------- forward declarations */

struct s_available_session;

/* ---------- types */

/* what a user looks for among the servers; the names are ours */
struct s_network_search_criteria
{
	word flags;
	s_network_game_description game;
	long map_origin;
	long server_hosting;
	long maximum_slots;
	wchar_t session_description[128];
};

/* A search for servers with XLocatorCreateServerEnumerator. The assertions name some of the members; the name of the class and those of its functions are ours. */
class c_network_locator_search
{
public:
	c_network_locator_search();

	void initialize();
	void dispose();
	bool search_active() const;
	void start(
		bool own_servers_only,
		s_network_search_criteria const *criteria,
		unsigned __int64 const *couch_session_ids,
		unsigned long couch_session_id_count,
		unsigned __int64 const *host_xuids,
		unsigned long host_xuid_count,
		bool allow_private_sessions,
		bool own_region_only);
	void cancel();
	long get_results(s_available_session *sessions, unsigned long maximum_session_count);

private:
	enum
	{
		k_maximum_results_per_enumeration = 100,
		k_maximum_reallocation_attempts = 1,
		k_max_filters = 100,
		k_max_filter_groups = 15,
		k_maximum_filter_string_length = 64
	};

	void begin_enumeration();
	bool allocate_result_buffer(unsigned long size);
	bool session_compatible(s_available_session const *session) const;
	bool session_accessible(s_available_session const *session) const;
	bool decode_search_result(s_xlocator_search_result const *in_search_result, s_available_session *out_session) const;
	void clear_filters();
	void add_criteria(s_network_search_criteria const *criteria);
	void add_couch_session_ids(unsigned __int64 const *session_ids, unsigned long session_id_count);
	void add_host_xuids(unsigned __int64 const *xuids, unsigned long xuid_count);
	void add_u64s(unsigned __int64 const *u64s, unsigned long u64_count, unsigned long property_id);
	void add_own_servers();
	void add_own_region();

	unsigned long m_result_buffer_size;
	s_xlocator_search_result *m_result_buffer;
	unsigned long m_result_count;
	unsigned long m_result_offset;
	unsigned long m_reallocation_attempts;
	unsigned long m_filter_count;
	unsigned long m_filter_group_count;
	s_xlocator_filter m_filters[k_max_filters];
	s_xlocator_filter_group m_filter_groups[k_max_filter_groups];
	wchar_t m_session_description[k_maximum_filter_string_length];
	wchar_t m_custom_map_hash[k_maximum_filter_string_length];
	wchar_t m_variant_name[k_maximum_filter_string_length];
	wchar_t m_gamertag[k_xlive_gamertag_size];
	bool m_allow_private_sessions;
	bool m_search_active;
	bool m_enumeration_pending;
	s_xlive_overlapped m_overlapped;
	void *m_enumerator;
};

#endif // __NETWORK_LOCATOR_SEARCH_H__
