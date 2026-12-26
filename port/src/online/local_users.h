#ifndef __LOCAL_USERS_H__
#define __LOCAL_USERS_H__
#pragma once

/* ---------- headers */

#include "interface/controllers.h"
#include <SDL3/SDL.h>
#include <stddef.h>

/* ---------- constants */

enum
{
	k_number_of_users = 4
};

/* ---------- types */

#pragma pack(push, 4)
struct s_xuid
{
	Uint64 userid;
	Uint32 user_flags;
};
#pragma pack(pop)

static_assert(sizeof(s_xuid) == 12 && alignof(s_xuid) == 4 && offsetof(s_xuid, user_flags) == 8);

struct s_local_user
{
	long controller_index;
	long profile_index;
	s_xuid user_identifier;
	s_xuid online_user;
};

class c_local_users
{
public:
	explicit c_local_users(Uint8 const (&unique_id)[6]);
	long set_player_profile(long controller_index, long profile_index);
	s_local_user const *get(long user_index) const;
	bool set_online_user(long user_index, s_xuid account);
	bool sign_in_guest(long user_index, long sponsor_index);
	void sign_out(long user_index);
	void switch_to_offline(void);

private:
	Uint64 m_machine_identifier;
	s_local_user m_users[k_number_of_users];
};

#endif
