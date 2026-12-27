/*
GAMESHELL_CHANNEL.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/gameshell_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\gameshell_channel.cpp"

/* ---------- public code */

c_gameshell_channel::c_gameshell_channel()
{
	m_widget_stack = NULL;
}

void c_gameshell_channel::initialize()
{
	m_widget_stack = NULL;
	c_user_interface_channel::initialize();
}

void c_gameshell_channel::dispose_from_old_map()
{
	dispose_widget_stack();
	c_user_interface_channel::dispose_from_old_map();
}

void c_gameshell_channel::go_forward(c_screen_widget *new_screen, s_screen_widget_setup_parameters *parameters)
{
	c_screen_widget *old_screen = m_active_screen;

	match_assert(THIS_FILE, 49, new_screen->get_channel()==_gameshell_screen_channel);

	if (old_screen != NULL)
	{
		bool add_to_history = !TEST_FLAG(parameters->flags, _screen_widget_setup_no_history_bit) && !TEST_FLAG(parameters->flags, _screen_widget_setup_clear_history_bit);

		match_assert(THIS_FILE, 58, old_screen->get_channel()==_gameshell_screen_channel);

		if (add_to_history)
		{
			s_screen_widget_setup_parameters old_parameters;

			old_parameters.flags = FLAG(_screen_widget_setup_no_history_bit);
			old_parameters.controller_mask = old_screen->get_controller_mask();
			old_parameters.channel = old_screen->get_channel();
			old_parameters.window_index = old_screen->get_render_window();
			old_screen->serialize(&old_parameters.state);
			old_parameters.load_function = old_screen->get_load_function();
			push_widget(&old_parameters);
		}
	}

	if (TEST_FLAG(parameters->flags, _screen_widget_setup_clear_history_bit))
	{
		dispose_widget_stack();
	}

	c_user_interface_channel::go_forward(new_screen, parameters);
}

void c_gameshell_channel::go_backward()
{
	if (m_widget_stack != NULL)
	{
		s_screen_widget_setup_parameters parameters;
		c_screen_widget *new_screen;

		pop_widget(&parameters);
		match_assert(THIS_FILE, 97, parameters.channel==_gameshell_screen_channel);
		SET_FLAG(parameters.flags, _screen_widget_setup_going_backward_bit, true);
		SET_FLAG(parameters.flags, _screen_widget_setup_no_history_bit, true);
		match_assert(THIS_FILE, 100, parameters.load_function!=NULL);

		new_screen = parameters.load_function(&parameters);
		match_assert(THIS_FILE, 107, new_screen!=NULL);
		match_assert(THIS_FILE, 108, m_incoming_screen==new_screen);
	}
}

c_user_interface_process *c_gameshell_channel::get_active_process()
{
	c_user_interface_process *process = m_active_screen != NULL ? m_active_screen->get_current_process_internal() : NULL;

	return process;
}

void c_gameshell_channel::push_widget(s_screen_widget_setup_parameters *parameters)
{
	s_widget_stack_node *node = UI_NEW s_widget_stack_node;

	if (node != NULL)
	{
		csmemcpy(&node->parameters, parameters, sizeof(node->parameters));
		node->next = m_widget_stack;
		m_widget_stack = node;
	}
}

void c_gameshell_channel::pop_widget(s_screen_widget_setup_parameters *parameters)
{
	s_widget_stack_node *node;

	match_assert(THIS_FILE, 144, m_widget_stack!=NULL);

	node = m_widget_stack;
	csmemcpy(parameters, &node->parameters, sizeof(*parameters));
	m_widget_stack = node->next;
	ui_track_delete(node);
}

void c_gameshell_channel::dispose_widget_stack()
{
	while (m_widget_stack != NULL)
	{
		s_screen_widget_setup_parameters parameters;

		pop_widget(&parameters);
	}
}
