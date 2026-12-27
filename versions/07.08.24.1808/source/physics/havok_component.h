#ifndef __HAVOK_COMPONENT_H__
#define __HAVOK_COMPONENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_model_definitions.h"
#include "physics/havok_referenced_object.h"
#include "physics/impacts.h"
#include "physics/physics_model_definitions.h"

#include <hkbase/hkBase.h>
#include <hkmath2/hkMath.h>

/* ---------- constants */

#define HAVOK_COMPONENT_H "e:\\h2v\\main\\source\\physics\\havok_component.h"

enum
{
	k_maximum_rigid_bodies_per_havok_component = 64
};

/* ---------- macros */

#ifndef DEBUG
#define DEBUG_validate_havok_components() ((void)0)
#endif

#define havok_component_get(havok_component_index) (DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component))

/* ---------- forward declarations */

enum e_havok_group;
enum hkMotionType;
enum string_id;
class c_character_physics_component;
class c_havok_component;
class c_runtime_node_to_havok_component_rigid_body_index_mapping;
class c_runtime_node_to_physics_model_rigid_body_index_mapping;
class hkAabbPhantom;
class hkCollidable;
class hkConstraint;
class hkContactPointProperties;
class hkDynamicsContactMgr;
class hkEntity;
class hkRigidBody;
class hkShape;
class hkSimpleShapePhantom;
struct hkContactPointAddedEvent;
struct hkContactPointRemovedEvent;
struct hkContactProcessEvent;
struct location;
struct s_character_physics_definition;
struct s_physics_model_constraint_bodies;
struct s_physics_model_instance;

/* ---------- prototypes */

long havok_component_new(long object_index);
void havok_component_construct_rigid_bodies(long havok_component_index);
void havok_component_delete(long havok_component_index);
void havok_components_initialize();
void havok_components_dispose();
void havok_components_initialize_global_allocations();
void havok_components_dispose_global_allocations();
void havok_components_initialize_for_new_map();
void havok_components_dispose_from_old_map();
void havok_components_disconnect_from_havok_world();
long havok_entity_get_havok_component_index(hkEntity const *entity);
void havok_entity_set_havok_component_index(hkEntity *entity, long havok_component_index);
long havok_entity_get_havok_component_rigid_body_index(hkEntity const *entity);
void havok_entity_set_havok_component_rigid_body_index(hkEntity *entity, long havok_component_rigid_body_index);
hkVector4 const *__cdecl havok_entity_get_surface_velocity_vector(hkEntity const *entity);
void havok_entity_set_surface_velocity_vector(hkEntity *entity, hkVector4 *surface_velocity);

#ifdef DEBUG
void DEBUG_validate_havok_components();
#endif

/* ---------- globals */

extern s_data_array *g_havok_component_data;

/* ---------- types */

/* The rigid bodies are those of the physics model. */
struct s_havok_component_rigid_body_state
{
	c_static_flags<k_maximum_rigid_bodies_per_havok_component> m_valid_bitvector;
	real_matrix4x3 initial_rigid_body_transforms[k_maximum_rigid_bodies_per_havok_component];
	real_vector3d initial_rigid_body_linear_velocities[k_maximum_rigid_bodies_per_havok_component];
	real_vector3d initial_rigid_body_angular_velocities[k_maximum_rigid_bodies_per_havok_component];
};

class c_havok_contact_point
{
public:
	real get_distance() const;
	real get_instantaneous_acceleration_applied() const;
	real_point3d const *get_position() const;
	real_vector3d const *get_normal() const;
	bool is_surface_climbable() const;
	bool is_physics_only_surface() const;
	bool is_conveyor_surface() const;
	bool is_breakable_surface() const;
	long get_contact_point_object_index() const;
	long get_contact_havok_component_index() const;
	long get_contact_surfce_index() const;
	void update(bool new_point, hkDynamicsContactMgr *dynamics_contact_mgr, hkShape const *contact_shape, bool reversed_normal, long havok_component_index, long rigid_body_index);

	unsigned int get_environment_shape_key() const
	{
		return m_environment_shape_key;
	}

	c_global_material_type get_global_material_type_a() const
	{
		return m_global_material_type_a;
	}

	c_global_material_type get_global_material_type_b() const
	{
		return m_global_material_type_b;
	}

	long get_rigid_body_index_a() const
	{
		return m_rigid_body_index_a;
	}

