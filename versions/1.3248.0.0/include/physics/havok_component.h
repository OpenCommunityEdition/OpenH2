#pragma once
#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "game/materials.h"

#include "memory/static_arrays.h"
#include "models/render_model_definitions.h"
enum string_id;
struct hkContactPointAddedEvent;
enum { k_maximum_rigid_bodies_per_havok_component = 64 };
struct s_havok_component_rigid_body_state
{
	c_static_flags<k_maximum_rigid_bodies_per_havok_component> m_valid_bitvector;
	real_matrix4x3 initial_rigid_body_transforms[k_maximum_rigid_bodies_per_havok_component];
	real_vector3d initial_rigid_body_linear_velocities[k_maximum_rigid_bodies_per_havok_component];
	real_vector3d initial_rigid_body_angular_velocities[k_maximum_rigid_bodies_per_havok_component];
};

enum e_rigid_body_size
{
    _rigid_body_size_default,
    _rigid_body_size_tiny,
    _rigid_body_size_small,
    _rigid_body_size_medium,
    _rigid_body_size_large,
    _rigid_body_size_huge,
    _rigid_body_size_extra_huge,
    k_rigid_body_size_count
};

extern s_data_array *g_havok_component_data;
#define havok_component_get(index) DATUM_GET(g_havok_component_data, index, c_havok_component)
enum e_havok_group;
struct location;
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
class c_character_physics_component;
struct s_character_physics_definition;

long impact_array_impact_count(long impact_array_index);
long impact_array_impact_get(long impact_array_index, long impact_array_impact_index);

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

private:
	long m_impact_datum_index;
	long m_surface_index;
	byte unknown08[2];
	c_global_material_type m_global_material_type_b;
	long m_contact_havok_component_index;
	long m_contact_point_object_index;
	real_point3d m_position;
	real_vector3d m_normal;
	real m_distance;
	real m_instantaneous_acceleration_applied;
	byte unknown34[0x42 - 0x34];
	char m_rigid_body_index_a;
	char m_rigid_body_index_b;
	unsigned long m_surface_flags;
	byte unknown48[4];
};
static_assert(sizeof(c_havok_contact_point) == 0x4C);

struct s_physics_model_constraint_reference;

class hkRigidBody;
class hkEntity;
class hkShape;
class c_havok_component
{
public:
	enum e_conveyor_belt_state
	{
		_conveyor_belt_state_none = 0,
		_conveyor_belt_state_stopped,
		_conveyor_belt_state_moving,
		k_conveyor_belt_state_count
	};

	e_conveyor_belt_state get_rigid_body_conveyor_belt_state(long rigid_body_index);
	bool const automatic_conveyor_motion_disabled() const
	{
		return TEST_BIT(m_flags, _automatic_conveyor_motion_disabled_bit);
	}

	bool rigid_body_calculate_fixed_position_along_z(long rigid_body_index, e_havok_group havok_group, hkShape const *shape, real dz, long iterations_count, long *ending_iteration_index);
	long calculate_rigid_body_index_from_node_index(long node_index);
	void set_rigid_body_simulation_island_flag(long rigid_body_index, long flag, bool value);
	void rigid_body_apply_acceleration(long rigid_body_index, real_vector3d const *acceleration);
	void rigid_body_apply_acceleration_at_point(long rigid_body_index, real_point3d const *point, real_vector3d const *acceleration);
	real rigid_body_calculate_radius(long rigid_body_index);
	void scale_constraint_limits(long constraint_index, real scale);
	long get_rigid_body_count() const
	{
		return m_rigid_body_count;
	}
	short const get_object_postion_controlling_rigid_body_index() const
	{
		if (m_object_postion_controlling_rigid_body_index >= 0 && m_object_postion_controlling_rigid_body_index < get_rigid_body_count())
		{
			return m_object_postion_controlling_rigid_body_index;
		}
		else
		{
			return NONE;
		}
	}

