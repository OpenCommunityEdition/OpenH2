#ifndef __SCREEN_CHOOSE_EMBLEM_H__
#define __SCREEN_CHOOSE_EMBLEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_multiplayer_settings_menu.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"

/* ---------- constants */

enum
{
	k_choose_emblem_list_item_count = 4
};

enum e_emblem_component_type
{
	_emblem_component_foreground = 0,
	_emblem_component_background,
	k_number_of_emblem_component_types
};

/* ---------- classes */

class c_choose_emblem_list : public c_list_widget
{
public:
	c_choose_emblem_list(short controller_mask, e_emblem_component_type component_type);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record *const &event, long const &datum_index);

private:
	c_list_item_widget m_list_items[k_choose_emblem_list_item_count];
	c_slot2<c_choose_emblem_list, s_event_record *, long> m_item_selected_slot;
	e_emblem_component_type m_component_type;
};

class c_screen_choose_emblem : public c_screen_player_appearance_base
{
public:
	c_screen_choose_emblem(e_emblem_component_type component_type, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_player_appearance_base(screen_id_from_emblem_component(component_type), channel, window_index, controller_mask, &m_list),
		m_list(controller_mask, component_type),
		m_component_type(component_type)
	{
	}

	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void post_initialize();

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *) = load_function_from_emblem_component_type(m_component_type);
		return load_function;
	}

	static e_screen_id screen_id_from_emblem_component(e_emblem_component_type component_type)
	{
		e_screen_id screen_id = _screen_none;

		switch (component_type)
		{
		case _emblem_component_foreground:
			screen_id = _screen_choose_emblem_foreground;
			break;

		case _emblem_component_background:
			screen_id = _screen_choose_emblem_background;
			break;

		default:
			match_unreachable("e:\\h2v\\main\\source\\interface\\screens\\screen_choose_emblem.h", 77);
			break;
		}

		return screen_id;
	}

	static c_screen_widget *load_foreground(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_choose_emblem *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_choose_emblem.h", 85)
			c_screen_choose_emblem(_emblem_component_foreground, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_choose_emblem.h", 86, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_background(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_choose_emblem *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_choose_emblem.h", 95)
			c_screen_choose_emblem(_emblem_component_background, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_choose_emblem.h", 96, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *(*load_function_from_emblem_component_type(e_emblem_component_type component_type))(c_screen_widget_setup_parameters *)
	{
		c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *) = NULL;

		switch (component_type)
		{
		case _emblem_component_foreground:
			load_function = load_foreground;
			break;

		case _emblem_component_background:
			load_function = load_background;
			break;

		default:
			match_unreachable("e:\\h2v\\main\\source\\interface\\screens\\screen_choose_emblem.h", 127);
			break;
		}

		return load_function;
	}

private:
	c_choose_emblem_list m_list;
	e_emblem_component_type m_component_type;
};

#endif // __SCREEN_CHOOSE_EMBLEM_H__