	long get_rigid_body_index_b() const
	{
		return m_rigid_body_index_b;
	}

	long get_impact_datum_index() const
	{
		return m_impact_datum_index;
	}

	void set_impact_datum_index(long impact_datum_index)
	{
		m_impact_datum_index = impact_datum_index;
	}

	bool matches_contact_description(unsigned short contact_point_id, long contact_havok_component_index, long rigid_body_index_a, long rigid_body_index_b) const
	{
		return m_contact_point_id == contact_point_id && m_contact_havok_component_index == contact_havok_component_index && rigid_body_index_a == m_rigid_body_index_a && rigid_body_index_b == m_rigid_body_index_b;
	}

private:
	friend class c_havok_component;

	c_havok_contact_point(unsigned short contact_point_id, real inverse_mass_scale, unsigned int environment_shape_key, long surface_index, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, long contact_object_index, byte surface_flags, real friction, real restitution, c_global_material_type global_material_type_a, c_global_material_type global_material_type_b);

	void update_contact_point_properties(hkContactPointProperties *properties, long havok_component_index);

	unsigned short m_contact_point_id;
	unsigned int m_environment_shape_key;
	long m_impact_datum_index;
	long m_surface_index;
	c_global_material_type m_global_material_type_a;
	c_global_material_type m_global_material_type_b;
	long m_contact_havok_component_index;
	long m_contact_point_object_index;
	real_point3d m_position;
	real_vector3d m_normal;
	real m_distance;
	real m_instantaneous_acceleration_applied;
	real m_friction;
	real m_restitution;
	byte m_surface_flags;
	char m_rigid_body_index_a;
	char m_rigid_body_index_b;
};

class c_havok_component
{
public:
	enum
	{
		k_maximum_havok_component_count = 512
	};

	enum e_conveyor_belt_state
	{
		_conveyor_belt_state_none = 0,
		_conveyor_belt_state_stopped,
		_conveyor_belt_state_moving,

		k_conveyor_belt_state_count
	};

	class c_rigid_body
	{
	public:
		c_rigid_body(hkRigidBody *rigid_body, char const *physics_model_rigid_body_indexes, long physics_model_rigid_body_index_count, bool plays_impact_effects);
		~c_rigid_body();

		hkRigidBody *get_rigid_body()
		{
			match_assert(HAVOK_COMPONENT_H, 908, m_rigid_body!=NULL);
			return m_rigid_body;
		}

		long get_physics_model_rigid_body_index_count() const
		{
			return m_rigid_body_indexes.getSize();
		}

		long get_physics_model_rigid_body_index(long rigid_body_index) const
		{
			return m_rigid_body_indexes[rigid_body_index];
		}

		real_point3d const *get_pre_simulation_position() const
		{
			return &m_pre_simulation_position;
		}

		real_vector3d const *get_pre_simulation_linear_velocity() const
		{
			return &m_pre_simulation_linear_velocity;
		}

		real_vector3d const *get_pre_simulation_angular_velocity() const
		{
			return &m_pre_simulation_angular_velocity;
		}

		void set_pre_simulation_state(real_point3d const *position, real_vector3d const *linear_velocity, real_vector3d const *angular_velocity)
		{
			match_assert(HAVOK_COMPONENT_H, 960, position!=NULL);
			match_assert(HAVOK_COMPONENT_H, 961, linear_velocity!=NULL);
			m_pre_simulation_position = *position;
			m_pre_simulation_linear_velocity = *linear_velocity;
			m_pre_simulation_angular_velocity = *angular_velocity;
		}

		bool plays_impact_effects() const
		{
			return TEST_BIT(m_flags, _plays_impact_effects_bit);
		}

		e_conveyor_belt_state get_conveyor_belt_state() const
		{
			return (e_conveyor_belt_state)m_conveyor_belt_state;
		}

		hkVector4 const *get_conveyor_belt_velocity() const
		{
			return &m_conveyor_belt_velocity;
		}

		bool is_fixed() const;
		bool is_keyframed() const;
		void update_conveyor_belt_state(long rigid_body_index, c_havok_component *havok_component);

	private:
		enum
		{
			_plays_impact_effects_bit = 0
		};

		enum
		{
			k_inplace_rigid_body_indexes = 4
		};

