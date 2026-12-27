#ifndef __NETWORK_MATCHMAKING_SEARCH_H__
#define __NETWORK_MATCHMAKING_SEARCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_available_session;

/* ---------- prototypes */

void network_matchmaking_session_search_end();
bool network_matchmaking_session_search_begin(long maximum_session_count, s_available_session *session_storage);
bool network_matchmaking_sesssion_search_is_complete();
bool network_matchmaking_session_search_initialize();
void network_matchmaking_session_search_dispose();
void network_matchmaking_session_search_update();

#endif // __NETWORK_MATCHMAKING_SEARCH_H__
