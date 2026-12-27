#ifndef __USER_INTERFACE_WIDGET_TABLE_VIEW_LIST_ITEM_H__
#define __USER_INTERFACE_WIDGET_TABLE_VIEW_LIST_ITEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_widget.h"
#include "math/integer_math.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

class c_table_view_widget;

/* ---------- types */

struct s_table_view_list_cell_reference
{
	unsigned long flags;
	short width;
	short string_list_index;
	point2d bitmap_top_left;
	tag_reference bitmap;
};

struct s_table_view_list_row_reference
{
	unsigned long flags;
	short height;
	short unknown6;
	tag_block cells;               /* s_table_view_list_cell_reference */
};

class c_table_view_cell_widget : public c_user_interface_widget
{
public:
	c_table_view_cell_widget();
	virtual void render(rectangle2d const *window_bounds);

	virtual c_user_interface_text *get_text()
	{
		return &m_text;
	}

	virtual bool should_render();

	c_table_view_widget *get_parent_table_view();
	void setup_from_tag_block(s_table_view_list_cell_reference *reference);
	short get_tag_reference_string_list_index();

protected:
	s_table_view_list_cell_reference *m_tag_reference;
	c_user_interface_text m_text;
};

class c_table_view_list_row_widget : public c_user_interface_widget
{
public:
	c_table_view_list_row_widget();
	virtual void render(rectangle2d const *window_bounds);
	virtual bool should_render();

	c_table_view_widget *get_parent_table_view();
	void setup_from_tag_block(s_table_view_list_row_reference *reference);

	long get_data_index()
	{
		return m_data_index;
	}

	void set_data_index(long data_index)
	{
		m_data_index = data_index;
	}

protected:
	long m_data_index;
	s_table_view_list_row_reference *m_tag_reference;
};

#endif // __USER_INTERFACE_WIDGET_TABLE_VIEW_LIST_ITEM_H__