		real_point3d m_pre_simulation_position;
		real_vector3d m_pre_simulation_linear_velocity;
		real_vector3d m_pre_simulation_angular_velocity;
		hkVector4 m_conveyor_belt_velocity;
		hkRigidBody *m_rigid_body;
		char m_conveyor_belt_state;
		byte m_flags;
		hkInplaceArray<char, k_inplace_rigid_body_indexes> m_rigid_body_indexes;
	};

	class c_constraint
	{
	public:
		c_constraint(hkConstraint *constraint, e_physics_model_constraint_type constraint_type, long constraint_type_index);
		~c_constraint();

		c_constraint &operator=(c_constraint const &constraint)
		{
			csmemcpy(this, &constraint, sizeof(c_constraint));
			return *this;
		}

		hkConstraint *get_constraint()
		{
			match_assert(HAVOK_COMPONENT_H, 1009, m_constraint!=NULL);
			return m_constraint;
		}

		e_physics_model_constraint_type get_constraint_type() const
		{
			return (e_physics_model_constraint_type)m_constraint_type;
		}

		long get_constraint_type_index() const
		{
			return m_constraint_type_index;
		}

		long get_constraint_impact_datum_index()
		{
			return m_impact_datum_index;
		}

		void set_constraint_impact_datum_index(long impact_datum_index)
		{
			m_impact_datum_index = impact_datum_index;
		}

		void render_debug();
		void get_connected_entities(hkEntity **entity_a, hkEntity **entity_b);
		void get_pivots(real_point3d *pivot_in_a, real_point3d *pivot_in_b);
		long get_result_count();
		real get_result(long result_index);

	private:
		short m_constraint_type;
		short m_constraint_type_index;
		long m_impact_datum_index;
		hkConstraint *m_constraint;
	};

	/* The contact points have no default constructor, so the array holds only their bytes. */
	struct s_contact_point_buffer
	{
		byte m_buffer[sizeof(c_havok_contact_point)];
	};

	struct s_rigid_body_construction_template
	{
		hkRigidBody *rigid_body;
		char rigid_body_indexes[k_maximum_rigid_bodies_per_havok_component];
		long rigid_body_indexes_count;
		bool plays_impact_effects;
	};

	struct s_body_in_phantom
	{
		char physics_model_material_index;
		char rigid_body_index;
		char reference_count;
		char self_rigid_body_index;
		long object_index;
	};

	long const get_object_index() const
	{
		return m_object_index;
	}

	long get_rigid_body_count() const
	{
		return m_havok_rigid_bodies.getSize();
	}

	short const get_object_postion_controlling_rigid_body_index() const
	{
		/* This branch is dead in the original too. */
		if (false)
		{
			match_assert(HAVOK_COMPONENT_H, 847, m_object_postion_controlling_rigid_body_index==NONE || IN_RANGE(m_object_postion_controlling_rigid_body_index, 0, get_rigid_body_count()-1));

			return m_object_postion_controlling_rigid_body_index;
		}
		else if (m_object_postion_controlling_rigid_body_index >= 0 && m_object_postion_controlling_rigid_body_index < get_rigid_body_count())
		{
			return m_object_postion_controlling_rigid_body_index;
		}
		else
		{
			return NONE;
		}
	}

	short const get_object_postion_controlling_node_index() const
	{
		return m_object_postion_controlling_node_index;
	}

	bool const records_contact_points() const
	{
		match_assert(HAVOK_COMPONENT_H, 751, TEST_BIT(m_flags, _records_contact_points_bit));
		return TEST_BIT(m_flags, _records_contact_points_bit);
	}

	bool const has_infinite_inertia_tensor() const
	{
		return TEST_BIT(m_flags, _has_infinite_inertia_tensor_bit);
	}

	bool const ignores_gravity() const
	{
		return TEST_BIT(m_flags, _ignores_gravity_bit);
	}

	bool const was_constructed_active() const
	{
		return TEST_BIT(m_flags, _was_constructed_active_bit);
	}

	bool const is_keyframed() const
	{
		return TEST_BIT(m_flags, _is_keyframed_bit);
	}

	bool const is_sentinal() const
	{
		return TEST_BIT(m_flags, _is_sentinel_bit);
	}

	bool const is_one_body_object_space_component() const
	{
		return TEST_BIT(m_flags, _is_one_body_object_space_component_bit);
	}

	bool const is_constrained_to_world_bit() const
	{
		return TEST_BIT(m_flags, _is_constrained_to_world_bit);
	}

