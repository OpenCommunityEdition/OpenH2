/* ---------- headers */

#include "stdafx.h"
#include "sapien/game_object_collection_helpers.h"

#include "ai/cl_engine.h"
#include "ai/firing_positions.h"
#include "ai/squads.h"
#include "math/real_math.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "sapien/editor_windows.h"
#include "sapien/game_object_orientation.h"
#include "sapien/game_view_interface.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "units/bipeds.h"

/* ---------- structures */

struct move_position_definition
{
	real_point3d position;
	real facing;
};

/* ---------- classes */

template<typename t_member> struct member_from_offset_getter
{
	member_from_offset_getter(t_member *offset) :
		m_offset(reinterpret_cast<long>(offset))
	{
	}

	t_member const &operator()(void const *element) const
	{
		return *reinterpret_cast<t_member const *>(static_cast<char const *>(element) + m_offset);
	}

	t_member &operator()(void *element) const
	{
		return *reinterpret_cast<t_member *>(static_cast<char *>(element) + m_offset);
	}

	long m_offset;
};

/* Without flags, the type needs a specialization. */
template<typename t_type, unsigned long t_movement_flags = 'ugh!'> struct movement_flags_getter
{
	static unsigned long invoke(tag_block_interface *block, t_type const *element)
	{
		return t_movement_flags;
	}
};

template<> struct movement_flags_getter<cs_point>
{
	static unsigned long invoke(tag_block_interface *block, cs_point const *element)
	{
		return 0xdf;
	}
};

template<> struct movement_flags_getter<firing_position_definition>
{
	static unsigned long invoke(tag_block_interface *block, firing_position_definition const *element)
	{
		unsigned long movement_flags = 0x01;

		if (editor_is_key_down(VK_MENU))
		{
			movement_flags |= 0x08;
			if (editor_is_key_down(VK_SHIFT))
			{
				movement_flags |= 0x06;
			}
		}

		return movement_flags;
	}
};

template<typename t_type, typename t_position_getter> class game_object_position_helper
{
public:
	game_object_position_helper(t_position_getter position_getter) :
		m_position_getter(position_getter)
	{
	}

protected:
	t_position_getter m_position_getter;
};

template<typename t_type, typename t_orientation_getter> class game_object_orientation_helper
{
public:
	game_object_orientation_helper(t_orientation_getter orientation_getter) :
		m_orientation_getter(orientation_getter)
	{
	}

protected:
	t_orientation_getter m_orientation_getter;
};

template<typename t_type, typename t_movement_flags_getter> class game_object_movement_flags_helper
{
public:
	game_object_movement_flags_helper(t_movement_flags_getter movement_flags_getter) :
		m_movement_flags_getter(movement_flags_getter)
	{
	}

protected:
	t_movement_flags_getter m_movement_flags_getter;
};

template<typename t_type, typename t_position_getter, typename t_orientation_getter, typename t_movement_flags_getter> class game_object_generic_helper :
	public scenario_object_collection_helper,
	public game_object_position_helper<t_type, t_position_getter>,
	public game_object_orientation_helper<t_type, t_orientation_getter>,
	public game_object_movement_flags_helper<t_type, t_movement_flags_getter>
{
public:
	game_object_generic_helper(t_position_getter position_getter, t_orientation_getter orientation_getter, t_movement_flags_getter movement_flags_getter, bool force_local_axes) :
		game_object_position_helper<t_type, t_position_getter>(position_getter),
		game_object_orientation_helper<t_type, t_orientation_getter>(orientation_getter),
		game_object_movement_flags_helper<t_type, t_movement_flags_getter>(movement_flags_getter),
		m_force_local_axes(force_local_axes)
	{
	}

	virtual bool is_valid(tag_block_interface *block, void const *element, game_view_interface *game_view) const
	{
		real_point3d position;

		get_position(block, element, &position);

		return game_view->cluster_index_from_point(position) != NONE;
	}

	virtual bool force_local_axes(tag_block_interface *block) const
	{
		return m_force_local_axes;
	}

	virtual unsigned long get_movement_flags(tag_block_interface *block, void const *element) const
	{
		return m_movement_flags_getter(block, static_cast<t_type const *>(element));
	}

	virtual void set_position(tag_block_interface *block, void *element, real_point3d const &position)
	{
		m_position_getter(element) = position;
	}

	virtual void get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		real_point3d const &element_position = m_position_getter(element);

		*position = element_position;
	}

	virtual void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const
	{
		convert(m_orientation_getter(element), orientation);
	}

	virtual void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation)
	{
		convert_back(orientation, &m_orientation_getter(element));
	}

	virtual bool ignore_environment_for_placement(tag_block_interface *block) const
	{
		return false;
	}

