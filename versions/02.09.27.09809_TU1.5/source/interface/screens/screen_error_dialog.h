#ifndef __SCREEN_ERROR_DIALOG_H__
#define __SCREEN_ERROR_DIALOG_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_window.h"
#include "memory/static_arrays.h"

/* ---------- classes */

class c_screen_error_dialog : public c_screen_widget
{
public:
	c_screen_error_dialog(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void update();
	virtual bool handle_event(s_event_record *event);

	void set_error(e_ui_error error_code, e_error_display_data_reason reason);
	void set_title_and_message(wchar_t const *title, wchar_t const *message);

	e_ui_error get_error()
	{
		return m_error;
	}

	void set_update_callback(bool (*update_callback)(c_screen_error_dialog *, e_ui_error))
	{
		m_update_callback = update_callback;
	}

	void set_default_button(c_enum<e_default_error_button, byte, _default_error_button_none, k_default_error_button_count> *default_button)
	{
		m_default_button = *default_button;
	}

	wchar_t const *get_ok_text()
	{
		return m_ok_text.get_string();
	}

	wchar_t const *get_cancel_text()
	{
		return m_cancel_text.get_string();
	}

protected:
	e_ui_error m_error;
	c_static_wchar_string<256> m_title;
	c_static_wchar_string<256> m_message;
	c_static_wchar_string<256> m_ok_text;
	c_static_wchar_string<256> m_cancel_text;
	c_enum<e_default_error_button, byte, _default_error_button_none, k_default_error_button_count> m_default_button;
	bool (*m_update_callback)(c_screen_error_dialog *, e_ui_error);
};

/* ---------- prototypes */

wchar_t const *user_interface_get_precaching_failed_message();
void display_error_dialog_ok(
	e_user_interface_channel channel,
	e_ui_error error_code,
	e_window_index window_index,
	short controller_mask,
	bool (*ok_callback)(e_controller_index),
	bool (*update_callback)(c_screen_error_dialog *, e_ui_error));
void display_confirmation_dialog(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask,
	bool (*ok_callback)(e_controller_index),
	e_ui_error error_code);
void display_error_dialog_ok_cancel(
	e_user_interface_channel channel,
	e_ui_error error_code,
	e_window_index window_index,
	short controller_mask,
	bool (*ok_callback)(e_controller_index),
	bool (*cancel_callback)(e_controller_index),
	bool (*update_callback)(c_screen_error_dialog *, e_ui_error));

#endif // __SCREEN_ERROR_DIALOG_H__
