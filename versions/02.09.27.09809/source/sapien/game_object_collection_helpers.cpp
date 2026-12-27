/* ---------- headers */

#include "stdafx.h"
#include "sapien/game_object_collection_helpers.h"

#include "ai/actor_firing_position.h"
#include "ai/ai_flocks.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/cl_engine.h"
#include "ai/firing_positions.h"
#include "ai/ai_hint_definitions.h"
#include "ai/squads.h"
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
#include "units/bipeds.h"

/* ---------- structures */

struct move_position_definition
{
	real_point3d position;
	real facing;
};

/* An element of which only the position is known, its first member. */
struct s_generic_position
{
	real_point3d position;
};

/* ---------- prototypes */

/* world space to the space of the reference frame that carries the point */
void ai_point_set_position(real_point3d const *world_point, ai_point3d *position);

/* ---------- globals */

extern tag_block_definition cs_point_set_block;
extern tag_block_definition user_hint_flight_block;
extern tag_block_definition user_hint_line_segment_block;
extern tag_block_definition user_hint_parallelogram_block;
extern tag_block_definition user_hint_well_block;
extern tag_block_definition zone_block;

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
		unsigned long movement_flags = 0x1cf;
		tag_block_interface *point_sets = block->resolve_element_reference(&cs_point_set_block);

		if (point_sets)
		{
			cs_point_set const *point_set = static_cast<cs_point_set const *>(point_sets->get_element(0));

			if (point_set->manual_bsp_index != NONE && point_set->manual_bsp_index != global_structure_bsp_index_get())
			{
				movement_flags = 0x300;
			}
		}

		return movement_flags;
	}
};

template<> struct movement_flags_getter<firing_position_definition>
{
	static unsigned long invoke(tag_block_interface *block, firing_position_definition const *element)
	{
		unsigned long movement_flags = 0x01;

		if (TEST_FLAG(editor_get_modifier_keys(), _editor_modifier_key_alt_bit))
		{
			movement_flags = 0x0e;
		}

		return movement_flags;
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
			movement_flags = 0x07;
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

template<> struct surface_offset_getter<scenario_netpoint>
{
	static real invoke()
	{
		return 1.0f / 16.0f;
	}
};

template<> struct surface_offset_getter<scenario_netgame_equipment>
{
	static real invoke()
	{
		return 1.0f / 16.0f;
	}
};

template<typename t_type> struct ignore_environment_getter
{
	static bool invoke()
	{
		return false;
	}
};

template<> struct ignore_environment_getter<s_decorator_projected_decal>
{
	static bool invoke()
	{
		return true;
	}
};

template<typename t_type> struct s_game_object_is_valid_helper
{
	bool is_position_valid(tag_block_interface *block, t_type const *element, real_point3d const &position, game_view_interface *game_view) const
	{
		return game_view->cluster_index_from_point(position) != NONE;
	}
};

template<> struct s_game_object_is_valid_helper<firing_position_definition>
{
	bool is_position_valid(tag_block_interface *block, firing_position_definition const *element, real_point3d const &position, game_view_interface *game_view) const;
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

	virtual bool is_valid(tag_block_interface *block, void const *element, game_view_interface *game_view) const
	{
		real_point3d position;

		get_position(block, element, &position);

		return is_position_valid(block, static_cast<t_type const *>(element), position, game_view);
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
		convert_back(position, &m_position_getter(element));
	}

	virtual bool get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		convert(m_position_getter(element), position);

		return true;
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
		return ignore_environment_getter<t_type>::invoke();
	}

	virtual real get_surface_offset() const
	{
		return surface_offset_getter<t_type>::invoke();
	}

private:
	bool m_force_local_axes;
};

static bool scenario_object_is_locked(s_scenario_object const *scenario_object);

class scenario_object_datum_collection_helper :
	public scenario_object_collection_helper
{
public:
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
			long element_size = object_type_definition_get(object_type)->placement_tag_block_definition->current_field_set->element_size;
			long element_index = pointer_difference(block->get_element(0), element) / element_size;

			object_index = editor_get_object_index(object_type, element_index);
		}

		return object_index;
	}


	virtual bool get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		*position = static_cast<s_scenario_object const *>(element)->object.position;

		return true;
	}

	virtual void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const
	{
		convert(static_cast<s_scenario_object const *>(element)->object.rotation, orientation);
	}

	virtual void set_position(tag_block_interface *block, void *element, real_point3d const &position)
	{
		s_scenario_object *scenario_object = static_cast<s_scenario_object *>(element);

		if (!scenario_object_is_locked(scenario_object))
		{
			scenario_object->object.position = position;
		}
	}

	virtual void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation)
	{
		s_scenario_object *scenario_object = static_cast<s_scenario_object *>(element);

		if (!scenario_object_is_locked(scenario_object))
		{
			convert_back(orientation, &scenario_object->object.rotation);
		}
	}

	virtual unsigned long get_movement_flags(tag_block_interface *block, void const *element) const
	{
		s_scenario_object const *scenario_object = static_cast<s_scenario_object const *>(element);

		return scenario_object_is_locked(scenario_object) ? 0x01 : 0x7f;
	}

	virtual bool force_local_axes(tag_block_interface *block) const
	{
		return false;
	}