	bool const is_physics_model_havok_component() const
	{
		return TEST_BIT(m_flags, _is_physics_model_havok_component_bit);
	}

	bool const is_outside_broadphase() const
	{
		return TEST_BIT(m_flags, _is_outside_broadphase_bit);
	}

	void set_is_outside_broadphase(bool is_outside_broadphase)
	{
		SET_BIT(m_flags, _is_outside_broadphase_bit, is_outside_broadphase);
	}

	bool const has_phantom_shape_in_at_least_one_rigid_body() const
	{
		return TEST_BIT(m_flags, _has_phantom_shape_in_at_least_one_rigid_body_bit);
	}

	bool const automatic_conveyor_motion_disabled() const
	{
		return TEST_BIT(m_flags, _automatic_conveyor_motion_disabled_bit);
	}

	bool const using_rigid_body_no_phantom_power_version() const
	{
		return TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit);
	}

	long get_physics_model_rigid_body_index_count(long rigid_body_index) const
	{
		return m_havok_rigid_bodies[rigid_body_index].get_physics_model_rigid_body_index_count();
	}

	long get_physics_model_rigid_body_index(long rigid_body_index, long physics_model_rigid_body_index) const
	{
		return m_havok_rigid_bodies[rigid_body_index].get_physics_model_rigid_body_index(physics_model_rigid_body_index);
	}

	long get_contact_point_count() const
	{
		return m_havok_contact_points.getSize();
	}

	c_havok_contact_point *get_contact_point(long contact_point_index)
	{
		return reinterpret_cast<c_havok_contact_point *>(&m_havok_contact_points[contact_point_index]);
	}

	long notify_contact_point_added(unsigned short contact_point_id, real inverse_mass_scale, unsigned int environment_shape_key, long surface_index, long contact_point_object_index, byte contact_point_surface_flags, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, real friction, real restitution, c_global_material_type global_material_type_a, c_global_material_type global_material_type_b)
	{
		long contact_point_index = NONE;

		if (records_contact_points())
		{
			contact_point_index = add_contact_point(contact_point_id, inverse_mass_scale, environment_shape_key, surface_index, contact_point_object_index, contact_point_surface_flags, rigid_body_a, rigid_body_b, friction, restitution, global_material_type_a, global_material_type_b);
		}

		return contact_point_index;
	}

	void notify_contact_point_removed(hkContactPointRemovedEvent *contact_point_removed_event, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b)
	{
		match_assert(HAVOK_COMPONENT_H, 703, contact_point_removed_event != NULL);

		if (records_contact_points())
		{
			remove_contact_point(contact_point_removed_event, rigid_body_a, rigid_body_b);
		}
	}

	void notify_contact_point_process(hkContactProcessEvent *contact_point_process_event, long havok_component_index_a, long havok_component_index_b, long rigid_body_index_a, long rigid_body_index_b)
	{
		match_assert(HAVOK_COMPONENT_H, 720, contact_point_process_event != NULL);

		if (records_contact_points())
		{
			process_contact_point(contact_point_process_event, havok_component_index_a, havok_component_index_b, rigid_body_index_a, rigid_body_index_b);
		}
	}

	long get_constraint_count() const
	{
		return m_constraints.getSize();
	}

	s_physics_model_constraint_reference get_physics_model_constraint_reference(long constraint_index)
	{
		s_physics_model_constraint_reference reference;
		c_constraint &constraint = m_constraints[constraint_index];

		reference.constraint_type = (short)constraint.get_constraint_type();
		reference.constraint_type_index = (short)constraint.get_constraint_type_index();
		return reference;
	}

	void get_constraint_rigid_bodies(long constraint_index, long *rigid_body_index_a, long *rigid_body_index_b)
	{
		match_assert(HAVOK_COMPONENT_H, 554, rigid_body_index_a!=NULL);
		match_assert(HAVOK_COMPONENT_H, 555, rigid_body_index_b!=NULL);

		hkEntity *entity_a = NULL;
		hkEntity *entity_b = NULL;

		m_constraints[constraint_index].get_connected_entities(&entity_a, &entity_b);

		match_assert(HAVOK_COMPONENT_H, 563, havok_component_get(havok_entity_get_havok_component_index(entity_a))==this);
		match_assert(HAVOK_COMPONENT_H, 564, havok_entity_get_havok_component_index(entity_b)==NONE || havok_component_get(havok_entity_get_havok_component_index(entity_b))==this);

		*rigid_body_index_a = havok_entity_get_havok_component_rigid_body_index(entity_a);
		if (havok_entity_get_havok_component_index(entity_b) != NONE)
		{
			*rigid_body_index_b = havok_entity_get_havok_component_rigid_body_index(entity_b);
		}
		else
		{
			*rigid_body_index_b = NONE;
		}
	}

	void get_constraint_pivots(long constraint_index, real_point3d *pivot_in_a, real_point3d *pivot_in_b)
	{
		m_constraints[constraint_index].get_pivots(pivot_in_a, pivot_in_b);
	}

	long get_constraint_impact_datum_index(long constraint_index)
	{
		return m_constraints[constraint_index].get_constraint_impact_datum_index();
	}

	void set_constraint_impact_datum_index(long constraint_index, long impact_datum_index)
	{
		m_constraints[constraint_index].set_constraint_impact_datum_index(impact_datum_index);
	}

	void add_impact(long impact_datum_index)
	{
		if (m_impact_array_index == NONE)
		{
			m_impact_array_index = impact_array_new();
		}

		impact_array_add_impact(m_impact_array_index, impact_datum_index);
	}

	void remove_impact(long impact_datum_index)
	{
		impact_array_remove_impact(m_impact_array_index, impact_datum_index);
		if (impact_array_impact_count(m_impact_array_index) == 0)
		{
			impact_array_delete(m_impact_array_index);
			m_impact_array_index = NONE;
		}
	}

	long get_impact_count() const
	{
		long impact_count;
		if (m_impact_array_index == NONE)
		{
			impact_count = 0;
		}
		else
		{
			impact_count = impact_array_impact_count(m_impact_array_index);
		}
		return impact_count;
	}

	long get_impact_datum_index(long impact_index) const
	{
		return impact_array_impact_get(m_impact_array_index, impact_index);
	}

	long find_impact_which_includes_contact(c_impact::s_contact_description const *contact_description, bool spatial_check);
	bool make_space_for_new_impact(real score, long rigid_body_index);

	void pre_simulation_update();
