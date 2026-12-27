#ifndef __ONLINE_TASK_XBOX_H__
#define __ONLINE_TASK_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/online_nat.h"
#include "networking/online/online_task.h"
#include "networking/online/online_xbox.h"

/* ---------- forward declarations */

struct _XONLINE_USER;
struct s_xuid;
enum string_id;

/* ---------- constants */

enum
{
	k_number_of_online_services = 13
};

/* ---------- types */

struct s_online_service
{
	dword service_id;
	dword required;
	bool granted;
};

/* ---------- prototypes */

void online_task_display_active_tasks(void);
s_online_task *online_task_try_and_get(long task_index);
e_online_nat_type online_get_nat_type(void);
void online_get_title_name_string(dword title_id, wchar_t *string, long length);
void online_task_dispose(long task_index);
inline s_xuid const *online_user_get_xuid(_XONLINE_USER const *user);
dword online_get_latest_hresult(s_online_task *task);
long init_string_verify_task(e_controller_index controller_index, wchar_t *string);
long xonline_string_verify_get_results(long task_index);
inline bool online_user_is_valid(_XONLINE_USER const *user);
void online_begin_title_update(void);
void online_initialize(void);
void online_dispose(void);
void online_update(void);
bool online_change_logon_users_task_in_progress(void);
long online_get_new_logon_task(void);
long online_get_new_task(void);
void online_stop_all_tasks(void);
s_online_task *online_task_get(long task_index);
e_online_task_status online_task_get_status(long task_index);
e_online_task_type online_task_get_type(long task_index);
long online_task_find_by_type_and_controller(e_online_task_type task_type, e_controller_index controller_index);
long online_task_count_by_type_and_controller(e_online_task_type task_type, e_controller_index controller_index);
e_online_logon_user_result online_get_logon_user_result(void);
char *online_task_type_to_string(e_online_task_type task_type);
void online_task_set_for_auomtatic_disposal(long task_index);
void online_task_process_until_complete(long task_index);
void online_task_recycle(long generic_task_index);
long online_continue_task(s_online_task *task);
bool online_should_use_prerelease_settings(void);
string_id online_task_get_primary_string_id(long task_index);
string_id online_task_get_secondary_string_id(long task_index);

/* ---------- globals */

extern s_online_service online_services_used_by_title[k_number_of_online_services];

extern "C" unsigned long __stdcall XUserGetXUID(unsigned long user_index, unsigned __int64 *xuid);

/* ---------- inline functions */

/* new in 2007, the name is ours */
inline bool online_get_controller_xuid(e_controller_index controller_index, s_xuid *xuid)
{
	return XUserGetXUID(controller_index, &xuid->userid) == 0;
}

inline s_xuid const *online_user_get_xuid(_XONLINE_USER const *user)
{
	s_xuid const *result = NULL;

	if (user != NULL)
	{
		result = &user->xuid;
	}

	return result;
}

inline bool online_user_is_valid(_XONLINE_USER const *user)
{
	bool valid = false;

#ifdef _XBOX
	if (user != NULL && user->xuid.userid != 0)
	{
		valid = true;
	}
#endif

	return valid;
}

#endif // __ONLINE_TASK_XBOX_H__
