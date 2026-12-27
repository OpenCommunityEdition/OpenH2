/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_button.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "text/font_group.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_error_dialog.cpp"

/* ---------- classes */

class c_screen_error_dialog_ok : public c_screen_error_dialog
{
public:
	c_screen_error_dialog_ok(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void allocate_interactive_child_widget_objects();
	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

	void ok(s_event_record *const &event, short const &button_index);

	void set_ok_button_clicked_callback(void (*callback)())
	{
		m_ok_button_clicked_callback = callback;
	}

protected:
	c_button_widget *m_ok_button;
	c_slot2<c_screen_error_dialog_ok, s_event_record *, short> m_ok_slot;
	void (*m_ok_button_clicked_callback)();
};

class c_screen_error_dialog_ok_cancel : public c_screen_error_dialog
{
public:
	c_screen_error_dialog_ok_cancel(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void allocate_interactive_child_widget_objects();
	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

	void ok(s_event_record *const &event, short const &button_index);
	void cancel(s_event_record *const &event, short const &button_index);

	void set_ok_button_clicked_callback(void (*callback)())
	{
		m_ok_button_clicked_callback = callback;
	}

	void set_cancel_button_clicked_callback(void (*callback)())
	{
		m_cancel_button_clicked_callback = callback;
	}

protected:
	c_button_widget *m_ok_button;
	c_slot2<c_screen_error_dialog_ok_cancel, s_event_record *, short> m_ok_slot;
	void (*m_ok_button_clicked_callback)();
	c_button_widget *m_cancel_button;
	c_slot2<c_screen_error_dialog_ok_cancel, s_event_record *, short> m_cancel_slot;
	void (*m_cancel_button_clicked_callback)();
};

/* ---------- public code */

void display_error_dialog_ok(e_error_message error_message, e_window_index window_index, char controller_index, void (*ok_callback)())
{
	s_screen_widget_setup_parameters parameters;

	match_assert(THIS_FILE, 22, 0<=error_message && error_message<k_number_of_user_interface_error_messages);

	parameters.flags = 0;
	parameters.controller_mask = (short)FLAG(controller_index);
	parameters.channel = _error_dialog_channel;
	parameters.window_index = window_index;
	csmemset(&parameters.state, NONE, sizeof(parameters.state));
	parameters.load_function = c_screen_error_dialog_ok::load;

	c_screen_error_dialog_ok *screen = (c_screen_error_dialog_ok *)parameters.load_function(&parameters);

	match_assert(THIS_FILE, 37, screen!=NULL);
	screen->set_error_message(error_message);
	screen->set_ok_button_clicked_callback(ok_callback);
}

void display_error_dialog_ok_cancel(e_error_message error_message, e_window_index window_index, char controller_index, void (*ok_callback)(), void (*cancel_callback)())
{
	s_screen_widget_setup_parameters parameters;

	match_assert(THIS_FILE, 51, 0<=error_message && error_message<k_number_of_user_interface_error_messages);

	parameters.flags = 0;
	parameters.controller_mask = (short)FLAG(controller_index);
	parameters.channel = _error_dialog_channel;
	parameters.window_index = window_index;
	csmemset(&parameters.state, NONE, sizeof(parameters.state));
	parameters.load_function = c_screen_error_dialog_ok_cancel::load;

	c_screen_error_dialog_ok_cancel *screen = (c_screen_error_dialog_ok_cancel *)parameters.load_function(&parameters);

	match_assert(THIS_FILE, 66, screen!=NULL);
	screen->set_error_message(error_message);
	screen->set_ok_button_clicked_callback(ok_callback);
	screen->set_cancel_button_clicked_callback(cancel_callback);
}

c_screen_error_dialog::c_screen_error_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(channel, window_index, controller_mask),
	m_error_message((e_error_message)0),
	m_error_text(NULL)
{
}

void c_screen_error_dialog::update()
{
	if (m_error_message > 0)
	{
		match_assert(THIS_FILE, 92, m_error_text!=NULL);
		m_error_text->set_string_list_index(m_error_message);
	}

	c_screen_widget::update();
}

bool c_screen_error_dialog::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			handled = true;
			break;
		case _controller_component_button_y:
			handled = true;
			break;
		}
	}

	return handled;
}

