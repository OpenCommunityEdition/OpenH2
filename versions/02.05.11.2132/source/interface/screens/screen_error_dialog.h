#ifndef __SCREEN_ERROR_DIALOG_H__
#define __SCREEN_ERROR_DIALOG_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

/* what the dialog says: the number of a string in the string list of the screen */
enum e_error_message
{
	_error_message_confirm_controller_sign_out = 12,
	k_number_of_user_interface_error_messages = 35
};

/* ---------- forward declarations */

class c_text_widget;

/* ---------- classes */

class c_screen_error_dialog : public c_screen_widget
{
public:
	c_screen_error_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual bool handle_event(s_event_record *event);

	void set_error_message(e_error_message error_message)
	{
		m_error_message = error_message;
	}

protected:
	e_error_message m_error_message;
	c_text_widget *m_error_text;
};

/* ---------- prototypes */

void display_error_dialog_ok(e_error_message error_message, e_window_index window_index, char controller_index, void (*ok_callback)());
void display_error_dialog_ok_cancel(e_error_message error_message, e_window_index window_index, char controller_index, void (*ok_callback)(), void (*cancel_callback)());

#endif // __SCREEN_ERROR_DIALOG_H__
