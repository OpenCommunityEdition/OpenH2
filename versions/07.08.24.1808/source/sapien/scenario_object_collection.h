#ifndef __SCENARIO_OBJECT_COLLECTION_H__
#define __SCENARIO_OBJECT_COLLECTION_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "sapien/scenario_object_collection_helper.h"
#include "sapien/scenario_object_picker_container.h"
#include "sapien/visible_object_collection.h"

/* ---------- types */

class block_field_extractor_base;
class field_information_extractor;

struct tag_block_definition;

/* The elements of one block of the scenario as objects of the game view. */
class scenario_object_collection : public visible_object_collection
{
public:
	scenario_object_collection();

	virtual void reset();
	virtual long size();
	virtual void render(bit_vector const &selected_items, long focus_index, long hilight_index, long selection_type);
	virtual create_tool_move_task *get_move_task(long selection_type);
	virtual long index_from_ray(real_point3d const &origin, real_vector3d const &direction, long *selection_type, bit_vector const *selected_items);
	virtual long position_item(long index, real_point3d const &origin, real_vector3d const &direction);
	virtual bool get_item_screen_position(long index, real_point2d *screen_position);
	virtual void active_basis_from_index(long index, real_quaternion *basis);
	virtual bool position_from_index(long index, real_point3d *position);
	virtual void orientation_from_index(long index, game_object_orientation *orientation);
	virtual void set_item_position(long index, real_point3d const &position);
	virtual void set_item_position_with_collision(long index, s_editor_collision_result const &collision);
	virtual void set_item_orientation(long index, game_object_orientation const &orientation);
	virtual void get_invalid_items(bit_vector const &items, bit_vector *invalid_items);
	virtual void get_element_name(long index, wchar_t *buffer, long buffer_size);
	virtual bool is_visible(long index);
	virtual long get_ignored_object_index(long index);
	virtual real get_surface_offset();
	virtual bool suppress_modifier_keys_for_selection() const;
	virtual bool use_object_local_axes() const;
	virtual bool ignore_environment_for_placement() const;
	virtual unsigned long get_collision_flags() const;
	virtual bool collection_matches_block(tag_block_interface *other_block) const;

	virtual void set_block_information(field_information_extractor *new_extractor, tag_block_interface *new_block, scenario_object_collection_helper *new_helper, scenario_object_picker_container *new_pickers);

	virtual unsigned long get_movement_flags(long index);
	virtual real get_object_radius(long index) const;
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition) const;
	virtual tag_block_interface *get_block() const;
	virtual long get_block_index(long index, tag_block_definition const *definition) const;
	virtual bool set_block_index(long index, tag_block_definition const *definition, long block_index) const;
	virtual void *get_element_direct_only_use_for_extreme_measures(long index, tag_block_definition *block_definition) const;

private:
	block_field_extractor_base *extractor;
	tag_block_interface *block;
	scenario_object_collection_helper *active_helper;
	scenario_object_picker_container *active_pickers;
};

/* ---------- prototypes */

void hack_matrix4x3_rotation_to_quaternion(real_matrix4x3 const *matrix, real_quaternion *quaternion);

#endif // __SCENARIO_OBJECT_COLLECTION_H__