c_screen_widget *c_screen_error_dialog_ok::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_error_dialog_ok *screen = UI_NEW c_screen_error_dialog_ok(parameters->channel, parameters->window_index, parameters->controller_mask);

	match_assert(THIS_FILE, 134, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_error_dialog_ok::c_screen_error_dialog_ok(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_error_dialog(channel, window_index, controller_mask),
	m_ok_button(NULL),
	m_ok_slot(this, &c_screen_error_dialog_ok::ok),
	m_ok_button_clicked_callback(NULL)
{
	m_id = _screen_error_dialog_ok;
}

void c_screen_error_dialog_ok::allocate_interactive_child_widget_objects()
{
	m_ok_button = UI_NEW c_button_widget(0);
	match_assert(THIS_FILE, 159, m_ok_button!=NULL);
	m_ok_button->set_allocated(true);
}

void c_screen_error_dialog_ok::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	if (tag_index != NONE)
	{
		c_button_widget *buttons[] = { m_ok_button };
		s_screen_layout_map layout_map = { NULL, 1, { { NUMBEROF(buttons), buttons, NULL, NULL } } };

		setup_from_tag(tag_index, &layout_map);

		short const text_widget_index = 2;

		m_error_text = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, text_widget_index, false);
		match_vassert(THIS_FILE, 195, m_error_text != NULL, "error dialog tag doesn't specify a text block");
	}
	else
	{
		rectangle2d text_bounds = { 100, -100, -80, 100 };
		rectangle2d button_bounds = { -80, -100, -100, 100 };
		real_argb_color text_color = { 1.0f, 1.0f, 1.0f, 1.0f };

		m_error_text = UI_NEW c_text_widget();
		match_assert(THIS_FILE, 207, m_error_text!=NULL);
		m_error_text->set_allocated(true);
		m_error_text->setup_without_tag_block(1, 0, NONE, &text_color, _body_text_font, &text_bounds);
		m_ok_button->get_text()->initialize(L"OK", 0, _body_text_font, &text_color.rgb, 0, NONE, 2, k_no_controller);
		m_ok_button->set_bounds(&button_bounds);
		add_child_widget(m_error_text);
		add_child_widget(m_ok_button);
	}

	connect(&m_ok_button->m_pressed_signal, &m_ok_slot);
	transfer_focus_to_child(m_ok_button);
	c_user_interface_widget::initialize();
}

void c_screen_error_dialog_ok::ok(s_event_record *const &event, short const &button_index)
{
	if (m_ok_button_clicked_callback != NULL)
	{
		m_ok_button_clicked_callback();
	}

	user_interface_dispose_screen(this);
}

c_screen_widget *c_screen_error_dialog_ok_cancel::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_error_dialog_ok_cancel *screen = UI_NEW c_screen_error_dialog_ok_cancel(parameters->channel, parameters->window_index, parameters->controller_mask);

	match_assert(THIS_FILE, 258, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_error_dialog_ok_cancel::c_screen_error_dialog_ok_cancel(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_error_dialog(channel, window_index, controller_mask),
	m_ok_button(NULL),
	m_ok_slot(this, &c_screen_error_dialog_ok_cancel::ok),
	m_ok_button_clicked_callback(NULL),
	m_cancel_button(NULL),
	m_cancel_slot(this, &c_screen_error_dialog_ok_cancel::cancel),
	m_cancel_button_clicked_callback(NULL)
{
	m_id = _screen_error_dialog_ok_cancel;
}

void c_screen_error_dialog_ok_cancel::allocate_interactive_child_widget_objects()
{
	m_ok_button = UI_NEW c_button_widget(0);
	match_assert(THIS_FILE, 286, m_ok_button!=NULL);
	m_ok_button->set_allocated(true);

	m_cancel_button = UI_NEW c_button_widget(1);
	match_assert(THIS_FILE, 290, m_cancel_button!=NULL);
	m_cancel_button->set_allocated(true);
}

void c_screen_error_dialog_ok_cancel::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	if (tag_index != NONE)
	{
		c_button_widget *buttons[] = { m_ok_button, m_cancel_button };
		s_screen_layout_map layout_map = { NULL, 1, { { NUMBEROF(buttons), buttons, NULL, NULL } } };

		setup_from_tag(tag_index, &layout_map);

		short const text_widget_index = 2;

		m_error_text = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, text_widget_index, true);
		match_vassert(THIS_FILE, 326, m_error_text != NULL, "error dialog tag doesn't specify a text block");
	}
	else
	{
		rectangle2d text_bounds = { 100, -100, -80, 100 };
		rectangle2d ok_button_bounds = { -80, -100, -100, 0 };
		rectangle2d cancel_button_bounds = { -80, 0, -100, 100 };
		real_argb_color text_color = { 1.0f, 1.0f, 1.0f, 1.0f };

		m_error_text = UI_NEW c_text_widget();
		match_assert(THIS_FILE, 339, m_error_text!=NULL);
		m_error_text->set_allocated(true);
		m_error_text->setup_without_tag_block(1, 0, NONE, &text_color, _body_text_font, &text_bounds);
		m_ok_button->get_text()->initialize(L"OK", 0, _body_text_font, &text_color.rgb, 0, NONE, 2, k_no_controller);
		m_ok_button->set_bounds(&ok_button_bounds);
		m_cancel_button->get_text()->initialize(L"CANCEL", 0, _body_text_font, &text_color.rgb, 0, NONE, 2, k_no_controller);
		m_cancel_button->set_bounds(&cancel_button_bounds);
		add_child_widget(m_error_text);
		add_child_widget(m_ok_button);
		add_child_widget(m_cancel_button);
	}

	connect(&m_ok_button->m_pressed_signal, &m_ok_slot);
	connect(&m_cancel_button->m_pressed_signal, &m_cancel_slot);
	transfer_focus_to_child(m_ok_button);
	c_user_interface_widget::initialize();
}

void c_screen_error_dialog_ok_cancel::ok(s_event_record *const &event, short const &button_index)
{
	if (m_ok_button_clicked_callback != NULL)
	{
		m_ok_button_clicked_callback();
	}

	user_interface_dispose_screen(this);
}

void c_screen_error_dialog_ok_cancel::cancel(s_event_record *const &event, short const &button_index)
{
	if (m_cancel_button_clicked_callback != NULL)
	{
		m_cancel_button_clicked_callback();
	}

	user_interface_dispose_screen(this);
}
