/* ---------- headers */

#include "stdafx.h"
#include "sapien/game_object_collection_helpers.h"

#include "camera/observer.h"
#include "decorators/decorators.h"
#include "decorators/decorator_projected_decals.h"
#include "math/real_math.h"
#include "models/models.h"
#include "objects/objects.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "sapien/editor.h"
#include "sapien/editor_facade.h"
#include "sapien/game_object_orientation.h"
#include "sapien/game_view_interface.h"
#include "sapien/scenario_block_field_extractor.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\game_object_collection_helpers.cpp"

/* ---------- structures */

/* An element of which only the position is known, its first member. */
struct s_generic_position
{
	real_point3d position;
};

/* ---------- classes */

template<typename t_member> struct member_from_offset_getter
{
	member_from_offset_getter(t_member *offset) :
		m_offset(reinterpret_cast<long>(offset))
	{
	}

	t_member *operator()(void const *element) const
	{
		return (t_member *)offset_pointer(element, m_offset);
	}

	long m_offset;
};

/* the name is a guess */
template<typename t_member> member_from_offset_getter<t_member> get_member_from_offset(t_member *offset)
{
	return member_from_offset_getter<t_member>(offset);
}

/* Without flags, the type needs a specialization. */
template<typename t_type, unsigned long t_movement_flags = 'ugh!'> struct movement_flags_getter
{
	static unsigned long invoke(tag_block_interface *block, t_type const *element)
	{
		return t_movement_flags;
	}
};

template<> struct movement_flags_getter<s_decorator_projected_decal>
{
	static unsigned long invoke(tag_block_interface *block, s_decorator_projected_decal const *element)
	{
		unsigned long movement_flags = 0;
		unsigned long modifier_keys = editor_get_modifier_keys();

		if (!modifier_keys)
		{
			movement_flags |= 0x07;
		}

		if (TEST_FLAG(modifier_keys, _editor_modifier_key_shift_bit))
		{
			movement_flags |= 0x70;
		}

		return movement_flags;
	}
};

/* The distance from the surface on which an element is placed. */
template<typename t_type> struct surface_offset_getter
{
	static real invoke()
	{
		return 1.0f / 4096.0f;
	}
};

template<> struct surface_offset_getter<scenario_player>
{
	static real invoke()
	{
		return 1.0f / 16.0f;
	}
};

template<typename t_type> struct ignore_environment_getter
{
	static bool const value = false;
};

template<> struct ignore_environment_getter<s_decorator_projected_decal>
{
	static bool const value = true;
};

template<typename t_type> struct s_game_object_is_valid_helper
{
	bool is_position_valid(tag_block_interface *block, t_type const *element, real_point3d const &position, game_view_interface *game_view) const
	{
		return game_view->cluster_index_from_point(position) != NONE;
	}
};

template<typename t_type, typename t_position_getter> class game_object_position_helper
{
public:
	game_object_position_helper(t_position_getter position_getter) :
		m_position_getter(position_getter)
	{
	}

	bool get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		return convert_position(position, *m_position_getter(element));
	}

	void set_position(tag_block_interface *block, void *element, real_point3d const &position)
	{
		convert_back(position, m_position_getter(element));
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

	void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const
	{
		convert(orientation, *m_orientation_getter(element));
	}

	void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation)
	{
		convert_back(orientation, m_orientation_getter(element));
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

	unsigned long get_movement_flags(tag_block_interface *block, void const *element) const
	{
		return m_movement_flags_getter(block, static_cast<t_type const *>(element));
	}

protected:
	t_movement_flags_getter m_movement_flags_getter;
};

