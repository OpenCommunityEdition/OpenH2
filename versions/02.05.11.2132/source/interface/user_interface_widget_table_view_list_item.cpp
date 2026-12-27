/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/user_interface_widget_table_view.h"
#include "interface/user_interface_widget_table_view_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_widget_table_view_list_item.cpp"

/* ---------- code */

c_table_view_cell_widget::c_table_view_cell_widget(void) :
	c_user_interface_widget(_widget_type_table_view_list_cell, NONE),
	m_tag_reference(NULL),
	m_text()
{
}

c_table_view_widget *c_table_view_cell_widget::get_parent_table_view(void)
{
	c_user_interface_widget *parent = get_parent();
	match_assert(THIS_FILE, 30, parent!=NULL);
	match_assert(THIS_FILE, 31, parent->get_type()==_widget_type_table_view_list_row);
	parent = parent->get_parent();
	match_assert(THIS_FILE, 33, parent!=NULL);
	match_assert(THIS_FILE, 34, parent->get_type()==_widget_type_table_view);
	return (c_table_view_widget *)parent;
}

void c_table_view_cell_widget::setup_from_tag_block(s_table_view_list_cell_reference *reference)
{
	c_table_view_widget *parent_table = get_parent_table_view();
	c_screen_widget *parent_screen = get_parent_screen();
	real_rgb_color text_color;

	match_assert(THIS_FILE, 46, reference!=NULL);
	match_assert(THIS_FILE, 47, parent_table!=NULL);
	match_assert(THIS_FILE, 48, parent_screen!=NULL);

	m_tag_reference = reference;
	set_animation_index(parent_table->get_animation_index());
	text_color = parent_table->get_text_rgb_color();
	get_text()->initialize(
		parent_screen->get_string_from_string_list(m_tag_reference->string_list_index),
		0,
		parent_table->get_text_font(),
		&text_color,
		0,
		_text_style_plain,
		_text_justification_center,
		k_no_controller);
}

short c_table_view_cell_widget::get_tag_reference_string_list_index(void)
{
	short string_list_index = m_tag_reference != NULL ? m_tag_reference->string_list_index : NONE;
	return string_list_index;
}

bool c_table_view_cell_widget::should_render(void)
{
	return get_parent() != NULL && get_parent()->should_render() && c_user_interface_widget::should_render();
}

void c_table_view_cell_widget::render(rectangle2d const *window_bounds)
{
	rectangle2d unprojected_bounds;
	get_unprojected_bounds(&unprojected_bounds);
	get_text()->render(&unprojected_bounds, &unprojected_bounds, get_rendered_depth(), get_render_alpha(), window_bounds);
}

c_table_view_list_row_widget::c_table_view_list_row_widget(void) :
	c_user_interface_widget(_widget_type_table_view_list_row, NONE),
	m_data_index(NONE),
	m_tag_reference(NULL)
{
}

c_table_view_widget *c_table_view_list_row_widget::get_parent_table_view(void)
{
	c_user_interface_widget *parent = get_parent();
	match_assert(THIS_FILE, 112, parent!=NULL);
	match_assert(THIS_FILE, 113, parent->get_type()==_widget_type_table_view);
	return (c_table_view_widget *)parent;
}

void c_table_view_list_row_widget::setup_from_tag_block(s_table_view_list_row_reference *reference)
{
	c_table_view_widget *parent = get_parent_table_view();
	match_assert(THIS_FILE, 123, reference!=NULL);
	match_assert(THIS_FILE, 124, parent!=NULL);
	m_tag_reference = reference;
	set_animation_index(parent->get_animation_index());
}

bool c_table_view_list_row_widget::should_render(void)
{
	c_table_view_widget *parent = get_parent_table_view();
	long data_index = parent->get_list_item_data_index(this);
	return data_index != NONE && c_user_interface_widget::should_render();
}

void c_table_view_list_row_widget::render(rectangle2d const *window_bounds)
{
	if (has_focus())
	{
	}
	c_user_interface_widget::render(window_bounds);
}