	void get_rigid_body_transform(long rigid_body_index, real_matrix4x3 *matrix);
	void get_rigid_body_linear_velocity_at_point(long rigid_body_index, real_vector3d *linear_velocity, real_point3d const *world_point);
	__declspec(noinline) e_rigid_body_size get_maximum_rigid_body_size() const;
	void get_rigid_body_center_of_mass(long rigid_body_index, real_point3d *center_of_mass);
	__declspec(noinline) bool get_rigid_body_is_fixed(long rigid_body_index);
	__declspec(noinline) bool get_rigid_body_is_keyframed(long rigid_body_index);
	void connect_to_havok_world();
	bool is_active();
	bool is_active(long rigid_body_index);
	bool rigid_body_calculate_fixed_position(long rigid_body_index, e_havok_group havok_group, real_point3d const *new_position, real_vector3d const *center_of_mass_offset, real_point3d *final_position, location *location, real minimum_xy_radius, real max_search_radius, bool fix_below_new_position, real_point3d const *position_to_raycast_from, long object_to_ignore_in_ray_cast_index);
	enum { k_maximum_havok_component_count = 512 };
	friend void havok_object_rebuild(long object_index, long flags);
	void align_rigid_bodies_to_object_tranform(long havok_component_index);
	bool has_phantom_transform() const
	{
		return TEST_BIT(m_flags, _has_phantom_transform_bit);
	}