#ifdef DEBUG
	void DEBUG_validate();
#else
	void DEBUG_validate()
	{
	}
#endif
	hkRigidBody *DEBUG_get_rigid_body(long rigid_body_index);
	void render_debug(bool render_physics_model, bool render_contact_points, bool render_constraints, bool render_vehicle_physics, bool render_mass);
	void notify_back_stepped();
	long get_last_back_step_tick() const;
	void notify_matrices_clean();
	void move_simple_shape_phantom(real_matrix4x3 const *matrix);
	void move_aabb_phantom(real_matrix4x3 const *matrix, real_rectangle3d const *aabb);
	void notify_velocity_clipped(real change_in_speed, long rigid_body_index, hkContactPointAddedEvent *event);
	bool is_last_velocity_clipping_active() const;
	real get_last_velocity_clipped_change_in_speed() const;
	void expire_next_update_last_clipping_velocity();
	long calculate_rigid_body_index_from_node_index(long node_index);
	void clear_rigid_bodies();

	void get_rigid_body_position(long rigid_body_index, real_point3d *position);
	void get_rigid_body_center_of_mass(long rigid_body_index, real_point3d *center_of_mass);
	void get_rigid_body_transform(long rigid_body_index, real_matrix4x3 *matrix);
	void get_rigid_body_orientation(long rigid_body_index, real_orientation *orientation);
	void get_rigid_body_linear_velocity(long rigid_body_index, real_vector3d *linear_velocity);
	void get_rigid_body_linear_velocity_at_point(long rigid_body_index, real_vector3d *linear_velocity, real_point3d const *world_point);
	void get_rigid_body_angular_velocity(long rigid_body_index, real_vector3d *angular_velocity);
	void get_rigid_body_inverse_inertia_tensor(long rigid_body_index, real_matrix3x3 *inverse_inertia_tensor);
	void get_rigid_body_inertia_tensor(long rigid_body_index, real_matrix3x3 *inertia_tensor);
	void get_rigid_body_world_center_of_mass(long rigid_body_index, real_point3d *center_of_mass);
	real get_rigid_body_mass(long rigid_body_index);
	real_vector3d const *get_rigid_body_pre_simulation_linear_velocity(long rigid_body_index);
	real_vector3d const *get_rigid_body_pre_simulation_angular_velocity(long rigid_body_index);
	real_point3d const *get_rigid_body_pre_simulation_position(long rigid_body_index);
	hkCollidable *get_rigid_body_collidable(long rigid_body_index);
	bool rigid_body_plays_impact_effects(long rigid_body_index);
	bool get_rigid_body_is_fixed(long rigid_body_index);
	bool get_rigid_body_is_keyframed(long rigid_body_index);
	e_rigid_body_size get_maximum_rigid_body_size() const;
	e_conveyor_belt_state get_rigid_body_conveyor_belt_state(long rigid_body_index);
	void get_rigid_body_conveyor_belt_velocity(long rigid_body_index, real_vector3d *conveyor_belt_velocity);
	void update_rigid_body_conveyor_belt_state(long rigid_body_index);
	bool rigid_body_is_shape_current_shape(long rigid_body_index, hkShape const *shape);

	void set_rigid_body_transform(long rigid_body_index, real_matrix4x3 const *matrix);
	void set_rigid_body_linear_velocity(long rigid_body_index, real_vector3d const *linear_velocity);
	void set_rigid_body_angular_velocity(long rigid_body_index, real_vector3d const *angular_velocity);
	void set_rigid_body_simulation_island_flag(long rigid_body_index, long flag, bool value);
	void rigid_body_apply_hard_keyframe(long rigid_body_index, real_matrix4x3 const *matrix);
	void rigid_body_apply_acceleration(long rigid_body_index, real_vector3d const *acceleration);
	void rigid_body_apply_angular_acceleration(long rigid_body_index, real_vector3d const *angular_acceleration);
	void rigid_body_apply_acceleration_at_point(long rigid_body_index, real_point3d const *point, real_vector3d const *acceleration);
	real rigid_body_calculate_radius(long rigid_body_index);

	void disconnect_from_havok_world();
	void connect_to_havok_world();
	bool is_connected_to_world();
	void save_rigid_body_state(s_havok_component_rigid_body_state *state);
	void restore_rigid_body_state(s_havok_component_rigid_body_state const *state);
	bool is_active();
	bool is_active(long rigid_body_index);
	bool is_force_deactivated();
	void force_activate();
	bool has_dynamic_rigid_bodies();
	bool has_dynamic_object_position_controlling_rigid_body();
	void notify_activated(long havok_component_index);
	void notify_deactivated();
	void notify_force_deactivated();

	void notify_entity_entered_phantom_material(long havok_component_index, long rigid_body_index, hkRigidBody const *phantom_rigid_body, hkEntity const *entity, long physics_model_material_index);
	void notify_entity_left_phantom_material(long havok_component_index, long rigid_body_index, hkRigidBody const *phantom_rigid_body, hkEntity const *entity, long physics_model_material_index);
	void update_phantom_physics_version();
	void update_phantoms(real power);
	bool compute_function_value(string_id function, real *value, bool *active);
	hkSimpleShapePhantom *get_simple_shape_phantom();
	hkAabbPhantom *get_aabb_phantom();

	void scale_constraint_limits(long constraint_index, real scale);
	long calculate_heap_memory_usage(long *contact_point_memory, long *rigid_body_memory, long *constaint_memory, long *phantom_memory);
	void body_slam_object_node_matrices(c_static_flags<MAXIMUM_NODES_PER_MODEL> *simulation_controlled_nodes_bit_vector, real z_offset);
	void align_rigid_bodies_to_object_tranform(long havok_component_index);
	void calculate_object_transform(real_matrix4x3 *object_transform);
	void calculate_object_transform(real_matrix4x3 *object_transform, real_matrix4x3 const *object_space_rigid_body_transform);
	bool calculate_object_bounding_sphere(real_point3d *bounding_sphere_center, real *bounding_sphere_radius);
	bool rigid_body_calculate_fixed_position(long rigid_body_index, e_havok_group havok_group, real_point3d const *new_position, real_vector3d const *center_of_mass_offset, real_point3d *final_position, location *location, real minimum_xy_radius, real max_search_radius, bool fix_below_new_position, real_point3d const *position_to_raycast_from, long object_to_ignore_in_ray_cast_index);
	bool rigid_body_calculate_fixed_position_along_z(long rigid_body_index, e_havok_group havok_group, hkShape const *shape, real dz, long iterations_count, long *ending_iteration_index);

