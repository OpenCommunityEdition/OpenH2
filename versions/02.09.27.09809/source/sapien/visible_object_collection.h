#ifndef __VISIBLE_OBJECT_COLLECTION_H__
#define __VISIBLE_OBJECT_COLLECTION_H__
#pragma once

/* ---------- constants */

/* Where resetting the height of an object looks for the ground. The names stand in the list of the dialog in this order. */
enum e_reset_object_z_direction
{
	_reset_object_z_both,
	_reset_object_z_up,
	_reset_object_z_down
};

/* ---------- types */

class bit_vector;
struct editor_collision_result;
class create_tool_move_task;
class tag_block_interface;

struct game_object_orientation
{
	real_vector3d forward;
	real_vector3d up;
};

/* The objects of the selected block of the scenario, which the create tool shows and moves. */
class __declspec(novtable) visible_object_collection
{
public:
	virtual void reset() = 0;
	virtual long size() = 0;
	virtual void render(bit_vector const &selected_items, long focus_index, long hilight_index, long selection_type) = 0;
	virtual create_tool_move_task *get_move_task(long selection_type) = 0;
	virtual long index_from_ray(real_point3d const &origin, real_vector3d const &direction, long *selection_type, bit_vector const *selected_items) = 0;
	virtual long position_item(long index, real_point3d const &origin, real_vector3d const &direction) = 0;
	virtual bool get_item_screen_position(long index, real_point2d *screen_position) = 0;
	virtual void active_basis_from_index(long index, real_quaternion *basis) = 0;
	virtual bool position_from_index(long index, real_point3d *position) = 0;
	virtual void orientation_from_index(long index, game_object_orientation *orientation) = 0;
	virtual void set_item_position(long index, real_point3d const &position) = 0;
	virtual void set_item_position_with_collision(long index, editor_collision_result const &collision) = 0;
	virtual void set_item_orientation(long index, game_object_orientation const &orientation) = 0;
	virtual void get_invalid_items(bit_vector const &items, bit_vector *invalid_items) = 0;
	virtual void get_element_name(long index, char *buffer, long buffer_size) = 0;
	virtual bool is_visible(long index) = 0;
	virtual long get_ignored_object_index(long index) = 0;
	virtual real get_surface_offset() = 0;
	virtual void snap_selected_objects_to_surface_normals(bit_vector const &selected_items);
	virtual void reset_selected_objects_z(bit_vector const &selected_items, real z_range, e_reset_object_z_direction direction);
	virtual void move_selected_objects_along_axis(real distance, int axis, real_quaternion const &basis, bit_vector const &selected_items);
	virtual void move_selected_objects_to_position(real_point3d const &origin, real_vector3d const &direction, long focus_index, bit_vector const &selected_items);
	virtual void rotate_selected_objects_with_vector_and_angle(real_vector3d const &axis, real angle, bit_vector const &selected_items, bool world_axes);
	virtual bool suppress_modifier_keys_for_selection() const = 0;
	virtual bool use_object_local_axes() const = 0;
	virtual bool ignore_environment_for_placement() const = 0;
	virtual unsigned long get_collision_flags() const = 0;
	virtual bool collection_matches_block(tag_block_interface *block) const = 0;
};

#endif // __VISIBLE_OBJECT_COLLECTION_H__
