#ifndef __SCREEN_MP_ALPHA_LEGAL_WARNING_H__
#define __SCREEN_MP_ALPHA_LEGAL_WARNING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

#define SCREEN_MP_ALPHA_LEGAL_WARNING_H "e:\\h2v\\main\\source\\interface\\screens\\screen_mp_alpha_legal_warning.h"

enum
{
	k_legalese_acceptance_list_item_count = 2
};

/* ---------- classes */

class c_legalese_acceptance_list : public c_list_widget
{
public:
	c_legalese_acceptance_list(short controller_mask);
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_legalese_acceptance_list_item_count;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record * const &event, long const &data_index);

private:
	c_list_item_widget m_list_items[k_legalese_acceptance_list_item_count];
	c_slot2<c_legalese_acceptance_list, s_event_record *, long> m_item_selected_slot;
	bool m_accepted;
};

class c_screen_mp_alpha_legal_warning : public c_screen_with_menu
{
public:
	c_screen_mp_alpha_legal_warning(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_mp_alpha_legal_warning, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual bool handle_event(s_event_record *event);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_mp_alpha_legal_warning *screen = UI_NEW(SCREEN_MP_ALPHA_LEGAL_WARNING_H, 63) c_screen_mp_alpha_legal_warning(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_MP_ALPHA_LEGAL_WARNING_H, 64, screen != NULL);

		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

private:
	bool handle_automation_event(s_event_record *event);

	c_legalese_acceptance_list m_list;
};

#endif // __SCREEN_MP_ALPHA_LEGAL_WARNING_H__
