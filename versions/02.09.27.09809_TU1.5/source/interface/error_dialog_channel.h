#ifndef __ERROR_DIALOG_CHANNEL_H__
#define __ERROR_DIALOG_CHANNEL_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_channel.h"

/* ---------- types */

struct s_hardware_error
{
	long type;
	long controller_index;
};

/* ---------- classes */

class c_hardware_error_dialog_channel : public c_user_interface_channel
{
public:
	c_hardware_error_dialog_channel();
	virtual void update();

private:
	s_hardware_error m_error;
	byte unknown40[0x4];
};

class c_game_error_dialog_channel : public c_user_interface_channel
{
public:
	c_game_error_dialog_channel();
};

#endif // __ERROR_DIALOG_CHANNEL_H__