template<typename t_type, typename t_position_getter, typename t_orientation_getter, typename t_movement_flags_getter> class game_object_generic_helper :
	public scenario_object_collection_helper,
	public game_object_position_helper<t_type, t_position_getter>,
	public game_object_orientation_helper<t_type, t_orientation_getter>,
	public game_object_movement_flags_helper<t_type, t_movement_flags_getter>,
	public s_game_object_is_valid_helper<t_type>
{
public:
	game_object_generic_helper(t_position_getter position_getter, t_orientation_getter orientation_getter, t_movement_flags_getter movement_flags_getter, bool force_local_axes) :
		game_object_position_helper<t_type, t_position_getter>(position_getter),
		game_object_orientation_helper<t_type, t_orientation_getter>(orientation_getter),
		game_object_movement_flags_helper<t_type, t_movement_flags_getter>(movement_flags_getter),
		m_force_local_axes(force_local_axes)
	{
	}

	virtual bool get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		return game_object_position_helper<t_type, t_position_getter>::get_position(block, element, position);
	}

	virtual void set_position(tag_block_interface *block, void *element, real_point3d const &position)
	{
		game_object_position_helper<t_type, t_position_getter>::set_position(block, element, position);
	}

	virtual void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const
	{
		game_object_orientation_helper<t_type, t_orientation_getter>::get_orientation(block, element, orientation);
	}

	virtual void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation)
	{
		game_object_orientation_helper<t_type, t_orientation_getter>::set_orientation(block, element, orientation);
	}

	virtual unsigned long get_movement_flags(tag_block_interface *block, void const *element) const
	{
		return game_object_movement_flags_helper<t_type, t_movement_flags_getter>::get_movement_flags(block, element);
	}

	virtual bool force_local_axes(tag_block_interface *block) const
	{
		return m_force_local_axes;
	}

	virtual bool is_valid(tag_block_interface *block, void const *element, game_view_interface *game_view) const
	{
		real_point3d position;

		get_position(block, element, &position);

		return is_position_valid(block, static_cast<t_type const *>(element), position, game_view);
	}

	virtual bool ignore_environment_for_placement(tag_block_interface *block) const
	{
		return ignore_environment_getter<t_type>::value;
	}

	virtual real get_surface_offset() const
	{
		return surface_offset_getter<t_type>::invoke();
	}

private:
	bool m_force_local_axes;
};

class scenario_object_datum_collection_helper :
	public scenario_object_collection_helper
{
public:
	virtual bool get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		*position = static_cast<s_scenario_object const *>(element)->object.position;

		return true;
	}

	virtual void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const
	{
		convert(orientation, static_cast<s_scenario_object const *>(element)->object.rotation);
	}

	virtual void set_position(tag_block_interface *block, void *element, real_point3d const &position)
	{
		if (!scenario_object_is_locked(static_cast<s_scenario_object const *>(element)))
		{
			static_cast<s_scenario_object *>(element)->object.position = position;
		}
	}

	virtual void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation)
	{
		if (!scenario_object_is_locked(static_cast<s_scenario_object const *>(element)))
		{
			convert_back(orientation, &static_cast<s_scenario_object *>(element)->object.rotation);
		}
	}

	virtual unsigned long get_movement_flags(tag_block_interface *block, void const *element) const
	{
		return scenario_object_is_locked(static_cast<s_scenario_object const *>(element)) ? 0x01 : 0x7f;
	}

	virtual bool force_local_axes(tag_block_interface *block) const
	{
		return false;
	}

	virtual bool is_valid(tag_block_interface *block, void const *element, game_view_interface *game_view) const
	{
		s_scenario_object const *scenario_object = static_cast<s_scenario_object const *>(element);

		return object_placement_inside_structure_bsp(get_object_type(block), scenario_object)
			&& (scenario_object_can_be_placed_in_active_bsp(get_object_type(block), scenario_object, FLAG(0))
				|| scenario_object->object.placement_flags.test(_scenario_object_placement_never_bit));
	}

	virtual long get_ignored_object_index(tag_block_interface *block, void const *element) const
	{
		long object_index = NONE;
		e_object_type object_type = get_object_type(block);

		if (object_type != NONE)
		{
			object_type_definition const *definition = object_type_definition_get(object_type);
			long size = definition->placement_tag_block_definition->current_field_set->element_size;
			long offset = pointer_difference(block->get_element(0), element);

			match_assert(THIS_FILE, 185, (offset%size)==0);

			object_index = editor_get_object_index(object_type, offset / size);
		}

		return object_index;
	}

private:
	static bool scenario_object_is_locked(s_scenario_object const *scenario_object)
	{
		return scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_position_and_rotation_bit);
	}

	/* the type of the objects in the block, or NONE */
	e_object_type get_object_type(tag_block_interface *block) const
	{
		e_object_type object_type;

		for (object_type = (e_object_type)0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			object_type_definition const *definition = object_type_definition_get(object_type);

			if (definition->placement_tag_block_offset != NONE
				&& block->matches_real_block(scenario_get_object_type_scenario_datums(global_scenario_get(), object_type, NULL)))
			{
				break;
			}
		}

		if (object_type == NUMBER_OF_OBJECT_TYPES)
		{
			object_type = (e_object_type)NONE;
		}

		return object_type;
	}
};

/* ---------- prototypes */

template<typename t_type, typename t_position, typename t_orientation, typename t_movement_flags_getter> scenario_object_collection_helper *create_helper(t_position *position_offset, t_orientation *orientation_offset, t_movement_flags_getter movement_flags_getter, bool force_local_axes);

/* ---------- macros */

#define MEMBER_OFFSET(type, member) (&static_cast<type *>(NULL)->member)

/* ---------- globals */

boost::shared_ptr<scenario_object_collection_helper> scenario_object_helper(new scenario_object_datum_collection_helper);

