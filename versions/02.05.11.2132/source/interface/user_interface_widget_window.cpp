/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_callout_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_process.h"
#include "interface/user_interface_shape_block.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_table_view.h"
#include "interface/user_interface_widget_window.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/font_group.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_widget_window.cpp"

enum
{
	k_maximum_shape_groups = 32
};

/* ---------- code */

c_screen_widget::c_screen_widget(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_user_interface_widget(_widget_type_screen, controller_mask),
	m_active_process(NULL),
	m_id(_screen_none),
	m_channel(channel),
	m_next_serialization_id(NONE),
	m_screen_definition(NULL),
	m_pane_definition(NULL),
	m_header_text(NULL),
	m_button_key_text(NULL)
{
	m_header_text = new(0, 0) c_text_widget();
	match_assert(THIS_FILE, 38, m_header_text!=NULL);
	m_header_text->set_allocated(true);

	m_button_key_text = new(0, 0) c_text_widget();
	match_assert(THIS_FILE, 47, m_button_key_text!=NULL);
	m_button_key_text->set_allocated(true);

	add_child_widget(m_button_key_text);
	add_child_widget(m_header_text);

	m_type = _widget_type_screen;
	m_render_window = window_index;
	m_enabled = true;
	m_serialization_id = get_next_serialization_id();
	set_bounds(&rasterizer_globals.frame_bounds);
}

void c_screen_widget::pre_initialize()
{
	allocate_interactive_child_widget_objects();
}

void c_screen_widget::post_initialize()
{
}

void c_screen_widget::dispose()
{
	if (m_active_process != NULL)
	{
		dispose_current_process();
	}
	c_user_interface_widget::dispose();
}

void c_screen_widget::update()
{
	if (m_active_process != NULL)
	{
		m_active_process->update();
	}
	c_user_interface_widget::update();
}

void c_screen_widget::setup_from_window_pane_reference(s_window_pane_reference *pane, s_screen_layout_map *expected_layout, long pane_index, bool is_tabbed)
{
	long i;

	match_assert(THIS_FILE, 112, pane_index<k_maximum_number_of_window_panes);

	m_pane_definition = pane;
	m_animation_index = pane->animation_index - 1;

	if (is_tabbed)
	{
		for (i = 0; i < pane->buttons.count; i++)
		{
			s_button_widget_reference *button_reference = (s_button_widget_reference *)pane->buttons.address + i;
			match_assert(THIS_FILE, 125, expected_layout->panes[pane_index].expected_buttons[i]!=NULL);
			expected_layout->panes[pane_index].expected_buttons[i]->setup_from_tag_block(button_reference, this);
			add_child_widget(expected_layout->panes[pane_index].expected_buttons[i]);
		}

		if (pane->lists.count > 0)
		{
			add_child_widget(expected_layout->panes[pane_index].expected_list);
			expected_layout->panes[pane_index].expected_list->setup_from_tag_block((s_list_reference *)pane->lists.address, is_tabbed);
		}

		if (pane->table_views.count > 0)
		{
			match_assert(THIS_FILE, 145, expected_layout->panes[pane_index].expected_table_view->get_children()!=NULL);
			add_child_widget(expected_layout->panes[pane_index].expected_table_view);
			expected_layout->panes[pane_index].expected_table_view->setup_from_tag_block(&pane->table_views, is_tabbed);
		}
	}
	else if (expected_layout->panes[pane_index].expected_button_count > 0)
	{
		match_vassert(THIS_FILE, 158, pane->buttons.count==expected_layout->panes[pane_index].expected_button_count, csprintf(temporary, "screen tag specified wrong number of buttons for pane #%d; expected %d, found %d", pane_index, expected_layout->panes[pane_index].expected_button_count, pane->buttons.count));

		for (i = 0; i < pane->buttons.count; i++)
		{
			s_button_widget_reference *button_reference = (s_button_widget_reference *)pane->buttons.address + i;
			match_assert(THIS_FILE, 163, expected_layout->panes[pane_index].expected_buttons[i]!=NULL);
			expected_layout->panes[pane_index].expected_buttons[i]->setup_from_tag_block(button_reference, this);
			add_child_widget(expected_layout->panes[pane_index].expected_buttons[i]);
		}
	}
	else if (expected_layout->panes[pane_index].expected_list != NULL)
	{
		match_vassert(THIS_FILE, 173, pane->lists.count==1, csprintf(temporary, "expected a list for pane #%d, but didn't find one in the tag", pane_index));
		add_child_widget(expected_layout->panes[pane_index].expected_list);
		expected_layout->panes[pane_index].expected_list->setup_from_tag_block((s_list_reference *)pane->lists.address, is_tabbed);
	}
	else if (expected_layout->panes[pane_index].expected_table_view != NULL)
	{
		match_vassert(THIS_FILE, 185, pane->table_views.count==1, csprintf(temporary, "expected a table view for pane #%d, but didn't find one in the tag", pane_index));
		match_assert(THIS_FILE, 187, expected_layout->panes[pane_index].expected_table_view->get_children()!=NULL);
		add_child_widget(expected_layout->panes[pane_index].expected_table_view);
		expected_layout->panes[pane_index].expected_table_view->setup_from_tag_block(&pane->table_views, is_tabbed);
	}

	for (i = 0; i < pane->bitmap_blocks.count; i++)
	{
		add_bitmap_block_from_tag_block_reference((s_bitmap_block_reference *)pane->bitmap_blocks.address + i);
	}

	for (i = 0; i < pane->text_blocks.count; i++)
	{
		add_text_block_from_tag_block_reference((s_text_block_reference *)pane->text_blocks.address + i);
	}

	for (i = 0; i < pane->model_blocks.count; i++)
	{
		add_model_block_from_tag_block_reference((s_model_block_reference *)pane->model_blocks.address + i);
	}

	for (i = 0; i < pane->callout_blocks.count; i++)
	{
		add_callout_block_from_tag_block_reference((s_callout_block_reference *)pane->callout_blocks.address + i);
	}
}

void c_screen_widget::setup_from_tag(long tag_index, s_screen_layout_map *expected_layout)
{
	match_assert(THIS_FILE, 228, expected_layout != NULL);
	match_assert(THIS_FILE, 229, m_screen_definition==NULL);

	bool is_tabbed = expected_layout->pane_count == NONE;
	m_screen_definition = (s_user_interface_screen_widget_definition *)tag_get(USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG, tag_index);
	match_assert(THIS_FILE, 234, m_screen_definition->window_panes.count>0);
	s_window_pane_reference *panes = (s_window_pane_reference *)m_screen_definition->window_panes.address;

	if (!is_tabbed)
	{
		match_vassert(THIS_FILE, 242, expected_layout->pane_count==m_screen_definition->window_panes.count, csprintf(temporary, "expected %d panes to be defined in the screen tag but found %d instead", expected_layout->pane_count, m_screen_definition->window_panes.count));
	}

	if (m_screen_definition->window_panes.count == 1)
	{
		setup_from_window_pane_reference(panes, expected_layout, 0, is_tabbed);
	}
	else
	{
		match_assert(THIS_FILE, 252, expected_layout->tab_view!=NULL);
		match_assert(THIS_FILE, 253, !"tab views not implemented yet - fix me stefan");
	}

	add_shapes_from_shape_group(m_screen_definition->shape_group_index - 1);
	setup_screen_header_text();
	setup_button_key_text();
}

void c_screen_widget::add_text_block_from_tag_block_reference(s_text_block_reference *reference)
{
	match_assert(THIS_FILE, 279, reference != NULL);
	c_text_widget *widget = new(0, 0) c_text_widget();
	match_assert(THIS_FILE, 281, widget != NULL);
	widget->set_allocated(true);
	add_child_widget(widget);
	widget->setup_from_tag_block(reference);
}

void c_screen_widget::add_bitmap_block_from_tag_block_reference(s_bitmap_block_reference *reference)
{
	match_assert(THIS_FILE, 293, reference != NULL);
	c_bitmap_widget *widget = new(0, 0) c_bitmap_widget(reference);
	match_assert(THIS_FILE, 295, widget != NULL);
	widget->set_allocated(true);
	add_child_widget(widget);
}

void c_screen_widget::add_model_block_from_tag_block_reference(s_model_block_reference *reference)
{
	match_assert(THIS_FILE, 305, reference != NULL);
	c_model_widget *widget = new(0, 0) c_model_widget(reference);
	match_assert(THIS_FILE, 307, widget != NULL);
	widget->set_allocated(true);
	add_child_widget(widget);
}

void c_screen_widget::add_callout_block_from_tag_block_reference(s_callout_block_reference *reference)
{
	match_assert(THIS_FILE, 317, reference != NULL);
	c_callout_widget *widget = new(0, 0) c_callout_widget(reference);
	match_assert(THIS_FILE, 319, widget != NULL);
	widget->set_allocated(true);
	add_child_widget(widget);
}

void c_screen_widget::add_shapes_from_shape_group(short shape_group_index)
{
	if (shape_group_index >= 0 && shape_group_index < k_maximum_shape_groups)
	{
		s_user_interface_tag_globals *ui_globals = user_interface_tag_globals_get();
		if (shape_group_index < ui_globals->shape_groups.count)
		{
			s_shape_group_reference *shape_group = (s_shape_group_reference *)ui_globals->shape_groups.address + shape_group_index;
			for (long i = 0; i < shape_group->shapes.count; i++)
			{
				s_shape_block_reference *shape_reference = (s_shape_block_reference *)shape_group->shapes.address + i;
				c_shape_widget *widget = new(0, 0) c_shape_widget(shape_reference);
				match_assert(THIS_FILE, 342, widget != NULL);
				widget->set_allocated(true);
				add_child_widget(widget);
			}
		}
	}
}

void c_screen_widget::setup_screen_header_text()
{
	if (m_screen_definition->header_string_index >= 0)
	{
		s_user_interface_tag_globals *ui_globals = user_interface_tag_globals_get();
		m_header_text->setup_without_tag_block(
			FLAG(_text_block_left_justify_text_bit),
			get_screen_level_animation_index(),
			m_screen_definition->header_string_index,
			&ui_globals->header_text_color,
			(font_id)(TEST_BIT(m_screen_definition->flags, _screen_widget_definition_dialog_bit) ? ui_globals->dialog_header_text_font : ui_globals->full_screen_header_text_font),
			TEST_BIT(m_screen_definition->flags, _screen_widget_definition_dialog_bit) ? &ui_globals->dialog_header_text_bounds : &ui_globals->full_screen_header_text_bounds);
	}
}

void c_screen_widget::setup_button_key_text()
{
	if (m_screen_definition->button_key_type > 0)
	{
		s_user_interface_tag_globals *ui_globals = user_interface_tag_globals_get();
		m_button_key_text->setup_without_tag_block(
			FLAG(_text_block_right_justify_text_bit),
			get_screen_level_animation_index(),
			NONE,
			&m_screen_definition->text_color,
			_body_text_font,
			TEST_BIT(m_screen_definition->flags, _screen_widget_definition_dialog_bit) ? &ui_globals->dialog_button_key_text_bounds : &ui_globals->full_screen_button_key_text_bounds);

		short string_index = m_screen_definition->button_key_type - 1;
		if (string_index >= 0)
		{
			wchar_t const *string = user_interface_global_string_get(string_index);
			m_button_key_text->get_text()->set_string(string);
		}
	}
}

short c_screen_widget::get_screen_level_animation_index()
{
	match_assert(THIS_FILE, 413, m_screen_definition!=NULL);
	match_assert(THIS_FILE, 414, m_screen_definition->window_panes.count>0);
	s_window_pane_reference *panes = (s_window_pane_reference *)m_screen_definition->window_panes.address;
	short result = panes->animation_index;
	return result;
}

bool c_screen_widget::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			user_interface_go_back(get_channel(), get_render_window());
			handled = true;
			break;
		case _controller_component_button_y:
			if (false)
			{
				handled = true;
			}
			break;
		}
	}

	return handled;
}

