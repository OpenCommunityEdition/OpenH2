#ifndef __GAME_VIEW_INTERFACE_H__
#define __GAME_VIEW_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- types */

class bit_vector;
struct s_editor_collision_result;

/* What the message handlers and the tools of the game view may do with the view. */
class game_view_interface
{
public:
	virtual void inverse_transform_screen_point(point2d const &screen_point, real_point3d *world_pos, real_vector3d *world_ray) = 0;
	virtual void select_item(long item_index, bool replace_selection) = 0;
	virtual void select_multiple_items(bit_vector const &items, bool preview, bool replace_selection) = 0;
	virtual long add_item() = 0;
	virtual void update(bool update_views) = 0;
	virtual bool world_position_to_screen_point(real_point3d const &position, real_point2d *screen_point) = 0;
	virtual void get_camera_position(real_point3d *position) = 0;
	virtual bool collide_vector(real_point3d const &point, real_vector3d const &vector, unsigned long flags, long ignored_object_index, s_editor_collision_result *collision) = 0;
	virtual bool ray_hits_structure(real_point3d const &point, real_vector3d const &vector, real_point3d *hit_point) = 0;
	virtual bool sphere_hits_structure(real_point3d const &center, real radius) = 0;
	virtual bool sphere_visible(real_point3d const &center, real radius) = 0;
	virtual long cluster_index_from_point(real_point3d const &point) = 0;
	virtual bool cluster_visible(long cluster_index) = 0;
	virtual bool point_visible(real_point3d const &point) = 0;
};

/* ---------- globals */

extern game_view_interface *global_game_view;

#endif // __GAME_VIEW_INTERFACE_H__
