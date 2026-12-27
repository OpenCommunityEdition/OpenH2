#ifndef __USER_INTERFACE_WIDGET_TABLE_VIEW_H__
#define __USER_INTERFACE_WIDGET_TABLE_VIEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget_list.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/tag_groups.h"
#include "text/font_group.h"

/* ---------- constants */

enum
{
	k_maximum_number_of_table_view_list_cell_blocks = 8
};

/* ---------- types */

struct s_table_view_list_reference
{
	unsigned long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	short font;
	short pad;
	real_argb_color text_color;
	point2d top_left;
	tag_block rows;                /* s_table_view_list_row_reference */
};

/* What the items of the data array of a table view look like: a cell shows a string of the screen's string list or the text itself. */
struct s_table_view_cell_contents
{
	short string_list_index;
	wchar_t *text;
};

struct s_table_view_row_datum : s_datum_header
{
	s_table_view_cell_contents cells[k_maximum_number_of_table_view_list_cell_blocks];
};

class c_table_view_widget : public c_list_widget
{
public:
	c_table_view_widget();
	virtual void update();

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin)
	{
	}

	virtual void setup_from_tag_block(tag_block *tag_block, bool remove_extra_items);

	font_id get_text_font();
	real_rgb_color get_text_rgb_color();
	void update_cell_contents();

protected:
	tag_block *m_tag_block;
};

#endif // __USER_INTERFACE_WIDGET_TABLE_VIEW_H__
