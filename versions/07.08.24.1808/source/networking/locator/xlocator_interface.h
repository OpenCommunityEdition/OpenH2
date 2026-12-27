#ifndef __XLOCATOR_INTERFACE_H__
#define __XLOCATOR_INTERFACE_H__
#pragma once

/* What the game calls in xlive.dll to list and to advertise servers. halo2.exe imports it by ordinal; the names of the functions are in its texts, those of the types and members follow the public documentation of Games for Windows - LIVE. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- constants */

/* s_xuser_data::type; the names are in the assertions */
enum
{
	XUSER_DATA_TYPE_CONTEXT = 0,
	XUSER_DATA_TYPE_INT32,
	XUSER_DATA_TYPE_INT64,
	XUSER_DATA_TYPE_DOUBLE,
	XUSER_DATA_TYPE_UNICODE
};

/* s_xlocator_filter::comparison_operator; the filters of c_network_locator_search show what they mean */
enum
{
	_xlocator_operator_equal = 0x01,
	_xlocator_operator_not_equal = 0x02,
	_xlocator_operator_greater = 0x04,
	_xlocator_operator_greater_or_equal = 0x08,
	_xlocator_operator_less = 0x10,
	_xlocator_operator_less_or_equal = 0x20,
	_xlocator_operator_substring = 0x40
};

enum e_xlocator_server_type
{
	_xlocator_server_type_public = 0,
	_xlocator_server_type_gold_only,
	_xlocator_server_type_peer_hosted
};

/* The properties of a server. The high bits are the type of the value. Those below 0x8207 belong to the service, the others to the game; the names are ours. */
enum e_locator_property_id
{
	_locator_property_id_total_games = 0x10008101,
	_locator_property_id_public_server_games = 0x10008102,
	_locator_property_id_gold_only_server_games = 0x10008103,
	_locator_property_id_peer_hosted_games = 0x10008104,

	_locator_property_id_server_type = 0x10008202,
	_locator_property_id_maximum_public_slots = 0x10008203,
	_locator_property_id_maximum_private_slots = 0x10008204,
	_locator_property_id_open_public_slots = 0x10008205,
	_locator_property_id_open_private_slots = 0x10008206,

	_locator_property_id_game_1_map_id = 0x10008207,
	_locator_property_id_game_1_teams_enabled = 0x10008208,
	_locator_property_id_game_1_engine_type = 0x10008209,
	_locator_property_id_game_2_map_id = 0x1000820a,
	_locator_property_id_game_2_teams_enabled = 0x1000820b,
	_locator_property_id_game_2_engine_type = 0x1000820c,
	_locator_property_id_executable_type = 0x1000820d,
	_locator_property_id_executable_version = 0x1000820e,
	_locator_property_id_compatible_version = 0x1000820f,
	_locator_property_id_privacy_mode = 0x10008210,
	_locator_property_id_life_cycle_state = 0x10008211,
	_locator_property_id_session_language = 0x10008212,
	_locator_property_id_strings_checked = 0x10008213,
	_locator_property_id_region = 0x10008231,

	_locator_property_id_couch_session_id = 0x2000821b,
	_locator_property_id_host_xuid = 0x2000822f,

	_locator_property_id_session_description = 0x40008225,
	_locator_property_id_game_1_custom_map_name = 0x40008226,
	_locator_property_id_game_1_custom_map_hash = 0x40008227,
	_locator_property_id_game_1_variant_name = 0x40008228,
	_locator_property_id_game_2_custom_map_name = 0x40008229,
	_locator_property_id_game_2_custom_map_hash = 0x4000822a,
	_locator_property_id_game_2_variant_name = 0x4000822b,
	_locator_property_id_owner_gamertag = 0x4000822c,
	_locator_property_id_session_name = 0x40008230
};

/* ---------- types */

struct s_xuser_data
{
	byte type;
	union
	{
		long integer;
		__int64 integer64;
		double real64;
		struct
		{
			unsigned long size;
			wchar_t *data;
		} string;
	};
};

struct s_xuser_property
{
	unsigned long id;
	s_xuser_data value;
};

struct s_xlocator_filter
{
	s_xuser_property property;
	unsigned long comparison_operator;
};

/* one of the filters has to fit; a server has to fit all groups */
struct s_xlocator_filter_group
{
	unsigned long filter_count;
	s_xlocator_filter *filters;
};

struct s_xlocator_sorter
{
	unsigned long property_id;
	unsigned long direction;
};

struct s_xlocator_search_result
{
	unsigned __int64 server_id;
	unsigned long server_type;
	byte server_address[36];
	byte session_id[8];
	byte session_key[16];
	unsigned long maximum_public_slots;
	unsigned long maximum_private_slots;
	unsigned long filled_public_slots;
	unsigned long filled_private_slots;
	unsigned long property_count;
	s_xuser_property *properties;
};

/* ---------- prototypes */

extern "C"
{
	unsigned long __stdcall XUserGetName(unsigned long user_index, char *name, unsigned long name_size);
	unsigned long __stdcall XLocatorCreateServerEnumerator(unsigned long user_index, unsigned long item_count, unsigned long required_property_id_count, unsigned long const *required_property_ids, unsigned long filter_group_count, s_xlocator_filter_group const *filter_groups, unsigned long sorter_count, s_xlocator_sorter const *sorters, unsigned long *buffer_size, void **enumerator);
	long __stdcall XLocatorGetServiceProperty(unsigned long user_index, unsigned long property_count, s_xuser_property *properties, s_xlive_overlapped *overlapped);
}

#endif // __XLOCATOR_INTERFACE_H__