e_user_interface_channel c_screen_widget::get_channel()
{
	return m_channel;
}

wchar_t *c_screen_widget::get_string_from_string_list(short string_index)
{
	return (m_screen_definition != NULL && m_screen_definition->string_list.index != NONE && string_index >= 0) ?
		unicode_string_list_get_string(m_screen_definition->string_list.index, string_index) :
		L"?";
}

real_rgb_color c_screen_widget::get_text_color()
{
	real_rgb_color color;

	if (m_screen_definition != NULL)
	{
		color = m_screen_definition->text_color.rgb;
	}
	else
	{
		color.red = color.green = color.blue = 1.0f;
	}

	return color;
}

void c_screen_widget::set_current_process(c_user_interface_process *process)
{
	match_assert(THIS_FILE, 486, process!=NULL);
	match_assert(THIS_FILE, 487, process->get_owner_screen_id()==get_id());
	match_assert(THIS_FILE, 488, m_active_process==NULL);
	match_assert(THIS_FILE, 490, get_channel()==_gameshell_screen_channel);
	m_active_process = process;
}

void c_screen_widget::dispose_current_process()
{
	match_assert(THIS_FILE, 499, m_active_process!=NULL);
	match_assert(THIS_FILE, 500, m_active_process->get_owner_screen_id()==get_id());
	ui_track_delete(m_active_process);
	m_active_process = NULL;
}

