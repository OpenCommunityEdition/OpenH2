#ifndef __NETWORK_SEARCH_H__
#define __NETWORK_SEARCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_allocation_base;
struct s_available_session;

/* ---------- prototypes */

void network_search_active(bool active);
bool network_search_is_complete();
s_available_session *network_search_session(long session_index);
long network_search_session_count();
bool network_search_start(bool xbox_live, long maximum_sessions, c_allocation_base *session_allocator);
void network_search_stop();
bool network_search_initialize();
void network_search_dispose();

#endif // __NETWORK_SEARCH_H__
