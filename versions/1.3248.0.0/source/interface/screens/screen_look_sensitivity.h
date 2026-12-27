#ifndef __SCREEN_LOOK_SENSITIVITY_H__
#define __SCREEN_LOOK_SENSITIVITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"

/* ---------- constants */

#ifndef NUMBEROF
#define NUMBEROF(arr) (sizeof(arr) / sizeof((arr)[0]))
#endif

#ifndef PIN
#define PIN(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))
#endif

enum
{
	k_number_of_visible_look_sensitivities = 4
};

enum e_widget_type
{
	_widget_type_screen = 0,
	_widget_type_list,
	_widget_type_list_item,
	_widget_type_button,
	_widget_type_group,
	_widget_type_tab_view,
	_widget_type_text,
	_widget_type_model,
	_widget_type_bitmap,
	_widget_type_hud,
	_widget_type_player,
	k_number_of_widget_types
};

enum e_list_item_skin
{
	_list_item_skin_default = 0
};

enum string_id
{
	_string_id_empty_string = 0,
	_string_id_look_sensitivity_1 = 0x120003dd,
	_string_id_look_sensitivity_2 = 0x120003de,
	_string_id_look_sensitivity_3 = 0x120003df,
	_string_id_look_sensitivity_4 = 0x120003e0,
	_string_id_look_sensitivity_5 = 0x120003e1,
	_string_id_look_sensitivity_6 = 0x120003e2,
	_string_id_look_sensitivity_7 = 0x120003e3,
	_string_id_look_sensitivity_8 = 0x120003e4,
	_string_id_look_sensitivity_9 = 0x120003e5,
	_string_id_look_sensitivity_10 = 0x130003e6
};

enum e_user_interface_channel;
enum e_window_index;
enum e_user_interface_focus;
enum e_widget_animation_state;
enum e_widget_animation_loop_mode;

struct s_event_record;
struct s_animation_keyframe_reference;
class c_user_interface_text;
class c_user_interface_widget;
class c_list_item_widget;

/* ---------- types */

struct s_controller_settings
{
	unsigned char look_sensitivity;
	unsigned char look_sensitivity_y;
	unsigned char pad2f4[0x15];
	unsigned char mouse_look_sensitivity;
};

struct s_player_profile
{
	unsigned char pad0[0x2f2];
	s_controller_settings controller_settings;
	unsigned char pad30a[0xfd2];
};

static_assert(sizeof(s_player_profile) == 0x12dc, "s_player_profile");

class _signal;

class _slot
{
public:
	_slot();
	~_slot();

	_slot *m_previous;
	_slot *m_next;
	_signal *m_signal;
};

template<typename t_param0, typename t_param1>
class _slot2 : public _slot
{
public:
	virtual void receive(t_param0 const &param0, t_param1 const &param1) = 0;
};

template<typename t_class, typename t_param0, typename t_param1>
class c_slot2 : public _slot2<t_param0, t_param1>
{
public:
	c_slot2(t_class *target, void (t_class::*method)(t_param0 const &, t_param1 const &)) :
		m_target(target),
		m_method(method)
	{
	}

	virtual void receive(t_param0 const &param0, t_param1 const &param1)
	{
		(m_target->*m_method)(param0, param1);
	}

private:
	t_class *m_target;
	void (t_class::*m_method)(t_param0 const &, t_param1 const &);
};

class _signal
{
public:
	_signal();
	~_signal();

	void _connect(_slot *slot);

protected:
	_slot *m_first;
};

template<typename t_param0>
class c_signal1 : public _signal
{
};

template<typename t_param0, typename t_param1>
class c_signal2 : public _signal
{
};

template<typename t_class, typename t_param0, typename t_param1>
void connect(c_signal2<t_param0, t_param1> *signal, c_slot2<t_class, t_param0, t_param1> *slot)
{
	signal->_connect(slot);
}

struct s_widget_animation
{
	e_widget_animation_state state;
	s_animation_keyframe_reference *keyframes;
	short number_of_keyframes;
	short current_keyframe_index;
	short direction;
	short flags;
	long delay_milliseconds;
	e_widget_animation_loop_mode loop_mode;
	long start_time;
	long delayed_start_time;
	long period_milliseconds;
	real_point3d current_position;
	real current_alpha;
};

