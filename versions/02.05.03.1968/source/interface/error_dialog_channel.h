#ifndef __ERROR_DIALOG_CHANNEL_H__
#define __ERROR_DIALOG_CHANNEL_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_channel.h"

/* ---------- constants */

enum
{
	k_maximum_queued_errors = 4
};

/* ---------- types */

struct s_queued_error
{
	long type;
	long controller_index;
};

/* ---------- classes */

class c_error_dialog_channel : public c_user_interface_channel
{
public:
	c_error_dialog_channel();
	virtual void initialize();
	virtual void initialize_for_new_map();
	virtual void dispose_from_old_map();

private:
	s_queued_error m_errors[k_maximum_queued_errors];
};

#endif // __ERROR_DIALOG_CHANNEL_H__
