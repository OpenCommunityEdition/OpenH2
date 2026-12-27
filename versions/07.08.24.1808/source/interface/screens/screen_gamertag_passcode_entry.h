#ifndef __SCREEN_GAMERTAG_PASSCODE_ENTRY_H__
#define __SCREEN_GAMERTAG_PASSCODE_ENTRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum
{
	k_gamertag_passcode_length = 4
};

/* ---------- forward declarations */

class c_bitmap_widget;

/* ---------- classes */

class c_screen_gamertag_passcode_entry : public c_screen_widget
{
public:
	c_screen_gamertag_passcode_entry(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

protected:
	byte m_passcode[k_gamertag_passcode_length];
	unsigned long m_passcode_index;
	c_bitmap_widget *m_passcode_bitmaps[k_gamertag_passcode_length];
};

#endif // __SCREEN_GAMERTAG_PASSCODE_ENTRY_H__