void c_screen_widget::serialize(s_screen_widget_state *state)
{
	match_assert(THIS_FILE, 511, state != NULL);

	c_user_interface_widget *focused_child = get_deepest_focused_child();
	long focused_list_item = NONE;
	c_user_interface_widget *child = get_children();
	c_user_interface_widget *next = child != NULL ? child->get_next() : NULL;
	while (child != NULL && focused_list_item == NONE)
	{
		switch (child->get_type())
		{
		case _widget_type_list:
			{
				c_list_widget *list = (c_list_widget *)child;
				focused_list_item = list->get_focused_item_index();
			}
			break;
		}

		child = next;
		next = next != NULL ? next->get_next() : NULL;
	}

	state->unknown0 = 0;
	state->focused_widget_serialization_id = focused_child != NULL ? focused_child->get_serialization_id() : NONE;
	state->focused_list_item_index = focused_list_item;
}

void c_screen_widget::deserialize(s_screen_widget_state *state)
{
	match_assert(THIS_FILE, 546, state != NULL);

	if (state->focused_list_item_index != NONE)
	{
		c_user_interface_widget *child;
		for (child = get_children(); child != NULL && child->get_type() != _widget_type_list; child = child->get_next())
		{
		}

		c_list_widget *list = (c_list_widget *)child;
		match_assert(THIS_FILE, 558, list);
		c_user_interface_widget *item = list->get_list_item_widget_from_item_data_index(state->focused_list_item_index);
		if (item != NULL)
		{
			list->transfer_focus_to_child(item);
			list->set_focused_item_index(state->focused_list_item_index);
		}
	}
	else if (state->focused_widget_serialization_id != NONE)
	{
		transfer_focus_to_child(get_widget_from_serialization_id(state->focused_widget_serialization_id));
	}
}