private:
	/* the type of the objects in the block, or NONE */
	e_object_type get_object_type(tag_block_interface *block) const
	{
		long object_type;

		for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			if (object_type_definition_get((e_object_type)object_type)->placement_tag_block_offset != NONE
				&& block->matches_real_block(scenario_get_object_type_scenario_datums(global_scenario_get(), (e_object_type)object_type, NULL)))
			{
				break;
			}
		}

		return (e_object_type)(object_type == NUMBER_OF_OBJECT_TYPES ? NONE : object_type);
	}
};

/* The hints of the ai refer to their geometry, which has no orientation and cannot be moved here. */
template<typename t_hint, tag_block_definition &t_definition> class c_ai_hint_reference :
	public scenario_object_collection_helper
{
public:
	virtual bool get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		tag_block_interface *hints = block->resolve_block_reference(&t_definition);
		long hint_index = get_element_index(block, element);

		if (PIN(hint_index, 0, hints->count() - 1) == hint_index)
		{
			t_hint const *hint = static_cast<t_hint const *>(hints->get_element(hint_index));

			ai_point3d const *point = &hint->point0;

			ai_point_get_position(point, position);

			return true;
		}

		return false;
	}

	virtual void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const
	{
	}

	virtual void set_position(tag_block_interface *block, void *element, real_point3d const &position)
	{
	}

	virtual void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation)
	{
	}

	virtual unsigned long get_movement_flags(tag_block_interface *block, void const *element) const
	{
		return 0x0e;
	}

	virtual bool force_local_axes(tag_block_interface *block) const
	{
		return false;
	}

	virtual bool is_valid(tag_block_interface *block, void const *element, game_view_interface *game_view) const
	{
		long element_index = get_element_index(block, element);

		return block->get_block_index(element_index, &t_definition) != NONE;
	}

private:
	long get_element_index(tag_block_interface *block, void const *element) const
	{
		void const *first_element = block->get_element(0);
		long element_size = block->get_definition()->current_field_set->element_size;

		return (static_cast<char const *>(element) - static_cast<char const *>(first_element)) / element_size;
	}
};

template<> bool c_ai_hint_reference<user_hint_well, user_hint_well_block>::get_position(tag_block_interface *block, void const *element, real_point3d *position) const
{
	user_hint_well const *hint = static_cast<user_hint_well const *>(element);
	bool has_points = hint->points.count > 0;

	if (has_points)
	{
		user_hint_well_point const *point = TAG_BLOCK_GET_ELEMENT(&hint->points, 0, user_hint_well_point);

		ai_point3d const *position0 = &point->position;

		ai_point_get_position(position0, position);
	}

	return has_points;
}

template<> bool c_ai_hint_reference<user_flight_hint, user_hint_flight_block>::get_position(tag_block_interface *block, void const *element, real_point3d *position) const
{
	user_flight_hint const *hint = static_cast<user_flight_hint const *>(element);
	bool has_points = hint->points.count > 0;

	if (has_points)
	{
		*position = TAG_BLOCK_GET_ELEMENT(&hint->points, 0, user_hint_flight_point)->point;
	}

	return has_points;
}

/* ---------- prototypes */

template<typename t_type, typename t_position, typename t_orientation, typename t_movement_flags_getter> scenario_object_collection_helper *create_helper(t_position *position_offset, t_orientation *orientation_offset, t_movement_flags_getter movement_flags_getter, bool force_local_axes);

/* ---------- macros */

#define MEMBER_OFFSET(type, member) (&static_cast<type *>(NULL)->member)

/* ---------- globals */

boost::shared_ptr<scenario_object_collection_helper> scenario_object_helper(new scenario_object_datum_collection_helper);

