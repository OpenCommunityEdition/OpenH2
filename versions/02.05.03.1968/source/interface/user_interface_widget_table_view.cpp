/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_widget_table_view.h"
#include "interface/user_interface_widget_table_view_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_widget_table_view.cpp"

/* ---------- code */

c_table_view_widget::c_table_view_widget(void) :
	c_list_widget(NONE)
{
	m_type = _widget_type_table_view;
}

void c_table_view_widget::update(void)
{
	update_cell_contents();
	c_user_interface_widget::update();
}

void c_table_view_widget::update_cell_contents(void)
{
	if (m_list_data != NULL)
	{
		c_screen_widget *parent_screen = get_parent_screen();
		match_assert(THIS_FILE, 41, parent_screen!=NULL);

		for (c_user_interface_widget *row = get_children(); row != NULL; row = row->get_next())
		{
			long data_index = get_list_item_data_index(row);
			match_assert(THIS_FILE, 49, row->get_type()==_widget_type_table_view_list_row);

			if (data_index != NONE)
			{
				s_table_view_row_datum *list_datum = (s_table_view_row_datum *)datum_get(m_list_data, data_index);
				short i = 0;

				for (c_user_interface_widget *cell = row->get_children(); cell != NULL; cell = cell->get_next())
				{
					match_assert(THIS_FILE, 60, i<k_maximum_number_of_table_view_list_cell_blocks);
					match_assert(THIS_FILE, 61, cell->get_type()==_widget_type_table_view_list_cell);

					if (list_datum->cells[i].string_list_index != NONE)
					{
						cell->get_text()->set_string(parent_screen->get_string_from_string_list(list_datum->cells[i].string_list_index));
					}
					else if (list_datum->cells[i].text != NULL)
					{
						cell->get_text()->set_string(list_datum->cells[i].text);
					}
					else
					{
						cell->get_text()->set_string(parent_screen->get_string_from_string_list(((c_table_view_cell_widget *)cell)->get_tag_reference_string_list_index()));
					}

					i++;
				}
			}
		}
	}
}

void c_table_view_widget::setup_from_tag_block(tag_block *tag_block, bool remove_extra_items)
{
	rectangle2d bounds;
	rectangle2d table_row_bounds;
	rectangle2d cell_bounds;
	short table_width = 0;
	short table_height = 0;

	match_assert(THIS_FILE, 94, tag_block!=NULL);
	s_table_view_list_reference *list_reference = (s_table_view_list_reference *)tag_block->address;
	match_assert(THIS_FILE, 97, list_reference!=NULL);

	m_tag_block = tag_block;
	set_animation_index(list_reference->animation_index - 1);

	bounds.x0 = list_reference->top_left.x;
	bounds.y0 = list_reference->top_left.y;
	table_row_bounds.x0 = bounds.x0;
	table_row_bounds.y0 = bounds.y0;

	c_user_interface_widget *row = get_children();
	for (long row_number = 0; row_number < list_reference->rows.count; row_number++)
	{
		s_table_view_list_row_reference *row_reference = (s_table_view_list_row_reference *)list_reference->rows.address + row_number;
		short row_width = 0;

		match_vassert(THIS_FILE, 134, row_reference->height>0, "table view row height must be >0");
		match_vassert(THIS_FILE, 136, row!=NULL && row->get_type()==_widget_type_table_view_list_row, "the code doesn't support as many table rows as the tag specified");

		c_user_interface_widget *cell_widget = row->get_children();
		table_height += row_reference->height;
		table_row_bounds.y1 = table_row_bounds.y0 - row_reference->height;
		((c_table_view_list_row_widget *)row)->setup_from_tag_block(row_reference);

		cell_bounds.x0 = table_row_bounds.x0;
		cell_bounds.y0 = table_row_bounds.y0;
		cell_bounds.y1 = table_row_bounds.y1;

		for (long j = 0; j < row_reference->cells.count; j++)
		{
			s_table_view_list_cell_reference *cell_reference = (s_table_view_list_cell_reference *)row_reference->cells.address + j;

			match_vassert(THIS_FILE, 164, cell_reference->width>0, "table view cell width must be >0");
			match_vassert(THIS_FILE, 166, cell_widget!=NULL && cell_widget->get_type()==_widget_type_table_view_list_cell, "the code doesn't support as many cells in a table view row as the tag specified");

			cell_bounds.x1 = cell_bounds.x0 + cell_reference->width;
			((c_table_view_cell_widget *)cell_widget)->setup_from_tag_block(cell_reference);
			cell_widget->set_bounds(&cell_bounds);
			row_width += cell_reference->width;
			cell_bounds.x0 = cell_bounds.x1;
			cell_widget = cell_widget->get_next();
		}

		table_width = MAX(table_width, row_width);
		table_row_bounds.x1 = table_row_bounds.x0 + table_width;
		row->set_bounds(&table_row_bounds);
		table_row_bounds.y0 = table_row_bounds.y1;
		row = row->get_next();
	}

	bounds.x1 = bounds.x0 + table_width;
	bounds.y1 = bounds.y0 - table_height;
	set_bounds(&bounds);
}

font_id c_table_view_widget::get_text_font(void)
{
	font_id font;

	if (m_tag_block != NULL)
	{
		s_table_view_list_reference *list_reference = (s_table_view_list_reference *)m_tag_block->address;
		font = (font_id)list_reference->font;
	}
	else
	{
		font = _body_text_font;
	}

	return font;
}

real_rgb_color c_table_view_widget::get_text_rgb_color(void)
{
	real_rgb_color color;

	if (m_tag_block != NULL)
	{
		s_table_view_list_reference *list_reference = (s_table_view_list_reference *)m_tag_block->address;
		color = list_reference->text_color.rgb;
	}
	else
	{
		color.red = color.green = color.blue = 1.0f;
	}

	return color;
}
