#ifndef __NETWORK_SEARCH_H__
#define __NETWORK_SEARCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_allocation_base;
struct s_available_session;
struct s_network_search_criteria;
struct s_network_squad_status_data;

/* ---------- prototypes */

void network_search_update();
void network_search_active(bool active);
bool network_search_is_complete();
s_available_session *network_search_session(long session_index);
long network_search_session_count();
bool network_search_start(bool xbox_live, long maximum_sessions, c_allocation_base *session_allocator);
void network_search_stop();
bool network_search_initialize();
void network_search_dispose();
bool network_search_start(bool xbox_live, long maximum_sessions, s_network_search_criteria const *criteria);
bool network_search_can_restart(bool xbox_live);
void network_search_end();
void network_search_clear_qos_reply();
void network_search_set_qos_reply(s_network_squad_status_data const *game_status);
void network_search_check_strings(s_network_squad_status_data *game_status);
void network_search_update_advertisement();
void network_search_stop_qos();
void network_search_update_qos();

#endif // __NETWORK_SEARCH_H__
