#ifndef __ONLINE_H__
#define __ONLINE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/online/online_task.h"
#include "networking/transport/transport_security.h"

/* ---------- types */

#ifdef _XBOX
struct _XONLINE_USER;
typedef _XONLINE_USER s_online_user;
#else
struct s_online_user
{
	long unused;
};
#endif

struct s_file_time
{
	dword low_date_time;
	dword high_date_time;
};

#pragma pack(push, 4)
struct s_xuid
{
	unsigned __int64 userid;
	unsigned long user_flags;
};
#pragma pack(pop)

/* ---------- prototypes */

void online_initialize(void);
void online_dispose(void);
void online_begin_title_update(void);
long online_logon_players(s_online_user players[k_number_of_controllers]);
e_online_logon_result online_get_player_logon_results(long task_index);
void online_logout_players(long task_index);

#endif // __ONLINE_H__