boost::shared_ptr<scenario_object_collection_helper> trigger_volume_helper(create_helper<scenario_trigger_volume>(
	static_cast<scenario_trigger_volume *>(NULL),
	static_cast<scenario_trigger_volume *>(NULL),
	movement_flags_getter<scenario_trigger_volume, 0x7f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> starting_position_helper(create_helper<scenario_player>(
	MEMBER_OFFSET(scenario_player, position),
	MEMBER_OFFSET(scenario_player, facing),
	movement_flags_getter<scenario_player, 0x1f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> netgame_flag_helper(create_helper<scenario_netpoint>(
	MEMBER_OFFSET(scenario_netpoint, position),
	MEMBER_OFFSET(scenario_netpoint, facing),
	movement_flags_getter<scenario_netpoint, 0x1f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> netgame_equipment_helper(create_helper<scenario_netgame_equipment>(
	MEMBER_OFFSET(scenario_netgame_equipment, position),
	MEMBER_OFFSET(scenario_netgame_equipment, orientation),
	movement_flags_getter<scenario_netgame_equipment, 0x7f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> editor_comment_helper(create_helper<editor_comment_definition>(
	MEMBER_OFFSET(editor_comment_definition, position),
	static_cast<null_orientation_type *>(NULL),
	movement_flags_getter<editor_comment_definition, 0x17f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> static_spawn_zone_helper(create_helper<s_static_spawn_zone>(
	MEMBER_OFFSET(s_static_spawn_zone, position),
	static_cast<null_orientation_type *>(NULL),
	movement_flags_getter<s_static_spawn_zone, 0x7f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> decorator_projected_decal_helper(create_helper<s_decorator_projected_decal>(
	MEMBER_OFFSET(s_decorator_projected_decal, position),
	static_cast<s_decorator_projected_decal *>(NULL),
	movement_flags_getter<s_decorator_projected_decal>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> generic_position_helper(create_helper<s_generic_position>(
	MEMBER_OFFSET(s_generic_position, position),
	static_cast<null_orientation_type *>(NULL),
	movement_flags_getter<s_generic_position, 0x0f>::invoke,
	false));

/* ---------- code */

void converter<real_point3d, real_point3d>::get_u_from_t(real_point3d const &position, real_point3d *u)
{
	match_assert(THIS_FILE, 498, u);

	*u = position;
}

void converter<real_point3d, real_point3d>::set_t_from_u(real_point3d const &point, real_point3d *t)
{
	match_assert(THIS_FILE, 501, t);

	*t = point;
}

void converter<real_euler_angles3d, game_object_orientation>::get_u_from_t(real_euler_angles3d const &angles, game_object_orientation *u)
{
	match_assert(THIS_FILE, 525, u);

	real_matrix4x3 matrix;
	real_point3d unused_position;

	matrix4x3_rotation_from_angles(&matrix, angles.yaw, angles.pitch, angles.roll);
	matrix4x3_to_point_and_vectors(&matrix, &unused_position, &u->forward, &u->up);
}

void converter<real_euler_angles3d, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, real_euler_angles3d *t)
{
	match_assert(THIS_FILE, 535, t);

	real_matrix4x3 matrix;

	matrix4x3_from_point_and_vectors(&matrix, global_origin3d, &orientation.forward, &orientation.up);
	matrix4x3_rotation_to_angles(&matrix, t);
}

void converter<real, game_object_orientation>::get_u_from_t(real const &facing, game_object_orientation *u)
{
	match_assert(THIS_FILE, 545, u);

	real_matrix4x3 matrix;
	real_point3d unused_position;

	matrix4x3_rotation_from_angles(&matrix, facing, 0.0f, 0.0f);
	matrix4x3_to_point_and_vectors(&matrix, &unused_position, &u->forward, &u->up);
}

void converter<real, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, real *t)
{
	match_assert(THIS_FILE, 555, t);

	real_euler_angles3d angles;
	real_matrix4x3 matrix;

	matrix4x3_from_point_and_vectors(&matrix, global_origin3d, &orientation.forward, &orientation.up);
	matrix4x3_rotation_to_angles(&matrix, &angles);
	*t = angles.yaw;
}

void trigger_volume_get_matrix(scenario_trigger_volume const *volume, real_matrix4x3 *out_transform)
{
	match_line_base(568);

	match_assert(THIS_FILE, __LINE__Var + 1, out_transform);

	*out_transform = *global_identity4x3;

	if (volume->object_name_index != NONE)
	{
		long object_index = object_index_from_name_index(volume->object_name_index);

		if (object_index != NONE)
		{
			object_datum const *object = object_get(object_index);
			object_definition const *definition = object_definition_get(object->definition_index);
			long node_index = model_find_node(definition->object.model.index, volume->node_name);

			if (node_index != NONE)
			{
				*out_transform = *object_get_node_matrix(object_index, (short)node_index);
			}
		}
	}
}

void converter<scenario_trigger_volume, real_point3d>::get_u_from_t(scenario_trigger_volume const &volume, real_point3d *u)
{
	match_assert(THIS_FILE, 602, u);

	real_matrix4x3 transform;

	trigger_volume_get_matrix(&volume, &transform);
	matrix4x3_transform_point(&transform, &volume.position, u);
}

void converter<scenario_trigger_volume, real_point3d>::set_t_from_u(real_point3d const &point, scenario_trigger_volume *t)
{
	match_assert(THIS_FILE, 610, t);

	real_matrix4x3 transform;

	trigger_volume_get_matrix(t, &transform);
	matrix4x3_inverse_transform_point(&transform, &point, &t->position);
}

void converter<scenario_trigger_volume, game_object_orientation>::get_u_from_t(scenario_trigger_volume const &volume, game_object_orientation *u)
{
	match_assert(THIS_FILE, 618, u);

	real_matrix4x3 transform;

	trigger_volume_get_matrix(&volume, &transform);
	matrix4x3_transform_vector(&transform, &volume.forward, &u->forward);
	matrix4x3_transform_vector(&transform, &volume.up, &u->up);
}

void converter<scenario_trigger_volume, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, scenario_trigger_volume *t)
{
	match_assert(THIS_FILE, 627, t);

	real_matrix4x3 transform;

	trigger_volume_get_matrix(t, &transform);
	matrix4x3_inverse_transform_vector(&transform, &orientation.forward, &t->forward);
	matrix4x3_inverse_transform_vector(&transform, &orientation.up, &t->up);
}

void converter<null_orientation_type, game_object_orientation>::get_u_from_t(null_orientation_type const &null_orientation, game_object_orientation *u)
{
	match_assert(THIS_FILE, 636, u);

	u->forward = *global_forward3d;
	u->up = *global_up3d;
}

void converter<null_orientation_type, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, null_orientation_type *null_orientation)
{
}

void converter<real_euler_angles2d, game_object_orientation>::get_u_from_t(real_euler_angles2d const &facing, game_object_orientation *u)
{
	match_assert(THIS_FILE, 645, u);

	real_euler_angles2d up_angles = facing;

	up_angles.pitch += _pi / 2.0f;
	vector3d_from_euler_angles2d(&u->forward, &facing);
	vector3d_from_euler_angles2d(&u->up, &up_angles);
}

void converter<real_euler_angles2d, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, real_euler_angles2d *t)
{
	match_assert(THIS_FILE, 656, t);

	if (orientation.up.k <= 0.0f)
	{
		real_vector3d left;

		cross_product3d(&orientation.up, &orientation.forward, &left);
		t->yaw = signed_angle_between_vectors2d(global_left2d, (real_vector2d const *)&left);
		t->pitch = orientation.forward.k < 0.0f ? -_pi / 2.0f : _pi / 2.0f;
	}
	else
	{
		euler_angles2d_from_vector3d(t, &orientation.forward);
	}
}

void converter<real_quaternion, game_object_orientation>::get_u_from_t(real_quaternion const &rotation, game_object_orientation *u)
{
	match_assert(THIS_FILE, 677, u);

	quaternion_transform_point(&rotation, (real_point3d const *)global_forward3d, (real_point3d *)&u->forward);
	quaternion_transform_point(&rotation, (real_point3d const *)global_up3d, (real_point3d *)&u->up);
}

void converter<s_decorator_projected_decal, game_object_orientation>::get_u_from_t(s_decorator_projected_decal const &decal, game_object_orientation *u)
{
	match_assert(THIS_FILE, 685, u);

	u->forward = decal.up;
	cross_product3d(&decal.left, &decal.up, &u->up);
	normalize3d(&u->forward);
	normalize3d(&u->up);
}

void converter<s_decorator_projected_decal, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, s_decorator_projected_decal *t)
{
	match_assert(THIS_FILE, 695, t);

	cross_product3d(&orientation.forward, &orientation.up, &t->left);
	t->up = orientation.forward;
}

template<typename t_type, typename t_position, typename t_orientation, typename t_movement_flags_getter> scenario_object_collection_helper *create_helper(t_position *position_offset, t_orientation *orientation_offset, t_movement_flags_getter movement_flags_getter, bool force_local_axes)
{
	return new game_object_generic_helper<t_type, member_from_offset_getter<t_position>, member_from_offset_getter<t_orientation>, t_movement_flags_getter>(
		get_member_from_offset(position_offset),
		get_member_from_offset(orientation_offset),
		movement_flags_getter,
		force_local_axes);
}
