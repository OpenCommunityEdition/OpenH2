#ifndef __ONLINE_MUTE_LIST_XBOX_H__
#define __ONLINE_MUTE_LIST_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"

/* ---------- forward declarations */

struct _XONLINE_MUTELISTUSER;
struct s_xuid;

/* ---------- prototypes */

bool online_mutelist_controller_muting_player(e_controller_index controller_index, s_xuid const *xuid);
void online_mutelist_add(e_controller_index controller_index, _XONLINE_MUTELISTUSER const *player);
void online_mutelist_remove(e_controller_index controller_index, _XONLINE_MUTELISTUSER const *player);
void online_mutelist_initialize(e_controller_index controller_index);
void online_mutelist_dispose(e_controller_index controller_index);
void online_mutelist_get(e_controller_index controller_index);
void online_mutelist_startup(e_controller_index controller_index);
_XONLINE_MUTELISTUSER const *online_mutelist_get_list(e_controller_index controller_index, long *mutelist_count);

#endif // __ONLINE_MUTE_LIST_XBOX_H__
