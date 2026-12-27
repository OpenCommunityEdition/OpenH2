#ifndef __USER_INTERFACE_WIDGET_LIST_H__
#define __USER_INTERFACE_WIDGET_LIST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_widget.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* the skins are the list item skins of the interface globals tag; the code itself uses only the first one */
enum e_list_item_skin
{
	_list_item_skin_default = 0
};

enum e_list_item_animation
{
	_list_item_animation_received_focus = 0,
	_list_item_animation_lost_focus,
	_list_item_animation_unfocused
};

/* ---------- forward declarations */

class c_list_item_widget;

/* ---------- types */

struct s_list_reference
{
	unsigned long flags;
	short skin_index;
	short number_of_visible_items;
	point2d bottom_left;
	byte unknownC[0x10];
};

struct s_single_animation_reference
{
	long flags;
	long period_milliseconds;
	tag_block keyframes;           /* s_animation_keyframe_reference */
};

struct s_list_item_skin_definition
{
	unsigned long flags;
	byte unknown4[0x40];
	tag_block item_animations;     /* s_single_animation_reference */
	tag_block text_blocks;         /* s_text_block_reference */
	tag_block bitmap_blocks;       /* s_bitmap_block_reference */
};

class c_list_widget : public c_user_interface_widget
{
public:
	c_list_widget(short controller_mask);
	virtual void initialize();
	virtual void transfer_focus_to_child(c_user_interface_widget *child);
	virtual bool handle_event(s_event_record *event);
	virtual void received_focus();
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin) = 0;

	static long circular_data_next_index(s_data_array *data, long index);
	static long circular_data_previous_index(s_data_array *data, long index);
	static long linear_data_next_index(s_data_array *data, long index);
	static long linear_data_previous_index(s_data_array *data, long index);

	void advance_list(char direction);
	long get_focused_item_index();
	s_single_animation_reference *get_list_item_animation(e_list_item_animation animation);
	long get_list_item_data_index(c_user_interface_widget *item);
	void *get_list_item_datum(long datum_index);
	c_user_interface_widget *get_list_item_widget_from_item_data_index(long data_index);
	c_user_interface_widget *get_nth_list_item(long n);
	long get_number_of_visible_list_items();
	e_list_item_skin get_skin();
	void insert_item(c_user_interface_widget *item);
	bool list_item_follows_focused_item(c_user_interface_widget *item);
	bool list_item_is_focused_item(c_user_interface_widget *item);
	bool list_item_preceeds_focused_item(c_user_interface_widget *item);
	void remove_all_items();
	void remove_item(c_user_interface_widget *item);
	void set_focused_item_index(long index);
	void setup_from_tag_block(s_list_reference *list_reference, bool remove_extra_items);
	void update_list_item_indices();

	bool list_items_wrap()
	{
		return m_list_items_wrap;
	}

protected:
	s_data_array *m_list_data;
	s_list_reference *m_list_reference;
	bool m_list_items_wrap;

public:
	c_signal1<long> m_item_highlighted_signal;
	c_signal2<s_event_record *, long> m_item_selected_signal;
};

#endif // __USER_INTERFACE_WIDGET_LIST_H__
