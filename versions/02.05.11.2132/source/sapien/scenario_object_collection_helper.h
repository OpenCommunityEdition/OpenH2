#ifndef __SCENARIO_OBJECT_COLLECTION_HELPER_H__
#define __SCENARIO_OBJECT_COLLECTION_HELPER_H__
#pragma once

/* ---------- headers */

#include "math/real_math_types.h"

/* ---------- forward declarations */

class game_view_interface;
class tag_block_interface;

struct game_object_orientation;

/* ---------- classes */

/* How the elements of a block are placed in the game view: where they are, and whether and how they can be moved. */
class __declspec(novtable) scenario_object_collection_helper
{
public:
	virtual ~scenario_object_collection_helper()
	{
	}

	virtual void get_position(tag_block_interface *block, void const *element, real_point3d *position) const = 0;
	virtual void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const = 0;
	virtual void set_position(tag_block_interface *block, void *element, real_point3d const &position) = 0;
	virtual void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation) = 0;
	virtual unsigned long get_movement_flags(tag_block_interface *block, void const *element) const = 0;
	virtual bool force_local_axes(tag_block_interface *block) const = 0;
	virtual bool is_valid(tag_block_interface *block, void const *element, game_view_interface *game_view) const = 0;

	virtual bool ignore_environment_for_placement(tag_block_interface *block) const
	{
		return true;
	}
};

#endif // __SCENARIO_OBJECT_COLLECTION_HELPER_H__
