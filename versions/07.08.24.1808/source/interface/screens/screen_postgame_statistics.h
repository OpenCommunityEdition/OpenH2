#ifndef __SCREEN_POSTGAME_STATISTICS_H__
#define __SCREEN_POSTGAME_STATISTICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_tab_view.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum
{
	k_postgame_list_item_count = 16
};

/* ---------- classes */

class c_base_pcr_list : public c_list_widget
{
public:
	enum e_voice_icon_display
	{
		_voice_icon_display_show = 0,
		_voice_icon_display_hide
	};

	c_base_pcr_list(bool hide_focus, long item_count, e_voice_icon_display voice_icon_display, short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);
	virtual bool list_item_is_focused_item(c_user_interface_widget *widget);
	virtual void format_entry(c_list_item_widget *item, long index) = 0;
	virtual void player_selected(s_event_record *const &event, long const &datum_index);

	bool get_hide_focus() const
	{
		return m_hide_focus;
	}

	void format_player_widget(c_list_item_widget *item, long index);
	void hide_voice_icon(c_list_item_widget *item, long index);
	void format_voice_icon(c_list_item_widget *item, long index);

protected:
	c_list_item_widget m_list_items[k_postgame_list_item_count];
	c_slot2<c_base_pcr_list, s_event_record *, long> m_item_selected_slot;
	bool m_hide_focus;
	long m_item_count;
	e_voice_icon_display m_voice_icon_display;
};

class c_team_stats_list : public c_base_pcr_list
{
public:
	c_team_stats_list(short controller_mask);
	virtual void format_entry(c_list_item_widget *item, long index);
};

class c_player_stats_list : public c_base_pcr_list
{
public:
	c_player_stats_list(bool is_pregame, short controller_mask);
	virtual void format_entry(c_list_item_widget *item, long index);
	virtual void player_selected(s_event_record *const &event, long const &datum_index);
};

class c_kill_stats_list : public c_base_pcr_list
{
public:
	c_kill_stats_list(bool is_pregame, short controller_mask);
	virtual void format_entry(c_list_item_widget *item, long index);
	virtual void player_selected(s_event_record *const &event, long const &datum_index);
};

class c_player_vs_player_list : public c_base_pcr_list
{
public:
	c_player_vs_player_list(bool is_pregame, short controller_mask);
	virtual void format_entry(c_list_item_widget *item, long index);
	virtual void player_selected(s_event_record *const &event, long const &datum_index);

protected:
	bool m_is_pregame;
};

class c_medals_list : public c_base_pcr_list
{
public:
	c_medals_list(bool is_pregame, short controller_mask);
	virtual void format_entry(c_list_item_widget *item, long index);
	virtual void player_selected(s_event_record *const &event, long const &datum_index);
};

class c_damage_stats_list : public c_base_pcr_list
{
public:
	c_damage_stats_list(bool is_pregame, short controller_mask);
	virtual void format_entry(c_list_item_widget *item, long index);
	virtual void player_selected(s_event_record *const &event, long const &datum_index);
};

/* One tab of the statistics. */
class c_base_pcr_screen : public c_screen_widget
{
public:
	c_base_pcr_screen(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual bool handle_event(s_event_record *event);
	virtual void post_initialize();

	/* the name is ours */
	virtual void update_favorite_server_bitmap();
};

class c_screen_pcr_team_stats_pane : public c_base_pcr_screen
{
public:
	c_screen_pcr_team_stats_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask);

	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_pcr_team_stats_pane::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		return NULL;
	}

	c_team_stats_list *get_team_stats_list()
	{
		return &m_team_stats_list;
	}

protected:
	c_team_stats_list m_team_stats_list;
};

class c_screen_pcr_player_stats_pane : public c_base_pcr_screen
{
public:
	c_screen_pcr_player_stats_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask);

	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_pcr_player_stats_pane::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		return NULL;
	}

	c_player_stats_list *get_player_stats_list()
	{
		return &m_player_stats_list;
	}

protected:
	c_player_stats_list m_player_stats_list;
};

class c_screen_pcr_kill_stats_pane : public c_base_pcr_screen
{
public:
	c_screen_pcr_kill_stats_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask);

	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_pcr_kill_stats_pane::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		return NULL;
	}

	c_kill_stats_list *get_kill_stats_list()
	{
		return &m_kill_stats_list;
	}

protected:
	c_kill_stats_list m_kill_stats_list;
};

class c_screen_pcr_player_vs_player_pane : public c_base_pcr_screen
{
public:
	c_screen_pcr_player_vs_player_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask);

	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_pcr_player_vs_player_pane::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		return NULL;
	}

	c_player_vs_player_list *get_player_vs_player_list()
	{
		return &m_player_vs_player_list;
	}

protected:
	c_player_vs_player_list m_player_vs_player_list;
};

class c_screen_pcr_medals_pane : public c_base_pcr_screen
{
public:
	c_screen_pcr_medals_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask);

	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_pcr_medals_pane::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		return NULL;
	}

	c_medals_list *get_medals_list()
	{
		return &m_medals_list;
	}

protected:
	c_medals_list m_medals_list;
};

class c_screen_pcr_damage_stats_pane : public c_base_pcr_screen
{
public:
	c_screen_pcr_damage_stats_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask);

	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_pcr_damage_stats_pane::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		return NULL;
	}

	c_damage_stats_list *get_damage_stats_list()
	{
		return &m_damage_stats_list;
	}

protected:
	c_damage_stats_list m_damage_stats_list;
};

class c_screen_pcr : public c_screen_widget
{
public:
	c_screen_pcr(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual c_user_interface_widget *get_widget_at_point(point2d const *point);
	virtual void pre_initialize();
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void post_initialize();
	virtual c_user_interface_widget *get_special_widget_at_cursor();
	virtual bool handle_mouse_event(s_event_record *event);
	virtual void post_render(rectangle2d const *bounds);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_pcr::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_pregame(c_screen_widget_setup_parameters *parameters);

	bool is_pre_game_version() const
	{
		return m_is_pre_game_version;
	}

	bool is_pane_active(c_screen_widget const *pane)
	{
		return m_tab_view.screen_is_active_tab(pane);
	}

	bool handle_button_event(s_event_record *event);
	bool handle_automation_event(s_event_record *event);

protected:
	c_tab_view_widget m_tab_view;
	c_screen_pcr_team_stats_pane m_team_stats_pane;
	c_screen_pcr_player_stats_pane m_player_stats_pane;
	c_screen_pcr_kill_stats_pane m_kill_stats_pane;
	c_screen_pcr_player_vs_player_pane m_player_vs_player_pane;
	c_screen_pcr_medals_pane m_medals_pane;
	c_screen_pcr_damage_stats_pane m_damage_stats_pane;
	bool m_is_pre_game_version;
	unsigned long m_start_time;
	long m_automation_delay;
	long m_unknown7F80;                              /* nothing in this file uses it; the size of the screen shows it */
};

/* ---------- forward declarations */

struct s_dedicated_server_postgame_statistics;

/* ---------- prototypes */

void user_interface_store_multiplayer_game_statistics_for_postgame_display(void);
bool user_interface_get_multiplayer_postgame_statistics_valid(void);
void user_interface_clear_multiplayer_game_statistics(void);
void user_interface_get_dedicated_server_postgame_statistics(s_dedicated_server_postgame_statistics *statistics);

#endif // __SCREEN_POSTGAME_STATISTICS_H__
