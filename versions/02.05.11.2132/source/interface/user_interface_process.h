#ifndef __USER_INTERFACE_PROCESS_H__
#define __USER_INTERFACE_PROCESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"

/* ---------- constants */

enum e_user_interface_process_id
{
	_process_controller_sign_in = 0,
	_process_controller_sign_out
};

/* ---------- classes */

/* Something that takes a while and belongs to a screen. */
class c_user_interface_process
{
public:
	c_user_interface_process(e_screen_id owner_screen_id, e_user_interface_process_id process_id);
	virtual void update();

	e_screen_id get_owner_screen_id()
	{
		return m_owner_screen_id;
	}

	e_user_interface_process_id get_process_id()
	{
		return m_process_id;
	}

protected:
	e_screen_id m_owner_screen_id;
	e_user_interface_process_id m_process_id;
};

/* ---------- inline code */

inline void ui_track_delete(c_user_interface_process *process)
{
	user_interface_free(process);
}

#endif // __USER_INTERFACE_PROCESS_H__
