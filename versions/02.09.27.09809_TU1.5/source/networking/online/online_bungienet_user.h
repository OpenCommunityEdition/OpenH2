#ifndef __ONLINE_BUNGIENET_USER_H__
#define __ONLINE_BUNGIENET_USER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_bungienet_user
{
	_bungienet_user_unknown = 0,
	_bungienet_user_none,
	_bungienet_user_cheater = 4,
	_bungienet_user_super_user = 7,
	k_bungienet_user_count
};

/* ---------- prototypes */

void bungienet_user_begin_download(void);

#endif // __ONLINE_BUNGIENET_USER_H__
