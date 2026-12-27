#ifndef __SCREEN_POSTGAME_STATISTICS_H__
#define __SCREEN_POSTGAME_STATISTICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_table_view.h"
#include "interface/user_interface_widget_table_view_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum
{
	k_number_of_stats_rows = 16,
	k_number_of_stats_columns = 6,
	k_maximum_stats_string_length = 32
};

/* ---------- forward declarations */

class c_text_widget;

/* ---------- classes */

class c_postgame_stats_table : public c_table_view_widget
{
public:
	c_postgame_stats_table();
	virtual void initialize();
	virtual void dispose();

	void update_contents();

protected:
	c_table_view_list_row_widget m_rows[k_number_of_stats_rows];
	c_table_view_cell_widget m_cells[k_number_of_stats_rows][k_number_of_stats_columns];
	wchar_t m_strings[k_number_of_stats_rows][k_number_of_stats_columns][k_maximum_stats_string_length];
};

class c_screen_postgame_statistics : public c_screen_widget
{
public:
	c_screen_postgame_statistics(e_user_interface_channel channel, e_window_index window_index);
	virtual void update();
	virtual bool handle_event(s_event_record *event);

	virtual void allocate_interactive_child_widget_objects()
	{
	}

	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

protected:
	c_postgame_stats_table m_table;
	c_text_widget *m_button_key_help_text;
};

#endif // __SCREEN_POSTGAME_STATISTICS_H__
