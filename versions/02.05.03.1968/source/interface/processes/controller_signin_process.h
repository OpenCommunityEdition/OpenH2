#ifndef __CONTROLLER_SIGNIN_PROCESS_H__
#define __CONTROLLER_SIGNIN_PROCESS_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_process.h"

/* ---------- classes */

class c_controller_sign_in_process : public c_user_interface_process
{
public:
	c_controller_sign_in_process(e_screen_id owner_screen_id) :
		c_user_interface_process(owner_screen_id, _process_controller_sign_in),
		m_active(true),
		m_selected_profile(false),
		m_selected_gamertag(false),
		m_cancelled_profile_selection(false),
		m_cancelled_gamertag_selection(false)
	{
	}

	bool get_active()
	{
		return m_active;
	}

	void set_cancelled_gamertag_selection()
	{
		m_active = false;
		m_cancelled_gamertag_selection = true;
	}

	void set_cancelled_profile_selection()
	{
		m_active = false;
		m_cancelled_profile_selection = true;
	}

	void set_selected_gamertag()
	{
		m_active = false;
		m_selected_gamertag = true;
	}

	void set_selected_profile()
	{
		m_selected_profile = true;
	}

protected:
	bool m_active;
	bool m_selected_profile;
	bool m_selected_gamertag;
	bool m_cancelled_profile_selection;
	bool m_cancelled_gamertag_selection;
};

#endif // __CONTROLLER_SIGNIN_PROCESS_H__
