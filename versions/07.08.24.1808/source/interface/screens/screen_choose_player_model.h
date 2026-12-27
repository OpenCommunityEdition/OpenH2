#ifndef __SCREEN_CHOOSE_PLAYER_MODEL_H__
#define __SCREEN_CHOOSE_PLAYER_MODEL_H__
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
	k_choose_model_list_item_count = 2
};

/* ---------- classes */

class c_choose_model_list : public c_list_widget
{
public:
	c_choose_model_list(short controller_mask);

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
	c_list_item_widget m_list_items[k_choose_model_list_item_count];
	c_slot2<c_choose_model_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_choose_model : public c_screen_player_appearance_base
{
public:
	c_screen_choose_model(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_player_appearance_base(_screen_choose_model, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual void update();

	virtual void post_initialize()
	{
		s_player_profile *profile = user_interface_get_edit_player_profile();
		if (profile != NULL && profile->appearance.player_character_type.in_range())
		{
			m_list.restore_focused_list_item_by_absolute_index((short)profile->appearance.player_character_type);
		}

		c_screen_widget::post_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_choose_model *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_choose_player_model.h", 50)
			c_screen_choose_model(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_choose_player_model.h", 51, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_choose_model_list m_list;
};

#endif // __SCREEN_CHOOSE_PLAYER_MODEL_H__
