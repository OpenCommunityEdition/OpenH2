#ifndef __SCREEN_CAMPAIGN_OPTIONS_DIALOG_H__
#define __SCREEN_CAMPAIGN_OPTIONS_DIALOG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include "saved_games/saved_game_files.h"

/* ---------- constants */

#define SCREEN_CAMPAIGN_OPTIONS_DIALOG_H "e:\\h2v\\main\\source\\interface\\screens\\screen_campaign_options_dialog.h"

enum
{
	k_campaign_options_list_item_count = 3,
	k_campaign_options_persistent_storage_header_size = 0x1400
};

/* What the start of the solo campaign waits for. The names are ours. */
enum e_campaign_start_state
{
	_campaign_start_state_none = 0,
	_campaign_start_state_confirming,
	_campaign_start_state_started
};

/* ---------- classes */

class c_campaign_options_list : public c_list_widget
{
public:
	c_campaign_options_list(short controller_mask);
	virtual void dispose();
	virtual void update();
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count();
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	short get_highlighted_item_option();
	void item_selected(s_event_record * const &event, long const &datum_index);

protected:
	static e_saved_game_dialog_result saved_game_dialog_update(unsigned long context_data, string_id *out_title, real *out_progress, e_saved_game_file_error *out_error);

private:
	c_list_item_widget m_list_items[k_campaign_options_list_item_count];
	c_slot2<c_campaign_options_list, s_event_record *, long> m_item_selected_slot;
	bool m_reading_persistent_storage_header;
	s_saved_game_io_completion m_io_completion;
	byte m_persistent_storage_header[k_campaign_options_persistent_storage_header_size];
	long m_resume_state; /* nothing reads it; the name is ours */
};

class c_screen_campaign_options : public c_screen_with_menu
{
public:
	c_screen_campaign_options(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_campaign_options, channel, window_index, controller_mask, &m_campaign_options_list),
		m_campaign_options_list(controller_mask)
	{
	}

	virtual void update();
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_widget *screen = UI_NEW(SCREEN_CAMPAIGN_OPTIONS_DIALOG_H, 96) c_screen_campaign_options(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_CAMPAIGN_OPTIONS_DIALOG_H, 97, screen != NULL);

		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

private:
	c_campaign_options_list m_campaign_options_list;
};

/* ---------- prototypes */

void campaign_options_set_start_state(long state);

#endif // __SCREEN_CAMPAIGN_OPTIONS_DIALOG_H__