private:
	bool m_force_local_axes;
};

class scenario_object_datum_collection_helper :
	public scenario_object_collection_helper
{
public:
	virtual bool is_valid(tag_block_interface *block, void const *element, game_view_interface *game_view) const
	{
		long object_type;

		for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			if (object_type_definition_get(object_type)->placement_tag_block_offset != NONE
				&& block->matches_real_block(scenario_get_object_type_scenario_datums(global_scenario_get(), object_type, NULL)))
			{
				break;
			}
		}

		if (object_type == NUMBER_OF_OBJECT_TYPES)
		{
			object_type = NONE;
		}

		return object_placement_inside_structure_bsp(object_type, static_cast<s_scenario_object const *>(element));
	}

	virtual void get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		*position = static_cast<s_scenario_object const *>(element)->object.position;
	}

	virtual void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const
	{
		convert(static_cast<s_scenario_object const *>(element)->object.rotation, orientation);
	}

	virtual void set_position(tag_block_interface *block, void *element, real_point3d const &position)
	{
		s_scenario_object *scenario_object = static_cast<s_scenario_object *>(element);

		if (!TEST_FLAG(scenario_object->object.placement_flags, _scenario_object_placement_editor_lock_position_and_rotation_bit))
		{
			scenario_object->object.position = position;
		}
	}

	virtual void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation)
	{
		s_scenario_object *scenario_object = static_cast<s_scenario_object *>(element);

		if (!TEST_FLAG(scenario_object->object.placement_flags, _scenario_object_placement_editor_lock_position_and_rotation_bit))
		{
			convert_back(orientation, &scenario_object->object.rotation);
		}
	}

	virtual unsigned long get_movement_flags(tag_block_interface *block, void const *element) const
	{
		s_scenario_object const *scenario_object = static_cast<s_scenario_object const *>(element);

		return TEST_FLAG(scenario_object->object.placement_flags, _scenario_object_placement_editor_lock_position_and_rotation_bit) ? 0x01 : 0x7f;
	}

	virtual bool force_local_axes(tag_block_interface *block) const
	{
		return false;
	}
};

/* ---------- prototypes */

template<typename t_type, typename t_position, typename t_orientation, typename t_movement_flags_getter> scenario_object_collection_helper *create_helper(t_position *position_offset, t_orientation *orientation_offset, t_movement_flags_getter movement_flags_getter, bool force_local_axes);

/* ---------- macros */

#define MEMBER_OFFSET(type, member) (&static_cast<type *>(NULL)->member)

/* ---------- globals */

boost::shared_ptr<scenario_object_collection_helper> scenario_object_helper(new scenario_object_datum_collection_helper);

