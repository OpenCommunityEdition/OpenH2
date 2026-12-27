#ifndef __GAMESHELL_CHANNEL_H__
#define __GAMESHELL_CHANNEL_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_channel.h"

/* ---------- classes */

class c_gameshell_channel : public c_channel_with_history
{
public:
	c_gameshell_channel();
};

#endif // __GAMESHELL_CHANNEL_H__