private:
	enum
	{
		_records_contact_points_bit = 0,
		_has_infinite_inertia_tensor_bit,
		_ignores_gravity_bit,
		_force_deactivated_bit,
		_has_sweep_shape_bit,
		_connected_to_world_bit,
		_has_phantom_transform_bit,
		_is_keyframed_bit,
		_is_sentinel_bit,
		_is_one_body_object_space_component_bit,
		_is_constrained_to_world_bit,
		_is_physics_model_havok_component_bit,
		_is_outside_broadphase_bit,
		_phantoms_powered_bit,
		_has_phantom_shape_in_at_least_one_rigid_body_bit,
		_has_dynamic_rigid_bodies_bit,
		_matrices_dirty_bit,
		_was_constructed_active_bit,
		_automatic_conveyor_motion_disabled_bit,
		_has_rigid_body_with_no_phantom_power_version_bit,
		_using_rigid_body_no_phantom_power_version_bit,

		k_havok_component_flags_count
	};

	enum
	{
		k_maximum_node_constraint_edges_per_physics_model = 4096
	};

	friend long havok_component_new(long object_index);
	friend void havok_object_rebuild(long object_index, long flags);
	friend void havok_component_construct_rigid_bodies(long havok_component_index);
	friend void havok_component_delete(long havok_component_index);
	friend void havok_components_dispose_from_old_map();
	friend class c_havok_contact_point;

	c_havok_component(long object_index);
	~c_havok_component();

	void update_rigid_body_pre_simulation_state(long rigid_body_index);

	hkRigidBody *get_rigid_body(long rigid_body_index)
	{
		match_assert(HAVOK_COMPONENT_H, 638, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
		return m_havok_rigid_bodies[rigid_body_index].get_rigid_body();
	}

	c_constraint *get_constraint(long constraint_index)
	{
		match_assert(HAVOK_COMPONENT_H, 669, m_constraints[constraint_index].get_constraint()!=NULL);
		return &m_constraints[constraint_index];
	}

	bool const has_phantom_transform() const
	{
		return TEST_BIT(m_flags, _has_phantom_transform_bit);
	}

	hkTransform const *get_phantom_transform() const
	{
		match_assert(HAVOK_COMPONENT_H, 872, has_phantom_transform());
		match_assert(HAVOK_COMPONENT_H, 873, get_rigid_body_count() <= 1);
		return &m_phantom_transform;
	}

	long find_rigid_body_index_from_physics_model_rigid_body_index(long physics_model_rigid_body_index);
	void add_rigid_body(hkRigidBody *havok_rigid_body, char const *physics_model_rigid_body_indexes, long physics_model_rigid_body_index_count, bool plays_impact_effects);
	void add_constraint(hkConstraint *constraint, e_physics_model_constraint_type constraint_type, long constraint_type_index);
	long add_contact_point(unsigned short contact_point_id, real inverse_mass_scale, unsigned int environment_shape_key, long surface_index, long contact_point_object_index, byte contact_point_surface_flags, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, real friction, real restitution, c_global_material_type global_material_type_a, c_global_material_type global_material_type_b);
	void remove_contact_point(hkContactPointRemovedEvent *contact_point_removed_event, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b);
	void remove_contact_point(long contact_point_index);
	void process_contact_point(hkContactProcessEvent *contact_point_process_event, long havok_component_index_a, long havok_component_index_b, long rigid_body_index_a, long rigid_body_index_b);
	void clear_contact_points();
	void set_rigid_body_transform_internal(long rigid_body_index, hkTransform const *transform);
	void body_slam_unsimulated_nodes_recursive(long node_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> *simulation_controlled_nodes_bit_vector, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *desired_simulation_controlled_nodes_bit_vector, real_orientation *node_orientations, long node_orientations_count);

	void build_crate_component();
	void build_vehicle_component();
	void build_biped_component();
	void build_creature_component();
	void build_machine_component();
	void build_character_component(s_character_physics_definition const *physics_definition, c_character_physics_component *character_physics, e_havok_group havok_group, e_havok_group dead_havok_group, bool crouching, bool is_dead);
	e_rigid_body_size build_physics_model_component(bool force_fixed_rigid_bodies, bool animated_nodes_are_keyframed, bool use_sweep_shape);
	bool build_physics_model_rigid_body_for_node(s_physics_model_instance const *instance, bool use_sweep_shape, long node_index, e_rigid_body_size *rigid_body_size, c_static_flags<MAXIMUM_NODES_PER_MODEL> *nodes_currently_in_graph_bit_vector, char const *rigid_body_motion_types, c_runtime_node_to_physics_model_rigid_body_index_mapping const *mapping, s_rigid_body_construction_template *rigid_body_construction_template);
	hkShape const *build_physics_model_rigid_body_shape(s_physics_model_instance const *instance, char const *rigid_body_motion_types, char *rigid_body_indexes, long *rigid_body_indexes_count, c_runtime_node_to_physics_model_rigid_body_index_mapping const *mapping, long node_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> *nodes_currently_in_graph_bit_vector, real *mass, hkVector4 *center_of_mass, hkMatrix3 *inertia_tensor, bool *constrainted_to_world, e_rigid_body_size *maximum_rigid_body_size, bool *plays_impact_effects, bool *has_phantom_in_shape);
	void generate_rigid_edges_bit_vector(s_physics_model_instance const *instance, c_static_flags<k_maximum_node_constraint_edges_per_physics_model> *rigid_physics_model_edges_bit_vector);
	void generate_rigidly_constrained_shape_list_recursive(s_physics_model_instance const *instance, char const *rigid_body_motion_types, c_static_flags<k_maximum_node_constraint_edges_per_physics_model> const *rigid_physics_model_edges_bit_vector, c_runtime_node_to_physics_model_rigid_body_index_mapping const *mapping, long root_node_index, long parent_node_index, long node_index, char *rigid_body_indexes, long *rigid_body_indexes_count, long max_count, c_static_flags<MAXIMUM_NODES_PER_MODEL> *nodes_currently_in_graph_bit_vector, bool *constrained_to_world);
	e_havok_group calculate_physics_model_rigid_body_havok_component_group(s_physics_model_instance const *instance, e_rigid_body_size rigid_body_size, hkMotionType motion_type, long rigid_body_index);
	void postprocess_physics_model_havok_component(s_physics_model_instance *instance);
	void build_constraints(s_physics_model_instance const *instance);
	void calculate_constraint_transforms(s_physics_model_instance const *instance, c_runtime_node_to_havok_component_rigid_body_index_mapping const *mapping, hkTransform *havok_transform_a, hkTransform *havok_transform_b, hkRigidBody **rigid_body_a, hkRigidBody **rigid_body_b, s_physics_model_constraint_bodies const *bodies);
	void calculate_transform_between_nodes_on_rigid_body(long rigid_body_index, long node_index_a, long node_index_b, real_matrix4x3 *transform);
	hkRigidBody *build_rigid_body(hkShape const *shape, bool use_phantom_transform, bool can_use_mopps, hkVector4 const *center_of_mass, real friction, real restitution, hkMatrix3 const *inertia_tensor, real mass, long motion_type, hkTransform const *transform, long havok_group, bool does_not_collide_with_self, bool only_collide_with_environment, real linear_damping, real angular_damping);
	hkRigidBody *build_sweep_shape(hkRigidBody *rigid_body, real maximum_linear_velocity);
	hkShape const *build_sweep_shape(hkShape const *shape, hkRigidBody *rigid_body, real velocity_scale);
	long rigid_body_motion_type_to_havok_motion_type(long rigid_body_motion_type);

	short identifier;
	unsigned long m_flags;
	long m_object_index;
	long m_last_back_step_tick;
	long m_last_velocity_clipped_tick;
	real m_last_velocity_clipped_change_in_speed;
	char m_object_postion_controlling_rigid_body_index;
	char m_object_postion_controlling_node_index;
	byte m_phantom_power_scale;
	byte m_phantom_speed_scale;
	char m_maximum_rigid_body_size;
	long m_impact_array_index;
	hkTransform m_phantom_transform;
	hkArray<c_rigid_body> m_havok_rigid_bodies;
	hkArray<c_constraint> m_constraints;
	hkArray<s_contact_point_buffer> m_havok_contact_points;
	hkArray<s_body_in_phantom> *m_bodies_in_phantom;
	hkSimpleShapePhantom *m_simple_shape_phantom;
	hkAabbPhantom *m_aabb_phantom;
};

#endif // __HAVOK_COMPONENT_H__
