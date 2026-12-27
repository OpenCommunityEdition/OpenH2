#ifndef __CONTROLLER_SIGNOUT_PROCESS_H__
#define __CONTROLLER_SIGNOUT_PROCESS_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_process.h"

/* ---------- classes */

class c_controller_sign_out_process : public c_user_interface_process
{
public:
	c_controller_sign_out_process(e_screen_id owner_screen_id, char controller_index);
	virtual void update();

	void set_cancelled();
	void set_process_complete(short actions);

	bool get_active()
	{
		return m_active;
	}

protected:
	char m_controller_index;
	bool m_active;
};

/* ---------- prototypes */

c_controller_sign_out_process *initiate_controller_signout_process(e_screen_id owner_screen_id, char controller_index);

#endif // __CONTROLLER_SIGNOUT_PROCESS_H__
