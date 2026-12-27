/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_xbox_live_task_progress_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_controller_sign_in.h"
#include "interface/user_interface_memory.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_xbox_live_task_progress_dialog.cpp"

enum
{
	_task_progress_dialog_header_text = 0,
	_task_progress_dialog_message_text = 2
};

enum
{
	E_FAIL = 0x80004005
};

/* ---------- public code */

c_screen_widget *c_screen_xbox_live_task_progress_dialog::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_xbox_live_task_progress_dialog *screen = UI_NEW(THIS_FILE, 24)
		c_screen_xbox_live_task_progress_dialog(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 25, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_xbox_live_task_progress_dialog::c_screen_xbox_live_task_progress_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_xbox_live_task_progress_dialog, channel, window_index, controller_mask),
	m_update_function(NULL),
	m_cancel_function(NULL),
	m_task_index(NONE),
	m_completion_hresult(0)
{
}

c_screen_xbox_live_task_progress_dialog::~c_screen_xbox_live_task_progress_dialog()
{
	if (online_connection_established() && m_task_index != NONE)
	{
		s_online_task *task = online_task_try_and_get(m_task_index);
		error(_error_silent, "disposing a task in ~c_screen_xbox_live_task_progress_dialog");

		if (task != NULL && task->type == _online_task_change_logon_users)
		{
			e_controller_index controller = get_first_responding_controller();

			if (IN_RANGE_INCLUSIVE(controller, _controller0, _controller3))
			{
				c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(controller);
				match_assert(THIS_FILE, 62, sign_in_setup);
				sign_in_setup->sign_in_or_out_failed_externally();
			}
			else
			{
				error(_error_silent, "invalid controller index for ~c_screen_xbox_live_task_progress_dialog");
			}
		}
	}

	dispose_task();
}

void c_screen_xbox_live_task_progress_dialog::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, 0 } } };
	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();
}

bool c_screen_xbox_live_task_progress_dialog::handle_event(s_event_record *event)
{
	match_assert(THIS_FILE, 110, event!=NULL);

	bool handled;

	if (event->type == _event_type_button_press &&
		(event->component == _controller_component_button_b || event->component == _controller_component_button_back) &&
		m_cancel_function != NULL)
	{
		m_cancel_function(this);
		close_dialog();
		handled = true;
	}
	else
	{
		handled = false;
	}

	return handled;
}

void c_screen_xbox_live_task_progress_dialog::update()
{
	if (m_task_index != NONE)
	{
		string_id text_id = online_task_get_primary_string_id(m_task_index);
		set_header_text(text_id);
		text_id = online_task_get_secondary_string_id(m_task_index);
		set_message_text(text_id);
	}

	if (m_update_function != NULL)
	{
		m_update_function(this);
	}
	else if (!get_current_animation_transitioning_out())
	{
		dispose_task();
		transition_out();
	}

	c_user_interface_widget::update();
}

void c_screen_xbox_live_task_progress_dialog::set_update_function(t_callback update_function)
{
	match_assert(THIS_FILE, 172, update_function!=NULL);
	m_update_function = update_function;
}

void c_screen_xbox_live_task_progress_dialog::set_cancel_function(t_callback cancel_function)
{
	m_cancel_function = cancel_function;
}

long c_screen_xbox_live_task_progress_dialog::get_task_index()
{
	return m_task_index;
}

void c_screen_xbox_live_task_progress_dialog::set_task(long task_index)
{
	m_task_index = task_index;
}

void c_screen_xbox_live_task_progress_dialog::dispose_task()
{
	if (m_task_index != NONE)
	{
		s_online_task *task = online_task_try_and_get(m_task_index);
		if (task != NULL)
		{
			m_completion_hresult = online_get_latest_hresult(task);
		}
		else
		{
			m_completion_hresult = E_FAIL;
		}
		online_task_dispose(m_task_index);
		set_task(NONE);
	}
}

void c_screen_xbox_live_task_progress_dialog::close_dialog()
{
	m_update_function = NULL;
	dispose_task();
}

void c_screen_xbox_live_task_progress_dialog::set_header_text(string_id id)
{
	c_text_widget *text_widget = try_and_get_nth_text_widget(_task_progress_dialog_header_text);
	if (text_widget != NULL)
	{
		text_widget->set_string_from_string_id(id);
	}
}

void c_screen_xbox_live_task_progress_dialog::set_message_text(string_id id)
{
	c_text_widget *text_widget = try_and_get_nth_text_widget(_task_progress_dialog_message_text);
	if (text_widget != NULL)
	{
		text_widget->set_string_from_string_id(id);
	}
}

void c_screen_xbox_live_task_progress_dialog::set_header_text_from_local_string_id_list(
	e_local_string_id_sections section,
	e_local_string_section_messages message)
{
	c_text_widget *text_widget = try_and_get_nth_text_widget(_task_progress_dialog_header_text);
	if (text_widget != NULL)
	{
		text_widget->set_string_from_tag_local_string_list(section, message);
	}
}

void c_screen_xbox_live_task_progress_dialog::set_message_text_from_local_string_id_list(
	e_local_string_id_sections section,
	e_local_string_section_messages message)
{
	c_text_widget *text_widget = try_and_get_nth_text_widget(_task_progress_dialog_message_text);
	if (text_widget != NULL)
	{
		text_widget->set_string_from_tag_local_string_list(section, message);
	}
}
