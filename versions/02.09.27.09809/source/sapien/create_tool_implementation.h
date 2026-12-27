#ifndef __CREATE_TOOL_IMPLEMENTATION_H__
#define __CREATE_TOOL_IMPLEMENTATION_H__
#pragma once

/* ---------- headers */

#include "math/integer_math.h"
#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_interface.h"

/* ---------- types */

template <typename t_interface> class interaction_task;
class no_selection_task;

class create_tool_implementation : public create_tool_interface
{
public:
	create_tool_implementation();
	~create_tool_implementation();

	virtual void activate();
	virtual void deactivate();
	virtual void render();
	virtual void update(bit_vector const &items);
	virtual void reset();

	virtual void on_new_item(new_item_transaction const &transaction);

	virtual void on_delete_selected_items(delete_item_transaction const &transaction);
	virtual void on_set_selection(select_item_transaction const &transaction);
	virtual void on_activate_selection(select_item_transaction const &transaction);
	virtual void on_kill_focus();
	virtual void on_left_button_down(point2d const &point);
	virtual void on_left_button_up(point2d const &point);
	virtual void on_right_button_down(point2d const &point);
	virtual void on_right_button_up(point2d const &point);
	virtual void on_mouse_move(point2d const &point);
	virtual void on_key_down(int key);
	virtual bool on_wnd_msg(unsigned int message, unsigned int wparam, long lparam);

	virtual bit_vector const &get_selected_items()
	{
		return selected_items;
	}

	virtual long get_focus_index();
	virtual long get_selection_type();
	virtual void set_selection_type(long new_selection_type);
	virtual void set_hilight_index(long index);
	virtual void set_object_collection(visible_object_collection *collection);
	virtual create_tool_move_task *get_move_task(long move_selection_type);
	virtual long index_from_ray(real_point3d const &origin, real_vector3d const &direction, long *hit_selection_type);
	virtual long position_item(long index, real_point3d const &origin, real_vector3d const &direction);
	virtual bool get_item_screen_position(long index, real_point2d *position);
	virtual bool suppress_modifier_keys_for_selection() const;
	virtual bool use_object_local_axes() const;
	virtual void move_selected_objects_along_axis(real distance, long axis, real_quaternion const &basis);
	virtual void move_selected_objects_to_position(real_point3d const &position, real_vector3d const &normal);
	virtual void rotate_selected_objects_with_vector_and_angle(real_vector3d const &axis, real angle, bool world_axes);

private:
	bit_vector invalid_items;
	bit_vector selected_items;
	long selection_type;
	long hilight_index;
	long focus_index;
	point2d mouse_position;
	unsigned long modifier_keys;
	visible_object_collection *object_collection;
	interaction_task<create_tool_interface> *current_task;
	no_selection_task *default_task;
};

#endif // __CREATE_TOOL_IMPLEMENTATION_H__
