#ifndef __SCREEN_FRIENDS_OPTIONS_DIALOG_H__
#define __SCREEN_FRIENDS_OPTIONS_DIALOG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "networking/online/online.h"

/* ---------- constants */

#define SCREEN_FRIENDS_OPTIONS_DIALOG_H "e:\\h2v\\main\\source\\interface\\screens\\screen_friends_options_dialog.h"

enum e_friends_option
{
	_friends_option_add_friend = 0,
	_friends_option_message_all_friends,
	_friends_option_invite_all_friends,
	_friends_option_voice_through_tv,
	_friends_option_voice_mask,
	_friends_option_appear_offline,
	NUMBER_OF_FRIENDS_OPTIONS
};

/* ---------- forward declarations */

struct s_data_array;

/* ---------- classes */

class c_friends_options_list : public c_list_widget
{
public:
	c_friends_options_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBER_OF_FRIENDS_OPTIONS;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record * const &event, long const &datum_index);

	void set_gamertag_buffer(wchar_t *gamertag_buffer)
	{
		m_gamertag_buffer = gamertag_buffer;
	}

	void set_spam_recipients(s_xuid *spam_recipients, long maximum_spam_recipients)
	{
		m_spam_recipients = spam_recipients;
		m_maximum_spam_recipients = maximum_spam_recipients;
	}

	void set_list_data(s_data_array *list_data)
	{
		m_friends_data = list_data;
	}

private:
	c_list_item_widget m_list_items[NUMBER_OF_FRIENDS_OPTIONS];
	wchar_t *m_gamertag_buffer;
	s_xuid *m_spam_recipients;
	long m_maximum_spam_recipients;
	s_data_array *m_friends_data;
	c_slot2<c_friends_options_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_friends_options : public c_screen_with_menu
{
public:
	c_screen_friends_options(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_friends_options, channel, window_index, controller_mask, &m_friends_options_list),
		m_friends_options_list(controller_mask)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_friends_options::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_friends_options *screen = UI_NEW(SCREEN_FRIENDS_OPTIONS_DIALOG_H, 71)
			c_screen_friends_options(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		if (screen != NULL)
		{
			screen->set_allocated(true);
			user_interface_advance_to_screen(screen, parameters);
		}
		return screen;
	}

	void set_gamertag_buffer(wchar_t *gamertag_buffer)
	{
		m_friends_options_list.set_gamertag_buffer(gamertag_buffer);
	}

	void set_spam_recipients(s_xuid *spam_recipients, long maximum_spam_recipients)
	{
		m_friends_options_list.set_spam_recipients(spam_recipients, maximum_spam_recipients);
	}

	void set_list_data(s_data_array *list_data)
	{
		m_friends_options_list.set_list_data(list_data);
	}

private:
	c_friends_options_list m_friends_options_list;
};

#endif // __SCREEN_FRIENDS_OPTIONS_DIALOG_H__