boost::shared_ptr<scenario_object_collection_helper> scenario_biped_helper(create_helper<s_scenario_biped>(
	MEMBER_OFFSET(s_scenario_biped, object.position),
	MEMBER_OFFSET(s_scenario_biped, object.rotation.yaw),
	movement_flags_getter<s_scenario_biped, 0x1f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> trigger_volume_helper(create_helper<scenario_trigger_volume>(
	MEMBER_OFFSET(scenario_trigger_volume, bounding_box.position),
	MEMBER_OFFSET(scenario_trigger_volume, bounding_box),
	movement_flags_getter<scenario_trigger_volume, 0x7f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> firing_position_helper(create_helper<firing_position_definition>(
	MEMBER_OFFSET(firing_position_definition, position),
	static_cast<null_orientation_type *>(NULL),
	movement_flags_getter<firing_position_definition>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> move_position_helper(create_helper<move_position_definition>(
	MEMBER_OFFSET(move_position_definition, position),
	MEMBER_OFFSET(move_position_definition, facing),
	movement_flags_getter<move_position_definition, 0x1f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> actor_starting_location_helper(create_helper<actor_starting_location_definition>(
	MEMBER_OFFSET(actor_starting_location_definition, position),
	MEMBER_OFFSET(actor_starting_location_definition, facing),
	movement_flags_getter<actor_starting_location_definition, 0x1f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> starting_position_helper(create_helper<scenario_player>(
	MEMBER_OFFSET(scenario_player, position),
	MEMBER_OFFSET(scenario_player, facing),
	movement_flags_getter<scenario_player, 0x1f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> cutscene_flag_helper(create_helper<scenario_cutscene_flag>(
	MEMBER_OFFSET(scenario_cutscene_flag, position),
	MEMBER_OFFSET(scenario_cutscene_flag, facing),
	movement_flags_getter<scenario_cutscene_flag, 0x5f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> netgame_flag_helper(create_helper<scenario_netgame_flag>(
	MEMBER_OFFSET(scenario_netgame_flag, position),
	MEMBER_OFFSET(scenario_netgame_flag, facing),
	movement_flags_getter<scenario_netgame_flag, 0x1f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> netgame_equipment_helper(create_helper<scenario_netgame_equipment>(
	MEMBER_OFFSET(scenario_netgame_equipment, position),
	MEMBER_OFFSET(scenario_netgame_equipment, facing),
	movement_flags_getter<scenario_netgame_equipment, 0x1f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> cs_point_helper(create_helper<cs_point>(
	MEMBER_OFFSET(cs_point, position),
	MEMBER_OFFSET(cs_point, facing),
	movement_flags_getter<cs_point>::invoke,
	false));

/* ---------- code */

void converter<real_euler_angles3d, game_object_orientation>::get_u_from_t(real_euler_angles3d const &angles, game_object_orientation *orientation)
{
	real_matrix4x3 transform;
	real_point3d position;

	matrix4x3_rotation_from_angles(&transform, angles.yaw, angles.pitch, angles.roll);
	matrix4x3_to_point_and_vectors(&transform, &position, &orientation->forward, &orientation->up);
}

void converter<real_euler_angles3d, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, real_euler_angles3d *angles)
{
	real_matrix4x3 transform;

	matrix4x3_from_point_and_vectors(&transform, global_origin3d, &orientation.forward, &orientation.up);
	matrix4x3_rotation_to_angles(&transform, angles);
}

void converter<real, game_object_orientation>::get_u_from_t(real const &facing, game_object_orientation *orientation)
{
	real_matrix4x3 transform;
	real_point3d position;

	matrix4x3_rotation_from_angles(&transform, facing, 0.0f, 0.0f);
	matrix4x3_to_point_and_vectors(&transform, &position, &orientation->forward, &orientation->up);
}

void converter<real, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, real *facing)
{
	real_matrix4x3 transform;
	real_euler_angles3d angles;

	matrix4x3_from_point_and_vectors(&transform, global_origin3d, &orientation.forward, &orientation.up);
	matrix4x3_rotation_to_angles(&transform, &angles);
	*facing = angles.yaw;
}

void converter<scenario_trigger_volume::arbitrary_box, game_object_orientation>::get_u_from_t(scenario_trigger_volume::arbitrary_box const &box, game_object_orientation *orientation)
{
	orientation->forward = box.forward;
	orientation->up = box.up;
}

void converter<scenario_trigger_volume::arbitrary_box, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, scenario_trigger_volume::arbitrary_box *box)
{
	box->forward = orientation.forward;
	box->up = orientation.up;
}

void converter<null_orientation_type, game_object_orientation>::get_u_from_t(null_orientation_type const &null_orientation, game_object_orientation *orientation)
{
	orientation->forward = *global_forward3d;
	orientation->up = *global_up3d;
}

void converter<real_euler_angles2d, game_object_orientation>::get_u_from_t(real_euler_angles2d const &facing, game_object_orientation *orientation)
{
	real_matrix4x3 transform;
	real_point3d position;

	matrix4x3_rotation_from_angles(&transform, facing.yaw, facing.pitch, 0.0f);
	matrix4x3_to_point_and_vectors(&transform, &position, &orientation->forward, &orientation->up);
}

void converter<real_euler_angles2d, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, real_euler_angles2d *facing)
{
	real_matrix4x3 transform;
	real_euler_angles3d angles;

	matrix4x3_from_point_and_vectors(&transform, global_origin3d, &orientation.forward, &orientation.up);
	matrix4x3_rotation_to_angles(&transform, &angles);
	facing->yaw = angles.yaw;
	facing->pitch = angles.pitch;
}

void converter<real_quaternion, game_object_orientation>::get_u_from_t(real_quaternion const &rotation, game_object_orientation *orientation)
{
	quaternion_transform_point(&rotation, (real_point3d const *)global_forward3d, (real_point3d *)&orientation->forward);
	quaternion_transform_point(&rotation, (real_point3d const *)global_up3d, (real_point3d *)&orientation->up);
}

template<typename t_type, typename t_position, typename t_orientation, typename t_movement_flags_getter> scenario_object_collection_helper *create_helper(t_position *position_offset, t_orientation *orientation_offset, t_movement_flags_getter movement_flags_getter, bool force_local_axes)
{
	return new game_object_generic_helper<t_type, member_from_offset_getter<t_position>, member_from_offset_getter<t_orientation>, t_movement_flags_getter>(
		position_offset,
		orientation_offset,
		movement_flags_getter,
		force_local_axes);
}
