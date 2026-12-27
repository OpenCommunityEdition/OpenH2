#ifndef __SCREEN_XBOX_LIVE_TASK_PROGRESS_DIALOG_H__
#define __SCREEN_XBOX_LIVE_TASK_PROGRESS_DIALOG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_window.h"

/* ---------- classes */

class c_screen_xbox_live_task_progress_dialog : public c_screen_widget
{
public:
	enum e_local_string_id_sections
	{
		_local_string_id_section_sign_in = 0
	};

	enum e_local_string_section_messages
	{
		_local_string_section_message_signing_in_header = 0,
		_local_string_section_message_signing_in_body,
		_local_string_section_message_signing_out_header,
		_local_string_section_message_signing_out_body
	};

	typedef void (*t_callback)(c_screen_xbox_live_task_progress_dialog *dialog);

	c_screen_xbox_live_task_progress_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual ~c_screen_xbox_live_task_progress_dialog();

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	void set_update_function(t_callback update_function);
	void set_cancel_function(t_callback cancel_function);
	long get_task_index();
	void set_task(long task_index);
	void dispose_task();
	void close_dialog();
	void set_header_text(string_id id);
	void set_message_text(string_id id);
	void set_header_text_from_local_string_id_list(e_local_string_id_sections section, e_local_string_section_messages message);
	void set_message_text_from_local_string_id_list(e_local_string_id_sections section, e_local_string_section_messages message);

	void *get_data()
	{
		return m_data;
	}

	void set_data(void *data)
	{
		m_data = data;
	}

	long get_completion_hresult()
	{
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_xbox_live_task_progress_dialog.h", 77, m_update_function==NULL);
		return m_completion_hresult;
	}

protected:
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_xbox_live_task_progress_dialog::load;
	}

private:
	t_callback m_update_function;
	t_callback m_cancel_function;
	void *m_data;
	long m_task_index;
	long m_completion_hresult;
};

#endif // __SCREEN_XBOX_LIVE_TASK_PROGRESS_DIALOG_H__
