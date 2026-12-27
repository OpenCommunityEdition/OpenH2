#ifndef __SCREEN_BUNGIE_NEWS_H__
#define __SCREEN_BUNGIE_NEWS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "networking/locator/network_locator_stats.h"
#include "networking/panorama/panorama_presence.h"

/* ---------- constants */

#define SCREEN_BUNGIE_NEWS_H "e:\\h2v\\main\\source\\interface\\screens\\screen_bungie_news.h"

enum
{
	k_bungie_news_list_item_count = 4,
	k_bungie_news_statistics_period_milliseconds = 5000
};

/* ---------- classes */

/* What became of the menu with the news of Bungie: the ways into a game on Live, and how many games there are. */
class c_bungie_news_list : public c_list_widget
{
public:
	c_bungie_news_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record *const &event, long const &datum_index);

private:
	c_list_item_widget m_list_items[k_bungie_news_list_item_count];
	c_slot2<c_bungie_news_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_bungie_news : public c_screen_with_menu
{
public:
	c_screen_bungie_news(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_bungie_news, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask),
		m_last_statistics_time(system_milliseconds() - k_bungie_news_statistics_period_milliseconds)
	{
	}

	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void post_initialize();
	virtual void dispose();
	virtual void update();
	virtual bool handle_event(s_event_record *event);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_bungie_news *screen = UI_NEW(SCREEN_BUNGIE_NEWS_H, 62)
			c_screen_bungie_news(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_BUNGIE_NEWS_H, 63, screen != NULL);
		screen->set_allocated(true);
		user_interface_set_bungie_news_active(true);
		panorama_presence_set(2);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	void update_statistics();

	c_bungie_news_list m_list;
	c_network_locator_stats m_statistics;
	unsigned long m_last_statistics_time;
};

#endif // __SCREEN_BUNGIE_NEWS_H__
