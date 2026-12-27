#ifndef __USER_INTERFACE_WIDGET_WINDOW_H__
#define __USER_INTERFACE_WIDGET_WINDOW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_number_of_window_panes = 4
};

enum e_screen_widget_definition_flags
{
	_screen_widget_definition_dialog_bit = 0
};

/* ---------- forward declarations */

class c_button_widget;
class c_list_widget;
class c_table_view_widget;
class c_text_widget;
class c_user_interface_process;
struct s_bitmap_block_reference;
struct s_callout_block_reference;
struct s_model_block_reference;
struct s_text_block_reference;

/* ---------- classes */

struct s_pane_layout_map
{
	long expected_button_count;
	c_button_widget **expected_buttons;
	c_list_widget *expected_list;
	c_table_view_widget *expected_table_view;
};

/* What a screen expects its tag to have. A pane_count of NONE takes what is there from the tag. */
struct s_screen_layout_map
{
	c_user_interface_widget *tab_view;
	long pane_count;
	s_pane_layout_map panes[k_maximum_number_of_window_panes];
};

struct s_window_pane_reference
{
	short pad0;
	short animation_index;
	tag_block buttons;             /* s_button_widget_reference */
	tag_block lists;               /* s_list_reference */
	tag_block table_views;         /* s_table_view_list_reference */
	tag_block text_blocks;         /* s_text_block_reference */
	tag_block bitmap_blocks;       /* s_bitmap_block_reference */
	tag_block model_blocks;        /* s_model_block_reference */
	tag_block callout_blocks;      /* s_callout_block_reference */
};

struct s_user_interface_screen_widget_definition
{
	unsigned long flags;
	short screen_id;
	short unknown6;
	short header_string_index;
	short button_key_type;
	real_argb_color text_color;
	tag_reference string_list;
	tag_block window_panes;        /* s_window_pane_reference */
	short shape_group_index;
	short pad3A;
	byte unknown3C[0x7C];
};

class c_screen_widget : public c_user_interface_widget
{
public:
	c_screen_widget(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void dispose();
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual e_user_interface_channel get_channel();
	virtual void allocate_interactive_child_widget_objects() = 0;
	virtual void pre_initialize();
	virtual void initialize(s_screen_widget_setup_parameters *parameters) = 0;
	virtual void post_initialize();
	virtual void serialize(s_screen_widget_state *state);
	virtual void deserialize(s_screen_widget_state *state);
	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *) = 0;

	void add_bitmap_block_from_tag_block_reference(s_bitmap_block_reference *reference);
	void add_callout_block_from_tag_block_reference(s_callout_block_reference *reference);
	void add_model_block_from_tag_block_reference(s_model_block_reference *reference);
	void add_shapes_from_shape_group(short shape_group_index);
	void add_text_block_from_tag_block_reference(s_text_block_reference *reference);
	void dispose_current_process();
	short get_screen_level_animation_index();
	wchar_t *get_string_from_string_list(short string_index);
	real_rgb_color get_text_color();
	void set_current_process(c_user_interface_process *process);
	void setup_button_key_text();
	void setup_from_tag(long tag_index, s_screen_layout_map *expected_layout);
	void setup_from_window_pane_reference(s_window_pane_reference *pane, s_screen_layout_map *expected_layout, long pane_index, bool is_tabbed);
	void setup_screen_header_text();

	c_user_interface_process *get_current_process_internal()
	{
		return m_active_process;
	}

	e_screen_id get_id()
	{
		return m_id;
	}

	long get_next_serialization_id()
	{
		m_next_serialization_id++;
		return m_next_serialization_id;
	}

protected:
	c_user_interface_process *m_active_process;
	e_screen_id m_id;
	e_user_interface_channel m_channel;
	long m_next_serialization_id;
	s_user_interface_screen_widget_definition *m_screen_definition;
	s_window_pane_reference *m_pane_definition;
	c_text_widget *m_header_text;
	c_text_widget *m_button_key_text;
};

#endif // __USER_INTERFACE_WIDGET_WINDOW_H__
