#ifndef __ONLINE_BUNGIENET_USER_FILE_H__
#define __ONLINE_BUNGIENET_USER_FILE_H__
#pragma once

/* ---------- headers */

#include "networking/logic/storage/network_storage_item.h"
#include "networking/online/online_bungienet_user.h"

/* ---------- types */

struct s_bungienet_user : public s_network_storage_file_header
{
	e_bungienet_user bungienet_user;
	byte unknown14[0x300];
};

/* ---------- prototypes */

bool bungienet_user_valid(long bungienet_user);

#endif // __ONLINE_BUNGIENET_USER_FILE_H__