	bool const has_infinite_inertia_tensor() const
	{
		return TEST_BIT(m_flags, _has_infinite_inertia_tensor_bit);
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

	bool const has_phantom_shape_in_at_least_one_rigid_body() const
	{
		return TEST_BIT(m_flags, _has_phantom_shape_in_at_least_one_rigid_body_bit);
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

	bool make_space_for_new_impact(real score, long rigid_body_index);
	long get_contact_point_count() const
	{
		return m_contact_point_count;
	}

	c_havok_contact_point *get_contact_point(long contact_point_index)
	{
		return &m_contact_points[contact_point_index];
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

	long get_constraint_count() const
	{
		return m_constraint_count;
	}
	s_physics_model_constraint_reference get_physics_model_constraint_reference(long constraint_index);
	void get_constraint_rigid_bodies(long constraint_index, long *rigid_body_index_a, long *rigid_body_index_b);

	void pre_simulation_update();
	void render_debug(bool render_physics_model, bool render_contact_points, bool render_constraints, bool render_vehicle_physics, bool render_mass);
	void notify_matrices_clean();
	void move_simple_shape_phantom(real_matrix4x3 const *matrix);
	void get_rigid_body_inertia_tensor(long rigid_body_index, real_matrix3x3 *inertia_tensor);
	void move_aabb_phantom(real_matrix4x3 const *matrix, real_rectangle3d const *aabb);
	void clear_rigid_bodies();
	void get_rigid_body_linear_velocity(long rigid_body_index, real_vector3d *linear_velocity);
	__declspec(noinline) void get_rigid_body_angular_velocity(long rigid_body_index, real_vector3d *angular_velocity);
	void get_rigid_body_world_center_of_mass(long rigid_body_index, real_point3d *center_of_mass);
	void set_rigid_body_transform(long rigid_body_index, real_matrix4x3 const *matrix);
	void set_rigid_body_linear_velocity(long rigid_body_index, real_vector3d const *linear_velocity);
	void set_rigid_body_angular_velocity(long rigid_body_index, real_vector3d const *angular_velocity);
	void rigid_body_apply_hard_keyframe(long rigid_body_index, real_matrix4x3 const *matrix);
	void disconnect_from_havok_world();
	bool is_connected_to_world();
	void save_rigid_body_state(s_havok_component_rigid_body_state *state);
	void restore_rigid_body_state(s_havok_component_rigid_body_state const *state);
	void force_activate();
	bool has_dynamic_rigid_bodies();
	bool has_dynamic_object_position_controlling_rigid_body();
	void update_phantom_physics_version();
	void update_phantoms(real power);
	void notify_entity_entered_phantom_material(long havok_component_index, long rigid_body_index, hkRigidBody const *phantom_rigid_body, hkEntity const *entity, long physics_model_material_index);
	void notify_entity_left_phantom_material(long havok_component_index, long rigid_body_index, hkRigidBody const *phantom_rigid_body, hkEntity const *entity, long physics_model_material_index);
	bool compute_function_value(string_id function, real *value, bool *active);
	void body_slam_object_node_matrices(c_static_flags<MAXIMUM_NODES_PER_MODEL> *simulation_controlled_nodes_bit_vector, real z_offset);
	void calculate_object_transform(real_matrix4x3 *object_transform);
	void calculate_object_transform(real_matrix4x3 *object_transform, real_matrix4x3 const *object_space_rigid_body_transform);
	bool calculate_object_bounding_sphere(real_point3d *bounding_sphere_center, real *bounding_sphere_radius);

	long const get_object_index() const
	{
		return m_object_index;
	}

	bool const is_physics_model_havok_component() const
	{
		return TEST_BIT(m_flags, _is_physics_model_havok_component_bit);
	}

	void expire_next_update_last_clipping_velocity();
	bool is_last_velocity_clipping_active() const;
	real get_last_velocity_clipped_change_in_speed() const;
	void get_rigid_body_position(long rigid_body_index, real_point3d *position);

	void DEBUG_validate();
	void notify_back_stepped();
	bool is_force_deactivated();
	void notify_activated(long havok_component_index);
	void notify_velocity_clipped(real change_in_speed, long rigid_body_index, hkContactPointAddedEvent *event);
	void notify_force_deactivated();
	void notify_deactivated();
	long get_last_back_step_tick() const;
	bool rigid_body_plays_impact_effects(long rigid_body_index);
	real_vector3d const *get_rigid_body_pre_simulation_angular_velocity(long rigid_body_index);
	real_point3d const *get_rigid_body_pre_simulation_position(long rigid_body_index);
	real get_rigid_body_mass(long rigid_body_index);
	real_vector3d const *get_rigid_body_pre_simulation_linear_velocity(long rigid_body_index);

private:
	friend long havok_component_new(long object_index);
	friend void havok_component_construct_rigid_bodies(long havok_component_index);
	friend void havok_component_delete(long havok_component_index);
	friend void havok_components_dispose_from_old_map();

	c_havok_component(long object_index);
	~c_havok_component();
	void build_crate_component();
	void build_vehicle_component();
	void update_rigid_body_pre_simulation_state(long rigid_body_index);
	void build_biped_component();
	void build_creature_component();
	void build_machine_component();
	void build_character_component(s_character_physics_definition const *physics_definition, c_character_physics_component *character_physics, e_havok_group havok_group, e_havok_group dead_havok_group, bool crouching, bool is_dead);
	e_rigid_body_size build_physics_model_component(bool force_fixed_rigid_bodies, bool animated_nodes_are_keyframed, bool use_sweep_shape);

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

	hkRigidBody *get_rigid_body(long rigid_body_index);

	class c_rigid_body
	{
	public:
		bool is_fixed() const;
		bool is_keyframed() const;

		hkRigidBody *get_rigid_body()
		{
			match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_component.h", 925, m_rigid_body!=NULL);
			return m_rigid_body;
		}

		e_conveyor_belt_state get_conveyor_belt_state() const
		{
			return (e_conveyor_belt_state)m_conveyor_belt_state;
		}

		long get_physics_model_rigid_body_index_count() const
		{
			return m_rigid_body_index_count;
		}

		long get_physics_model_rigid_body_index(long index) const
		{
			return m_rigid_body_indexes[index];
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

		bool plays_impact_effects() const
		{
			return TEST_BIT(m_flags, _plays_impact_effects_bit);
		}

	private:
		enum { _plays_impact_effects_bit = 0 };
		real_point3d m_pre_simulation_position;
		real_vector3d m_pre_simulation_linear_velocity;
		real_vector3d m_pre_simulation_angular_velocity;
		byte unknown24[0x40 - 0x24];
		hkRigidBody *m_rigid_body;
		char m_conveyor_belt_state;
		byte m_flags;
		byte unknown4a[0x50 - 0x4A];
		char *m_rigid_body_indexes;
		long m_rigid_body_index_count;
		byte unknown5c[0x70 - 0x5C];
	};
	static_assert(sizeof(c_rigid_body) == 0x70);

	// Unidentified fields are kept opaque at the original offsets.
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
	byte unknown24[0x70 - 0x24];
	c_rigid_body *m_havok_rigid_bodies;
	long m_rigid_body_count;
	byte unknown7c[4];
	struct s_constraint
	{
		short constraint_type;
		short constraint_type_index;
		long impact_datum_index;
		byte unknown8[8];
	};
	s_constraint *m_constraints;
	long m_constraint_count;
	byte unknown8c[4];
	c_havok_contact_point *m_contact_points;
	long m_contact_point_count;
	byte unknown9c[0xC0 - 0x9C];
};
static_assert(sizeof(c_havok_component) == 0xC0);
