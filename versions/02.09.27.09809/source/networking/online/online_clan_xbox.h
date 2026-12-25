#ifndef __ONLINE_CLAN_XBOX_H__
#define __ONLINE_CLAN_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/online/online.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

enum
{
	k_maximum_clans_per_player = 8,
	k_maximum_clan_name_length = 16,
	k_maximum_clan_description_length = 256,
	k_maximum_clan_motto_length = 256,
	k_maximum_clan_url_length = 256,
	k_maximum_clan_data_size = 100,
	k_maximum_clan_member_data_size = 100
};

enum e_game_clan_privilege_level
{
	_game_clan_privilege_level_none = NONE,

	_game_clan_privilege_level_recruit = 0,
	_game_clan_privilege_level_member,
	_game_clan_privilege_level_staff,
	_game_clan_privilege_level_overlord,
	NUMBER_OF_CLAN_PRIVILEGE_LEVELS
};

/* s_clan_member_properties::privileges, XONLINE_TEAM_LIVE_PERMISSIONS */
enum
{
	_clan_privilege_delete_bit = 0,
	_clan_privilege_modify_data_bit,
	_clan_privilege_modify_member_permissions_bit,
	_clan_privilege_delete_member_bit,
	_clan_privilege_recruit_members_bit
};

/* ---------- types */

/* These are Xbox Live's teams: XONLINE_TEAM_PROPERTIES, XONLINE_TEAM, XONLINE_TEAM_MEMBER_PROPERTIES and XONLINE_TEAM_MEMBER. */
#pragma pack(push, 1)
struct s_online_clan_data
{
	wchar_t name[k_maximum_clan_name_length];
	wchar_t description[k_maximum_clan_description_length];
	wchar_t motto[k_maximum_clan_motto_length];
	wchar_t url[k_maximum_clan_url_length];
	word data_size;
	byte data[k_maximum_clan_data_size];
};

struct s_online_clan
{
	s_xuid xuid;
	s_online_clan_data data;
	dword flags;
	s_file_time creation_time;
	dword member_count;
};

struct s_clan_member_properties
{
	union
	{
		dword privileges;                            /* for Xbox Live */
		e_game_clan_privilege_level privilege_level; /* what online_clan_member_get_details makes of them */
	};
	word data_size;
	byte data[k_maximum_clan_member_data_size];
};

struct s_clan_member
{
	s_xuid xuid;
	char gamertag[XONLINE_GAMERTAG_SIZE];
	s_clan_member_properties properties;
	dword flags;
	s_file_time join_time;
};
#pragma pack(pop)

/* ---------- prototypes */

dword online_clan_build_magical_flags_for_someone_who_sent_us_a_clan_invite(void);
void online_clan_enumerate_for_user(long task_index, long *count, s_xuid *const clan_xuids);
void online_clan_get_details(long task_index, s_xuid const *clan_xuid, s_online_clan *clan);
void online_clan_member_get_details(long task_index, s_xuid const *member_xuid, s_clan_member *member_data);
bool online_clan_member_has_sent_recruitment_message(s_clan_member const *member);
bool online_clan_member_is_recruit(s_clan_member const *member);
void online_clan_members_enumerate(long task_index, long *count, s_xuid *const member_list);
long online_clan_members_get(e_controller_index controller, s_xuid const *clan_xuid);
long online_user_get_clans(e_controller_index controller, s_xuid const *player_xuid);
long online_clan_remove(e_controller_index controller, s_xuid const *clan_xuid, s_xuid const *member_xuid);
long online_clan_delete(e_controller_index controller, s_xuid const *clan_xuid);
long online_clan_create(e_controller_index controller, s_online_clan_data const *clan_data);
long online_clan_update(e_controller_index controller, s_xuid const *clan_xuid, s_online_clan_data const *clan_data);
long online_clan_answer_membership_request(e_controller_index controller, s_xuid const *clan_xuid, e_online_peer_reply reply);
long online_clan_member_set_details(e_controller_index controller, s_xuid const *clan_xuid, s_clan_member const *member_data);

#endif // __ONLINE_CLAN_XBOX_H__