class c_user_interface_widget
{
public:
	c_user_interface_widget(e_widget_type type, short controller_mask);
	virtual ~c_user_interface_widget();
	virtual void initialize();
	virtual void dispose();
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual void get_mouse_region(rectangle2d *mouse_region_out);
	virtual void set_current_animation_recursive(s_widget_animation const *animation);
	virtual long get_intro_animation_delay_milliseconds();
	virtual rectangle2d *get_unprojected_bounds(rectangle2d *unprojected_bounds);
	virtual void transfer_focus_to_child(c_user_interface_widget *child);
	virtual void transfer_focus_to_next_sibling();
	virtual void transfer_focus_to_previous_sibling();
	virtual bool handle_event(s_event_record *event);
	virtual e_user_interface_channel get_channel();
	virtual e_window_index get_render_window();
	virtual void received_focus(e_user_interface_focus focus);
	virtual void lost_focus(e_user_interface_focus focus);
	virtual c_user_interface_widget *get_widget_at_point(point2d const *point);
	virtual bool can_receive_mouse_focus();
	virtual c_user_interface_text *get_text() = 0;
	virtual bool should_render();

	c_user_interface_widget *try_and_get_nth_widget_of_type(e_widget_type type, short n, bool recurse_if_not_found);

protected:
	e_widget_type m_type;
	short m_controller_mask;
	short m_tag_block_index;
	long m_serialization_id;
	c_user_interface_widget *m_parent;
	c_user_interface_widget *m_children;
	c_user_interface_widget *m_next;
	c_user_interface_widget *m_previous;
	rectangle2d m_bounds;
	real_argb_color m_tint_color;
	s_widget_animation m_current_animation;
	short m_animation_index;
	short m_render_depth_bias;
	bool m_allocated;
	bool m_enabled;
	bool m_visible;
	bool m_accepts_events;
};

static_assert(sizeof(c_user_interface_widget) == 0x98, "c_user_interface_widget");

class c_group_widget : public c_user_interface_widget
{
public:
	virtual c_user_interface_text *get_text()
	{
		return NULL;
	}
};

class c_list_item_widget : public c_group_widget
{
public:
	c_list_item_widget();
	virtual ~c_list_item_widget();

	long get_data_index()
	{
		return m_data_index;
	}

protected:
	long m_data_index;
	long m_intro_animation_delay_milliseconds;
	bool m_selectable;
	c_signal1<long> m_focused_signal;
	c_signal1<s_event_record *> m_selected_signal;
};

static_assert(sizeof(c_list_item_widget) == 0xb8, "c_list_item_widget");

class c_text_widget : public c_user_interface_widget
{
public:
	void set_string_from_string_id(string_id string);
};

class c_list_widget : public c_user_interface_widget
{
public:
	c_list_widget(short controller_mask);
	virtual c_user_interface_text *get_text()
	{
		return NULL;
	}
	virtual void pre_initialize();
	virtual c_list_item_widget *get_list_item_array() = 0;
	virtual long get_list_item_array_count() = 0;
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin) = 0;
	virtual bool list_item_is_focused_item(c_user_interface_widget *item);

protected:
	s_data_array *m_list_data;
	short m_up_arrow_highlight_frames;
	short m_down_arrow_highlight_frames;
	long m_intro_animation_delay_milliseconds;
	short m_scroll_direction;
	real_rectangle2d m_up_arrow_bounds;
	real_rectangle2d m_down_arrow_bounds;
	bool m_up_arrow_visible;
	bool m_down_arrow_visible;
	bool m_select_items_on_focus;
	bool m_list_items_wrap;
	bool m_list_can_receive_mouse_focus;
	bool m_list_datums_wrap;
	bool m_list_flavor_descriptions_come_from_panes;
	bool m_owns_list_data;

public:
	c_signal1<long> m_item_highlighted_signal;
	c_signal2<s_event_record *, long> m_item_selected_signal;
};

static_assert(sizeof(c_list_widget) == 0xe8, "c_list_widget");

class c_look_sensitivity_edit_list : public c_list_widget
{
public:
	c_look_sensitivity_edit_list(short controller_mask);
	virtual ~c_look_sensitivity_edit_list();

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_visible_look_sensitivities;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record * const &event, long const &data_index);

	void set_immediate_save(bool immediate_save)
	{
		m_immediate_save = immediate_save;
	}

	void set_mouse(bool mouse)
	{
		m_mouse = mouse;
	}

protected:
	c_list_item_widget m_list_items[k_number_of_visible_look_sensitivities];
	bool m_immediate_save;
	c_slot2<c_look_sensitivity_edit_list, s_event_record *, long> m_item_selected_slot;
	bool m_mouse;
};

static_assert(sizeof(c_look_sensitivity_edit_list) == 0x408, "c_look_sensitivity_edit_list");

/* ---------- prototypes */

s_data_array *user_interface_data_new_tracked(char const *name, long maximum_count, long size, char const *file, long line);
s_player_profile *user_interface_get_edit_player_profile();
void user_interface_save_edit_player_profile_nonblocking();
void user_interface_go_back(e_user_interface_channel channel, e_window_index window_index);

#endif // __SCREEN_LOOK_SENSITIVITY_H__