boost::shared_ptr<scenario_object_collection_helper> ai_hint_parallelogram_helper(new c_ai_hint_reference<user_hint_parallelogram, user_hint_parallelogram_block>);

boost::shared_ptr<scenario_object_collection_helper> ai_hint_line_segment_helper(new c_ai_hint_reference<user_hint_line_segment, user_hint_line_segment_block>);

boost::shared_ptr<scenario_object_collection_helper> ai_hint_well_helper(new c_ai_hint_reference<user_hint_well, user_hint_well_block>);

boost::shared_ptr<scenario_object_collection_helper> ai_hint_flight_helper(new c_ai_hint_reference<user_flight_hint, user_hint_flight_block>);

boost::shared_ptr<scenario_object_collection_helper> scenario_biped_helper(create_helper<s_scenario_biped>(
	MEMBER_OFFSET(s_scenario_biped, object.position),
	MEMBER_OFFSET(s_scenario_biped, object.rotation.yaw),
	movement_flags_getter<s_scenario_biped, 0x1f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> trigger_volume_helper(create_helper<scenario_trigger_volume>(
	static_cast<scenario_trigger_volume *>(NULL),
	static_cast<scenario_trigger_volume *>(NULL),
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
	MEMBER_OFFSET(actor_starting_location_definition, facing_angles),
	movement_flags_getter<actor_starting_location_definition, 0xcf>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> starting_position_helper(create_helper<scenario_player>(
	MEMBER_OFFSET(scenario_player, position),
	MEMBER_OFFSET(scenario_player, facing),
	movement_flags_getter<scenario_player, 0x1f>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> cutscene_flag_helper(create_helper<scenario_cutscene_flag>(
	MEMBER_OFFSET(scenario_cutscene_flag, position),
	MEMBER_OFFSET(scenario_cutscene_flag, facing),
	movement_flags_getter<scenario_cutscene_flag, 0x1cf>::invoke,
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

boost::shared_ptr<scenario_object_collection_helper> cs_point_helper(create_helper<cs_point>(
	MEMBER_OFFSET(cs_point, position),
	MEMBER_OFFSET(cs_point, facing),
	movement_flags_getter<cs_point>::invoke,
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

boost::shared_ptr<scenario_object_collection_helper> flock_source_helper(create_helper<flock_source>(
	MEMBER_OFFSET(flock_source, position),
	MEMBER_OFFSET(flock_source, angles),
	movement_flags_getter<flock_source, 0xcf>::invoke,
	false));

boost::shared_ptr<scenario_object_collection_helper> flock_sink_helper(create_helper<flock_sink>(
	MEMBER_OFFSET(flock_sink, position),
	static_cast<null_orientation_type *>(NULL),
	movement_flags_getter<flock_sink, 0x0f>::invoke,
	false));

/* ---------- code */

static bool scenario_object_is_locked(s_scenario_object const *scenario_object)
{
	return scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_position_and_rotation_bit);
}

bool s_game_object_is_valid_helper<firing_position_definition>::is_position_valid(tag_block_interface *block, firing_position_definition const *element, real_point3d const &position, game_view_interface *game_view) const
{
	tag_block_interface *zone = block->resolve_element_reference(&zone_block);
	tag_block_interface *zones = block->resolve_block_reference(&zone_block);
	bool valid = true;

	if (zones && zone)
	{
		char const *firing_positions = static_cast<char const *>(block->get_element(0));
		char const *zone_element = static_cast<char const *>(zone->get_element(0));
		char const *first_zone = static_cast<char const *>(zones->get_element(0));

		valid = verify_firing_position((zone_element - first_zone) / sizeof(zone_definition), ((char const *)element - firing_positions) / sizeof(firing_position_definition), false);
	}

	return valid && global_structure_bsp_index_get() != NONE && scenario_leaf_index_from_point(&position) != NONE;
}

void converter<real_point3d, real_point3d>::get_u_from_t(real_point3d const &position, real_point3d *point)
{
	*point = position;
}

void converter<real_point3d, real_point3d>::set_t_from_u(real_point3d const &point, real_point3d *position)
{
	*position = point;
}

void converter<ai_point3d, real_point3d>::get_u_from_t(ai_point3d const &position, real_point3d *point)
{
	ai_point_get_position(&position, point);
}

void converter<ai_point3d, real_point3d>::set_t_from_u(real_point3d const &point, ai_point3d *position)
{
	real_point3d world_point = point;

	ai_point_set_position(&world_point, position);
}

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

void trigger_volume_get_matrix(scenario_trigger_volume const *volume, real_matrix4x3 *out_transform)
{
	*out_transform = *global_identity4x3;

	if (volume->object_name_index != NONE)
	{
		long object_index = object_index_from_name_index(volume->object_name_index);

		if (object_index != NONE)
		{
			object_definition const *definition = object_definition_get(object_get(object_index)->definition_index);
			long node_index = model_find_node(definition->object.model.index, volume->node_name);

			if (node_index != NONE)
			{
				*out_transform = *object_get_node_matrix(object_index, (short)node_index);
			}
		}
	}
}

void converter<scenario_trigger_volume, real_point3d>::get_u_from_t(scenario_trigger_volume const &volume, real_point3d *point)
{
	real_matrix4x3 transform;

	trigger_volume_get_matrix(&volume, &transform);
	matrix4x3_transform_point(&transform, &volume.position, point);
}

void converter<scenario_trigger_volume, real_point3d>::set_t_from_u(real_point3d const &point, scenario_trigger_volume *volume)
{
	real_matrix4x3 transform;

	trigger_volume_get_matrix(volume, &transform);
	matrix4x3_inverse_transform_point(&transform, &point, &volume->position);
}

void converter<scenario_trigger_volume, game_object_orientation>::get_u_from_t(scenario_trigger_volume const &volume, game_object_orientation *orientation)
{
	real_matrix4x3 transform;

	trigger_volume_get_matrix(&volume, &transform);
	matrix4x3_transform_vector(&transform, &volume.forward, &orientation->forward);
	matrix4x3_transform_vector(&transform, &volume.up, &orientation->up);
}

void converter<scenario_trigger_volume, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, scenario_trigger_volume *volume)
{
	real_matrix4x3 transform;

	trigger_volume_get_matrix(volume, &transform);
	matrix4x3_inverse_transform_vector(&transform, &orientation.forward, &volume->forward);
	matrix4x3_inverse_transform_vector(&transform, &orientation.up, &volume->up);
}

void converter<null_orientation_type, game_object_orientation>::get_u_from_t(null_orientation_type const &null_orientation, game_object_orientation *orientation)
{
	orientation->forward = *global_forward3d;
	orientation->up = *global_up3d;
}

void converter<real_euler_angles2d, game_object_orientation>::get_u_from_t(real_euler_angles2d const &facing, game_object_orientation *orientation)
{
	real_euler_angles2d up_angles = facing;

	up_angles.pitch += _pi / 2.0f;
	vector3d_from_euler_angles2d(&orientation->forward, &facing);
	vector3d_from_euler_angles2d(&orientation->up, &up_angles);
}

void converter<real_euler_angles2d, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, real_euler_angles2d *facing)
{
	if (orientation.up.k <= 0.0f)
	{
		real_vector3d left;

		cross_product3d(&orientation.up, &orientation.forward, &left);
		facing->yaw = signed_angle_between_vectors2d(global_left2d, (real_vector2d const *)&left);
		facing->pitch = orientation.forward.k < 0.0f ? -_pi / 2.0f : _pi / 2.0f;
	}
	else
	{
		euler_angles2d_from_vector3d(facing, &orientation.forward);
	}
}

void converter<s_decorator_projected_decal, game_object_orientation>::get_u_from_t(s_decorator_projected_decal const &decal, game_object_orientation *orientation)
{
	orientation->forward = decal.up;
	cross_product3d(&decal.left, &decal.up, &orientation->up);
	normalize3d(&orientation->forward);
	normalize3d(&orientation->up);
}

void converter<s_decorator_projected_decal, game_object_orientation>::set_t_from_u(game_object_orientation const &orientation, s_decorator_projected_decal *decal)
{
	cross_product3d(&orientation.forward, &orientation.up, &decal->left);
	decal->up = orientation.forward;
}

template<typename t_type, typename t_position, typename t_orientation, typename t_movement_flags_getter> scenario_object_collection_helper *create_helper(t_position *position_offset, t_orientation *orientation_offset, t_movement_flags_getter movement_flags_getter, bool force_local_axes)
{
	return new game_object_generic_helper<t_type, member_from_offset_getter<t_position>, member_from_offset_getter<t_orientation>, t_movement_flags_getter>(
		position_offset,
		orientation_offset,
		movement_flags_getter,
		force_local_axes);
}
