#ifndef __SCREEN_LIVE_FEEDBACK_DIALOG_H__
#define __SCREEN_LIVE_FEEDBACK_DIALOG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum e_player_feedback_type
{
	_player_feedback_type_none = 0,
	_player_feedback_type_player,
	_player_feedback_type_message
};

enum
{
	k_live_feedback_list_item_count = 4
};

/* ---------- forward declarations */

enum e_online_player_feedback;

/* ---------- classes */

class c_live_feedback_list : public c_list_widget
{
public:
	c_live_feedback_list(short controller_mask, e_player_feedback_type feedback_type);
	virtual ~c_live_feedback_list()
	{
		m_feedback_list = NULL;
	}

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_live_feedback_list_item_count;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void feedback_selected(s_event_record * const &event, long const &datum_index);

protected:
	static bool confirm_send_negative_feedback_callback(e_controller_index controller_index);

	e_online_player_feedback get_feedback() const
	{
		return m_feedback;
	}

	static c_live_feedback_list *m_feedback_list;

private:
	c_list_item_widget m_list_items[k_live_feedback_list_item_count];
	c_slot2<c_live_feedback_list, s_event_record *, long> m_feedback_selected_slot;
	e_online_player_feedback m_feedback;
	e_player_feedback_type m_feedback_type;
};

class c_live_feedback_dialog : public c_screen_with_menu
{
public:
	c_live_feedback_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask, e_player_feedback_type feedback_type) :
		c_screen_with_menu(_screen_live_feedback_dialog, channel, window_index, controller_mask, &m_feedback_list),
		m_feedback_list(controller_mask, feedback_type),
		m_feedback_type(feedback_type)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_message(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_player(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_internal(c_screen_widget_setup_parameters *parameters, e_player_feedback_type feedback_type);

private:
	c_live_feedback_list m_feedback_list;
	e_player_feedback_type m_feedback_type;
};

#endif // __SCREEN_LIVE_FEEDBACK_DIALOG_H__
