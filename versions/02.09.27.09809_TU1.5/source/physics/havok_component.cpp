/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "cseries/allocation.h"
#include "editor/editor_stubs.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/crates.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_mode_dead.h"
#include "physics/character_physics_mode_sentinel.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_collision_damage.h"
#include "physics/havok_component.h"
#include "physics/havok_constants.h"
#include "physics/havok_listeners.h"
#include "physics/havok_material.h"
#include "physics/havok_shapes.h"
#include "physics/havok_simulation_island.h"
#include "physics/havok_utilities.h"
#include "physics/impacts.h"
#include "physics/physics_constants.h"
#include "physics/physics_model_definitions.h"
#include "physics/physics_models.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <new>
#ifdef OPENH2_NATIVE
/* port: stop construction if a graph exceeds the TU working arrays. */
#include <stdexcept>
#endif

#include <hkbase/hkBase.h>
#include <hkdynamics2/phantom/hkAabbPhantom.h>
#include <hkdynamics2/phantom/hkSimpleShapePhantom.h>
#include <hkdynamics2/entity/hkRigidBody.h>
#include <hkdynamics2/world/hkWorld.h>
#include <hkdynamics2/collide/hkCollisionListener.h>
#include <hkdynamics2/world/hkSimulationIsland.h>
#include <hkdynamics2/entity/hkEntityActivationListener.h>
#include <hkdynamics2/entity/hkSpatialRigidBodyDeactivator.h>
#include <hkdynamics2/entity/hkSpatialRigidBodyDeactivatorCinfo.h>
#include <hkdynamics2/collide/hkDynamicsContactMgr.h>
#include <hkcollide2/algorithms/util/hkAabbUtil.h>
#include <hkcollide2/broadphase/hkBroadPhase.h>
#include <hkcollide2/filter/group/hkGroupFilter.h>
#include <hkdynamics2/phantom/hkAabbPhantomCinfo.h>
#include <hkdynamics2/phantom/hkSimpleShapePhantomCinfo.h>
#include <hkcollide2/shape/list/hkListShape.h>
#include <hkcollide2/shape/mopp/hkMoppBvTreeShape.h>
#include <hkcollide2/shape/transform/hkTransformShape.h>
#include <hkutilities2/simulation/hkConvexSweepShape.h>
#include <hkutilities2/keyframe/hkKeyFrameUtility.h>
#include <hkutilities2/inertia/hkInertiaTensorComputer.h>
#include <hkcollide2/agent/hkCdBodyPairCollector.h>
#include <hkcollide2/agent/hkProcessCdPoint.h>
#include <hkcollide2/agent/hkProcessCollisionOutput.h>
#include <hkdynamics2/constraint/bilateral/ballandsocket/hkBallAndSocketConstraint.h>
#include <hkdynamics2/constraint/bilateral/hinge/hkHingeConstraint.h>
#include <hkdynamics2/constraint/bilateral/limitedhinge/hkLimitedHingeConstraint.h>
#include <hkdynamics2/constraint/bilateral/ragdoll/hkRagdollConstraint.h>
#include <hkdynamics2/constraint/bilateral/stiffspring/hkStiffSpringConstraint.h>
#include <hkdynamics2/constraint/bilateral/prismatic/hkPrismaticConstraint.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\havok_component.cpp"

#define _valid_real_epsilon 0.001f

enum
{
	k_havok_component_alignment_bits = 4,
	k_havok_component_alignment_mask = MASK(k_havok_component_alignment_bits)
};

/* The properties of an entity. */
enum e_havok_property
{
	_havok_property_havok_component_index = 0x2001,
	_havok_property_havok_component_rigid_body_index,
	_havok_property_surface_velocity_vector
};

static real const k_automatic_conveyor_speed_scale = 2.5f;
static real const k_sweep_shape_linear_velocity_clip_fraction = 0.25f;
static real const k_havok_component_velocity_clipping_time = 0.35f;
static real const k_sweep_shape_maximum_linear_velocity = 0.85f;
static real const k_havok_component_maximum_linear_speed = 100.0f;
static real const k_havok_component_maximum_angular_speed = 50.0f;

#define IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(tick) ((game_time_get() - (tick)) < game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time))

/* All dead bipeds share a system group, so they do not collide with each other.
   The last directions of the search for a fixed position point down. */
enum
{
	k_maximum_rigid_body_construction_templates = 32,
	k_dead_bipeds_system_group = 2050,
	k_search_directions_below_count = 9
};

/* ---------- types */

class c_penetration_collector :
	public hkCdBodyPairCollector
{
public:
	virtual void addCdBodyPair(hkCdBody const &body_a, hkCdBody const &body_b);

private:
	/* Nothing uses this, but without it the collector is too small. */
	long unknown8;
};

/* ---------- prototypes */

static hkConvexSweepShape *build_sweep_shape(hkConvexShape const *convex_shape, hkRigidBody *rigid_body, real maximum_linear_velocity);
static real calculate_acceleration_magnitude_from_phantom(bool unlimited_velocity, bool acceleration_is_force, real mass, real distance, real base_acceleration, real current_velocity, real maximum_velocity, real stop_distance, real falloff_exponent, bool ignore_distance, real *scale);
static long convert_rigid_body_index_to_alternate_no_phantom_version(s_physics_model_instance const *instance, bool phantom_power_was_off_last_update, long rigid_body_index, bool *has_rigid_body_with_no_phantom_power_version, bool *using_rigid_body_no_phantom_power_version);
static bool entity_belongs_in_phantom(long havok_component_index, long body_havok_component_index, long body_rigid_body_index, long physics_model_material_index);

/* ---------- globals */

s_data_array *g_havok_component_data;

/* ---------- code */

void havok_components_initialize_global_allocations()
{
	match_assert(THIS_FILE, 113, g_havok_component_data == NULL);
	g_havok_component_data = data_new("havok components", c_havok_component::k_maximum_havok_component_count, sizeof(c_havok_component), k_havok_component_alignment_bits, THIS_FILE, 115, g_normal_allocation);
	match_assert(THIS_FILE, 117, g_havok_component_data!=NULL);
	match_assert(THIS_FILE, 118, g_havok_component_data->data==align_pointer(g_havok_component_data->data, k_havok_component_alignment_bits));
}

void havok_components_dispose_global_allocations()
{
	match_assert(THIS_FILE, 126, g_havok_component_data != NULL);
	data_dispose(g_havok_component_data, THIS_FILE, 128);
	g_havok_component_data = NULL;
}

void havok_components_initialize()
{
}

void havok_components_dispose()
{
}

void havok_components_initialize_for_new_map()
{
	data_make_valid(g_havok_component_data);
}

void havok_components_dispose_from_old_map()
{
	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		havok_component_get(iterator.get_index())->~c_havok_component();
	}
	data_make_invalid(g_havok_component_data);
}

#ifdef DEBUG
void DEBUG_validate_havok_components()
{
	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		c_havok_component *havok_component = iterator.get_datum();
		havok_component->DEBUG_validate();
	}
}
#endif

void havok_components_disconnect_from_havok_world()
{
	match_assert(THIS_FILE, 196, havok_can_modify_state());

	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		c_havok_component *havok_component = iterator.get_datum();
		if (havok_component->is_connected_to_world())
		{
			havok_component->disconnect_from_havok_world();
		}
	}
}

void c_havok_component::pre_simulation_update()
{
	match_assert(THIS_FILE, 216, havok_can_modify_state());

	if (is_connected_to_world() && is_active())
	{
		real_vector3d gravity_acceleration;
		set_real_vector3d(&gravity_acceleration, 0.0f, 0.0f, -global_gravity_get() * game_tick_length());
		object_set_requires_motion(get_object_index());

		if (!ignores_gravity() && TEST_FLAG(_object_mask_vehicle, object_get_type(get_object_index())))
		{
			vehicle_adjust_gravity(get_object_index(), &gravity_acceleration);
		}

		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			if (!get_rigid_body_is_keyframed(rigid_body_index))
			{
				real_vector3d linear_velocity;
				real_vector3d angular_velocity;
				get_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
				get_rigid_body_angular_velocity(rigid_body_index, &angular_velocity);
				if (limit3d(&linear_velocity, k_havok_component_maximum_linear_speed))
				{
					set_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
				}
				if (limit3d(&angular_velocity, k_havok_component_maximum_angular_speed))
				{
					set_rigid_body_angular_velocity(rigid_body_index, &angular_velocity);
				}
			}

			update_rigid_body_pre_simulation_state(rigid_body_index);

			if (is_active(rigid_body_index) && !ignores_gravity() && !get_rigid_body_is_keyframed(rigid_body_index) && !get_rigid_body_is_fixed(rigid_body_index))
			{
				rigid_body_apply_acceleration(rigid_body_index, &gravity_acceleration);
			}
		}
	}
}

void c_havok_component::update_rigid_body_pre_simulation_state(long rigid_body_index)
{
	match_assert(THIS_FILE, 273, havok_can_modify_state());
	match_assert(THIS_FILE, 274, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	real_point3d position;
	real_vector3d linear_velocity;
	real_vector3d angular_velocity;
	get_rigid_body_position(rigid_body_index, &position);
	get_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
	get_rigid_body_angular_velocity(rigid_body_index, &angular_velocity);
	rigid_body->set_pre_simulation_state(&position, &linear_velocity, &angular_velocity);
}

long havok_component_new(long object_index)
{
	long havok_component_index = datum_new(g_havok_component_data);
	match_assert(THIS_FILE, 294, havok_can_modify_state());

	c_havok_component *havok_component = havok_component_get(havok_component_index);
	new (havok_component) c_havok_component(object_index);
	match_assert(THIS_FILE, 300, (reinterpret_cast<long>(havok_component)&k_havok_component_alignment_mask) == 0);

	havok_notify_havok_component_created(object_index);
	return havok_component_index;
}

void havok_component_construct_rigid_bodies(long havok_component_index)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	object_header_datum *object_header = DATUM_GET(object_header_data, havok_component->get_object_index(), object_header_datum);
	object_datum *object = object_header->datum;
	bool const active = TEST_BIT(object_header->flags, _object_header_active_bit);

	match_assert(THIS_FILE, 315, havok_can_modify_state());
	match_assert(THIS_FILE, 316, havok_component->get_rigid_body_count() == 0);

	switch (object->object.object_identifier.get_type())
	{
	case _object_type_crate:
		havok_component->build_crate_component();
		break;
	case _object_type_biped:
		havok_component->build_biped_component();
		break;
	case _object_type_creature:
		havok_component->build_creature_component();
		break;
	case _object_type_machine:
		havok_component->build_machine_component();
		break;
	case _object_type_vehicle:
		havok_component->build_vehicle_component();
		break;
	default:
		match_unreachable(THIS_FILE, 341);
		break;
	}

	havok_object_set_velocities(havok_component->get_object_index(), &object->object.translational_velocity, &object->object.angular_velocity, false);
	SET_BIT(havok_component->m_flags, c_havok_component::_records_contact_points_bit, true);
	SET_BIT(havok_component->m_flags, c_havok_component::_was_constructed_active_bit, active);
	havok_component->DEBUG_validate();
}

void havok_component_delete(long havok_component_index)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	long object_index = havok_component->get_object_index();
	match_assert(THIS_FILE, 366, havok_can_modify_state());

	havok_component->~c_havok_component();
	datum_delete(g_havok_component_data, havok_component_index);
	havok_notify_havok_component_deleted(object_index);
}

long havok_entity_get_havok_component_index(hkEntity const *entity)
{
	match_assert(THIS_FILE, 379, havok_can_modify_state());
	match_assert(THIS_FILE, 380, entity != NULL);

	hkPropertyValue property_value = entity->getProperty(_havok_property_havok_component_index);
	return property_value.asInt;
}

void havok_entity_set_havok_component_index(hkEntity *entity, long havok_component_index)
{
	match_assert(THIS_FILE, 393, havok_can_modify_state());

	hkPropertyValue hk_property_value;
	hk_property_value.asInt = havok_component_index;
	if (entity->hasProperty(_havok_property_havok_component_index))
	{
		entity->removeProperty(_havok_property_havok_component_index);
	}
	entity->addProperty(_havok_property_havok_component_index, hk_property_value);
}

long havok_entity_get_havok_component_rigid_body_index(hkEntity const *entity)
{
	match_assert(THIS_FILE, 410, entity != NULL);
	match_assert(THIS_FILE, 411, havok_can_modify_state());

	hkPropertyValue property_value = entity->getProperty(_havok_property_havok_component_rigid_body_index);
	return property_value.asInt;
}

void havok_entity_set_havok_component_rigid_body_index(hkEntity *entity, long havok_component_rigid_body_index)
{
	match_assert(THIS_FILE, 424, havok_can_modify_state());

	hkPropertyValue hk_property_value;
	hk_property_value.asInt = havok_component_rigid_body_index;
	if (entity->hasProperty(_havok_property_havok_component_rigid_body_index))
	{
		entity->removeProperty(_havok_property_havok_component_rigid_body_index);
	}
	match_assert(THIS_FILE, 433, !is_havok_environment_rigid_body(static_cast<const hkRigidBody *>(entity)));
	entity->addProperty(_havok_property_havok_component_rigid_body_index, hk_property_value);
}

hkVector4 const *__cdecl havok_entity_get_surface_velocity_vector(hkEntity const *entity)
{
	match_assert(THIS_FILE, 443, entity != NULL);
	match_assert(THIS_FILE, 444, havok_can_modify_state());

	hkPropertyValue property_value = entity->getProperty(_havok_property_surface_velocity_vector);
	match_assert(THIS_FILE, 450, !is_havok_environment_rigid_body(static_cast<const hkRigidBody *>(entity)));
	match_assert(THIS_FILE, 452, property_value.asPtr==NULL || !havok_component_get(havok_entity_get_havok_component_index(entity))->automatic_conveyor_motion_disabled());
	return static_cast<hkVector4 const *>(property_value.asPtr);
}

void havok_entity_set_surface_velocity_vector(hkEntity *entity, hkVector4 *surface_velocity)
{
	match_assert(THIS_FILE, 465, havok_can_modify_state());

	hkPropertyValue hk_property_value;
	hk_property_value.asPtr = surface_velocity;
	if (entity->hasProperty(_havok_property_surface_velocity_vector))
	{
		entity->removeProperty(_havok_property_surface_velocity_vector);
	}
	entity->addProperty(_havok_property_surface_velocity_vector, hk_property_value);
}

c_havok_contact_point::c_havok_contact_point(unsigned short contact_point_id, real inverse_mass_scale, unsigned int environment_shape_key, long surface_index, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, long contact_object_index, byte surface_flags, real friction, real restitution, c_global_material_type global_material_type_a, c_global_material_type global_material_type_b) :
	m_contact_point_id(contact_point_id),
	m_environment_shape_key(environment_shape_key),
	m_impact_datum_index(NONE),
	m_surface_index(surface_index),
	m_global_material_type_a(global_material_type_a),
	m_global_material_type_b(global_material_type_b),
	m_contact_havok_component_index(havok_entity_get_havok_component_index(rigid_body_b)),
	m_contact_point_object_index(environment_shape_key != NONE ? havok_environment_shape_object_index_from_shape_key(environment_shape_key) : contact_object_index),
	m_instantaneous_acceleration_applied(0.0f),
	m_friction(friction),
	m_restitution(restitution),
	m_surface_flags(surface_flags),
	m_rigid_body_index_a((char)havok_entity_get_havok_component_rigid_body_index(rigid_body_a)),
	m_rigid_body_index_b((char)havok_entity_get_havok_component_rigid_body_index(rigid_body_b))
{
	match_assert(THIS_FILE, 507, havok_can_modify_state());
}

real c_havok_contact_point::get_distance() const
{
	return m_distance;
}

real c_havok_contact_point::get_instantaneous_acceleration_applied() const
{
	return m_instantaneous_acceleration_applied;
}

real_point3d const *c_havok_contact_point::get_position() const
{
	return &m_position;
}

real_vector3d const *c_havok_contact_point::get_normal() const
{
	return &m_normal;
}

bool c_havok_contact_point::is_surface_climbable() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_climbable_bit);
}

bool c_havok_contact_point::is_physics_only_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_invisible_bit);
}

bool c_havok_contact_point::is_conveyor_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_conveyor_bit);
}

bool c_havok_contact_point::is_breakable_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_breakable_bit);
}

long c_havok_contact_point::get_contact_point_object_index() const
{
	return m_contact_point_object_index;
}

long c_havok_contact_point::get_contact_havok_component_index() const
{
	return m_contact_havok_component_index;
}

long c_havok_contact_point::get_contact_surfce_index() const
{
	return m_surface_index;
}

void c_havok_contact_point::update(bool new_point, hkDynamicsContactMgr *dynamics_contact_mgr, hkShape const *contact_shape, bool reversed_normal, long havok_component_index, long rigid_body_index)
{
	match_assert(THIS_FILE, 586, havok_can_modify_state());
	match_assert(THIS_FILE, 587, dynamics_contact_mgr != NULL);
	match_assert(THIS_FILE, 588, havok_component_index != NONE);
	match_assert(THIS_FILE, 589, rigid_body_index != NONE);

	hkContactPoint *havok_contact_point = dynamics_contact_mgr->getContactPoint(m_contact_point_id);
	hkContactPointProperties *properties = dynamics_contact_mgr->getContactPointProperties(m_contact_point_id);
	real const k_significant_acceleration = 0.4f;

	match_assert(THIS_FILE, 595, havok_contact_point != NULL);
	match_assert(THIS_FILE, 596, properties != NULL);

	c_havok_component *havok_component = havok_component_get(havok_component_index);
	m_distance = havok_contact_point->getDistance();
	real_point3d_from_hkVector4(&m_position, &havok_contact_point->getPosition());
	real_vector3d_from_hkVector4(&m_normal, &havok_contact_point->getNormal());

	hkRigidBody *rigid_body = havok_component->get_rigid_body(rigid_body_index);
	hkRigidBodyCinfo::MotionType motion_type = rigid_body->getMotionType();
	real rigid_body_mass = havok_component->get_rigid_body_mass(rigid_body_index);
	real impulse_applied = ABS(properties->getImpulseApplied());
	if (!valid_real(impulse_applied))
	{
		impulse_applied = 0.0f;
	}

	match_assert(THIS_FILE, 616, motion_type!=hkRigidBodyCinfo::MOTION_INVALID);
	match_assert(THIS_FILE, 617, impulse_applied>=0.0f);
	match_assert(THIS_FILE, 618, rigid_body_mass>_valid_real_epsilon);

	m_instantaneous_acceleration_applied = impulse_applied / rigid_body_mass;
	if (reversed_normal)
	{
		scale_vector3d(&m_normal, -1.0f, &m_normal);
	}
	if (!reversed_normal)
	{
		update_contact_point_properties(properties, havok_component_index);
	}

	if (m_instantaneous_acceleration_applied > k_significant_acceleration || is_breakable_surface() || havok_component->is_last_velocity_clipping_active())
	{
		object_datum *object = (object_datum *)object_get_and_verify_type(havok_component->get_object_index(), NONE);
		object->object.physics_flags.set(_object_collision_damage_pending_bit, true);
	}

#ifdef DEBUG
	{
		real_point3d rigid_body_position;
		havok_component->get_rigid_body_position(rigid_body_index, &rigid_body_position);
		match_vassert(THIS_FILE, 648, distance_squared3d(&rigid_body_position, &m_position) < 1000000.0f, "sanity check: being 1000 WU from your rigid body is bad, very bad.");
	}
#endif

	if (!new_point && TEST_BIT(m_surface_flags, _collision_surface_conveyor_bit))
	{
		if (havok_component->get_rigid_body_conveyor_belt_state(get_rigid_body_index_a()) == c_havok_component::_conveyor_belt_state_moving && !havok_component->automatic_conveyor_motion_disabled())
		{
			hkRigidBody *conveyor_rigid_body = havok_component->get_rigid_body(get_rigid_body_index_a());
			hkVector4 rigid_body_moving_surface_velocity;
			real_vector3d conveyor_belt_velocity;
			havok_component->get_rigid_body_conveyor_belt_velocity(get_rigid_body_index_a(), &conveyor_belt_velocity);
			hkVector4_from_real_vector3d(&rigid_body_moving_surface_velocity, &conveyor_belt_velocity);
			hkSimdReal conveyor_scale(0.6f);
			rigid_body_moving_surface_velocity.mul4(conveyor_scale);
			if (rigid_body_moving_surface_velocity.lengthSquared3() > _valid_real_epsilon * _valid_real_epsilon)
			{
				hkVector4 desired_velocity_direction(rigid_body_moving_surface_velocity);
				hkVector4 current_point_velocity;
				hkVector4 impulse(rigid_body_moving_surface_velocity);
				conveyor_rigid_body->getPointVelocity(havok_contact_point->getPosition(), current_point_velocity);
				desired_velocity_direction.normalize3();
				real velocity_along_conveyor = current_point_velocity.dot3(desired_velocity_direction);
				hkVector4 component_in_velocity_direction(desired_velocity_direction);
				hkSimdReal direction_scale(velocity_along_conveyor);
				component_in_velocity_direction.mul4(direction_scale);
				impulse.sub4(component_in_velocity_direction);
				real const k_impulse_mass_scale = 0.2f;
				hkSimdReal impulse_scale(k_impulse_mass_scale * conveyor_rigid_body->getMass());
				impulse.mul4(impulse_scale);
				conveyor_rigid_body->applyPointImpulse(impulse, havok_contact_point->getPosition());
			}
		}
	}
}

void c_havok_contact_point::update_contact_point_properties(hkContactPointProperties *properties, long havok_component_index)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	long object_index = havok_component->get_object_index();
	bool has_friciton_override = false;

	match_assert(THIS_FILE, 702, havok_can_modify_state());

	if (TEST_FLAG(_object_mask_vehicle, object_get_type(object_index)))
	{
		vehicle_datum *vehicle = vehicle_get(object_index);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		if (vehicle_definition->vehicle.flags.test(_vehicle_frictionless_with_driver_bit))
		{
			has_friciton_override = vehicle->unit.motion_control_unit_index != NONE || vehicle->unit.flags.test(_unit_actively_controlled_bit);
		}
	}

	properties->setFriction(has_friciton_override ? 0.0f : m_friction);
	properties->setRestitution(m_restitution);
}

c_havok_component::c_havok_component(long object_index) :
	m_flags(0),
	m_object_index(object_index),
	m_last_back_step_tick(NONE),
	m_last_velocity_clipped_tick(-game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time)),
	m_last_velocity_clipped_change_in_speed(0.0f),
	m_object_postion_controlling_rigid_body_index(NONE),
	m_object_postion_controlling_node_index(NONE),
	m_phantom_power_scale(0),
	m_phantom_speed_scale(0),
	m_maximum_rigid_body_size(_rigid_body_size_default),
	m_impact_array_index(NONE),
	m_phantom_transform(),
	m_havok_rigid_bodies(),
	m_constraints(),
	m_havok_contact_points(),
	m_bodies_in_phantom(NULL),
	m_simple_shape_phantom(NULL),
	m_aabb_phantom(NULL)
{
	match_assert(THIS_FILE, 739, havok_can_modify_state());
	match_assert(THIS_FILE, 740, object_index != NONE);
	match_assert(THIS_FILE, 741, object_get(object_index) != NULL);
	match_assert(THIS_FILE, 742, !IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick));
}

c_havok_component::~c_havok_component()
{
	match_assert(THIS_FILE, 750, havok_can_modify_state());

	if (TEST_BIT(m_flags, _connected_to_world_bit))
	{
		disconnect_from_havok_world();
	}
	clear_rigid_bodies();

	if (m_bodies_in_phantom != NULL)
	{
		delete m_bodies_in_phantom;
		m_bodies_in_phantom = NULL;
	}

	match_assert(THIS_FILE, 765, m_simple_shape_phantom==NULL);
	match_assert(THIS_FILE, 766, m_aabb_phantom==NULL);
	match_assert(THIS_FILE, 767, m_impact_array_index==NONE);
}

hkRigidBody *c_havok_component::DEBUG_get_rigid_body(long rigid_body_index)
{
	return get_rigid_body(rigid_body_index);
}

#ifdef DEBUG
void c_havok_component::DEBUG_validate()
{
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		real_matrix4x3 matrix;
		get_rigid_body_transform(rigid_body_index, &matrix);
		match_assert_valid_real_matrix4x3(THIS_FILE, 786, &matrix);
	}
}
#endif

void c_havok_component::notify_back_stepped()
{
	m_last_back_step_tick = game_time_get();
}

long c_havok_component::get_last_back_step_tick() const
{
	return m_last_back_step_tick;
}

void c_havok_component::notify_matrices_clean()
{
	DEBUG_validate();
	SET_BIT(m_flags, _matrices_dirty_bit, false);
}

void c_havok_component::move_simple_shape_phantom(real_matrix4x3 const *matrix)
{
	match_assert(THIS_FILE, 818, havok_can_modify_state());

	if (m_simple_shape_phantom != NULL)
	{
		hkTransform havok_transform;
		hkTransform_from_matrix4x3(&havok_transform, matrix);
		m_simple_shape_phantom->setTransform(havok_transform);
	}
}

void c_havok_component::move_aabb_phantom(real_matrix4x3 const *matrix, real_rectangle3d const *aabb)
{
	match_assert(THIS_FILE, 835, havok_can_modify_state());
	match_assert(THIS_FILE, 836, aabb!=NULL);

	if (m_aabb_phantom != NULL)
	{
		hkVector4 center((aabb->x0 + aabb->x1) * 0.5f, (aabb->y0 + aabb->y1) * 0.5f, (aabb->z0 + aabb->z1) * 0.5f, 0.0f);
		hkVector4 half_extents((aabb->x1 - aabb->x0) * 0.5f, (aabb->y1 - aabb->y0) * 0.5f, (aabb->z1 - aabb->z0) * 0.5f, 0.0f);
		hkTransform havok_transform;
		hkAabb aabb_out;
		hkTransform_from_matrix4x3(&havok_transform, matrix);
		hkAabbUtil::calcAabb(havok_transform, half_extents, center, 0.0f, aabb_out);
		m_aabb_phantom->setAabb(aabb_out);
	}
}

void c_havok_component::notify_velocity_clipped(real change_in_speed, long rigid_body_index, hkContactPointAddedEvent *event)
{
	match_assert(THIS_FILE, 858, havok_can_modify_state());
	match_assert(THIS_FILE, 859, event!=NULL);

	short const count = 2;
	real restitutions[count];
	for (long body_index = 0; body_index < count; body_index++)
	{
		hkCdBody const *body = body_index == 0 ? &event->m_bodyA : &event->m_bodyB;
		hkRigidBody const *rigid_body = hkGetRigidBody(body->getRootCollidable());
		hkShape const *shape = body->getShape();
		real friction;
		c_global_material_type global_material_type;
		calculate_havok_shape_properties(shape, rigid_body, &friction, &restitutions[body_index], &global_material_type);
	}

	{
		real combined_restitution = hkMaterial::getCombinedRestitution(restitutions[0], restitutions[1]);
		change_in_speed *= combined_restitution;
		if (change_in_speed > m_last_velocity_clipped_change_in_speed || !is_last_velocity_clipping_active())
		{
			m_last_velocity_clipped_change_in_speed = change_in_speed;
		}
	}
	m_last_velocity_clipped_tick = game_time_get();
}

bool c_havok_component::is_last_velocity_clipping_active() const
{
	return IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick);
}

real c_havok_component::get_last_velocity_clipped_change_in_speed() const
{
	match_assert(THIS_FILE, 903, is_last_velocity_clipping_active());
	return m_last_velocity_clipped_change_in_speed;
}

void c_havok_component::expire_next_update_last_clipping_velocity()
{
	match_assert(THIS_FILE, 911, IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick));
	m_last_velocity_clipped_tick = game_time_get() - game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time) + 1;
	match_assert(THIS_FILE, 916, IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick));
	match_assert(THIS_FILE, 917, !IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick-1));
}

void c_havok_component::calculate_constraint_transforms(s_physics_model_instance const *instance, c_runtime_node_to_havok_component_rigid_body_index_mapping const *mapping, hkTransform *havok_transform_a, hkTransform *havok_transform_b, hkRigidBody **rigid_body_a, hkRigidBody **rigid_body_b, s_physics_model_constraint_bodies const *bodies)
{
	match_assert(THIS_FILE, 6120, havok_transform_a!=NULL);
	match_assert(THIS_FILE, 6121, havok_transform_b!=NULL);
	match_assert(THIS_FILE, 6122, rigid_body_a!=NULL);
	match_assert(THIS_FILE, 6123, rigid_body_b!=NULL);
	match_assert(THIS_FILE, 6124, bodies!=NULL);
	match_assert(THIS_FILE, 6125, havok_can_modify_state());

	{
		long havok_component_rigid_body_index_a = mapping->get_rigid_body_index(bodies->node_index_a);
		long havok_component_physics_model_rigid_body_index_count = get_physics_model_rigid_body_index_count(havok_component_rigid_body_index_a);
		s_physics_model_rigid_body *new_definition_rigid_body_zero = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_a, 0), s_physics_model_rigid_body);
		s_physics_model_rigid_body *new_definition_rigid_body;
		match_assert(THIS_FILE, 6133, havok_component_physics_model_rigid_body_index_count>0);

		for (long havok_component_physics_model_rigid_body_index = 0; havok_component_physics_model_rigid_body_index < havok_component_physics_model_rigid_body_index_count; havok_component_physics_model_rigid_body_index++)
		{
			new_definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_a, havok_component_physics_model_rigid_body_index), s_physics_model_rigid_body);
			if (new_definition_rigid_body->node_index == bodies->node_index_a)
			{
				break;
			}
		}
		match_assert(THIS_FILE, 6145, new_definition_rigid_body->node_index==bodies->node_index_a);

		if (new_definition_rigid_body_zero->node_index != bodies->node_index_a)
		{
			real_matrix4x3 local_transform;
			real_matrix4x3 transform;

			calculate_transform_between_nodes_on_rigid_body(havok_component_rigid_body_index_a, new_definition_rigid_body_zero->node_index, bodies->node_index_a, &local_transform);
			matrix4x3_multiply(&local_transform, &bodies->transform_a, &transform);
			hkTransform_from_matrix4x3(havok_transform_a, &transform);
		}
		else
		{
			hkTransform_from_matrix4x3(havok_transform_a, &bodies->transform_a);
		}
		*rigid_body_a = m_havok_rigid_bodies[havok_component_rigid_body_index_a].get_rigid_body();
	}

	long havok_component_rigid_body_index_b = bodies->node_index_b == NONE ? NONE : mapping->get_rigid_body_index(bodies->node_index_b);
	if (havok_component_rigid_body_index_b != NONE)
	{
		long havok_component_physics_model_rigid_body_index_count = get_physics_model_rigid_body_index_count(havok_component_rigid_body_index_b);
		s_physics_model_rigid_body *new_definition_rigid_body_zero = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_b, 0), s_physics_model_rigid_body);
		s_physics_model_rigid_body *new_definition_rigid_body;
		match_assert(THIS_FILE, 6172, havok_component_physics_model_rigid_body_index_count>0);

		for (long havok_component_physics_model_rigid_body_index = 0; havok_component_physics_model_rigid_body_index < havok_component_physics_model_rigid_body_index_count; havok_component_physics_model_rigid_body_index++)
		{
			new_definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_b, havok_component_physics_model_rigid_body_index), s_physics_model_rigid_body);
			if (new_definition_rigid_body->node_index == bodies->node_index_b)
			{
				break;
			}
		}
		match_assert(THIS_FILE, 6184, new_definition_rigid_body->node_index==bodies->node_index_b);

		if (new_definition_rigid_body_zero->node_index != bodies->node_index_b)
		{
			real_matrix4x3 local_transform;
			real_matrix4x3 transform;

			calculate_transform_between_nodes_on_rigid_body(havok_component_rigid_body_index_b, new_definition_rigid_body_zero->node_index, bodies->node_index_b, &local_transform);
			matrix4x3_multiply(&local_transform, &bodies->transform_b, &transform);
			hkTransform_from_matrix4x3(havok_transform_b, &transform);
		}
		else
		{
			hkTransform_from_matrix4x3(havok_transform_b, &bodies->transform_b);
		}
		*rigid_body_b = m_havok_rigid_bodies[havok_component_rigid_body_index_b].get_rigid_body();
	}
	else
	{
		match_assert(THIS_FILE, 6204, rigid_body_a!=NULL);
		havok_transform_b->setMul((*rigid_body_a)->getTransform(), *havok_transform_a);
		*rigid_body_b = g_havok_world->getFixedRigidBody();
	}
}

inline long c_havok_component::find_rigid_body_index_from_physics_model_rigid_body_index(long physics_model_rigid_body_index)
{
	long result_rigid_body_index = NONE;
	for (long rigid_body_index = 0; rigid_body_index < m_havok_rigid_bodies.getSize(); rigid_body_index++)
	{
		for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index); index++)
		{
			/* An original bug: this compares the index with itself instead of with the parameter. */
			long physics_model_rigid_body_iterator_index = get_physics_model_rigid_body_index(rigid_body_index, index);
			if (get_physics_model_rigid_body_index(rigid_body_index, index) == physics_model_rigid_body_iterator_index)
			{
				result_rigid_body_index = rigid_body_index;
				break;
			}
		}
	}
	return result_rigid_body_index;
}

void c_havok_component::render_debug(bool render_physics_model, bool render_contact_points, bool render_constraints, bool render_vehicle_physics, bool render_mass)
{
	real_argb_color const *override_color = NULL;

	if (is_connected_to_world() && get_rigid_body_count() > 0)
	{
#ifdef DEBUG
		if (get_last_back_step_tick() != NONE && get_last_back_step_tick() + 20 > game_time_get())
		{
			override_color = global_real_argb_pink;
		}
		if (m_last_velocity_clipped_tick + 20 > game_time_get())
		{
			override_color = global_real_argb_red;
		}
#endif

		if (render_physics_model)
		{
			for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
			{
				hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
				real_argb_color const *color;
				if (override_color)
				{
					color = override_color;
				}
				else if (rigid_body->isFixed())
				{
					color = global_real_argb_black;
				}
				else
				{
					color = rigid_body->isActive() ? global_real_argb_white : global_real_argb_grey;
				}

				match_assert(THIS_FILE, 1026, rigid_body->getCollidable()->getShape() != NULL);

				real_matrix4x3 matrix;
				matrix4x3_from_hkTransform(&matrix, &get_rigid_body(rigid_body_index)->getTransform());
				render_debug_physics_shape(rigid_body->getCollidable()->getShape(), &matrix, color);
			}
		}

		if (render_contact_points && records_contact_points())
		{
			for (long contact_point_index = 0; contact_point_index < get_contact_point_count(); contact_point_index++)
			{
				c_havok_contact_point *havok_contact_point = get_contact_point(contact_point_index);
				if (PIN(havok_contact_point->get_rigid_body_index_a(), 0, get_rigid_body_count() - 1) == havok_contact_point->get_rigid_body_index_a())
				{
					real_point3d const *position = havok_contact_point->get_position();
					real_vector3d const *normal = havok_contact_point->get_normal();
					real_point3d rigid_body_position;
					get_rigid_body_position(havok_contact_point->get_rigid_body_index_a(), &rigid_body_position);
					render_debug_vector(true, position, normal, 0.35f, global_real_argb_red);
					render_debug_sphere(true, position, 0.1f, havok_contact_point->get_contact_havok_component_index() == NONE ? global_real_argb_black : global_real_argb_blue);
					render_debug_line(true, position, &rigid_body_position, global_real_argb_black);
				}
			}
		}

		if (render_mass)
		{
			for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
			{
				real mass = havok_compute_definition_mass_from_runtime_mass(get_rigid_body_mass(rigid_body_index));
				char const *rigid_body_size_string = NULL;
				real_point3d position;
				real_point3d center_of_mass;
				get_rigid_body_position(rigid_body_index, &position);
				get_rigid_body_world_center_of_mass(rigid_body_index, &center_of_mass);

				match_assert(THIS_FILE, 1067, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);

				c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
				char buffer[1024];
				if (rigid_body->get_physics_model_rigid_body_index_count() > 0 && is_physics_model_havok_component())
				{
					object_datum *object = object_get(get_object_index());
					struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
					s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
					s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
					long maximum_rigid_body_size = _rigid_body_size_tiny;
					for (long physics_model_rigid_body_iterator_index = 0; physics_model_rigid_body_iterator_index < rigid_body->get_physics_model_rigid_body_index_count(); physics_model_rigid_body_iterator_index++)
					{
						s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body->get_physics_model_rigid_body_index(physics_model_rigid_body_iterator_index), s_physics_model_rigid_body);
						maximum_rigid_body_size = MAX(maximum_rigid_body_size, physics_model_rigid_body->rigid_body_size);
					}

					switch (maximum_rigid_body_size)
					{
					case _rigid_body_size_tiny:
						rigid_body_size_string = "tiny";
						break;
					case _rigid_body_size_small:
						rigid_body_size_string = "small";
						break;
					case _rigid_body_size_medium:
						rigid_body_size_string = "medium";
						break;
					case _rigid_body_size_large:
						rigid_body_size_string = "large";
						break;
					case _rigid_body_size_huge:
						rigid_body_size_string = "huge";
						break;
					case _rigid_body_size_extra_huge:
						rigid_body_size_string = "extra huge";
						break;
					default:
						match_unreachable(THIS_FILE, 1095);
						break;
					}
				}

				if (!is_active())
				{
					render_debug_string_at_point(&position, csnzprintf(buffer, sizeof(buffer), "%s%s mass: %.3f\n", rigid_body_size_string ? "size " : "", rigid_body_size_string ? rigid_body_size_string : "", mass / 1000.0f), global_real_argb_blue);
				}
				else
				{
					real_vector3d linear_velocity;
					/* an original bug: always the speed of the first rigid body, not of the one that the text is drawn at */
					get_rigid_body_linear_velocity(0, &linear_velocity);
					render_debug_string_at_point(&position, csnzprintf(buffer, sizeof(buffer), "%s%s mass: %.3f\n speed: %.3f", rigid_body_size_string ? "size " : "", rigid_body_size_string ? rigid_body_size_string : "", mass / 1000.0f, magnitude3d(&linear_velocity)), global_real_argb_blue);
				}
				render_debug_point(true, &center_of_mass, 2.25f, global_real_argb_aqua);
			}
		}

		if (render_constraints)
		{
			for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
			{
				c_constraint *constraint = get_constraint(constraint_index);
				constraint->render_debug();
			}
		}

		if (get_havok_constants()->havok_render_collision_damage)
		{
			long havok_component_index = object_get(get_object_index())->object.havok_component_index;
			real_point3d position;
			get_rigid_body_position(0, &position);

			match_assert(THIS_FILE, 1133, havok_component_get(havok_component_index)==this);

			char buffer[1024];
			if (c_debug_collision_damage_cache_entry::havok_component_applied_damage_in_cache_entry(havok_component_index))
			{
				render_debug_string_at_point(&position, csnzprintf(buffer, sizeof(buffer), "applied damage [%x]", havok_component_index), global_real_argb_blue);
			}
			if (c_debug_collision_damage_cache_entry::havok_component_recieved_damage_in_cache_entry(havok_component_index))
			{
				position.z += 0.5f;
				render_debug_string_at_point(&position, csnzprintf(buffer, sizeof(buffer), "received damage [%x]", havok_component_index), global_real_argb_blue);
			}
		}
	}
}

void c_havok_component::clear_rigid_bodies()
{
	match_assert(THIS_FILE, 1481, !TEST_BIT(m_flags, _connected_to_world_bit));
	match_assert(THIS_FILE, 1482, havok_can_modify_state());

	for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
	{
		c_constraint *constraint = get_constraint(constraint_index);
		constraint->get_constraint()->removeReference();
		constraint->~c_constraint();
	}

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		match_assert(THIS_FILE, 1495, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);

		c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
		hkRigidBody *havok_rigid_body = rigid_body->get_rigid_body();
		havok_entity_set_havok_component_index(havok_rigid_body, NONE);
		havok_entity_set_havok_component_rigid_body_index(havok_rigid_body, NONE);
		havok_rigid_body->removeReference();
		rigid_body->~c_rigid_body();
	}

	m_flags = 0;
	m_maximum_rigid_body_size = _rigid_body_size_default;
	m_object_postion_controlling_rigid_body_index = NONE;
	m_object_postion_controlling_node_index = NONE;
	m_havok_rigid_bodies.clear();
	m_constraints.clear();

	if (m_simple_shape_phantom != NULL)
	{
		match_assert(THIS_FILE, 1518, m_simple_shape_phantom->getReferenceCount()==1);
		m_simple_shape_phantom->removeReference();
		m_simple_shape_phantom = NULL;
	}

	if (m_aabb_phantom != NULL)
	{
		match_assert(THIS_FILE, 1526, m_aabb_phantom->getReferenceCount()==1);
		m_aabb_phantom->removeReference();
		m_aabb_phantom = NULL;
	}
}

void c_havok_component::get_rigid_body_position(long rigid_body_index, real_point3d *position)
{
	if (has_phantom_transform())
	{
		match_assert(THIS_FILE, 1735, position!=NULL);

		real_matrix4x3 matrix;
		get_rigid_body_transform(rigid_body_index, &matrix);
		*position = matrix.position;
	}
	else
	{
		real_point3d_from_hkVector4(position, &get_rigid_body(rigid_body_index)->getPosition());
	}
}

void c_havok_component::get_rigid_body_center_of_mass(long rigid_body_index, real_point3d *center_of_mass)
{
	real_point3d_from_hkVector4(center_of_mass, &get_rigid_body(rigid_body_index)->getCenterOfMassInWorld());
}

void c_havok_component::get_rigid_body_orientation(long rigid_body_index, real_orientation *orientation)
{
	match_assert(THIS_FILE, 1785, orientation!=NULL);

	if (has_phantom_transform())
	{
		hkTransform havok_transform(get_rigid_body(rigid_body_index)->getTransform());
		hkQuaternion havok_quaternion;
		havok_transform.setMulEq(*get_phantom_transform());
		havok_quaternion.set(havok_transform.getRotation());
		real_quaternion_from_hkQuaternion(&orientation->rotation, &havok_quaternion);
		real_point3d_from_hkVector4(&orientation->translation, &havok_transform.getTranslation());
		orientation->scale = 1.0f;
	}
	else
	{
		real_quaternion_from_hkQuaternion(&orientation->rotation, &get_rigid_body(rigid_body_index)->getRotation());
		real_point3d_from_hkVector4(&orientation->translation, &get_rigid_body(rigid_body_index)->getPosition());
		orientation->scale = 1.0f;
	}
}

void c_havok_component::get_rigid_body_linear_velocity(long rigid_body_index, real_vector3d *linear_velocity)
{
	match_assert(THIS_FILE, 1813, linear_velocity!=NULL);

	if (!get_rigid_body(rigid_body_index)->isFixed())
	{
		real_vector3d_from_hkVector4(linear_velocity, &get_rigid_body(rigid_body_index)->getLinearVelocity());
	}
	else
	{
		*linear_velocity = *global_zero_vector3d;
	}
}

void c_havok_component::get_rigid_body_linear_velocity_at_point(long rigid_body_index, real_vector3d *linear_velocity, real_point3d const *world_point)
{
	match_assert(THIS_FILE, 1832, linear_velocity != NULL);

	if (!get_rigid_body(rigid_body_index)->isFixed())
	{
		match_assert(THIS_FILE, 1836, world_point != NULL);

		hkVector4 havok_result;
		hkVector4 havok_world_point;
		hkVector4_from_real_point3d(&havok_world_point, world_point);
		get_rigid_body(rigid_body_index)->getPointVelocity(havok_world_point, havok_result);
		real_vector3d_from_hkVector4(linear_velocity, &havok_result);
	}
	else
	{
		*linear_velocity = *global_zero_vector3d;
	}
}

void c_havok_component::get_rigid_body_angular_velocity(long rigid_body_index, real_vector3d *angular_velocity)
{
	match_assert(THIS_FILE, 1858, angular_velocity!=NULL);

	if (!get_rigid_body(rigid_body_index)->isFixed())
	{
		real_vector3d_from_hkVector4(angular_velocity, &get_rigid_body(rigid_body_index)->getAngularVelocity());
	}
	else
	{
		*angular_velocity = *global_zero_vector3d;
	}
}

void c_havok_component::get_rigid_body_inverse_inertia_tensor(long rigid_body_index, real_matrix3x3 *inverse_inertia_tensor)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	hkRotation havok_inverse_inertia;
	rigid_body->getInertiaInvLocal(havok_inverse_inertia);
	matrix3x3_from_hkMatrix3(inverse_inertia_tensor, &havok_inverse_inertia);
}

void c_havok_component::get_rigid_body_inertia_tensor(long rigid_body_index, real_matrix3x3 *inertia_tensor)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	hkRotation havok_inertia;
	rigid_body->getInertiaLocal(havok_inertia);
	matrix3x3_from_hkMatrix3(inertia_tensor, &havok_inertia);
}

void c_havok_component::get_rigid_body_world_center_of_mass(long rigid_body_index, real_point3d *center_of_mass)
{
	match_assert(THIS_FILE, 1897, center_of_mass!=NULL);

	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	real_point3d_from_hkVector4(center_of_mass, &rigid_body->getCenterOfMassInWorld());
}

real c_havok_component::get_rigid_body_mass(long rigid_body_index)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	return MAX(1.0f, rigid_body->getMass());
}

real_vector3d const *c_havok_component::get_rigid_body_pre_simulation_linear_velocity(long rigid_body_index)
{
	match_assert(THIS_FILE, 1915, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_linear_velocity();
}

real_vector3d const *c_havok_component::get_rigid_body_pre_simulation_angular_velocity(long rigid_body_index)
{
	match_assert(THIS_FILE, 1925, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_angular_velocity();
}

real_point3d const *c_havok_component::get_rigid_body_pre_simulation_position(long rigid_body_index)
{
	match_assert(THIS_FILE, 1935, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_position();
}

hkCollidable *c_havok_component::get_rigid_body_collidable(long rigid_body_index)
{
	match_assert(THIS_FILE, 1945, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_rigid_body()->getCollidable();
}

bool c_havok_component::rigid_body_plays_impact_effects(long rigid_body_index)
{
	match_assert(THIS_FILE, 1955, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->plays_impact_effects();
}

bool c_havok_component::get_rigid_body_is_fixed(long rigid_body_index)
{
	match_assert(THIS_FILE, 1965, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->is_fixed();
}

bool c_havok_component::get_rigid_body_is_keyframed(long rigid_body_index)
{
	match_assert(THIS_FILE, 1975, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->is_keyframed();
}

e_rigid_body_size c_havok_component::get_maximum_rigid_body_size() const
{
	match_assert(THIS_FILE, 1985, IN_RANGE(m_maximum_rigid_body_size, 0, k_rigid_body_size_count-1));
	return (e_rigid_body_size)m_maximum_rigid_body_size;
}

c_havok_component::e_conveyor_belt_state c_havok_component::get_rigid_body_conveyor_belt_state(long rigid_body_index)
{
	match_assert(THIS_FILE, 1993, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
	return m_havok_rigid_bodies[rigid_body_index].get_conveyor_belt_state();
}

void c_havok_component::get_rigid_body_conveyor_belt_velocity(long rigid_body_index, real_vector3d *conveyor_belt_velocity)
{
	match_assert(THIS_FILE, 2002, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
	real_vector3d_from_hkVector4(conveyor_belt_velocity, m_havok_rigid_bodies[rigid_body_index].get_conveyor_belt_velocity());
}

void c_havok_component::update_rigid_body_conveyor_belt_state(long rigid_body_index)
{
	match_assert(THIS_FILE, 2010, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
	m_havok_rigid_bodies[rigid_body_index].update_conveyor_belt_state(rigid_body_index, this);
}

bool c_havok_component::rigid_body_is_shape_current_shape(long rigid_body_index, hkShape const *shape)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	if (rigid_body->getCollidable()->getShape()->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
	{
		hkConvexSweepShape const *sweep_shape = static_cast<hkConvexSweepShape const *>(rigid_body->getCollidable()->getShape());
		return sweep_shape == shape || sweep_shape->getChildShape() == shape;
	}
	else
	{
		return rigid_body->getCollidable()->getShape() == shape;
	}
}

void c_havok_component::set_rigid_body_transform(long rigid_body_index, real_matrix4x3 const *matrix)
{
	hkTransform havok_transform;
	match_assert(THIS_FILE, 2039, havok_can_modify_state());

	hkTransform_from_matrix4x3(&havok_transform, matrix);
	set_rigid_body_transform_internal(rigid_body_index, &havok_transform);
}

void c_havok_component::set_rigid_body_transform_internal(long rigid_body_index, hkTransform const *transform)
{
	hkTransform havok_transform(*transform);
	match_assert(THIS_FILE, 2053, havok_can_modify_state());

	if (has_phantom_transform())
	{
		hkTransform havok_inverse_transform;
		havok_inverse_transform.setInverse(*get_phantom_transform());
		havok_transform.setMulEq(havok_inverse_transform);
	}

	if (get_rigid_body(rigid_body_index)->isFixed() && TEST_BIT(m_flags, _connected_to_world_bit))
	{
		disconnect_from_havok_world();
		get_rigid_body(rigid_body_index)->setTransform(havok_transform);
		connect_to_havok_world();
	}
	else
	{
		get_rigid_body(rigid_body_index)->setTransform(havok_transform);
	}
}

void c_havok_component::set_rigid_body_linear_velocity(long rigid_body_index, real_vector3d const *linear_velocity)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	match_assert(THIS_FILE, 2084, havok_can_modify_state());

	if (!rigid_body->isFixed())
	{
		hkVector4 havok_linear_velocity;
		hkVector4_from_real_vector3d(&havok_linear_velocity, linear_velocity);
		rigid_body->setLinearVelocity(havok_linear_velocity);
	}
}

void c_havok_component::set_rigid_body_angular_velocity(long rigid_body_index, real_vector3d const *angular_velocity)
{
	match_assert(THIS_FILE, 2101, havok_can_modify_state());

	if (!has_infinite_inertia_tensor() && !get_rigid_body(rigid_body_index)->isFixed())
	{
		hkVector4 havok_angular_velocity;
		hkVector4_from_real_vector3d(&havok_angular_velocity, angular_velocity);
		get_rigid_body(rigid_body_index)->setAngularVelocity(havok_angular_velocity);
	}
}

void c_havok_component::set_rigid_body_simulation_island_flag(long rigid_body_index, long flag, bool value)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	s_havok_simulation_island *simulation_island = static_cast<s_havok_simulation_island *>(rigid_body->getSimulationIsland());
	match_assert(THIS_FILE, 2123, havok_can_modify_state());

	if (simulation_island != NULL)
	{
		if (simulation_island->flags_update_time != game_time_get())
		{
			simulation_island->flags = 0;
		}
		SET_BIT(simulation_island->flags, flag, value);
		simulation_island->flags_update_time = game_time_get();
	}
}

void c_havok_component::rigid_body_apply_hard_keyframe(long rigid_body_index, real_matrix4x3 const *matrix)
{
	real tick_rate = (real)game_tick_rate();
	hkTransform havok_transform;
	hkTransform_from_matrix4x3(&havok_transform, matrix);
	match_assert(THIS_FILE, 2148, havok_can_modify_state());

	if (has_phantom_transform())
	{
		hkTransform havok_inverse_transform;
		havok_inverse_transform.setInverse(*get_phantom_transform());
		havok_transform.setMulEq(havok_inverse_transform);
	}

	hkQuaternion quaternion(havok_transform.getRotation());
	hkKeyFrameUtility::applyHardKeyFrame(havok_transform.getTranslation(), quaternion, tick_rate, get_rigid_body(rigid_body_index));
}

void c_havok_component::rigid_body_apply_acceleration(long rigid_body_index, real_vector3d const *acceleration)
{
	match_assert(THIS_FILE, 2169, havok_can_modify_state());
	match_assert(THIS_FILE, 2170, acceleration);

	real_vector3d linear_velocity;
	get_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
	add_vectors3d(&linear_velocity, acceleration, &linear_velocity);
	set_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
}

void c_havok_component::rigid_body_apply_angular_acceleration(long rigid_body_index, real_vector3d const *angular_acceleration)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	hkVector4 havok_torque;
	match_assert(THIS_FILE, 2186, havok_can_modify_state());
	match_assert(THIS_FILE, 2187, angular_acceleration);

	hkVector4_from_real_vector3d(&havok_torque, angular_acceleration);
	havok_torque.mul4(rigid_body->getMass());
	rigid_body->applyTorque(havok_torque);
}

void c_havok_component::rigid_body_apply_acceleration_at_point(long rigid_body_index, real_point3d const *point, real_vector3d const *acceleration)
{
	match_assert(THIS_FILE, 2202, havok_can_modify_state());

	if (has_infinite_inertia_tensor())
	{
		rigid_body_apply_acceleration(rigid_body_index, acceleration);
	}
	else
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		hkVector4 havok_point;
		hkVector4 havok_impulse;
		match_assert(THIS_FILE, 2214, point);
		match_assert(THIS_FILE, 2215, acceleration);

		hkVector4_from_real_point3d(&havok_point, point);
		hkVector4_from_real_vector3d(&havok_impulse, acceleration);
		havok_impulse.mul4(rigid_body->getMass());
		rigid_body->getRigidMotion()->applyPointImpulse(havok_impulse, havok_point);
	}
}

real c_havok_component::rigid_body_calculate_radius(long rigid_body_index)
{
	match_assert(THIS_FILE, 2229, havok_can_modify_state());
	return calculate_havok_shape_bounding_sphere_radius(get_rigid_body(rigid_body_index)->getCollidable()->getShape());
}

void c_havok_component::disconnect_from_havok_world()
{
	match_assert(THIS_FILE, 2237, TEST_BIT(m_flags, _connected_to_world_bit));
	match_assert(THIS_FILE, 2238, havok_can_modify_state());

	for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
	{
		c_constraint *constraint = get_constraint(constraint_index);
		havok_world_remove_constraint(constraint->get_constraint());
	}

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		rigid_body->removeEntityActivationListener(c_entity_listener::get_global_entity_listener());
		if (records_contact_points() && !rigid_body->isFixed() && rigid_body->getMotionType() != hkRigidBodyCinfo::MOTION_KEYFRAMED)
		{
			rigid_body->removeCollisionListener(c_entity_listener::get_global_entity_listener());
		}
		havok_world_remove_entity(rigid_body);
	}

	if (m_bodies_in_phantom)
	{
		object_datum *object = object_get(get_object_index());
		object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
		for (long body_index = m_bodies_in_phantom->getSize() - 1; body_index >= 0; body_index--)
		{
			s_body_in_phantom *body = &(*m_bodies_in_phantom)[body_index];
			s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, body->physics_model_material_index, s_physics_model_material);
			s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
			if (body->object_index != NONE)
			{
				void *body_object = object_try_and_get_and_verify_type(body->object_index, _object_mask_all);
				if (body_object)
				{
					object_set_at_rest(body->object_index, false);
					if (TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_localizes_physics_bit) && (FLAG(object_get_type(body->object_index)) & _object_mask_biped))
					{
						biped_datum *biped = biped_get(body->object_index);
						if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground && biped->biped.physics.get_localized_physics_object_index() == get_object_index())
						{
							biped->biped.physics.set_localized_physics_object_index(NONE);
						}
					}
				}
			}
		}
		m_bodies_in_phantom->clear();
	}

	if (records_contact_points())
	{
		while (get_impact_count())
		{
			impact_delete(get_impact_datum_index(0));
		}
		m_havok_contact_points.clearAndDeallocate();
		match_assert(THIS_FILE, 2311, m_impact_array_index==NONE);
	}

	if (m_simple_shape_phantom)
	{
		match_assert(THIS_FILE, 2316, m_simple_shape_phantom->isAddedToWorld());
		havok_world_remove_phantom(m_simple_shape_phantom);
	}
	if (m_aabb_phantom)
	{
		match_assert(THIS_FILE, 2323, m_aabb_phantom->isAddedToWorld());
		havok_world_remove_phantom(m_aabb_phantom);
	}

	SET_BIT(m_flags, _connected_to_world_bit, false);
}

void c_havok_component::connect_to_havok_world()
{
	match_assert(THIS_FILE, 2336, havok_can_modify_state());

	if (m_aabb_phantom)
	{
		match_assert(THIS_FILE, 2340, !m_aabb_phantom->isAddedToWorld());
		havok_world_add_phantom(m_aabb_phantom);
	}
	if (m_simple_shape_phantom)
	{
		match_assert(THIS_FILE, 2347, !m_simple_shape_phantom->isAddedToWorld());
		havok_world_add_phantom(m_simple_shape_phantom);
	}

	class c_object_rigid_body_deactivator : public hkSpatialRigidBodyDeactivator
	{
	public:
		c_object_rigid_body_deactivator(hkRigidBody *rigid_body, long object_index) :
			hkSpatialRigidBodyDeactivator(rigid_body),
			m_object_index(object_index),
			m_rigid_body_index(havok_entity_get_havok_component_rigid_body_index(rigid_body))
		{
		}

		virtual hkBool shouldDeactivateHighFrequency(hkEntity const *entity)
		{
			return should_override_deactivaion() ? hkBool(false) : hkSpatialRigidBodyDeactivator::shouldDeactivateHighFrequency(entity);
		}

		virtual hkBool shouldDeactivateLowFrequency(hkEntity const *entity)
		{
			return should_override_deactivaion() ? hkBool(false) : hkSpatialRigidBodyDeactivator::shouldDeactivateLowFrequency(entity);
		}

	private:
		bool should_override_deactivaion()
		{
			object_datum *object = object_get(m_object_index);
			c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);
			bool conveyor_belt_stopped = havok_component->get_rigid_body_conveyor_belt_state(m_rigid_body_index) == _conveyor_belt_state_stopped ? true : false;
			bool result = false;

			switch (object_get_type(m_object_index))
			{
			case _object_type_vehicle:
				result = conveyor_belt_stopped || vehicle_should_override_deactivation(m_object_index);
				break;
			case _object_type_biped:
			{
				biped_datum *biped = biped_get(m_object_index);
				if (biped->biped.relaxation_state != _biped_relaxation_state_in_progress)
				{
					result = conveyor_belt_stopped || biped_should_override_deactivation(m_object_index);
				}
			}
			break;
			default:
				result = conveyor_belt_stopped;
			}

			return result;
		}

		long m_object_index;
		long m_rigid_body_index;
	};

	match_assert(THIS_FILE, 2414, !TEST_BIT(m_flags, _connected_to_world_bit));
	match_assert(THIS_FILE, 2415, m_impact_array_index==NONE);

	object_datum *object = object_get(get_object_index());
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		hkVector4 linear_velocity;
		hkVector4 angular_velocity;
		rigid_body->addEntityActivationListener(c_entity_listener::get_global_entity_listener());
		if (records_contact_points() && !rigid_body->isFixed() && rigid_body->getMotionType() != hkRigidBodyCinfo::MOTION_KEYFRAMED)
		{
			rigid_body->addCollisionListener(c_entity_listener::get_global_entity_listener());
			rigid_body->setProcessContactCallbackDelay(0);
		}
		havok_world_add_entity(rigid_body, object->object.physics_flags.test(_object_at_rest_bit));
		set_rigid_body_linear_velocity(rigid_body_index, &object->object.translational_velocity);
		set_rigid_body_angular_velocity(rigid_body_index, &object->object.angular_velocity);

		hkSpatialRigidBodyDeactivator *deactivator = new c_object_rigid_body_deactivator(rigid_body, get_object_index());
		if (is_physics_model_havok_component())
		{
			object_datum *object = object_get(get_object_index());
			object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
			if (physics_model->high_frequency_deactivator_scale != 1.0f || physics_model->low_frequency_deactivator_scale != 1.0f)
			{
				hkSpatialRigidBodyDeactivatorCinfo construction_info;
				deactivator->getCinfo(construction_info);
				construction_info.m_minHighFrequencyTranslation *= physics_model->high_frequency_deactivator_scale;
				construction_info.m_minHighFrequencyRotation *= physics_model->high_frequency_deactivator_scale;
				construction_info.m_minLowFrequencyTranslation *= physics_model->low_frequency_deactivator_scale;
				construction_info.m_minLowFrequencyRotation *= physics_model->low_frequency_deactivator_scale;
				deactivator->updateFromCinfo(construction_info);
			}
		}
		rigid_body->setDeactivator(deactivator);
		match_assert(THIS_FILE, 2472, deactivator->getReferenceCount()>1);
		deactivator->removeReference();
	}

	for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
	{
		c_constraint *constraint = get_constraint(constraint_index);
		havok_world_add_constraint(constraint->get_constraint());
	}

	SET_BIT(m_flags, _force_deactivated_bit, false);
	SET_BIT(m_flags, _connected_to_world_bit, true);
}

bool c_havok_component::is_connected_to_world()
{
	match_assert(THIS_FILE, 2494, havok_can_modify_state());

#ifdef DEBUG
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		if (TEST_BIT(m_flags, _connected_to_world_bit))
		{
			match_assert(THIS_FILE, 2504, rigid_body->getSimulationIsland() != NULL);
		}
		else
		{
			match_assert(THIS_FILE, 2508, rigid_body->getSimulationIsland() == NULL);
		}
	}
#endif

	match_vassert(THIS_FILE, 2512, TEST_BIT(m_flags, _connected_to_world_bit)==object_get(get_object_index())->object.physics_flags.test(_object_connected_to_physics_bit), "TEST_BIT(m_flags, _connected_to_world_bit)==TEST_FLAG(object_get(get_object_index())->object.physics_flags, _object_connected_to_physics_bit)");
	return TEST_BIT(m_flags, _connected_to_world_bit);
}

void c_havok_component::save_rigid_body_state(s_havok_component_rigid_body_state *state)
{
	state->m_valid_bitvector.clear();
	match_assert(THIS_FILE, 2524, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
		{
			long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			if (physics_model_rigid_body_index >= 0 && physics_model_rigid_body_index < k_maximum_rigid_bodies_per_physics_model)
			{
				state->m_valid_bitvector.set(physics_model_rigid_body_index, true);
				get_rigid_body_transform(rigid_body_index, &state->initial_rigid_body_transforms[physics_model_rigid_body_index]);
				get_rigid_body_linear_velocity(rigid_body_index, &state->initial_rigid_body_linear_velocities[physics_model_rigid_body_index]);
				get_rigid_body_angular_velocity(rigid_body_index, &state->initial_rigid_body_angular_velocities[physics_model_rigid_body_index]);
			}
		}
	}
}

void c_havok_component::restore_rigid_body_state(s_havok_component_rigid_body_state const *state)
{
	match_assert(THIS_FILE, 2550, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
		{
			long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			if (physics_model_rigid_body_index >= 0 && physics_model_rigid_body_index < k_maximum_rigid_bodies_per_physics_model && state->m_valid_bitvector.test(physics_model_rigid_body_index))
			{
				set_rigid_body_transform(rigid_body_index, &state->initial_rigid_body_transforms[physics_model_rigid_body_index]);
				set_rigid_body_linear_velocity(rigid_body_index, &state->initial_rigid_body_linear_velocities[physics_model_rigid_body_index]);
				set_rigid_body_angular_velocity(rigid_body_index, &state->initial_rigid_body_angular_velocities[physics_model_rigid_body_index]);
			}
		}
	}
}

bool c_havok_component::is_active()
{
	bool active = false;
	match_assert(THIS_FILE, 2577, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		if (rigid_body->isActive())
		{
			active = true;
			break;
		}
	}
	return active;
}

bool c_havok_component::is_active(long rigid_body_index)
{
	match_assert(THIS_FILE, 2597, havok_can_modify_state());
	return get_rigid_body(rigid_body_index)->isActive();
}

bool c_havok_component::is_force_deactivated()
{
	return TEST_BIT(m_flags, _force_deactivated_bit);
}

void c_havok_component::force_activate()
{
	match_assert(THIS_FILE, 2611, havok_can_modify_state());

	if (is_connected_to_world())
	{
		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
			rigid_body->forceActivate();
		}
	}
}

bool c_havok_component::has_dynamic_rigid_bodies()
{
#ifdef DEBUG
	bool has_dynamic_rigid_bodies = false;
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		if (rigid_body->getMotionType() != hkRigidBodyCinfo::MOTION_FIXED && rigid_body->getMotionType() != hkRigidBodyCinfo::MOTION_KEYFRAMED)
		{
			has_dynamic_rigid_bodies = true;
			break;
		}
	}

	match_assert(THIS_FILE, 2646, has_dynamic_rigid_bodies==TEST_BIT(m_flags, _has_dynamic_rigid_bodies_bit));
#endif
	return TEST_BIT(m_flags, _has_dynamic_rigid_bodies_bit);
}

bool c_havok_component::has_dynamic_object_position_controlling_rigid_body()
{
	long rigid_body_index = get_object_postion_controlling_rigid_body_index();
	bool has_dynamic_object_position_controlling_rigid_body = false;
	if (rigid_body_index != NONE)
	{
		has_dynamic_object_position_controlling_rigid_body = !get_rigid_body_is_keyframed(rigid_body_index) && !get_rigid_body_is_fixed(rigid_body_index);
	}
	return has_dynamic_object_position_controlling_rigid_body;
}

void c_havok_component::notify_activated(long havok_component_index)
{
	match_assert(THIS_FILE, 2670, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 2671, havok_can_modify_state());

	SET_BIT(m_flags, _force_deactivated_bit, false);
	object_wake(get_object_index());
	impacts_create_constraint_impacts_for_havok_component(havok_component_index);
}

void c_havok_component::notify_deactivated()
{
	match_assert(THIS_FILE, 2687, havok_can_modify_state());

	if (is_connected_to_world())
	{
		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			update_rigid_body_pre_simulation_state(rigid_body_index);
		}
	}
}

void c_havok_component::notify_force_deactivated()
{
	match_assert(THIS_FILE, 2703, havok_can_modify_state());
	SET_BIT(m_flags, _force_deactivated_bit, true);
}

void c_havok_component::notify_entity_entered_phantom_material(long havok_component_index, long rigid_body_index, hkRigidBody const *phantom_rigid_body, hkEntity const *entity, long physics_model_material_index)
{
	match_assert(THIS_FILE, 2756, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 2757, havok_can_modify_state());

	long body_havok_component_index = havok_entity_get_havok_component_index(entity);
	long body_rigid_body_index = havok_entity_get_havok_component_rigid_body_index(entity);
	if (body_havok_component_index != NONE && body_havok_component_index != havok_component_index && entity_belongs_in_phantom(havok_component_index, body_havok_component_index, body_rigid_body_index, physics_model_material_index))
	{
		c_havok_component *body_havok_component = havok_component_get(body_havok_component_index);
		long body_object_index = body_havok_component->get_object_index();
		if (!m_bodies_in_phantom)
		{
			m_bodies_in_phantom = new hkArray<s_body_in_phantom>();
		}

		match_assert(THIS_FILE, 2775, m_bodies_in_phantom!=NULL);

		hkArray<s_body_in_phantom> *bodies_in_phantom = m_bodies_in_phantom;
		s_body_in_phantom *matching_body = NULL;
		for (long body_index = 0; body_index < bodies_in_phantom->getSize(); body_index++)
		{
			s_body_in_phantom *body = &(*bodies_in_phantom)[body_index];
			if (body->object_index == body_object_index && body->self_rigid_body_index == rigid_body_index && body->rigid_body_index == body_rigid_body_index && body->physics_model_material_index == physics_model_material_index)
			{
				matching_body = body;
				break;
			}
		}

		if (!matching_body)
		{
			object_datum *object = object_get(get_object_index());
			object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
			s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_material_index, s_physics_model_material);
			s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
			matching_body = &bodies_in_phantom->expandOne();

			match_assert(THIS_FILE, 2807, IN_RANGE(physics_model_material_index, 0, CHAR_MAX));
			match_assert(THIS_FILE, 2808, IN_RANGE(body_rigid_body_index, 0, CHAR_MAX));

			matching_body->self_rigid_body_index = rigid_body_index;
			matching_body->physics_model_material_index = physics_model_material_index;
			matching_body->rigid_body_index = body_rigid_body_index;
			matching_body->reference_count = 0;
			matching_body->object_index = body_object_index;

			if (TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_localizes_physics_bit) && (FLAG(object_get_type(body_object_index)) & _object_mask_biped))
			{
				biped_datum *biped = biped_get(body_object_index);
				if (biped->biped.physics.get_localized_physics_object_index() == NONE)
				{
					biped->biped.physics.set_localized_physics_object_index(get_object_index());
				}
			}
		}

		match_assert(THIS_FILE, 2830, matching_body!=NULL);
		match_assert(THIS_FILE, 2831, IN_RANGE(matching_body->reference_count+1, 0, CHAR_MAX));

		matching_body->reference_count++;
	}
}

static bool entity_belongs_in_phantom(long havok_component_index, long body_havok_component_index, long body_rigid_body_index, long physics_model_material_index)
{
	bool in_phantom = false;

	match_assert(THIS_FILE, 2718, havok_can_modify_state());

	if (body_havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		object_datum *object = object_get(havok_component->get_object_index());
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
		s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_material_index, s_physics_model_material);
		s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
		c_havok_component *body_havok_component = havok_component_get(body_havok_component_index);
		object_header_datum *body_object_header = DATUM_GET(object_header_data, body_havok_component->get_object_index(), object_header_datum);
		object_datum *body_object = body_object_header->datum;
		e_rigid_body_size rigid_body_size = body_havok_component->get_maximum_rigid_body_size();
		bool is_player = (FLAG(body_object_header->type) & _object_mask_unit) && unit_get(body_havok_component->get_object_index())->unit.player_index != NONE ? true : false;
		bool is_dead_biped = (FLAG(body_object_header->type) & _object_mask_biped) && body_object->object.damage_flags.test(_object_dead_bit) ? true : false;

		if (rigid_body_size == _rigid_body_size_default || IN_RANGE(rigid_body_size, phantom_type->minimum_physics_size, phantom_type->maximum_physics_size))
		{
			if ((!is_player || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_players_bit)) &&
				(is_player || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_nonplayers_bit)) &&
				(!is_dead_biped || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_dead_bipeds_bit)) &&
				!TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_first_object_type_bit + body_object_header->type))
			{
				in_phantom = true;
			}
		}
	}

	return in_phantom;
}

void c_havok_component::notify_entity_left_phantom_material(long havok_component_index, long rigid_body_index, hkRigidBody const *phantom_rigid_body, hkEntity const *entity, long physics_model_material_index)
{
	match_assert(THIS_FILE, 2847, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 2848, havok_can_modify_state());

	long body_havok_component_index = havok_entity_get_havok_component_index(entity);
	long body_rigid_body_index = havok_entity_get_havok_component_rigid_body_index(entity);
	if (body_havok_component_index != NONE && body_havok_component_index != havok_component_index && m_bodies_in_phantom)
	{
		c_havok_component *body_havok_component = havok_component_get(body_havok_component_index);
		long body_object_index = body_havok_component->get_object_index();
		hkArray<s_body_in_phantom> *bodies_in_phantom = m_bodies_in_phantom;
		bool found = false;
		for (long body_index = 0; body_index < bodies_in_phantom->getSize(); body_index++)
		{
			s_body_in_phantom &body = (*bodies_in_phantom)[body_index];
			if (body.object_index == body_object_index && body.self_rigid_body_index == rigid_body_index && body.rigid_body_index == body_rigid_body_index && body.physics_model_material_index == physics_model_material_index)
			{
				match_assert(THIS_FILE, 2873, IN_RANGE(body.reference_count, 1, CHAR_MAX));

				body.reference_count--;
				found = true;
				if (body.reference_count == 0)
				{
					object_datum *object = object_get(get_object_index());
					object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
					s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
					s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
					s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_material_index, s_physics_model_material);
					s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
					bodies_in_phantom->removeAt(body_index);
					if (TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_localizes_physics_bit) && (FLAG(object_get_type(body_object_index)) & _object_mask_biped))
					{
						biped_datum *biped = biped_get(body_object_index);
						if (biped->biped.physics.get_localized_physics_object_index() == get_object_index())
						{
							biped->biped.physics.set_localized_physics_object_index(NONE);
						}
					}
				}
				break;
			}
		}

		if (bodies_in_phantom->getSize() == 0)
		{
			delete m_bodies_in_phantom;
			m_bodies_in_phantom = NULL;
		}
	}
}

void c_havok_component::update_phantom_physics_version()
{
	match_assert(THIS_FILE, 2980, havok_can_modify_state());

	if (TEST_BIT(m_flags, _has_phantom_shape_in_at_least_one_rigid_body_bit) || TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
	{
		if (!TEST_BIT(m_flags, _phantoms_powered_bit))
		{
			if (TEST_BIT(m_flags, _has_rigid_body_with_no_phantom_power_version_bit) && !TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
			{
				havok_object_rebuild(get_object_index());
			}
		}
		else if (TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
		{
			havok_object_rebuild(get_object_index(), FLAG(_phantoms_powered_bit));
		}
	}
}

void c_havok_component::update_phantoms(real power)
{
	match_assert(THIS_FILE, 3010, havok_can_modify_state());

	if (TEST_BIT(m_flags, _has_phantom_shape_in_at_least_one_rigid_body_bit) || TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
	{
		bool const phantom_on = !realcmp(power, 0.0f);
		bool const phantom_was_on = TEST_BIT(m_flags, _phantoms_powered_bit);
		bool const phantom_powered_up = phantom_on && !phantom_was_on;
		bool phantom_powered = false;
		real phantom_speed_scale = 0.0f;

		if (m_bodies_in_phantom && phantom_on)
		{
			object_datum *object = object_get(get_object_index());
			object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);

			for (long body_index = 0; body_index < m_bodies_in_phantom->getSize(); body_index++)
			{
				s_body_in_phantom *body = &(*m_bodies_in_phantom)[body_index];
				s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, body->physics_model_material_index, s_physics_model_material);
				s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
				object_datum *body_object = body->object_index != NONE ? object_try_and_get(body->object_index) : NULL;
				bool updated = false;

				if (body->object_index != NONE && body_object && body_object->object.havok_component_index != NONE)
				{
					c_havok_component *body_havok_component = havok_component_get(body_object->object.havok_component_index);

					/* an original bug: the last valid index is the count minus one; an index equal to the count reads past the end of the rigid bodies */
					if (IN_RANGE(body->rigid_body_index, 0, body_havok_component->get_rigid_body_count()))
					{
						bool const govern_velocity = true;
						bool const acceleration_as_force = TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_treat_accelerations_as_forces_bit);
						bool const negates_gravity = TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_negates_gravity_bit);
						bool const apply_acceleration_at_point = false;
						bool const force_active = (!get_rigid_body(body->self_rigid_body_index)->isFixed() && get_rigid_body(body->self_rigid_body_index)->isActive()) || phantom_powered_up;
						bool const should_accelerate = body_havok_component->get_rigid_body(body->rigid_body_index)->isActive() || force_active;
						bool const disable_linear_damping = TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_disable_linear_damping_bit);
						bool const disable_angular_damping = TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_disable_angular_damping_bit);
						object_marker marker;
						real_matrix4x3 *phantom_matrix = &marker.matrix;

						if (object_get_markers_by_string_id(get_object_index(), phantom_type->marker_name, &marker, 1) == 0)
						{
							object_get_world_matrix(get_object_index(), phantom_matrix);
						}

						if (should_accelerate)
						{
							real_vector3d linear_acceleration = *global_zero_vector3d;
							real_point3d point_of_acceleration = phantom_matrix->position;
							real_point3d center_of_mass;
							real_vector3d angular_velocity;
							real_vector3d linear_velocity;
							e_object_type object_type = object_get_type(body_havok_component->get_object_index());

							if (FLAG(object_type) & _object_mask_biped)
							{
								biped_effected_by_shape_phantom_this_tick(body_havok_component->get_object_index());
							}
							else if (FLAG(object_type) & _object_mask_creature)
							{
								creature_effected_by_shape_phantom_this_tick(body_havok_component->get_object_index());
							}

							body_havok_component->get_rigid_body_center_of_mass(body->rigid_body_index, &center_of_mass);
							body_havok_component->get_rigid_body_angular_velocity(body->rigid_body_index, &angular_velocity);
							if (apply_acceleration_at_point)
							{
								body_havok_component->get_rigid_body_linear_velocity_at_point(body->rigid_body_index, &linear_velocity, &point_of_acceleration);
							}
							else
							{
								body_havok_component->get_rigid_body_linear_velocity(body->rigid_body_index, &linear_velocity);
							}

							if (phantom_type->acceleration_towards_center != 0.0f && phantom_type->maximum_velocity_towards_center != 0.0f)
							{
								real phantom_scale;
								real_vector3d vector_to_target;
								real_vector3d normalized_vector_to_target;
								real_vector3d acceleration;

								vector_from_points3d(&center_of_mass, &phantom_matrix->position, &vector_to_target);
								normalized_vector_to_target = vector_to_target;

								real distance = normalize3d(&normalized_vector_to_target);
								if (distance == 0.0f)
								{
									normalized_vector_to_target = *global_up3d;
								}

								real velocity_towards_target = dot_product3d(&normalized_vector_to_target, &linear_velocity);
								real acceleration_magnitude = calculate_acceleration_magnitude_from_phantom(govern_velocity, acceleration_as_force, body_havok_component->get_rigid_body_mass(body->rigid_body_index), distance, phantom_type->acceleration_towards_center * power, velocity_towards_target, phantom_type->maximum_velocity_towards_center, phantom_type->linear_acceleration_dead_radius, phantom_type->hookes_law_e, disable_linear_damping, &phantom_scale);
								real acceleration_towards_center_per_tick = phantom_type->acceleration_towards_center * game_tick_length();

								scale_vector3d(&normalized_vector_to_target, acceleration_magnitude, &acceleration);
								if (!negates_gravity && acceleration_magnitude < acceleration_towards_center_per_tick)
								{
									real acceleration_delta = global_gravity_get() * game_tick_length();
									real remainder = acceleration_towards_center_per_tick - acceleration_magnitude;

									acceleration.k += MIN(acceleration_delta, remainder);
								}

								if (distance - phantom_type->linear_acceleration_dead_radius >= 0.0f)
								{
									real_vector3d velocity_towards_target_vector;
									real_vector3d velocity_not_towards_target_vector;

									scale_vector3d(&normalized_vector_to_target, velocity_towards_target, &velocity_towards_target_vector);
									subtract_vectors3d(&linear_velocity, &velocity_towards_target_vector, &velocity_not_towards_target_vector);

									real velocity_not_towards_target_vector_magnitude = magnitude3d(&velocity_not_towards_target_vector);
									if (ABS(velocity_not_towards_target_vector_magnitude) > _valid_real_epsilon)
									{
										if (velocity_not_towards_target_vector_magnitude > acceleration_towards_center_per_tick)
										{
											real_vector3d velocity_to_dampen;

											scale_vector3d(&velocity_not_towards_target_vector, 1.0f - (velocity_not_towards_target_vector_magnitude - ABS(acceleration_towards_center_per_tick)) / velocity_not_towards_target_vector_magnitude, &velocity_to_dampen);
											subtract_vectors3d(&acceleration, &velocity_to_dampen, &acceleration);
										}
										else
										{
											subtract_vectors3d(&acceleration, &velocity_not_towards_target_vector, &acceleration);
										}
									}

									phantom_speed_scale = MAX(phantom_speed_scale, phantom_scale);
									phantom_powered = true;
								}

								add_vectors3d(&acceleration, &linear_acceleration, &linear_acceleration);
							}

							if (phantom_type->acceleration_towards_axis != 0.0f && phantom_type->maximum_velocity_towards_axis != 0.0f)
							{
								real_vector3d normalized_vector_to_target_on_plane;
								real_vector3d vector_to_target;
								real_vector3d vector_to_target_forward_component;

								vector_from_points3d(&center_of_mass, &phantom_matrix->position, &vector_to_target);

								real dot = dot_product3d(&phantom_matrix->forward, &vector_to_target);
								scale_vector3d(&phantom_matrix->forward, dot, &vector_to_target_forward_component);
								subtract_vectors3d(&vector_to_target, &vector_to_target_forward_component, &normalized_vector_to_target_on_plane);

								real distance = normalize3d(&normalized_vector_to_target_on_plane);
								if (distance != 0.0f)
								{
									real phantom_scale;
									real_vector3d acceleration;

									if (apply_acceleration_at_point)
									{
										point_from_line3d(&phantom_matrix->position, &phantom_matrix->forward, dot, &point_of_acceleration);
										body_havok_component->get_rigid_body_linear_velocity_at_point(body->rigid_body_index, &linear_velocity, &point_of_acceleration);
									}

									real velocity_towards_axis = dot_product3d(&normalized_vector_to_target_on_plane, &linear_velocity);
									real acceleration_magnitude = calculate_acceleration_magnitude_from_phantom(govern_velocity, acceleration_as_force, body_havok_component->get_rigid_body_mass(body->rigid_body_index), distance, phantom_type->acceleration_towards_axis * power, velocity_towards_axis, phantom_type->maximum_velocity_towards_axis, phantom_type->linear_acceleration_dead_radius, phantom_type->hookes_law_e, disable_linear_damping, &phantom_scale);

									scale_vector3d(&normalized_vector_to_target_on_plane, acceleration_magnitude, &acceleration);
									if (distance - phantom_type->linear_acceleration_dead_radius >= 0.0f)
									{
										real dot_axis = dot_product3d(&phantom_matrix->forward, &linear_velocity);
										real_vector3d linear_velocity_on_plane;
										real_vector3d velocity_not_on_plane;
										real_vector3d linear_velocity_on_plane_not_towards_target;
										real_vector3d linear_velocity_on_plane_towards_target;

										scale_vector3d(&phantom_matrix->forward, dot_axis, &velocity_not_on_plane);
										subtract_vectors3d(&linear_velocity, &velocity_not_on_plane, &linear_velocity_on_plane);
										scale_vector3d(&normalized_vector_to_target_on_plane, velocity_towards_axis, &linear_velocity_on_plane_towards_target);
										subtract_vectors3d(&linear_velocity_on_plane, &linear_velocity_on_plane_towards_target, &linear_velocity_on_plane_not_towards_target);

										real velocity_on_plane_to_dampen = magnitude3d(&linear_velocity_on_plane_not_towards_target);
										if (ABS(velocity_on_plane_to_dampen) > _valid_real_epsilon)
										{
											if (velocity_on_plane_to_dampen > phantom_type->acceleration_towards_axis * game_tick_length())
											{
												real_vector3d velocity_to_dampen;

												scale_vector3d(&linear_velocity_on_plane_not_towards_target, 1.0f - (velocity_on_plane_to_dampen - ABS(phantom_type->acceleration_towards_axis) * game_tick_length()) / velocity_on_plane_to_dampen, &velocity_to_dampen);
												subtract_vectors3d(&acceleration, &velocity_to_dampen, &acceleration);
											}
											else
											{
												subtract_vectors3d(&acceleration, &linear_velocity_on_plane_not_towards_target, &acceleration);
											}
										}

										phantom_speed_scale = MAX(phantom_speed_scale, phantom_scale);
										phantom_powered = true;
									}

									add_vectors3d(&acceleration, &linear_acceleration, &linear_acceleration);
								}
							}

							if (phantom_type->acceleration_towards_direction != 0.0f && phantom_type->maximum_velocity_towards_direction != 0.0f)
							{
								real phantom_scale;
								real_vector3d acceleration;
								real velocity_in_direction = dot_product3d(&phantom_matrix->forward, &linear_velocity);
								real acceleration_magnitude = calculate_acceleration_magnitude_from_phantom(govern_velocity, acceleration_as_force, body_havok_component->get_rigid_body_mass(body->rigid_body_index), 10000.0f, phantom_type->acceleration_towards_direction * power, velocity_in_direction, phantom_type->maximum_velocity_towards_direction, phantom_type->linear_acceleration_dead_radius, phantom_type->hookes_law_e, disable_linear_damping, &phantom_scale);

								scale_vector3d(&phantom_matrix->forward, acceleration_magnitude, &acceleration);
								add_vectors3d(&acceleration, &linear_acceleration, &linear_acceleration);
								phantom_speed_scale = MAX(phantom_speed_scale, phantom_scale);
								phantom_powered = true;
							}

							if (negates_gravity)
							{
								linear_acceleration.k += global_gravity_get() * game_tick_length();
							}

							if (apply_acceleration_at_point)
							{
								body_havok_component->rigid_body_apply_acceleration_at_point(body->rigid_body_index, &point_of_acceleration, &linear_acceleration);
							}
							else
							{
								body_havok_component->rigid_body_apply_acceleration(body->rigid_body_index, &linear_acceleration);
							}

							if (!body_havok_component->has_infinite_inertia_tensor())
							{
								real_vector3d angular_acceleration;

								if (phantom_type->alignment_marker_name != _string_id_default)
								{
									if (object_get_markers_by_string_id(get_object_index(), phantom_type->alignment_marker_name, &marker, 1) != 0)
									{
										phantom_matrix = &marker.matrix;
									}
								}

								angular_acceleration = *global_zero_vector3d;
								if (phantom_type->alignment_angular_acceleration != 0.0f && phantom_type->maximum_alignment_angular_velocity != 0.0f)
								{
									real phantom_scale;
									real angle;
									real_quaternion rotation_quaternion;
									real_matrix4x3 current_transform;
									real_matrix3x3 rotation;
									real_matrix3x3 const *desired_rotation = &phantom_matrix->matrix3x3;
									real_vector3d axis;

									body_havok_component->get_rigid_body_transform(body->rigid_body_index, &current_transform);
									matrix3x3_transpose(&current_transform.matrix3x3, &current_transform.matrix3x3);
									matrix3x3_multiply(desired_rotation, &current_transform.matrix3x3, &rotation);
									matrix3x3_rotation_to_quaternion(&rotation, &rotation_quaternion);
									quaternion_to_angle_and_vector(&rotation_quaternion, &angle, &axis);

									real velocity_in_direction = dot_product3d(&angular_velocity, &axis);
									real acceleration_magnitude = calculate_acceleration_magnitude_from_phantom(govern_velocity, acceleration_as_force, body_havok_component->get_rigid_body_mass(body->rigid_body_index), angle, phantom_type->alignment_angular_acceleration * power, velocity_in_direction, phantom_type->maximum_alignment_angular_velocity, 0.0f, phantom_type->angular_hookes_law_e, disable_angular_damping, &phantom_scale);

									{
										real_vector3d velocity_in_direction_vector;
										real_vector3d deceleration;
										real_vector3d velocity_not_in_diretion_vector;

										scale_vector3d(&axis, acceleration_magnitude, &angular_acceleration);
										scale_vector3d(&axis, velocity_in_direction, &velocity_in_direction_vector);
										subtract_vectors3d(&angular_velocity, &velocity_in_direction_vector, &velocity_not_in_diretion_vector);
										limit3d(&velocity_not_in_diretion_vector, phantom_type->alignment_angular_acceleration * game_tick_length());
										scale_vector3d(&velocity_not_in_diretion_vector, -1.0f, &deceleration);
										add_vectors3d(&angular_acceleration, &deceleration, &angular_acceleration);
									}

									phantom_speed_scale = MAX(phantom_speed_scale, phantom_scale);
									phantom_powered = true;
								}

								add_vectors3d(&angular_velocity, &angular_acceleration, &angular_velocity);
								body_havok_component->set_rigid_body_angular_velocity(body->rigid_body_index, &angular_velocity);
							}
						}

						updated = true;
					}
				}

				if (!updated)
				{
					match_assert(THIS_FILE, 3373, m_bodies_in_phantom!=NULL);
					m_bodies_in_phantom->removeAt(body_index);
					body_index--;
				}
			}
		}

		if (m_bodies_in_phantom && m_bodies_in_phantom->getSize() == 0)
		{
			delete m_bodies_in_phantom;
			m_bodies_in_phantom = NULL;
		}

		real const k_time_to_power_up = 0.5f;
		real const k_time_to_speed_up = 0.5f;
		long power_change_per_tick = game_seconds_to_ticks_round(k_time_to_power_up);
		long speed_change_per_tick = game_seconds_to_ticks_round(k_time_to_speed_up);
		long long_phantom_power_scale = m_phantom_power_scale;
		long long_phantom_speed_scale = m_phantom_speed_scale;

		if (phantom_powered)
		{
			long desired_phantom_speed_scale = (long)(PIN(phantom_speed_scale, 0.0f, 1.0f) * UNSIGNED_CHAR_MAX);

			if (desired_phantom_speed_scale == long_phantom_speed_scale)
			{
			}
			else if (desired_phantom_speed_scale > long_phantom_speed_scale)
			{
				long_phantom_speed_scale = MIN(long_phantom_speed_scale + speed_change_per_tick, desired_phantom_speed_scale);
			}
			else
			{
				/* an original bug: MAX was meant; the scale drops to the new value at once, or even below it, instead of step by step */
				long_phantom_speed_scale = MIN(long_phantom_speed_scale - speed_change_per_tick, desired_phantom_speed_scale);
			}

			long_phantom_power_scale += power_change_per_tick;
		}
		else
		{
			long_phantom_power_scale -= power_change_per_tick;
			long_phantom_speed_scale -= speed_change_per_tick;
		}

		m_phantom_power_scale = PIN(long_phantom_power_scale, 0, UNSIGNED_CHAR_MAX);
		m_phantom_speed_scale = PIN(long_phantom_speed_scale, 0, UNSIGNED_CHAR_MAX);
		SET_FLAG(m_flags, _phantoms_powered_bit, phantom_on);
	}
}

bool c_havok_component::compute_function_value(string_id function, real *value, bool *active)
{
	bool result = true;
	match_assert(THIS_FILE, 3436, value!=NULL);

	switch (function)
	{
	case _string_id_phantom_power:
		*value = (real)m_phantom_power_scale / 255.0f;
		break;
	case _string_id_phantom_speed:
		*value = (real)m_phantom_speed_scale / 255.0f;
		break;
	case _string_id_phantom_on:
		*value = TEST_BIT(m_flags, _phantoms_powered_bit) ? 1.0f : 0.0f;
		break;
	default:
		result = false;
		break;
	}

	if (result)
	{
		*active = *value > 0.0f;
	}
	return result;
}

hkSimpleShapePhantom *c_havok_component::get_simple_shape_phantom()
{
	return is_connected_to_world() ? m_simple_shape_phantom : NULL;
}

hkAabbPhantom *c_havok_component::get_aabb_phantom()
{
	return is_connected_to_world() ? m_aabb_phantom : NULL;
}

void c_havok_component::scale_constraint_limits(long constraint_index, real scale)
{
	c_constraint *constraint = &m_constraints[constraint_index];
	object_datum *object = object_get(get_object_index());
	object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
	s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
	real friction = 0.0f;

	match_assert(THIS_FILE, 3490, havok_can_modify_state());

	for (long edge_index = 0; edge_index < physics_model->node_constraint_edges.count; edge_index++)
	{
		s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&physics_model->node_constraint_edges, edge_index, s_physics_model_node_constraint_edge);
		for (long index = 0; index < edge->constraint_references.count; index++)
		{
			s_physics_model_node_constraint_edge_constraint *edge_constraint = TAG_BLOCK_GET_ELEMENT(&edge->constraint_references, index, s_physics_model_node_constraint_edge_constraint);
			if (edge_constraint->constraint_reference.constraint_type == constraint->get_constraint_type() && edge_constraint->constraint_reference.constraint_type_index == constraint->get_constraint_type_index())
			{
				friction = edge_constraint->friction;
				break;
			}
		}
	}

	switch (constraint->get_constraint_type())
	{
	case _physics_model_constraint_type_limited_hinge:
	{
		s_physics_model_limited_hinge_constraint *limited_hinge_definition = TAG_BLOCK_GET_ELEMENT(&physics_model->limited_hinge_constraints, constraint->get_constraint_type_index(), s_physics_model_limited_hinge_constraint);
		hkLimitedHingeConstraint *limited_hinge_constraint = static_cast<hkLimitedHingeConstraint *>(constraint->get_constraint());
		limited_hinge_constraint->setMaxFrictionTorque(scale * (friction != 0.0f ? friction : limited_hinge_definition->limit_friction));
		limited_hinge_constraint->setMinAngularLimit(scale * k_degrees_to_radians * MIN(-limited_hinge_definition->limit_min_angle, -limited_hinge_definition->limit_max_angle));
		limited_hinge_constraint->setMaxAngularLimit(scale * k_degrees_to_radians * MAX(-limited_hinge_definition->limit_min_angle, -limited_hinge_definition->limit_max_angle));
		break;
	}
	case _physics_model_constraint_type_ragdoll:
	{
		s_physics_model_ragdoll_constraint *ragdoll_definition = TAG_BLOCK_GET_ELEMENT(&physics_model->ragdoll_constraints, constraint->get_constraint_type_index(), s_physics_model_ragdoll_constraint);
		hkRagdollConstraint *ragdoll_constraint = static_cast<hkRagdollConstraint *>(constraint->get_constraint());
		ragdoll_constraint->setTwistMinAngularLimit(scale * k_degrees_to_radians * MIN(ragdoll_definition->min_twist, ragdoll_definition->max_twist));
		ragdoll_constraint->setTwistMaxAngularLimit(scale * k_degrees_to_radians * MAX(ragdoll_definition->min_twist, ragdoll_definition->max_twist));
		ragdoll_constraint->setPlaneMinAngularLimit(scale * k_degrees_to_radians * MIN(ragdoll_definition->min_plane, ragdoll_definition->max_plane));
		ragdoll_constraint->setPlaneMaxAngularLimit(scale * k_degrees_to_radians * MAX(ragdoll_definition->min_plane, ragdoll_definition->max_plane));
		ragdoll_constraint->setConeMinAngularLimit(scale * k_degrees_to_radians * MAX(ragdoll_definition->min_cone, ragdoll_definition->max_cone));
		ragdoll_constraint->setMaxFrictionTorque(scale * (friction != 0.0f ? friction : ragdoll_definition->max_friction_torque));
		break;
	}
	}
}

long c_havok_component::calculate_heap_memory_usage(long *contact_point_memory, long *rigid_body_memory, long *constaint_memory, long *phantom_memory)
{
	match_assert(THIS_FILE, 3573, contact_point_memory!=NULL);
	match_assert(THIS_FILE, 3574, rigid_body_memory!=NULL);
	match_assert(THIS_FILE, 3575, constaint_memory!=NULL);
	match_assert(THIS_FILE, 3576, phantom_memory!=NULL);

	*contact_point_memory = get_contact_point_count() * sizeof(s_contact_point_buffer);
	*constaint_memory = m_constraints.getCapacity() * sizeof(c_constraint);
	*phantom_memory = (m_bodies_in_phantom == NULL ? 0 : m_bodies_in_phantom->getCapacity()) * sizeof(s_body_in_phantom);
	*rigid_body_memory = m_havok_rigid_bodies.getCapacity() * sizeof(c_rigid_body);

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		long physics_model_rigid_body_count = get_physics_model_rigid_body_index_count(rigid_body_index);
		if (physics_model_rigid_body_count > 4)
		{
			*rigid_body_memory += ((physics_model_rigid_body_count + 3) >> 2) * 4;
		}
	}

	return *contact_point_memory + *constaint_memory + *phantom_memory + *rigid_body_memory;
}

void c_havok_component::body_slam_object_node_matrices(c_static_flags<MAXIMUM_NODES_PER_MODEL> *simulation_controlled_nodes_bit_vector, real z_offset)
{
	match_assert(THIS_FILE, 3600, simulation_controlled_nodes_bit_vector!=NULL);
	match_assert(THIS_FILE, 3601, havok_can_modify_state());

	if (!is_one_body_object_space_component() && get_rigid_body_count() > 0)
	{
		object_datum *object = object_get(get_object_index());
		object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model->render_model.index);
		c_static_flags<MAXIMUM_NODES_PER_MODEL> nodes_to_be_physically_controlled;
		long node_orientations_count = 0;
		real_orientation *node_orientations = NULL;
		bool any_nodes_body_slammed = false;

		match_assert(THIS_FILE, 3616, IN_RANGE(physics_model->nodes.count, 0, MAXIMUM_NODES_PER_MODEL));

		nodes_to_be_physically_controlled.clear();
		if (object_can_interpolate(get_object_index()))
		{
			node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(get_object_index(), object, &object->object.node_orientations, sizeof(real_orientation), &node_orientations_count);
		}

		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			long root_physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			s_physics_model_rigid_body *root_physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, root_physics_model_rigid_body_index, s_physics_model_rigid_body);
			if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
			{
				for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index); index++)
				{
					long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, index);
					s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body);

					match_assert(THIS_FILE, 3637, IN_RANGE(physics_model_rigid_body->node_index, 0, physics_model->nodes.count-1));

					if (physics_model_rigid_body->node_index != NONE && !get_rigid_body_is_keyframed(rigid_body_index) && !simulation_controlled_nodes_bit_vector->test(physics_model_rigid_body->node_index))
					{
						long node_index = physics_model_rigid_body->node_index;
						bool child_of_root_node = false;
						while (node_index != NONE)
						{
							s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, node_index, s_physics_model_node);
							if (node_index == root_physics_model_rigid_body->node_index)
							{
								child_of_root_node = true;
								break;
							}
							node_index = node->parent_node_index;
						}

						if (!child_of_root_node || physics_model_rigid_body->node_index == root_physics_model_rigid_body->node_index)
						{
							s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, physics_model_rigid_body->node_index, s_physics_model_node);
							long parent_node_index = node->parent_node_index;
							real_matrix4x3 *node_matrix = object_get_node_matrix(get_object_index(), physics_model_rigid_body->node_index);
							get_rigid_body_transform(rigid_body_index, node_matrix);
							node_matrix->position.z += z_offset;
							if (physics_model_rigid_body->node_index != root_physics_model_rigid_body->node_index)
							{
								hkRigidBody const *rigid_body = get_rigid_body(rigid_body_index);
								hkShape const *shape = rigid_body->getCollidable()->getShape();

								match_assert(THIS_FILE, 3677, shape->getType()==HK_SHAPE_LIST);

								hkListShape const *list_shape = (hkListShape const *)shape;
								hkShapeCollection::AllocBuffer buffer;
								hkShape const *child_shape = list_shape->getChildShape(index, buffer);

								match_assert(THIS_FILE, 3682, child_shape->getType()==HK_SHAPE_TRANSFORM);

								hkTransformShape const *transform_shape = (hkTransformShape const *)child_shape;
								real_matrix4x3 local_transform;
								matrix4x3_from_hkTransform(&local_transform, &transform_shape->getTransform());
								matrix4x3_multiply(node_matrix, &local_transform, node_matrix);
							}
							any_nodes_body_slammed = true;

							match_assert(THIS_FILE, 3693, IN_RANGE(physics_model_rigid_body->node_index, 0, MAXIMUM_NODES_PER_MODEL-1));

							simulation_controlled_nodes_bit_vector->set(physics_model_rigid_body->node_index, true);
							nodes_to_be_physically_controlled.set(physics_model_rigid_body->node_index, true);
							while (parent_node_index != NONE)
							{
								s_physics_model_node *parent_node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, parent_node_index, s_physics_model_node);
								nodes_to_be_physically_controlled.set(parent_node_index, true);
								parent_node_index = parent_node->parent_node_index;
							}
						}
					}
				}
			}
		}

		if (any_nodes_body_slammed && render_model->nodes.count > 0)
		{
			body_slam_unsimulated_nodes_recursive(0, simulation_controlled_nodes_bit_vector, &nodes_to_be_physically_controlled, node_orientations, node_orientations_count);
		}
	}
}

void c_havok_component::body_slam_unsimulated_nodes_recursive(long node_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> *simulation_controlled_nodes_bit_vector, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *desired_simulation_controlled_nodes_bit_vector, real_orientation *node_orientations, long node_orientations_count)
{
	object_datum *object = object_get(get_object_index());
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
	s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
	s_physics_model_node *physics_node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, node_index, s_physics_model_node);
	render_model_definition *render_model_definition = (::render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model->render_model.index);

	match_assert(THIS_FILE, 3736, havok_can_modify_state());
	match_assert(THIS_FILE, 3737, desired_simulation_controlled_nodes_bit_vector!=NULL);
	match_assert(THIS_FILE, 3738, simulation_controlled_nodes_bit_vector!=NULL);
	match_assert(THIS_FILE, 3739, IN_RANGE(node_index, 0, physics_model->nodes.count));

	if (physics_node->parent_node_index != NONE)
	{
		if (simulation_controlled_nodes_bit_vector->test(node_index))
		{
			if (node_orientations)
			{
				real_matrix4x3 *parent_transform = object_get_node_matrix(get_object_index(), physics_node->parent_node_index);
				real_matrix4x3 *transform = object_get_node_matrix(get_object_index(), node_index);

				match_assert(THIS_FILE, 3752, IN_RANGE(node_index, 0, node_orientations_count-1));

				real_matrix4x3 inverse_parent;
				real_matrix4x3 local_transform;
				matrix4x3_inverse(parent_transform, &inverse_parent);
				matrix4x3_multiply(&inverse_parent, transform, &local_transform);
				matrix4x3_to_orientation(&local_transform, &node_orientations[node_index]);
			}
		}
		else if (desired_simulation_controlled_nodes_bit_vector->test(node_index))
		{
			struct render_model_node *render_model_node = TAG_BLOCK_GET_ELEMENT(&render_model_definition->nodes, node_index, struct render_model_node);
			real_matrix4x3 *parent_transform = object_get_node_matrix(get_object_index(), physics_node->parent_node_index);
			real_matrix4x3 *matrix = object_get_node_matrix(get_object_index(), node_index);
			matrix4x3_rotation_from_quaternion(matrix, &render_model_node->default_rotation);
			matrix->position = render_model_node->default_translation;
			matrix4x3_multiply(parent_transform, matrix, matrix);
			simulation_controlled_nodes_bit_vector->set(node_index, true);
			if (node_orientations)
			{
				match_assert(THIS_FILE, 3772, IN_RANGE(node_index, 0, node_orientations_count-1));

				node_orientations[node_index].rotation = render_model_node->default_rotation;
				node_orientations[node_index].translation = render_model_node->default_translation;
				node_orientations[node_index].scale = 1.0f;
			}
		}
	}

	long child_node_index = physics_node->first_child_node_index;
	while (child_node_index != NONE)
	{
		s_physics_model_node *child_physics_node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, child_node_index, s_physics_model_node);
		body_slam_unsimulated_nodes_recursive(child_node_index, simulation_controlled_nodes_bit_vector, desired_simulation_controlled_nodes_bit_vector, node_orientations, node_orientations_count);
		child_node_index = child_physics_node->next_sibling_node_index;
	}
}

void c_havok_component::align_rigid_bodies_to_object_tranform(long havok_component_index)
{
	match_assert(THIS_FILE, 3797, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 3798, havok_can_modify_state());

	if (is_constrained_to_world_bit())
	{
		bool was_connected_to_world = is_connected_to_world();

		if (!game_in_editor())
		{
			error(_error_category_objects, _error_delayed, "setting the position of an object at run time that is constrained to the world (%s)",
				object_describe(get_object_index()));
		}

		if (was_connected_to_world)
		{
			disconnect_from_havok_world();
		}

		clear_rigid_bodies();
		object_compute_node_matrices(get_object_index());
		havok_component_construct_rigid_bodies(havok_component_index);

		if (was_connected_to_world)
		{
			connect_to_havok_world();
		}
	}
	else if (is_one_body_object_space_component())
	{
		real_matrix4x3 object_matrix;
		real z_offset;

		match_assert(THIS_FILE, 3829, get_rigid_body_count()==1);
		object_get_world_matrix(get_object_index(), &object_matrix);

		if (TEST_FLAG(_object_mask_biped, object_get_type(get_object_index())) &&
			biped_calculate_invisible_crouched_uber_melee_z_offset(get_object_index(), &z_offset))
		{
			object_matrix.position.z -= z_offset;
		}
		set_rigid_body_transform(0, &object_matrix);
	}
	else
	{
		real_matrix4x3 old_object_matrix;
		real_matrix4x3 object_matrix;
		real_matrix4x3 inverse_old_object_matrix;
		real_matrix4x3 transform;

		calculate_object_transform(&old_object_matrix);
		object_get_world_matrix(get_object_index(), &object_matrix);
		matrix4x3_inverse(&old_object_matrix, &inverse_old_object_matrix);
		matrix4x3_multiply(&object_matrix, &inverse_old_object_matrix, &transform);
		match_assert_valid_real_matrix4x3(THIS_FILE, 3859, &transform);

		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			real_matrix4x3 matrix;
			real_matrix4x3 transformed_matrix;

			get_rigid_body_transform(rigid_body_index, &matrix);
			match_assert_valid_real_matrix4x3(THIS_FILE, 3868, &matrix);
			matrix4x3_multiply(&transform, &matrix, &transformed_matrix);

			/* Repeated alignment accumulates error: make the axes perpendicular again. */
			if (TEST_BIT(m_flags, _matrices_dirty_bit) || game_in_editor())
			{
				real_vector3d component;

				normalize3d(&transformed_matrix.forward);
				normalize3d(&transformed_matrix.left);
				normalize3d(&transformed_matrix.up);

				real scale = dot_product3d(&transformed_matrix.up, &transformed_matrix.forward);
				scale_vector3d(&transformed_matrix.forward, scale, &component);
				subtract_vectors3d(&transformed_matrix.up, &component, &transformed_matrix.up);
				normalize3d(&transformed_matrix.up);
				cross_product3d(&transformed_matrix.up, &transformed_matrix.forward, &transformed_matrix.left);
				normalize3d(&transformed_matrix.left);
			}
			match_assert_valid_real_matrix4x3(THIS_FILE, 3889, &transformed_matrix);
			set_rigid_body_transform(rigid_body_index, &transformed_matrix);
		}

		SET_BIT(m_flags, _matrices_dirty_bit, true);
	}
}

void c_havok_component::calculate_object_transform(real_matrix4x3 *object_transform)
{
	real_matrix4x3 object_space_rigid_body_transform;
	match_assert(THIS_FILE, 3905, havok_can_modify_state());

	if (get_object_postion_controlling_rigid_body_index() != NONE)
	{
		get_rigid_body_transform(get_object_postion_controlling_rigid_body_index(), &object_space_rigid_body_transform);
	}
	else
	{
		object_get_world_matrix(get_object_index(), &object_space_rigid_body_transform);
	}
	calculate_object_transform(object_transform, &object_space_rigid_body_transform);
}

void c_havok_component::calculate_object_transform(real_matrix4x3 *object_transform, real_matrix4x3 const *object_space_rigid_body_transform)
{
	match_assert(THIS_FILE, 3925, object_transform!=NULL);
	match_assert(THIS_FILE, 3926, object_space_rigid_body_transform!=NULL);
	match_assert(THIS_FILE, 3927, havok_can_modify_state());

	if (is_one_body_object_space_component())
	{
		match_assert(THIS_FILE, 3931, get_rigid_body_count()==1);

		*object_transform = *object_space_rigid_body_transform;
		match_assert_valid_real_matrix4x3(THIS_FILE, 3933, object_transform);
		if (FLAG(object_get_type(get_object_index())) & _object_mask_biped)
		{
			real z_offset;
			if (biped_calculate_invisible_crouched_uber_melee_z_offset(get_object_index(), &z_offset))
			{
				object_transform->position.z += z_offset;
			}
		}
	}
	else if (get_object_postion_controlling_rigid_body_index() != NONE)
	{
		*object_transform = *object_space_rigid_body_transform;
		if (get_object_postion_controlling_node_index() != NONE)
		{
			object_datum *object = object_get(get_object_index());
			object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			render_model_definition *render_model_definition = (::render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model_definition->render_model.index);
			render_model_node *render_model_node = TAG_BLOCK_GET_ELEMENT(&render_model_definition->nodes, get_object_postion_controlling_node_index(), ::render_model_node);
			match_assert_valid_real_matrix4x3(THIS_FILE, 3958, &render_model_node->default_inverse_matrix);
			matrix4x3_multiply(object_transform, &render_model_node->default_inverse_matrix, object_transform);
			match_assert_valid_real_matrix4x3(THIS_FILE, 3960, object_transform);
		}
	}
	else
	{
		*object_transform = *object_space_rigid_body_transform;
		match_assert_valid_real_matrix4x3(THIS_FILE, 3966, object_transform);
	}
}

bool c_havok_component::calculate_object_bounding_sphere(real_point3d *bounding_sphere_center, real *bounding_sphere_radius)
{
	match_assert(THIS_FILE, 3976, bounding_sphere_center!=NULL);
	match_assert(THIS_FILE, 3977, bounding_sphere_radius!=NULL);
	match_assert(THIS_FILE, 3978, g_havok_world!=NULL);
	match_assert(THIS_FILE, 3979, havok_can_modify_state());

	bool result = false;
	if (get_rigid_body_count() > 0 && is_connected_to_world() && is_physics_model_havok_component())
	{
		object_datum *object = object_get(get_object_index());
		object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		if (!TEST_BIT(definition->object.runtime_flags, _object_runtime_user_specified_bounding_sphere_bit))
		{
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
			hkAabb object_aabb;
			for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
			{
				hkCollidable *rigid_body_collidable = get_rigid_body_collidable(rigid_body_index);
				real maximum_bounding_sphere_pad = 0.0f;
				hkAabb aabb;
				for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index); index++)
				{
					s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, get_physics_model_rigid_body_index(rigid_body_index, index), s_physics_model_rigid_body);
					maximum_bounding_sphere_pad = MAX(maximum_bounding_sphere_pad, physics_model_rigid_body->bounding_sphere_pad);
				}

				match_assert(THIS_FILE, 4009, g_havok_world->getBroadPhase()!=NULL);

				g_havok_world->getBroadPhase()->getAabb(rigid_body_collidable, aabb);
				if (maximum_bounding_sphere_pad != 0.0f)
				{
					for (long axis = 0; axis < 3; axis++)
					{
						aabb.m_min(axis) -= maximum_bounding_sphere_pad;
						aabb.m_max(axis) += maximum_bounding_sphere_pad;
					}
				}

				if (rigid_body_index == 0)
				{
					object_aabb = aabb;
				}
				else
				{
					object_aabb.m_min.setMin4(object_aabb.m_min, aabb.m_min);
					object_aabb.m_max.setMax4(object_aabb.m_max, aabb.m_max);
				}
			}

			{
				hkVector4 position;
				hkVector4 half_extents;
				position.setAdd4(object_aabb.m_min, object_aabb.m_max);
				position.mul4(0.5f);
				half_extents.setSub4(object_aabb.m_max, object_aabb.m_min);
				half_extents.mul4(0.5f);
				real_point3d_from_hkVector4(bounding_sphere_center, &position);
				*bounding_sphere_radius = half_extents.length3();
				*bounding_sphere_radius += _valid_real_epsilon;

				match_assert(THIS_FILE, 4046, *bounding_sphere_radius>=_valid_real_epsilon);
			}

			result = true;
		}
	}

	return result;
}

void c_havok_component::c_constraint::render_debug()
{
	switch (get_constraint_type())
	{
	case _physics_model_constraint_type_ragdoll:
	{
		hkRagdollConstraint *constraint = (hkRagdollConstraint *)get_constraint();
		hkRagdollConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "ra%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "   rb%d", get_constraint_type_index()), global_real_argb_blue);
	}
	break;
	case _physics_model_constraint_type_limited_hinge:
	{
		hkLimitedHingeConstraint *constraint = (hkLimitedHingeConstraint *)get_constraint();
		hkLimitedHingeConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		hkVector4 havok_axis;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "lha%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "    lhb%d", get_constraint_type_index()), global_real_argb_blue);
		havok_axis.setRotatedDir(constraint->getRigidBodyA()->getTransform().getRotation(), construction_info.m_axleInA);
		real_vector3d axis;
		real_vector3d_from_hkVector4(&axis, &havok_axis);
		render_debug_vector(true, &position_a, &axis, 0.2f, global_real_argb_blue);
	}
	break;
	case _physics_model_constraint_type_hinge:
	{
		hkHingeConstraint *constraint = (hkHingeConstraint *)get_constraint();
		hkHingeConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "ha%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "   hb%d", get_constraint_type_index()), global_real_argb_blue);
	}
	break;
	case _physics_model_constraint_type_stiff_spring:
	{
		hkStiffSpringConstraint *constraint = (hkStiffSpringConstraint *)get_constraint();
		hkStiffSpringConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "ssa%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "    ssb%d", get_constraint_type_index()), global_real_argb_blue);
	}
	break;
	case _physics_model_constraint_type_ball_and_socket:
	{
		hkBallAndSocketConstraint *constraint = (hkBallAndSocketConstraint *)get_constraint();
		hkBallAndSocketConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "bsa%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "    bsb%d", get_constraint_type_index()), global_real_argb_blue);
	}
	break;
	case _physics_model_constraint_type_prismatic:
	{
		hkPrismaticConstraint *constraint = (hkPrismaticConstraint *)get_constraint();
		hkPrismaticConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "pa%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "    psb%d", get_constraint_type_index()), global_real_argb_blue);
	}
	break;
	default:
		match_unreachable(THIS_FILE, 1313);
		break;
	}
}

void c_havok_component::c_constraint::get_connected_entities(hkEntity **entity_a, hkEntity **entity_b)
{
	match_assert(THIS_FILE, 1338, entity_a!=NULL);
	match_assert(THIS_FILE, 1339, entity_b!=NULL);
	match_assert(THIS_FILE, 1340, m_constraint!=NULL);
	match_assert(THIS_FILE, 1341, havok_can_modify_state());

	*entity_a = m_constraint->getEntityA();
	*entity_b = m_constraint->getEntityB();
	match_assert(THIS_FILE, 1346, *entity_a!=NULL);
	match_assert(THIS_FILE, 1347, *entity_b!=NULL);
}

/* An original bug: both results are the pivot in body a. */
void c_havok_component::c_constraint::get_pivots(real_point3d *pivot_in_a, real_point3d *pivot_in_b)
{
	match_assert(THIS_FILE, 1356, pivot_in_a!=NULL);
	match_assert(THIS_FILE, 1357, pivot_in_b!=NULL);
	match_assert(THIS_FILE, 1358, havok_can_modify_state());

	switch (get_constraint_type())
	{
	case _physics_model_constraint_type_ragdoll:
	{
		hkRagdollConstraint *ragdoll_constraint = static_cast<hkRagdollConstraint *>(get_constraint());
		hkRagdollConstraintCinfo construction_info;
		ragdoll_constraint->getCinfo(construction_info);
		real_point3d_from_hkVector4(pivot_in_a, &construction_info.m_pivotInA);
		real_point3d_from_hkVector4(pivot_in_b, &construction_info.m_pivotInA);
	}
	break;
	case _physics_model_constraint_type_limited_hinge:
	{
		hkLimitedHingeConstraint *limited_hinge_constraint = static_cast<hkLimitedHingeConstraint *>(get_constraint());
		hkLimitedHingeConstraintCinfo construction_info;
		limited_hinge_constraint->getCinfo(construction_info);
		real_point3d_from_hkVector4(pivot_in_a, &construction_info.m_pivotInA);
		real_point3d_from_hkVector4(pivot_in_b, &construction_info.m_pivotInA);
	}
	break;
	case _physics_model_constraint_type_hinge:
	{
		hkHingeConstraint *hinge_constraint = static_cast<hkHingeConstraint *>(get_constraint());
		hkHingeConstraintCinfo construction_info;
		hinge_constraint->getCinfo(construction_info);
		real_point3d_from_hkVector4(pivot_in_a, &construction_info.m_pivotInA);
		real_point3d_from_hkVector4(pivot_in_b, &construction_info.m_pivotInA);
	}
	break;
	case _physics_model_constraint_type_ball_and_socket:
	{
		hkBallAndSocketConstraint *ball_and_socket_constraint = static_cast<hkBallAndSocketConstraint *>(get_constraint());
		hkBallAndSocketConstraintCinfo construction_info;
		ball_and_socket_constraint->getCinfo(construction_info);
		real_point3d_from_hkVector4(pivot_in_a, &construction_info.m_pivotInA);
		real_point3d_from_hkVector4(pivot_in_b, &construction_info.m_pivotInA);
	}
	break;
	default:
		*pivot_in_a = *global_origin3d;
		*pivot_in_b = *global_origin3d;
		break;
	}
}

long c_havok_component::c_constraint::get_result_count()
{
	match_assert(THIS_FILE, 1420, m_constraint!=NULL);
	match_assert(THIS_FILE, 1421, havok_can_modify_state());
	return m_constraint->getNumSolverResults();
}

real c_havok_component::c_constraint::get_result(long result_index)
{
	match_assert(THIS_FILE, 1429, m_constraint!=NULL);
	match_assert(THIS_FILE, 1430, IN_RANGE(result_index, 0, m_constraint->getNumSolverResults()-1));
	match_assert(THIS_FILE, 1431, havok_can_modify_state());
	return m_constraint->getSolverResults()[result_index].getImpulseApplied();
}

void c_havok_component::add_rigid_body(hkRigidBody *havok_rigid_body, char const *physics_model_rigid_body_indexes, long physics_model_rigid_body_index_count, bool plays_impact_effects)
{
	match_assert(THIS_FILE, 1442, havok_rigid_body!=NULL);
	match_assert(THIS_FILE, 1443, havok_can_modify_state());

	object_datum *object = object_get(get_object_index());
	long rigid_body_index = m_havok_rigid_bodies.getSize();
	match_assert(THIS_FILE, 1448, m_havok_rigid_bodies.getSize()==0 || m_havok_rigid_bodies.getSize()+1<=m_havok_rigid_bodies.getCapacity());

	new (&m_havok_rigid_bodies.expandOne()) c_rigid_body(havok_rigid_body, physics_model_rigid_body_indexes, physics_model_rigid_body_index_count, plays_impact_effects);
	update_rigid_body_pre_simulation_state(rigid_body_index);
	havok_entity_set_havok_component_index(havok_rigid_body, object->object.havok_component_index);
	havok_entity_set_havok_component_rigid_body_index(havok_rigid_body, rigid_body_index);

	if (havok_rigid_body->getMotionType() != hkRigidBodyCinfo::MOTION_FIXED && havok_rigid_body->getMotionType() != hkRigidBodyCinfo::MOTION_KEYFRAMED)
	{
		SET_BIT(m_flags, _has_dynamic_rigid_bodies_bit, true);
	}
}

void c_havok_component::add_constraint(hkConstraint *constraint, e_physics_model_constraint_type constraint_type, long constraint_type_index)
{
	match_assert(THIS_FILE, 1470, constraint!=NULL);
	match_assert(THIS_FILE, 1471, havok_can_modify_state());

	m_constraints.pushBack(c_constraint(constraint, constraint_type, constraint_type_index));
}

inline c_havok_component::c_constraint::c_constraint(hkConstraint *constraint, e_physics_model_constraint_type constraint_type, long constraint_type_index) :
	m_constraint_type((short)constraint_type),
	m_constraint_type_index((short)constraint_type_index),
	m_impact_datum_index(NONE),
	m_constraint(constraint)
{
}

inline c_havok_component::c_constraint::~c_constraint()
{
	match_assert(THIS_FILE, 1325, m_constraint!=NULL);
	match_assert(THIS_FILE, 1326, havok_can_modify_state());
	m_constraint = NULL;
}

long c_havok_component::find_impact_which_includes_contact(c_impact::s_contact_description const *contact_description, bool spatial_check)
{
	long result_impact_datum_index = NONE;

	match_assert(THIS_FILE, 4402, havok_can_modify_state());

	for (long impact_index = 0; impact_index < get_impact_count(); impact_index++)
	{
		long impact_datum_index = get_impact_datum_index(impact_index);
		c_impact *impact = impact_get(impact_datum_index);
		if (impact->includes_point(contact_description, spatial_check))
		{
			result_impact_datum_index = impact_datum_index;
			break;
		}
	}

#ifdef DEBUG
	if (contact_description->vehicle_friction_point_index == NONE)
	{
		for (long impact_index = 0; impact_index < get_impact_count(); impact_index++)
		{
			long impact_datum_index = get_impact_datum_index(impact_index);
			c_impact *impact = impact_get(impact_datum_index);
			if (impact->get_vehicle_friction_point_index() == NONE && impact->get_reference_count() > 0)
			{
				bool found = false;
				for (long contact_point_index = 0; contact_point_index < get_contact_point_count(); contact_point_index++)
				{
					c_havok_contact_point *havok_contact_point = get_contact_point(contact_point_index);
					if (havok_contact_point->get_impact_datum_index() == impact_datum_index)
					{
						found = true;
						break;
					}
				}
				for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
				{
					if (get_constraint_impact_datum_index(constraint_index) == impact_datum_index)
					{
						found = true;
						break;
					}
				}

				match_assert(THIS_FILE, 4453, found);
			}
		}

		for (long contact_point_index = 0; contact_point_index < get_contact_point_count(); contact_point_index++)
		{
			c_havok_contact_point *havok_contact_point = get_contact_point(contact_point_index);
			if (havok_contact_point->get_impact_datum_index() != NONE)
			{
				bool found = false;
				for (long impact_index = 0; impact_index < get_impact_count(); impact_index++)
				{
					if (get_impact_datum_index(impact_index) == havok_contact_point->get_impact_datum_index())
					{
						found = true;
						break;
					}
				}

				match_assert(THIS_FILE, 4477, found);
			}
		}
	}
#endif

	return result_impact_datum_index;
}

bool c_havok_component::make_space_for_new_impact(real score, long rigid_body_index)
{
	long index_to_delete = NONE;
	bool has_space = false;

	match_assert(THIS_FILE, 4493, havok_can_modify_state());

	if (rigid_body_index == NONE || rigid_body_plays_impact_effects(rigid_body_index))
	{
		if (get_impact_count() == k_maximum_impacts_per_havok_component)
		{
			for (long impact_index = 0; impact_index < get_impact_count(); impact_index++)
			{
				c_impact *impact = impact_get(get_impact_datum_index(impact_index));
				if (impact->get_score() > score)
				{
					index_to_delete = impact_index;
				}
			}
		}

		if (get_impact_count() < k_maximum_impacts_per_havok_component || index_to_delete != NONE)
		{
			match_assert(THIS_FILE, 4515, g_impact_data != NULL);
			match_assert(THIS_FILE, 4516, g_impact_data->maximum_count == c_impact::k_maximum_impact_count);
			match_assert(THIS_FILE, 4517, IN_RANGE(g_impact_data->actual_count, 0, c_impact::k_maximum_impact_count));

			if (index_to_delete != NONE)
			{
				impact_delete(get_impact_datum_index(index_to_delete));

				match_assert(THIS_FILE, 4523, get_impact_count()<c_impact::k_maximum_impact_count);
			}
			else if (g_impact_data->actual_count == c_impact::k_maximum_impact_count)
			{
				long datum_index_to_delete = impacts_get_highest_score_datum_index();
				if (datum_index_to_delete != NONE)
				{
					c_impact *impact = impact_get(datum_index_to_delete);
					if (impact->get_score() > score)
					{
						impact_delete(datum_index_to_delete);
						impacts_pop_highest_score_datum_index();
					}
				}
			}

			has_space = g_impact_data->actual_count < c_impact::k_maximum_impact_count && get_impact_count() < k_maximum_impacts_per_havok_component;
		}
	}

	return has_space;
}

long c_havok_component::add_contact_point(unsigned short contact_point_id, real inverse_mass_scale, unsigned int environment_shape_key, long surface_index, long contact_point_object_index, byte contact_point_surface_flags, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, real friction, real restitution, c_global_material_type global_material_type_a, c_global_material_type global_material_type_b)
{
	long const k_maximum_contact_point_count = 28;
	bool room_available = m_havok_contact_points.getSize() < k_maximum_contact_point_count;
	long contact_index = NONE;
	match_assert(THIS_FILE, 1553, havok_can_modify_state());

	if (!room_available && TEST_FLAG(_object_mask_biped, object_get_type(get_object_index())))
	{
		real lowest_normal_k = k_real_max;
		long lowest_contact_index = NONE;
		for (long index = 0; index < get_contact_point_count(); index++)
		{
			c_havok_contact_point *contact_point = get_contact_point(index);
			if (lowest_normal_k > contact_point->get_normal()->k)
			{
				lowest_contact_index = index;
				lowest_normal_k = contact_point->get_normal()->k;
			}
		}

		if (lowest_contact_index != NONE)
		{
			remove_contact_point(lowest_contact_index);
			room_available = true;
			match_assert(THIS_FILE, 1577, m_havok_contact_points.getSize()<k_maximum_contact_point_count);
		}
	}

	if (room_available)
	{
		contact_index = m_havok_contact_points.getSize();
		s_contact_point_buffer *buffer = m_havok_contact_points.expandBy(1);
		match_assert(THIS_FILE, 1587, buffer);

		new (buffer) c_havok_contact_point(contact_point_id, inverse_mass_scale, environment_shape_key, surface_index, rigid_body_a, rigid_body_b, contact_point_object_index, contact_point_surface_flags, friction, restitution, global_material_type_a, global_material_type_b);
		match_assert(THIS_FILE, 1591, get_object_index() != NONE);

		if (get_contact_point(contact_index)->is_conveyor_surface())
		{
			update_rigid_body_conveyor_belt_state(havok_entity_get_havok_component_rigid_body_index(rigid_body_a));
		}
	}

	return contact_index;
}

void c_havok_component::remove_contact_point(hkContactPointRemovedEvent *contact_point_removed_event, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b)
{
	match_assert(THIS_FILE, 1607, contact_point_removed_event!=NULL);
	match_assert(THIS_FILE, 1608, havok_can_modify_state());

	long havok_component_index = havok_entity_get_havok_component_index(rigid_body_b);
	long rigid_body_index_a = havok_entity_get_havok_component_rigid_body_index(rigid_body_a);
	long rigid_body_index_b = havok_entity_get_havok_component_rigid_body_index(rigid_body_b);
	for (long contact_point_index = 0; contact_point_index < get_contact_point_count(); contact_point_index++)
	{
		c_havok_contact_point *contact_point = get_contact_point(contact_point_index);
		if (contact_point->matches_contact_description(contact_point_removed_event->m_contactPointId, havok_component_index, rigid_body_index_a, rigid_body_index_b))
		{
			remove_contact_point(contact_point_index);
			break;
		}
	}
}

void c_havok_component::remove_contact_point(long contact_point_index)
{
	c_havok_contact_point *contact_point = get_contact_point(contact_point_index);
	long rigid_body_index_a = contact_point->get_rigid_body_index_a();
	bool conveyor_surface = contact_point->is_conveyor_surface();
	match_assert(THIS_FILE, 1656, havok_can_modify_state());

	if (contact_point->get_impact_datum_index() != NONE)
	{
		long impact_datum_index = contact_point->get_impact_datum_index();
		c_impact *impact = impact_get(impact_datum_index);
		impact->remove_reference(impact_datum_index);
		contact_point->set_impact_datum_index(NONE);
	}

	m_havok_contact_points.removeAt(contact_point_index);
	if (conveyor_surface)
	{
		update_rigid_body_conveyor_belt_state(rigid_body_index_a);
	}
}

void c_havok_component::process_contact_point(hkContactProcessEvent *contact_point_process_event, long havok_component_index_a, long havok_component_index_b, long rigid_body_index_a, long rigid_body_index_b)
{
	match_assert(THIS_FILE, 1684, havok_can_modify_state());
	match_assert(THIS_FILE, 1685, contact_point_process_event != NULL);

	for (long point_index = 0; point_index < contact_point_process_event->m_collisionResult.m_contactPoints.getSize(); point_index++)
	{
		hkProcessCdPoint *process_point = &contact_point_process_event->m_collisionResult.m_contactPoints[point_index];
		bool updated_contact_point = false;
		for (long contact_point_index = 0; contact_point_index < get_contact_point_count(); contact_point_index++)
		{
			c_havok_contact_point *contact_point = get_contact_point(contact_point_index);
			if (contact_point->matches_contact_description(process_point->m_contactPointId, havok_component_index_b, rigid_body_index_a, rigid_body_index_b))
			{
				hkRigidBody *rigid_body = hkGetRigidBody(&contact_point_process_event->m_collidableA);
				if (rigid_body != NULL)
				{
					bool const reversed_normal = rigid_body != contact_point_process_event->m_callbackFiredFrom;
					get_contact_point(contact_point_index)->update(false, &contact_point_process_event->m_contactMgr, reversed_normal ? contact_point_process_event->m_collidableA.getShape() : contact_point_process_event->m_collidableB.getShape(), reversed_normal, havok_component_index_a, rigid_body_index_a);
					updated_contact_point = true;
				}
			}
		}
	}
}

void c_havok_component::clear_contact_points()
{
	match_assert(THIS_FILE, 1721, havok_can_modify_state());
	m_havok_contact_points.clear();
}

inline c_havok_component::c_rigid_body::c_rigid_body(hkRigidBody *rigid_body, char const *physics_model_rigid_body_indexes, long physics_model_rigid_body_index_count, bool plays_impact_effects) :
	m_rigid_body(rigid_body),
	m_conveyor_belt_state(_conveyor_belt_state_none),
	m_flags(0),
	m_rigid_body_indexes(0)
{
	match_assert(THIS_FILE, 6352, rigid_body!=NULL);
	match_assert(THIS_FILE, 6353, havok_can_modify_state());

	m_pre_simulation_linear_velocity = *global_zero_vector3d;
	m_pre_simulation_angular_velocity = *global_zero_vector3d;
	m_pre_simulation_position = *global_origin3d;
	m_conveyor_belt_velocity.setZero4();
	havok_entity_set_surface_velocity_vector(rigid_body, NULL);
	m_rigid_body_indexes.setSize(physics_model_rigid_body_index_count);
	SET_BIT(m_flags, _plays_impact_effects_bit, plays_impact_effects);

	for (long index = 0; index < physics_model_rigid_body_index_count; index++)
	{
		m_rigid_body_indexes[index] = physics_model_rigid_body_indexes[index];
	}
}

inline c_havok_component::c_rigid_body::~c_rigid_body()
{
	match_assert(THIS_FILE, 6374, m_rigid_body!=NULL);
	match_assert(THIS_FILE, 6375, havok_can_modify_state());
	m_rigid_body = NULL;
}

inline bool c_havok_component::c_rigid_body::is_fixed() const
{
	match_assert(THIS_FILE, 6509, m_rigid_body!=NULL);
	return m_rigid_body->isFixed();
}

inline bool c_havok_component::c_rigid_body::is_keyframed() const
{
	match_assert(THIS_FILE, 6517, m_rigid_body!=NULL);
	hkRigidBodyCinfo::MotionType motion_type = m_rigid_body->getMotionType();
	return motion_type == hkRigidBodyCinfo::MOTION_KEYFRAMED;
}

void c_havok_component::c_rigid_body::update_conveyor_belt_state(long rigid_body_index, c_havok_component *havok_component)
{
	match_assert(THIS_FILE, 6386, havok_component!=NULL);
	match_assert(THIS_FILE, 6387, havok_can_modify_state());

	long const max_conveyor_surface_count = 3;
	long conveyor_surface_count = 0;
	long contact_point_count = 0;
	real_vector3d conveyor_normal = *global_zero_vector3d;
	long conveyor_surface_material_indices[max_conveyor_surface_count];
	for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
	{
		c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);
		if (contact_point->get_rigid_body_index_a() == rigid_body_index && contact_point->is_conveyor_surface() && conveyor_surface_count < max_conveyor_surface_count)
		{
			collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&global_collision_bsp_get()->surfaces, contact_point->get_contact_surfce_index(), collision_surface);
			bool found = false;

			match_assert(THIS_FILE, 6408, conveyor_surface_count<max_conveyor_surface_count);

			for (long conveyor_surface_index = 0; conveyor_surface_index < conveyor_surface_count; conveyor_surface_index++)
			{
				match_assert(THIS_FILE, 6412, conveyor_surface_index<max_conveyor_surface_count);

				if (surface->material_index == conveyor_surface_material_indices[conveyor_surface_index])
				{
					found = true;
					break;
				}
			}

			if (!found)
			{
				add_vectors3d(&conveyor_normal, contact_point->get_normal(), &conveyor_normal);

				match_assert(THIS_FILE, 6425, IN_RANGE(conveyor_surface_count, 0, max_conveyor_surface_count-1));

				conveyor_surface_material_indices[conveyor_surface_count++] = surface->material_index;
			}
		}
	}

	if (!conveyor_surface_count)
	{
		havok_entity_set_surface_velocity_vector(get_rigid_body(), NULL);
		m_conveyor_belt_velocity.setZero4();
		m_conveyor_belt_state = _conveyor_belt_state_none;
	}
	else
	{
		normalize3d_with_default(&conveyor_normal, global_up3d);
		for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
		{
			c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);
			if (contact_point->get_rigid_body_index_a() == rigid_body_index && !contact_point->is_conveyor_surface())
			{
				real const k_blocking_contact_dot = 0.25f;
				if (dot_product3d(&conveyor_normal, contact_point->get_normal()) > k_blocking_contact_dot)
				{
					contact_point_count++;
				}
			}
		}

		real conveyor_speed = 0.0f;
		real_vector3d conveyor_velocity = *global_zero_vector3d;
		for (long conveyor_surface_index = 0; conveyor_surface_index < conveyor_surface_count; conveyor_surface_index++)
		{
			real_vector3d surface_velocity;
			if (!calculate_conveyor_surface_velocity(conveyor_surface_material_indices[conveyor_surface_index], &surface_velocity))
			{
				surface_velocity = *global_zero_vector3d;
			}
			add_vectors3d(&conveyor_velocity, &surface_velocity, &conveyor_velocity);
			conveyor_speed += magnitude3d(&surface_velocity);
		}
		normalize3d(&conveyor_velocity);

		match_assert(THIS_FILE, 6477, conveyor_surface_count>0);

		real conveyor_speed_scale = havok_component->automatic_conveyor_motion_disabled() ? 1.0f : k_automatic_conveyor_speed_scale;
		scale_vector3d(&conveyor_velocity, conveyor_speed_scale * conveyor_speed / conveyor_surface_count, &conveyor_velocity);
		hkVector4_from_real_vector3d(&m_conveyor_belt_velocity, &conveyor_velocity);
		if (!contact_point_count)
		{
			m_conveyor_belt_state = _conveyor_belt_state_stopped;
			if (havok_component->automatic_conveyor_motion_disabled())
			{
				havok_entity_set_surface_velocity_vector(get_rigid_body(), NULL);
			}
			else
			{
				havok_entity_set_surface_velocity_vector(get_rigid_body(), &m_conveyor_belt_velocity);
			}
		}
		else
		{
			m_conveyor_belt_state = _conveyor_belt_state_moving;
			havok_entity_set_surface_velocity_vector(get_rigid_body(), NULL);
		}
	}
}

void c_havok_component::build_crate_component()
{
	crate_datum *crate = crate_get(get_object_index());
	match_assert(THIS_FILE, 4553, havok_can_modify_state());

	m_maximum_rigid_body_size = build_physics_model_component(false, false, true);
	crate->crate.flags.set(_crate_non_collidable_bit, get_maximum_rigid_body_size() <= _rigid_body_size_tiny);
}

void c_havok_component::build_vehicle_component()
{
	vehicle_datum *vehicle = vehicle_get(get_object_index());
	vehicle_definition *definition = (vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
	bool fixed = vehicle->vehicle.flags.test(_vehicle_hovering_bit);
	match_assert(THIS_FILE, 4569, havok_can_modify_state());

	m_maximum_rigid_body_size = build_physics_model_component(fixed, false, true);
	match_assert(THIS_FILE, 4573, m_aabb_phantom==NULL);
	match_assert(THIS_FILE, 4574, m_simple_shape_phantom==NULL);

	if (get_object_postion_controlling_rigid_body_index() != NONE)
	{
		hkShape const *phantom_shape = havok_vehicle_physics_get_phantom_shape(&definition->vehicle.physics);
		if (phantom_shape != NULL)
		{
			hkSimpleShapePhantomCinfo info;
			real_matrix4x3 transform;
			calculate_object_transform(&transform);
			info.m_shape = phantom_shape;
			info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(_havok_group_vehicles, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
			hkTransform_from_matrix4x3(&info.m_transform, &transform);
			m_simple_shape_phantom = new hkSimpleShapePhantom(info);
		}

		if (havok_vehicle_physics_has_suspension(&definition->vehicle.physics) || !vehicle_physics_disabled(get_object_index()))
		{
			real_rectangle3d aabb;
			if (havok_vehicle_physics_get_phantom_aabb(&definition->vehicle.physics, &aabb))
			{
				hkAabbPhantomCinfo info;
				info.m_min.set(aabb.x0, aabb.y0, aabb.z0, 0.0f);
				info.m_max.set(aabb.x1, aabb.y1, aabb.z1, 0.0f);
				info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(_havok_group_vehicles, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
				m_aabb_phantom = new hkAabbPhantom(info);
			}
		}
	}
}

void c_havok_component::build_biped_component()
{
	biped_datum *biped = biped_get(get_object_index());
	biped_definition *definition = biped_definition_get(biped->definition_index);
	s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
	bool const crouching = biped->unit.flags.test(_unit_crouching_bit) || biped_is_running_invisible_crouched_uber_melee(get_object_index());
	bool const is_dead = biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead;
	match_assert(THIS_FILE, 5403, havok_can_modify_state());

	if (is_dead && model_definition->physics_model.index != NONE &&
		(biped->biped.relaxation_state == _biped_relaxation_state_in_progress || definition->biped.flags.test(_biped_always_ragdoll_when_dead_bit)))
	{
		m_maximum_rigid_body_size = build_physics_model_component(false, false, true);
		if (get_rigid_body_count() == 0)
		{
			clear_rigid_bodies();
			build_character_component(&definition->biped.physics, &biped->biped.physics, _havok_group_bipeds, _havok_group_dead_bipeds, crouching, is_dead);
		}
		else
		{
			SET_BIT(m_flags, _automatic_conveyor_motion_disabled_bit, true);
		}
	}
	else
	{
		build_character_component(&definition->biped.physics, &biped->biped.physics, _havok_group_bipeds,
			biped->biped.relaxation_state == _biped_relaxation_state_finished ? _havok_group_ragdoll_bipeds : _havok_group_dead_bipeds, crouching, is_dead);
	}
}

e_rigid_body_size c_havok_component::build_physics_model_component(bool force_fixed_rigid_bodies, bool animated_nodes_are_keyframed, bool use_sweep_shape)
{
	e_rigid_body_size rigid_body_size_max = _rigid_body_size_default;
	object_header_datum *object_header = DATUM_GET(object_header_data, get_object_index(), object_header_datum);

	match_assert(THIS_FILE, 4619, havok_can_modify_state());

	if (!TEST_BIT(object_header->flags, _object_header_active_bit) && !(FLAG(object_header->type) & _object_mask_machine))
	{
		force_fixed_rigid_bodies = true;
	}

	s_physics_model_instance instance;
	if (physics_model_instance_new(&instance, get_object_index()))
	{
		c_runtime_node_to_physics_model_rigid_body_index_mapping mapping(get_object_index(), false);
		c_static_flags<MAXIMUM_NODES_PER_MODEL> nodes_currently_in_graph_bit_vector;

		match_assert(THIS_FILE, 4635, IN_RANGE(instance.physics_model->rigid_bodies.count, 0, k_maximum_rigid_bodies_per_physics_model));
		match_assert(THIS_FILE, 4636, IN_RANGE(instance.physics_model->nodes.count, 0, MAXIMUM_NODES_PER_MODEL));

		nodes_currently_in_graph_bit_vector.clear();
		{
			long region_count;
			char *region_permutation_indices;
			object_get_region_information(get_object_index(), &region_count, &region_permutation_indices, NULL, NULL);
		}

		char rigid_body_motion_types[k_maximum_rigid_bodies_per_physics_model];
		for (long rigid_body_index = 0; rigid_body_index < instance.physics_model->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
			long user_defined_motion_type = rigid_body_motion_type_to_havok_motion_type(definition_rigid_body->motion_type);
			long motion_type = force_fixed_rigid_bodies ? hkRigidBodyCinfo::MOTION_FIXED : user_defined_motion_type;
			if (animated_nodes_are_keyframed && motion_type != hkRigidBodyCinfo::MOTION_FIXED)
			{
				if (definition_rigid_body->node_index == NONE || !TAG_BLOCK_GET_ELEMENT(&instance.physics_model->nodes, definition_rigid_body->node_index, s_physics_model_node)->flags.test(s_physics_model_node::_does_not_animate_bit))
				{
					motion_type = hkRigidBodyCinfo::MOTION_KEYFRAMED;
				}
			}

			match_assert(THIS_FILE, 4658, IN_RANGE(rigid_body_index, 0, static_cast<long>(NUMBEROF(rigid_body_motion_types))-1));

			rigid_body_motion_types[rigid_body_index] = motion_type;
		}

		e_rigid_body_size rigid_body_size = _rigid_body_size_default;
		long construction_templates_count = 0;
		s_rigid_body_construction_template construction_templates[k_maximum_rigid_body_construction_templates];
#ifdef OPENH2_NATIVE
		/* port: the component owns each reference only after add_rigid_body. */
		struct s_pending_bodies
		{
			s_rigid_body_construction_template *templates;
			long &count;
			long added;

			~s_pending_bodies()
			{
				while (added < count)
					templates[added++].rigid_body->removeReference();
			}
		} pending = {construction_templates, construction_templates_count, 0};
#endif
		if (build_physics_model_rigid_body_for_node(&instance, use_sweep_shape, NONE, &rigid_body_size, &nodes_currently_in_graph_bit_vector, rigid_body_motion_types, &mapping, &construction_templates[construction_templates_count]))
		{
			construction_templates_count++;
		}
		rigid_body_size_max = MAX(rigid_body_size_max, rigid_body_size);

		for (long node_index = 0; node_index < instance.physics_model->nodes.count; node_index++)
		{
			if (!nodes_currently_in_graph_bit_vector.test(node_index))
			{
				e_rigid_body_size local_rigid_body_size = _rigid_body_size_default;

#ifdef OPENH2_NATIVE
				/* port: the template limit is smaller than the number of rigid bodies. */
				if (construction_templates_count >= NUMBEROF(construction_templates))
				{
					if (!mapping.get_rigid_body_count(node_index))
						continue;
					throw std::runtime_error("too many rigid body templates");
				}
#endif
				match_assert(THIS_FILE, 4687, IN_RANGE(construction_templates_count, 0, static_cast<long>(NUMBEROF(construction_templates))-1));

				if (build_physics_model_rigid_body_for_node(&instance, use_sweep_shape, node_index, &local_rigid_body_size, &nodes_currently_in_graph_bit_vector, rigid_body_motion_types, &mapping, &construction_templates[construction_templates_count]))
				{
					construction_templates_count++;
				}
				rigid_body_size_max = MAX(rigid_body_size_max, local_rigid_body_size);
			}
		}

		if (construction_templates_count > 0)
		{
			m_havok_rigid_bodies.reserveExactly(construction_templates_count);
			for (long construction_template_index = 0; construction_template_index < construction_templates_count; construction_template_index++)
			{
				add_rigid_body(construction_templates[construction_template_index].rigid_body, construction_templates[construction_template_index].rigid_body_indexes, construction_templates[construction_template_index].rigid_body_indexes_count, construction_templates[construction_template_index].plays_impact_effects);
#ifdef OPENH2_NATIVE
				/* port: leave transferred bodies to component disposal. */
				pending.added++;
#endif
			}
		}
		postprocess_physics_model_havok_component(&instance);
		SET_BIT(m_flags, _is_physics_model_havok_component_bit, true);
	}

	match_assert(THIS_FILE, 4725, get_rigid_body_count()==0 || rigid_body_size_max!=_rigid_body_size_default);

	return rigid_body_size_max;
}

bool c_havok_component::build_physics_model_rigid_body_for_node(s_physics_model_instance const *instance, bool use_sweep_shape, long node_index, e_rigid_body_size *rigid_body_size, c_static_flags<MAXIMUM_NODES_PER_MODEL> *nodes_currently_in_graph_bit_vector, char const *rigid_body_motion_types, c_runtime_node_to_physics_model_rigid_body_index_mapping const *mapping, s_rigid_body_construction_template *rigid_body_construction_template)
{
	match_assert(THIS_FILE, 4740, nodes_currently_in_graph_bit_vector!=NULL);
	match_assert(THIS_FILE, 4741, instance!=NULL);
	match_assert(THIS_FILE, 4742, rigid_body_motion_types!=NULL);
	match_assert(THIS_FILE, 4743, mapping!=NULL);
	match_assert(THIS_FILE, 4744, rigid_body_size!=NULL);
	match_assert(THIS_FILE, 4745, rigid_body_construction_template!=NULL);
	match_assert(THIS_FILE, 4746, havok_can_modify_state());

	bool result = false;
	hkShape const *shape = NULL;
	long rigid_body_indexes_count = 0;
	bool constrained_to_world = false;
	bool plays_impact_effects = true;
	bool has_phantom_in_shape = false;
	hkVector4 center_of_mass;
	hkMatrix3 inertia_tensor;
	real mass;
	char rigid_body_indexes[k_maximum_rigid_bodies_per_physics_model];

	shape = build_physics_model_rigid_body_shape(instance, rigid_body_motion_types, rigid_body_indexes, &rigid_body_indexes_count, mapping, node_index, nodes_currently_in_graph_bit_vector, &mass, &center_of_mass, &inertia_tensor, &constrained_to_world, rigid_body_size, &plays_impact_effects, &has_phantom_in_shape);
	if (shape)
	{
		match_assert(THIS_FILE, 4763, rigid_body_indexes_count>0);

		long first_rigid_body_index = rigid_body_indexes[0];

		match_assert(THIS_FILE, 4767, IN_RANGE(first_rigid_body_index, 0, instance->physics_model->rigid_bodies.count-1));

		s_physics_model_rigid_body *first_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, first_rigid_body_index, s_physics_model_rigid_body);
		hkMotionType motion_type = (hkMotionType)(constrained_to_world ? hkRigidBodyCinfo::MOTION_FIXED : rigid_body_motion_types[first_rigid_body_index]);
		e_havok_group havok_group = calculate_physics_model_rigid_body_havok_component_group(instance, *rigid_body_size, motion_type, first_rigid_body_index);
		hkTransform transform;
		hkTransform_from_matrix4x3(&transform, instance->get_node_matrix(first_rigid_body->node_index));

		hkRigidBody *rigid_body = build_rigid_body(
			shape,
			instance->physics_model->rigid_bodies.count == 1,
			motion_type == hkRigidBodyCinfo::MOTION_FIXED || motion_type == hkRigidBodyCinfo::MOTION_KEYFRAMED,
			&center_of_mass,
			1.0f,
			0.0f,
			&inertia_tensor,
			mass,
			motion_type,
			&transform,
			havok_group,
			TEST_BIT(first_rigid_body->flags, _rigid_body_flag_disable_collisions_with_self_bit) || (FLAG(object_get_type(get_object_index())) & _object_mask_vehicle),
			TEST_BIT(first_rigid_body->flags, _rigid_body_flag_disable_non_environment_collisions_bit),
			first_rigid_body->linear_damping,
			first_rigid_body->angular_damping);

		match_assert(THIS_FILE, 4793, shape->getReferenceCount()>1);
		shape->removeReference();

		if (use_sweep_shape)
		{
			rigid_body = build_sweep_shape(rigid_body, k_sweep_shape_maximum_linear_velocity);
		}

		rigid_body_construction_template->rigid_body = rigid_body;
		csmemcpy(rigid_body_construction_template->rigid_body_indexes, rigid_body_indexes, rigid_body_indexes_count);
		rigid_body_construction_template->rigid_body_indexes_count = rigid_body_indexes_count;
		rigid_body_construction_template->plays_impact_effects = plays_impact_effects;
		result = true;
		if (has_phantom_in_shape)
		{
			SET_BIT(m_flags, _has_phantom_shape_in_at_least_one_rigid_body_bit, true);
		}
	}
	return result;
}

e_havok_group c_havok_component::calculate_physics_model_rigid_body_havok_component_group(s_physics_model_instance const *instance, e_rigid_body_size rigid_body_size, hkMotionType motion_type, long rigid_body_index)
{
	e_object_type object_type = object_get_type(get_object_index());
	e_havok_group havok_group = _havok_group_only_collide_with_environment;
	s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

	match_assert(THIS_FILE, 5265, havok_can_modify_state());

	if (motion_type == hkRigidBodyCinfo::MOTION_FIXED)
	{
		switch (object_type)
		{
		case _object_type_vehicle:
			havok_group = _havok_group_vehicles;
			break;
		default:
			havok_group = _havok_group_environment;
			break;
		}
	}
	else
	{
		switch (object_type)
		{
		case _object_type_crate:
			if (rigid_body_size <= _rigid_body_size_tiny)
			{
				havok_group = _havok_group_small_crates;
			}
			else if (rigid_body_size >= _rigid_body_size_huge)
			{
				havok_group = _havok_group_super_collidable_crates;
			}
			else
			{
				havok_group = _havok_group_crates;
			}
			break;
		case _object_type_vehicle:
			if (TEST_BIT(rigid_body->flags, _rigid_body_flag_does_not_need_to_interact_with_environment_bit))
			{
				havok_group = _havok_group_vehicles_without_environment;
			}
			else
			{
				havok_group = _havok_group_vehicles;
			}
			break;
		case _object_type_biped:
		{
			biped_datum *biped = biped_get(get_object_index());
			havok_group = biped->object.damage_flags.test(_object_dead_bit) ? _havok_group_ragdoll_bipeds : _havok_group_bipeds;
			break;
		}
		case _object_type_machine:
			match_assert(THIS_FILE, 5323, motion_type!=hkRigidBodyCinfo::MOTION_FIXED);

			if (motion_type == hkRigidBodyCinfo::MOTION_KEYFRAMED)
			{
				havok_group = _havok_group_keyframed_machines;
			}
			else
			{
				s_physics_model_rigid_body *machine_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
				if (TEST_BIT(machine_rigid_body->flags, _rigid_body_flag_does_not_need_to_interact_with_environment_bit))
				{
					havok_group = _havok_group_machines_without_environment;
				}
				else
				{
					havok_group = _havok_group_machines;
				}
			}
			break;
		default:
			match_unreachable(THIS_FILE, 5346);
			break;
		}
	}

	return havok_group;
}

hkShape const *c_havok_component::build_physics_model_rigid_body_shape(s_physics_model_instance const *instance, char const *rigid_body_motion_types, char *rigid_body_indexes, long *rigid_body_indexes_count, c_runtime_node_to_physics_model_rigid_body_index_mapping const *mapping, long node_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> *nodes_currently_in_graph_bit_vector, real *mass, hkVector4 *center_of_mass, hkMatrix3 *inertia_tensor, bool *constrainted_to_world, e_rigid_body_size *maximum_rigid_body_size, bool *plays_impact_effects, bool *has_phantom_in_shape)
{
	match_assert(THIS_FILE, 4834, maximum_rigid_body_size!=NULL);
	match_assert(THIS_FILE, 4835, nodes_currently_in_graph_bit_vector!=NULL);
	match_assert(THIS_FILE, 4836, constrainted_to_world!=NULL);
	match_assert(THIS_FILE, 4837, center_of_mass!=NULL);
	match_assert(THIS_FILE, 4838, inertia_tensor!=NULL);
	match_assert(THIS_FILE, 4839, mass!=NULL);
	match_assert(THIS_FILE, 4840, rigid_body_indexes!=NULL);
	match_assert(THIS_FILE, 4841, rigid_body_indexes_count!=NULL);
	match_assert(THIS_FILE, 4842, plays_impact_effects!=NULL);
	match_assert(THIS_FILE, 4843, has_phantom_in_shape!=NULL);
	match_assert(THIS_FILE, 4844, havok_can_modify_state());

	c_static_flags<k_maximum_node_constraint_edges_per_physics_model> rigid_physics_model_edges_bit_vector;
	hkShape const *shape = NULL;

	*rigid_body_indexes_count = 0;
	*constrainted_to_world = false;
	*plays_impact_effects = false;

	match_assert(THIS_FILE, 4853, IN_RANGE(instance->physics_model->node_constraint_edges.count, 0, k_maximum_node_constraint_edges_per_physics_model));

	generate_rigid_edges_bit_vector(instance, &rigid_physics_model_edges_bit_vector);
	generate_rigidly_constrained_shape_list_recursive(instance, rigid_body_motion_types, &rigid_physics_model_edges_bit_vector, mapping, node_index, NONE, node_index, rigid_body_indexes, rigid_body_indexes_count, k_maximum_rigid_bodies_per_physics_model, nodes_currently_in_graph_bit_vector, constrainted_to_world);

	if (*rigid_body_indexes_count > 0)
	{
		long first_rigid_body_index = rigid_body_indexes[0];

		match_assert(THIS_FILE, 4863, IN_RANGE(first_rigid_body_index, 0, k_maximum_rigid_bodies_per_physics_model-1));

		bool const can_use_mopps = rigid_body_motion_types[first_rigid_body_index] == hkRigidBodyCinfo::MOTION_FIXED || rigid_body_motion_types[first_rigid_body_index] == hkRigidBodyCinfo::MOTION_KEYFRAMED;
		long rigid_bodies_with_impact_effects_disabled = 0;

		if (*rigid_body_indexes_count == 1)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, first_rigid_body_index, s_physics_model_rigid_body);

			*mass = rigid_body->mass;
			*center_of_mass = rigid_body->center_of_mass;
			*inertia_tensor = rigid_body->inertia_tensor;
			*maximum_rigid_body_size = (e_rigid_body_size)rigid_body->rigid_body_size;
			rigid_bodies_with_impact_effects_disabled += TEST_BIT(rigid_body->flags, _rigid_body_flag_disable_impact_effects_bit);
			shape = rigid_body->shape;
			shape->addReference();
			if (TEST_BIT(rigid_body->runtime_flags, _rigid_body_runtime_flag_has_phantom_bit))
			{
				*has_phantom_in_shape = true;
			}
		}
		else
		{
			match_assert(THIS_FILE, 4888, *rigid_body_indexes_count>0);
			match_assert(THIS_FILE, 4889, *rigid_body_indexes_count<=k_maximum_rigid_bodies_per_physics_model);
			match_assert(THIS_FILE, 4890, instance->model->render_model.index!=NONE);

			s_physics_model_rigid_body *first_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, first_rigid_body_index, s_physics_model_rigid_body);
			render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, instance->model->render_model.index);
			real_matrix4x3 const *first_inverse_matrix;
			if (first_rigid_body->node_index != NONE)
			{
				first_inverse_matrix = &TAG_BLOCK_GET_ELEMENT(&render_model->nodes, first_rigid_body->node_index, render_model_node)->default_inverse_matrix;
			}
			else
			{
				first_inverse_matrix = global_identity4x3;
			}

			hkShape const *shapes[k_maximum_rigid_bodies_per_physics_model];
			shapes[0] = first_rigid_body->shape;
			if (!can_use_mopps && shapes[0]->getType() == HK_SHAPE_MOPP)
			{
				hkMoppBvTreeShape const *mopp_shape = static_cast<hkMoppBvTreeShape const *>(shapes[0]);
				shapes[0] = mopp_shape->getShapeCollection();

				match_assert(THIS_FILE, 4915, shapes[0]!=NULL);
			}
			shapes[0]->addReference();
			if (TEST_BIT(first_rigid_body->runtime_flags, _rigid_body_runtime_flag_has_phantom_bit))
			{
				*has_phantom_in_shape = true;
			}

			hkArray<hkMassElement> mass_elements(*rigid_body_indexes_count);
			hkMassProperties mass_properties_result;

			mass_elements[0].m_transform.setIdentity();
			mass_elements[0].m_properties.m_volume = 0.0f;
			mass_elements[0].m_properties.m_mass = first_rigid_body->mass;
			mass_elements[0].m_properties.m_centerOfMass = first_rigid_body->center_of_mass;
			mass_elements[0].m_properties.m_inertiaTensor = first_rigid_body->inertia_tensor;
			*maximum_rigid_body_size = (e_rigid_body_size)first_rigid_body->rigid_body_size;
			rigid_bodies_with_impact_effects_disabled += TEST_BIT(first_rigid_body->flags, _rigid_body_flag_disable_impact_effects_bit);

			for (long shape_index = 1; shape_index < *rigid_body_indexes_count; shape_index++)
			{
				long child_rigid_body_index = rigid_body_indexes[shape_index];
				s_physics_model_rigid_body *child_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, child_rigid_body_index, s_physics_model_rigid_body);
				hkShape const *child_shape = child_rigid_body->shape;
				bool const needs_transform = first_rigid_body->node_index != child_rigid_body->node_index;
				hkTransform transform;

				if (needs_transform)
				{
					render_model_node *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, child_rigid_body->node_index, render_model_node);
					real_matrix4x3 const *inverse_matrix = &node->default_inverse_matrix;
					real_matrix4x3 child_transform;
					real_matrix4x3 local_transform;

					matrix4x3_inverse(inverse_matrix, &child_transform);
					matrix4x3_multiply(first_inverse_matrix, &child_transform, &local_transform);
					hkTransform_from_matrix4x3(&transform, &local_transform);
					if (child_shape->getType() == HK_SHAPE_TRANSFORM)
					{
						hkTransformShape const *child_transform_shape = static_cast<hkTransformShape const *>(child_shape);
						transform.setMulEq(child_transform_shape->getTransform());
						child_shape = child_transform_shape->getChildShape();
					}
				}
				else
				{
					transform.setIdentity();
				}

				if (!can_use_mopps && child_shape->getType() == HK_SHAPE_MOPP)
				{
					hkMoppBvTreeShape const *mopp_shape = static_cast<hkMoppBvTreeShape const *>(child_shape);
					child_shape = mopp_shape->getShapeCollection();

					match_assert(THIS_FILE, 4976, child_shape!=NULL);
				}

				if (needs_transform)
				{
					hkTransformShape *transform_shape = new hkTransformShape(child_shape);
					transform_shape->setTransform(transform);
					child_shape = transform_shape;
				}
				else
				{
					child_shape->addReference();
				}

				if (TEST_BIT(child_rigid_body->runtime_flags, _rigid_body_runtime_flag_has_phantom_bit))
				{
					*has_phantom_in_shape = true;
				}

				shapes[shape_index] = child_shape;
				mass_elements[shape_index].m_transform = transform;
				mass_elements[shape_index].m_properties.m_volume = 0.0f;
				mass_elements[shape_index].m_properties.m_mass = child_rigid_body->mass;
				mass_elements[shape_index].m_properties.m_centerOfMass = child_rigid_body->center_of_mass;
				mass_elements[shape_index].m_properties.m_inertiaTensor = child_rigid_body->inertia_tensor;
				*maximum_rigid_body_size = MAX(*maximum_rigid_body_size, (e_rigid_body_size)child_rigid_body->rigid_body_size);
				rigid_bodies_with_impact_effects_disabled += TEST_BIT(child_rigid_body->flags, _rigid_body_flag_disable_impact_effects_bit);
			}

			hkInertiaTensorComputer::combineMassProperties(mass_elements, mass_properties_result);
			*mass = mass_properties_result.m_mass;
			*center_of_mass = mass_properties_result.m_centerOfMass;
			*inertia_tensor = mass_properties_result.m_inertiaTensor;

			shape = new hkListShape(const_cast<hkShape **>(shapes), *rigid_body_indexes_count);
			for (long shape_index = 0; shape_index < *rigid_body_indexes_count; shape_index++)
			{
				match_assert(THIS_FILE, 5016, shapes[shape_index]->getReferenceCount()>1);

				shapes[shape_index]->removeReference();
			}
		}

		*plays_impact_effects = rigid_bodies_with_impact_effects_disabled != *rigid_body_indexes_count;
	}

	return shape;
}

void c_havok_component::generate_rigid_edges_bit_vector(s_physics_model_instance const *instance, c_static_flags<k_maximum_node_constraint_edges_per_physics_model> *rigid_physics_model_edges_bit_vector)
{
	match_assert(THIS_FILE, 5031, instance!=NULL);
	match_assert(THIS_FILE, 5032, instance->physics_model!=NULL);
	match_assert(THIS_FILE, 5033, rigid_physics_model_edges_bit_vector!=NULL);
	match_assert(THIS_FILE, 5034, havok_can_modify_state());

	for (long constraint_edge_index = 0; constraint_edge_index < instance->physics_model->node_constraint_edges.count; constraint_edge_index++)
	{
		s_physics_model_node_constraint_edge *constraint_edge = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->node_constraint_edges, constraint_edge_index, s_physics_model_node_constraint_edge);

		match_assert(THIS_FILE, 5040, IN_RANGE(constraint_edge_index, 0, k_maximum_node_constraint_edges_per_physics_model-1));

		rigid_physics_model_edges_bit_vector->set(constraint_edge_index, false);
		if (constraint_edge->constraint_references.count == 0)
		{
			rigid_physics_model_edges_bit_vector->set(constraint_edge_index, true);
		}
		else
		{
			for (long constraint_edge_constraint_index = 0; constraint_edge_constraint_index < constraint_edge->constraint_references.count; constraint_edge_constraint_index++)
			{
				s_physics_model_node_constraint_edge_constraint *constraint_edge_constraint = TAG_BLOCK_GET_ELEMENT(&constraint_edge->constraint_references, constraint_edge_constraint_index, s_physics_model_node_constraint_edge_constraint);
				if (TEST_BIT(constraint_edge_constraint->flags, _physics_model_rigid_body_constraint_edge_constraint_is_rigid_bit) && !object_constraint_is_loosened(get_object_index(), (e_physics_model_constraint_type)constraint_edge_constraint->constraint_reference.constraint_type, constraint_edge_constraint->constraint_reference.constraint_type_index))
				{
					match_assert(THIS_FILE, 5057, IN_RANGE(constraint_edge_index, 0, k_maximum_node_constraint_edges_per_physics_model-1));

					rigid_physics_model_edges_bit_vector->set(constraint_edge_index, true);
					break;
				}
			}
		}
	}
}

void c_havok_component::generate_rigidly_constrained_shape_list_recursive(s_physics_model_instance const *instance, char const *rigid_body_motion_types, c_static_flags<k_maximum_node_constraint_edges_per_physics_model> const *rigid_physics_model_edges_bit_vector, c_runtime_node_to_physics_model_rigid_body_index_mapping const *mapping, long root_node_index, long parent_node_index, long node_index, char *rigid_body_indexes, long *rigid_body_indexes_count, long max_count, c_static_flags<MAXIMUM_NODES_PER_MODEL> *nodes_currently_in_graph_bit_vector, bool *constrained_to_world)
{
	match_assert(THIS_FILE, 5114, IN_RANGE(*rigid_body_indexes_count, 0, max_count-1));
	match_assert(THIS_FILE, 5115, rigid_physics_model_edges_bit_vector!=NULL);
	match_assert(THIS_FILE, 5116, mapping!=NULL);
	match_assert(THIS_FILE, 5117, nodes_currently_in_graph_bit_vector!=NULL);
	match_assert(THIS_FILE, 5118, havok_can_modify_state());

	bool const phantom_power_was_off_last_update = !TEST_BIT(m_flags, _phantoms_powered_bit);
	long region_count;
	char *region_permutation_indices;
	object_get_region_information(get_object_index(), &region_count, &region_permutation_indices, NULL, NULL);

	if (mapping->get_rigid_body_count(node_index) > 0)
	{
		for (long node_rigid_body_index = 0; node_rigid_body_index < mapping->get_rigid_body_count(node_index); node_rigid_body_index++)
		{
			bool has_rigid_body_no_phantom_power_version;
			bool using_rigid_body_no_phantom_power_version;
			long rigid_body_index = mapping->get_rigid_body_index(node_index, node_rigid_body_index);

			match_assert(THIS_FILE, 5134, rigid_body_index!=NONE);

#ifdef OPENH2_NATIVE
			/* port: account for every body appended during graph traversal. */
			if (*rigid_body_indexes_count >= max_count)
				throw std::runtime_error("too many rigid bodies in graph");
#endif
			rigid_body_indexes[*rigid_body_indexes_count] = convert_rigid_body_index_to_alternate_no_phantom_version(instance, phantom_power_was_off_last_update, rigid_body_index, &has_rigid_body_no_phantom_power_version, &using_rigid_body_no_phantom_power_version);
			(*rigid_body_indexes_count)++;

			if (using_rigid_body_no_phantom_power_version)
			{
				SET_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit, true);
			}
			if (has_rigid_body_no_phantom_power_version)
			{
				SET_BIT(m_flags, _has_rigid_body_with_no_phantom_power_version_bit, true);
			}

			match_assert(THIS_FILE, 5149, !using_rigid_body_no_phantom_power_version || has_rigid_body_no_phantom_power_version);
		}

		if (node_index != NONE)
		{
			match_assert(THIS_FILE, 5154, !nodes_currently_in_graph_bit_vector->test(node_index));
			match_assert(THIS_FILE, 5155, IN_RANGE(node_index, 0, MAXIMUM_NODES_PER_MODEL-1));

			nodes_currently_in_graph_bit_vector->set(node_index, true);
		}

		for (long node_edges_index = 0; node_edges_index < instance->physics_model->node_constraint_edges.count; node_edges_index++)
		{
			s_physics_model_node_constraint_edge *node_constraint_edge = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->node_constraint_edges, node_edges_index, s_physics_model_node_constraint_edge);

			match_assert(THIS_FILE, 5164, node_constraint_edge->node_index_a!=node_constraint_edge->node_index_b);
			match_assert(THIS_FILE, 5165, IN_RANGE(node_edges_index, 0, k_maximum_node_constraint_edges_per_physics_model-1));

			if (rigid_physics_model_edges_bit_vector->test(node_edges_index) && (node_constraint_edge->node_index_a == node_index || node_constraint_edge->node_index_b == node_index))
			{
				long alt_node_index = node_constraint_edge->node_index_a == node_index ? node_constraint_edge->node_index_b : node_constraint_edge->node_index_a;
				long rigid_body_index = mapping->get_rigid_body_index(node_index, 0);
				long alt_rigid_body_index = alt_node_index != NONE && mapping->get_rigid_body_count(alt_node_index) > 0 ? mapping->get_rigid_body_index(alt_node_index, 0) : NONE;

				match_assert(THIS_FILE, 5176, rigid_body_index!=NONE);

				if (alt_rigid_body_index == NONE || (rigid_body_motion_types[alt_rigid_body_index] != hkRigidBodyCinfo::MOTION_KEYFRAMED && !nodes_currently_in_graph_bit_vector->test(alt_node_index)))
				{
					bool is_rigid = true;

					if (alt_node_index == NONE)
					{
						is_rigid = false;
						for (long constraint_index = 0; constraint_index < node_constraint_edge->constraint_references.count; constraint_index++)
						{
							s_physics_model_node_constraint_edge_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&node_constraint_edge->constraint_references, constraint_index, s_physics_model_node_constraint_edge_constraint);
							if (!object_constraint_is_loosened(get_object_index(), (e_physics_model_constraint_type)constraint->constraint_reference.constraint_type, constraint->constraint_reference.constraint_type_index) &&
								!object_constraint_is_broken(get_object_index(), (e_physics_model_constraint_type)constraint->constraint_reference.constraint_type, constraint->constraint_reference.constraint_type_index))
							{
								is_rigid = true;
								break;
							}
						}
					}
					else if (mapping->get_rigid_body_count(alt_node_index) > 0)
					{
						if (node_constraint_edge->constraint_references.count == 0)
						{
							long rigid_body_index = mapping->get_rigid_body_index(node_index, 0);
							long alt_rigid_body_index = mapping->get_rigid_body_index(alt_node_index, 0);

							match_assert(THIS_FILE, 5207, IN_RANGE(rigid_body_index, 0, instance->physics_model->rigid_bodies.count-1));
							match_assert(THIS_FILE, 5208, IN_RANGE(alt_rigid_body_index, 0, instance->physics_model->rigid_bodies.count-1));

							if (rigid_body_motion_types[rigid_body_index] == hkRigidBodyCinfo::MOTION_FIXED || rigid_body_motion_types[alt_rigid_body_index] == hkRigidBodyCinfo::MOTION_FIXED)
							{
								is_rigid = false;
							}
						}
						else
						{
							is_rigid = false;
							for (long constraint_reference_index = 0; constraint_reference_index < node_constraint_edge->constraint_references.count; constraint_reference_index++)
							{
								s_physics_model_node_constraint_edge_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&node_constraint_edge->constraint_references, constraint_reference_index, s_physics_model_node_constraint_edge_constraint);
								if (!object_constraint_is_loosened(get_object_index(), (e_physics_model_constraint_type)constraint->constraint_reference.constraint_type, constraint->constraint_reference.constraint_type_index) &&
									!object_constraint_is_broken(get_object_index(), (e_physics_model_constraint_type)constraint->constraint_reference.constraint_type, constraint->constraint_reference.constraint_type_index))
								{
									is_rigid = true;
									break;
								}
							}
						}
					}

					if (is_rigid)
					{
						if (alt_node_index == NONE)
						{
							*constrained_to_world = true;
						}
						else if (alt_rigid_body_index != NONE)
						{
							generate_rigidly_constrained_shape_list_recursive(instance, rigid_body_motion_types, rigid_physics_model_edges_bit_vector, mapping, root_node_index, node_index, alt_node_index, rigid_body_indexes, rigid_body_indexes_count, max_count, nodes_currently_in_graph_bit_vector, constrained_to_world);
						}
					}
				}
			}
		}
	}
}

static long convert_rigid_body_index_to_alternate_no_phantom_version(s_physics_model_instance const *instance, bool phantom_power_was_off_last_update, long rigid_body_index, bool *has_rigid_body_with_no_phantom_power_version, bool *using_rigid_body_no_phantom_power_version)
{
	s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
	long converted_rigid_body_index = rigid_body_index;

	match_assert(THIS_FILE, 5079, has_rigid_body_with_no_phantom_power_version!=NULL);
	match_assert(THIS_FILE, 5080, using_rigid_body_no_phantom_power_version!=NULL);

	*has_rigid_body_with_no_phantom_power_version = false;
	*using_rigid_body_no_phantom_power_version = false;
	if (TEST_BIT(rigid_body->flags, _rigid_body_flag_has_no_phantom_power_version_bit) && IN_RANGE(rigid_body->no_phantom_power_version_rigid_body_index, 0, instance->physics_model->rigid_bodies.count-1))
	{
		*has_rigid_body_with_no_phantom_power_version = true;
		if (phantom_power_was_off_last_update)
		{
			*using_rigid_body_no_phantom_power_version = true;
			converted_rigid_body_index = rigid_body->no_phantom_power_version_rigid_body_index;
		}
	}

	return converted_rigid_body_index;
}

void c_havok_component::postprocess_physics_model_havok_component(s_physics_model_instance *instance)
{
	match_assert(THIS_FILE, 5357, instance!=NULL);
	match_assert(THIS_FILE, 5358, havok_can_modify_state());

	m_object_postion_controlling_rigid_body_index = NONE;
	m_object_postion_controlling_node_index = NONE;
	long best_node_index = LONG_MAX;
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
		{
			long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body);
			if (rigid_body->node_index == NONE)
			{
				m_object_postion_controlling_rigid_body_index = rigid_body_index;
				m_object_postion_controlling_node_index = rigid_body->node_index;
				break;
			}
			if (rigid_body->node_index < best_node_index)
			{
				m_object_postion_controlling_rigid_body_index = rigid_body_index;
				best_node_index = rigid_body->node_index;
				m_object_postion_controlling_node_index = best_node_index;
			}
		}
	}

	SET_BIT(m_flags, _is_one_body_object_space_component_bit, get_rigid_body_count() == 1 && m_object_postion_controlling_node_index == NONE);
	build_constraints(instance);
}

void c_havok_component::build_creature_component()
{
	creature_datum *creature = creature_get(get_object_index());
	creature_definition *definition = (creature_definition *)tag_get(CREATURE_DEFINITION_TAG, creature->definition_index);
	bool const is_dead = creature->creature.physics.get_mode() == c_character_physics_component::_mode_dead;
	match_assert(THIS_FILE, 5436, havok_can_modify_state());

	build_character_component(&definition->creature.physics, &creature->creature.physics, _havok_group_creatures, _havok_group_creatures, false, is_dead);
}

void c_havok_component::build_character_component(s_character_physics_definition const *physics_definition, c_character_physics_component *character_physics, e_havok_group havok_group, e_havok_group dead_havok_group, bool crouching, bool is_dead)
{
	match_assert(THIS_FILE, 5451, havok_can_modify_state());

	SET_BIT(m_flags, _automatic_conveyor_motion_disabled_bit, !is_dead);
	if (physics_definition->flags.test(s_character_physics_definition::_always_dead_character_collision_group_bit))
	{
		havok_group = _havok_group_dead_bipeds;
		dead_havok_group = _havok_group_dead_bipeds;
	}

	if (physics_definition->flags.test(s_character_physics_definition::_not_physical_bit))
	{
		m_object_postion_controlling_rigid_body_index = NONE;
	}
	else
	{
		object_header_datum *object_header = object_header_get(get_object_index());
		long motion_type = TEST_BIT(object_header->flags, _object_header_active_bit) ? hkRigidBodyCinfo::MOTION_STABILIZED_BOX_INERTIA : hkRigidBodyCinfo::MOTION_FIXED;
		char const rigid_body_indexes[1] = { NONE };
		real_matrix4x3 transform = *global_identity4x3;
		hkTransform havok_transform;
		hkVector4 zero_length_vector(0.0f, 0.0f, 0.0f, 0.0f);
		hkMatrix3 inertia_inv;
		hkShape const *shape;

		if (is_dead)
		{
			shape = &TAG_BLOCK_GET_ELEMENT(&physics_definition->dead_spheres, character_physics->get_mode_dead()->get_dead_size(), s_physics_model_sphere)->transform_shape;
		}
		else
		{
			shape = character_physics_definition_get_shape(physics_definition, crouching ? s_character_physics_definition::_shape_type_crouching : s_character_physics_definition::_shape_type_standing);
		}
		inertia_inv.setCols(zero_length_vector, zero_length_vector, zero_length_vector);

		SET_BIT(m_flags, _ignores_gravity_bit, !is_dead);
		SET_BIT(m_flags, _has_infinite_inertia_tensor_bit, true);
		SET_BIT(m_flags, _records_contact_points_bit, true);
		SET_BIT(m_flags, _is_one_body_object_space_component_bit, true);
		SET_BIT(m_flags, _is_sentinel_bit, character_physics->is_sentinel_mode());

		if (character_physics->is_sentinel_mode())
		{
			transform.position = *character_physics->get_mode_sentinel()->get_sentinel_physics_position();
		}
		else
		{
			object_get_origin(get_object_index(), &transform.position);
			if (TEST_FLAG(_object_mask_biped, object_get_type(get_object_index())))
			{
				real z_offset;
				if (biped_calculate_invisible_crouched_uber_melee_z_offset(get_object_index(), &z_offset))
				{
					transform.position.z -= z_offset;
				}
			}
		}
		hkTransform_from_matrix4x3(&havok_transform, &transform);

		hkVector4 center_of_mass;
		if (shape->getType() == HK_SHAPE_CAPSULE)
		{
			hkCapsuleShape const *capsule_shape = static_cast<hkCapsuleShape const *>(shape);
			center_of_mass.setAdd4(capsule_shape->getVertex(0), capsule_shape->getVertex(1));
			center_of_mass.mul4(0.5f);
		}
		else if (shape->getType() == HK_SHAPE_TRANSFORM)
		{
			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);
			match_assert(THIS_FILE, 5528, transform_shape->getChildShape()->getType()==HK_SHAPE_SPHERE);
			center_of_mass = transform_shape->getTransform().getTranslation();
		}
		else
		{
			match_assert(THIS_FILE, 5534, shape->getType()==HK_SHAPE_SPHERE);
			hkVector4_from_real_point3d(&center_of_mass, global_origin3d);
		}

		hkRigidBody *rigid_body = build_rigid_body(shape, false, false, &center_of_mass, is_dead ? 1.0f : 0.0f, 0.0f, &havok_transform.getRotation(), physics_definition->collision_mass, motion_type, &havok_transform, is_dead ? dead_havok_group : havok_group, true, false, 0.0f, 0.0f);
		if (!rigid_body->isFixed())
		{
			rigid_body->setInertiaInvLocal(inertia_inv);
		}
		if (!is_sentinal())
		{
			rigid_body = build_sweep_shape(rigid_body, k_sweep_shape_maximum_linear_velocity);
		}
		add_rigid_body(rigid_body, rigid_body_indexes, NUMBEROF(rigid_body_indexes), true);
		m_object_postion_controlling_rigid_body_index = 0;
	}
}

void c_havok_component::build_machine_component()
{
	match_assert(THIS_FILE, 5561, havok_can_modify_state());

	SET_BIT(m_flags, _is_keyframed_bit, true);
	m_maximum_rigid_body_size = build_physics_model_component(false, true, false);
}

void c_havok_component::calculate_transform_between_nodes_on_rigid_body(long rigid_body_index, long node_index_a, long node_index_b, real_matrix4x3 *transform)
{
	object_datum *object = object_get(get_object_index());
	object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
	s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model_definition->physics_model.index);
	long rigid_body_index_a = NONE;
	long rigid_body_index_b = NONE;
	match_assert(THIS_FILE, 6226, node_index_a!=node_index_b);
	match_assert(THIS_FILE, 6227, havok_can_modify_state());

	for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index) && (rigid_body_index_a == NONE || rigid_body_index_b == NONE); index++)
	{
		long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, index);
		s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, physics_model_rigid_body_index, ::s_physics_model_rigid_body);
		if (physics_model_rigid_body->node_index == node_index_a && rigid_body_index_a == NONE)
		{
			rigid_body_index_a = index;
		}
		if (physics_model_rigid_body->node_index == node_index_b && rigid_body_index_b == NONE)
		{
			rigid_body_index_b = index;
		}
	}
	match_assert(THIS_FILE, 6249, rigid_body_index_a!=NONE);
	match_assert(THIS_FILE, 6250, rigid_body_index_b!=NONE);
	match_assert(THIS_FILE, 6251, rigid_body_index_a!=rigid_body_index_b);

	{
		hkRigidBody const *rigid_body = get_rigid_body(rigid_body_index);
		hkShape const *shape = rigid_body->getCollidable()->getShape();
		match_assert(THIS_FILE, 6257, shape->getType()==HK_SHAPE_LIST);

		hkListShape const *list_shape = static_cast<hkListShape const *>(shape);
		if (rigid_body_index_a == 0)
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = list_shape->getChildShape(rigid_body_index_b, buffer);
			match_assert(THIS_FILE, 6266, child_shape->getType()==HK_SHAPE_TRANSFORM);

			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(child_shape);
			matrix4x3_from_hkTransform(transform, &transform_shape->getTransform());
		}
		else if (rigid_body_index_b == 0)
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = list_shape->getChildShape(rigid_body_index_a, buffer);
			match_assert(THIS_FILE, 6277, child_shape->getType()==HK_SHAPE_TRANSFORM);

			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(child_shape);
			matrix4x3_from_hkTransform(transform, &transform_shape->getTransform());
			matrix4x3_inverse(transform, transform);
		}
		else
		{
			hkTransform transform_a_inverse;
			hkTransform havok_transform;
			hkShapeCollection::AllocBuffer buffer_a;
			hkShape const *child_shape_a = list_shape->getChildShape(rigid_body_index_a, buffer_a);
			hkShapeCollection::AllocBuffer buffer_b;
			hkShape const *child_shape_b = list_shape->getChildShape(rigid_body_index_b, buffer_b);
			match_assert(THIS_FILE, 6294, child_shape_a->getType()==HK_SHAPE_TRANSFORM);
			match_assert(THIS_FILE, 6295, child_shape_b->getType()==HK_SHAPE_TRANSFORM);

			hkTransformShape const *transform_shape_a = static_cast<hkTransformShape const *>(child_shape_a);
			hkTransformShape const *transform_shape_b = static_cast<hkTransformShape const *>(child_shape_b);
			transform_a_inverse.setInverse(transform_shape_a->getTransform());
			havok_transform.setMul(transform_shape_b->getTransform(), transform_a_inverse);
			matrix4x3_from_hkTransform(transform, &havok_transform);
		}
	}
}

long c_havok_component::rigid_body_motion_type_to_havok_motion_type(long rigid_body_motion_type)
{
	long havok_motion_type = hkRigidBodyCinfo::MOTION_DYNAMIC;
	switch (rigid_body_motion_type)
	{
	case _rigid_body_motion_type_sphere:
		havok_motion_type = hkRigidBodyCinfo::MOTION_SPHERE_INERTIA;
		break;
	case _rigid_body_motion_type_stabilized_sphere:
		havok_motion_type = hkRigidBodyCinfo::MOTION_STABILIZED_SPHERE_INERTIA;
		break;
	case _rigid_body_motion_type_box:
		havok_motion_type = hkRigidBodyCinfo::MOTION_BOX_INERTIA;
		break;
	case _rigid_body_motion_type_stabilized_box:
		havok_motion_type = hkRigidBodyCinfo::MOTION_STABILIZED_BOX_INERTIA;
		break;
	case _rigid_body_motion_type_keyframed:
		havok_motion_type = hkRigidBodyCinfo::MOTION_KEYFRAMED;
		break;
	case _rigid_body_motion_type_fixed:
		havok_motion_type = hkRigidBodyCinfo::MOTION_FIXED;
		break;
	default:
		match_unreachable(THIS_FILE, 6336);
		break;
	}
	return havok_motion_type;
}

bool c_havok_component::rigid_body_calculate_fixed_position(long rigid_body_index, e_havok_group havok_group, real_point3d const *new_position, real_vector3d const *center_of_mass_offset, real_point3d *final_position, location *location, real minimum_xy_radius, real max_search_radius, bool fix_below_new_position, real_point3d const *position_to_raycast_from, long object_to_ignore_in_ray_cast_index)
{
	static real_vector3d const k_search_directions[] =
	{
		{ 0.0f, 0.0f, 0.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.70710678f, 0.0f, 0.70710678f },
		{ 0.57735027f, 0.57735027f, 0.57735027f },
		{ 0.57735027f, -0.57735027f, 0.57735027f },
		{ 0.70710678f, 0.70710678f, 0.0f },
		{ 0.70710678f, -0.70710678f, 0.0f },
		{ 0.0f, 0.70710678f, 0.70710678f },
		{ 0.0f, -0.70710678f, 0.70710678f },
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ -0.70710678f, -0.70710678f, 0.0f },
		{ -0.70710678f, 0.70710678f, 0.0f },
		{ -0.70710678f, 0.0f, 0.70710678f },
		{ -0.57735027f, -0.57735027f, 0.57735027f },
		{ -0.57735027f, 0.57735027f, 0.57735027f },
		{ 0.0f, 0.0f, -1.0f },
		{ 0.70710678f, 0.0f, -0.70710678f },
		{ -0.70710678f, 0.0f, -0.70710678f },
		{ 0.0f, 0.70710678f, -0.70710678f },
		{ 0.0f, -0.70710678f, -0.70710678f },
		{ 0.57735027f, 0.57735027f, -0.57735027f },
		{ 0.57735027f, -0.57735027f, -0.57735027f },
		{ -0.57735027f, -0.57735027f, -0.57735027f },
		{ -0.57735027f, 0.57735027f, -0.57735027f }
	};

	match_assert(THIS_FILE, 4104, g_havok_world);
	match_assert(THIS_FILE, 4105, new_position != NULL);
	match_assert(THIS_FILE, 4106, final_position != NULL);
	match_assert(THIS_FILE, 4107, max_search_radius>=_valid_real_epsilon);
	match_assert(THIS_FILE, 4108, location!=NULL);
	match_assert(THIS_FILE, 4109, havok_can_modify_state());

	hkAabbPhantom *aabb_phantom = NULL;
	long aabb_phantom_ignore_havok_component_index = NONE;
	havok_prepare_fpu_for_update();
	if (position_to_raycast_from)
	{
		hkAabbPhantomCinfo info;
		real search_radius = max_search_radius + _valid_real_epsilon;
		info.m_min.set(new_position->x - search_radius, new_position->y - search_radius, new_position->z - search_radius, 0.0f);
		info.m_max.set(new_position->x + search_radius, new_position->y + search_radius, new_position->z + search_radius, 0.0f);
		for (long axis = 0; axis < 3; axis++)
		{
			if (info.m_min(axis) + _valid_real_epsilon > position_to_raycast_from->n[axis])
			{
				info.m_min(axis) = position_to_raycast_from->n[axis] - _valid_real_epsilon;
			}
			if (position_to_raycast_from->n[axis] > info.m_max(axis) - _valid_real_epsilon)
			{
				info.m_max(axis) = position_to_raycast_from->n[axis] + _valid_real_epsilon;
			}
		}
		info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(havok_group, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
		aabb_phantom = new hkAabbPhantom(info);
		havok_world_add_phantom(aabb_phantom);
		if (object_to_ignore_in_ray_cast_index != NONE)
		{
			object_datum *ignore_object = object_get(object_to_ignore_in_ray_cast_index);
			aabb_phantom_ignore_havok_component_index = ignore_object->object.havok_component_index;
		}
	}

	bool found = false;
	long search_direction_count = NUMBEROF(k_search_directions) - (fix_below_new_position ? 0 : k_search_directions_below_count);
	hkTransform transform;
	hkSimpleShapePhantom *simple_shape_phantom;
	{
		hkSimpleShapePhantomCinfo info;
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		hkShape const *shape = rigid_body->getCollidable()->getShape();

		match_assert(THIS_FILE, 4198, shape);

		if (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
		{
			shape = ((hkConvexSweepShape const *)shape)->getChildShape();
		}
		transform = rigid_body->getTransform();
		info.m_shape = shape;
		info.m_transform = transform;
		info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(havok_group, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
		simple_shape_phantom = new hkSimpleShapePhantom(info);
	}
	g_havok_world->addPhantom(simple_shape_phantom);

	c_penetration_collector penetration_collector;
	for (long search_direction_index = 0; search_direction_index < search_direction_count; search_direction_index++)
	{
		real_vector3d new_position_to_final_position_vector = k_search_directions[search_direction_index];
		if (minimum_xy_radius > 0.0f)
		{
			real_vector3d new_position_to_final_position_vector_minimum = new_position_to_final_position_vector;
			new_position_to_final_position_vector_minimum.k = 0.0f;
			if (normalize3d(&new_position_to_final_position_vector_minimum) == 0.0f)
			{
				continue;
			}
			scale_vector3d(&new_position_to_final_position_vector_minimum, minimum_xy_radius, &new_position_to_final_position_vector_minimum);
			scale_vector3d(&new_position_to_final_position_vector, (max_search_radius - minimum_xy_radius) / max_search_radius, &new_position_to_final_position_vector);
			add_vectors3d(&new_position_to_final_position_vector, &new_position_to_final_position_vector_minimum, &new_position_to_final_position_vector);
		}
		point_from_line3d(new_position, &new_position_to_final_position_vector, max_search_radius, final_position);
		hkVector4_from_real_point3d(&transform.getTranslation(), final_position);
		penetration_collector.reset();
		simple_shape_phantom->setTransform(transform);
		simple_shape_phantom->getPenetrations(penetration_collector);
		if (!penetration_collector.getEarlyOut())
		{
			real_point3d target_center_of_mass = *final_position;
			point_from_line3d(&target_center_of_mass, center_of_mass_offset, 1.0f, &target_center_of_mass);
			if (!collision_test_point(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_objects_bit) | FLAG(_collision_test_objects_scenery_bit) | FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_ignore_invisible_surfaces_bit) | FLAG(_collision_test_allow_early_out_bit), &target_center_of_mass, get_object_index(), NONE))
			{
				if (aabb_phantom)
				{
					match_assert(THIS_FILE, 4270, position_to_raycast_from!=NULL);

					s_havok_ray_test ray_test;
					ray_test.start_point = *position_to_raycast_from;
					vector_from_points3d(&ray_test.start_point, &target_center_of_mass, &ray_test.vector);
					if (!havok_ray_cast_in_aabb_phantom(aabb_phantom, &ray_test, aabb_phantom_ignore_havok_component_index))
					{
						found = true;
					}
				}
				else
				{
					found = true;
				}

				if (found)
				{
					real_matrix4x3 object_space_rigid_body_transform;
					real_matrix4x3 object_transform;
					matrix4x3_from_hkTransform(&object_space_rigid_body_transform, &transform);
					calculate_object_transform(&object_transform, &object_space_rigid_body_transform);
					*final_position = object_transform.position;
					scenario_location_from_point(location, final_position);
					found = location->cluster_index != NONE;
					if (found)
					{
						break;
					}
				}
			}
		}
	}

	g_havok_world->removePhantom(simple_shape_phantom);
	match_assert(THIS_FILE, 4308, simple_shape_phantom->getReferenceCount()==1);
	simple_shape_phantom->removeReference();
	simple_shape_phantom = NULL;

	if (aabb_phantom)
	{
		havok_world_remove_phantom(aabb_phantom);
		match_assert(THIS_FILE, 4315, aabb_phantom->getReferenceCount()==1);
		aabb_phantom->removeReference();
		aabb_phantom = NULL;
	}
	havok_restore_fpu_from_update();

	return found;
}

inline void c_penetration_collector::addCdBodyPair(hkCdBody const &body_a, hkCdBody const &body_b)
{
	hkRigidBody *rigid_body_b = hkGetRigidBody(body_b.getRootCollidable());
	if (rigid_body_b != NULL)
	{
		bool phantom_primitive = false;
		if (body_b.getShape()->getType() != HK_SHAPE_COLLISION_SURFACE && body_b.getShape()->getUserData() && !IN_RANGE(body_b.getShape()->getUserData(), 1, 16))
		{
			s_physics_model_primitive const *primitive = hkShape_get_primitive(body_b.getShape());
			phantom_primitive = primitive->phantom_block_index != NONE;
		}

		if (!phantom_primitive)
		{
			m_earlyOut = true;
		}
	}
}

hkRigidBody *c_havok_component::build_rigid_body(hkShape const *shape, bool use_phantom_transform, bool can_use_mopps, hkVector4 const *center_of_mass, real friction, real restitution, hkMatrix3 const *inertia_tensor, real mass, long motion_type, hkTransform const *transform, long havok_group, bool does_not_collide_with_self, bool only_collide_with_environment, real linear_damping, real angular_damping)
{
	match_assert(THIS_FILE, 5586, havok_can_modify_state());
	match_assert(THIS_FILE, 5587, shape!=NULL);
	match_assert(THIS_FILE, 5588, center_of_mass!=NULL);
	match_assert(THIS_FILE, 5589, inertia_tensor!=NULL);
	match_assert(THIS_FILE, 5590, transform!=NULL);
	match_assert(THIS_FILE, 5591, mass>_valid_real_epsilon);

	does_not_collide_with_self = true;
	long system_group = does_not_collide_with_self ? DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1 : 0;
	hkRigidBodyCinfo body_info;
	hkQuaternion quaternion(transform->getRotation());
	object_datum *object = object_get(get_object_index());

	if (object->object.physics_flags.test(_object_dynamic_simulation_disabled_bit))
	{
		motion_type = hkRigidBodyCinfo::MOTION_FIXED;
	}

	if (havok_group == _havok_group_dead_bipeds)
	{
		system_group = k_dead_bipeds_system_group;
	}

	match_assert(THIS_FILE, 5612, system_group<SHORT_MAX);
	quaternion.normalize();
	body_info.m_shape = shape;
	body_info.m_centerOfMass = *center_of_mass;
	body_info.m_friction = friction;
	body_info.m_restitution = restitution;
	body_info.m_inertiaTensor = *inertia_tensor;
	body_info.m_mass = mass;
	body_info.m_motionType = static_cast<hkRigidBodyCinfo::MotionType>(motion_type);
	body_info.m_position = transform->getTranslation();
	body_info.m_rotation = quaternion;
	body_info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(only_collide_with_environment ? _havok_group_only_collide_with_environment : havok_group, system_group);
	body_info.m_linearDamping = linear_damping;
	body_info.m_angularDamping = angular_damping;

	if (!can_use_mopps)
	{
		match_assert(THIS_FILE, 5633, body_info.m_shape!=NULL);
		if (body_info.m_shape->getType() == HK_SHAPE_MOPP)
		{
			hkMoppBvTreeShape const *mopp_shape = static_cast<hkMoppBvTreeShape const *>(body_info.m_shape);
			body_info.m_shape = mopp_shape->getShapeCollection();
			match_assert(THIS_FILE, 5641, body_info.m_shape!=NULL);
		}
	}

	if (use_phantom_transform)
	{
		match_assert(THIS_FILE, 5647, !has_phantom_transform());
		if (body_info.m_shape->getType() == HK_SHAPE_TRANSFORM)
		{
			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(body_info.m_shape);
			hkShape const *convex_child_shape = transform_shape->getChildShape();
			match_assert(THIS_FILE, 5654, shape != NULL);
			match_assert(THIS_FILE, 5655, is_havok_convex_shape(convex_child_shape));
			body_info.m_shape = convex_child_shape;

			{
				hkTransform rigid_body_transform;
				rigid_body_transform.setMul(*transform, transform_shape->getTransform());
				body_info.m_position = rigid_body_transform.getTranslation();
				body_info.m_rotation.set(rigid_body_transform.getRotation());
				body_info.m_rotation.normalize();
			}

			hkVector4 new_center_of_mass;
			SET_BIT(m_flags, _has_phantom_transform_bit, true);
			m_phantom_transform.setInverse(transform_shape->getTransform());
			new_center_of_mass.setTransformedPos(m_phantom_transform, body_info.m_centerOfMass);
			body_info.m_centerOfMass = new_center_of_mass;

#ifdef DEBUG
			{
				real_matrix4x3 phantom_transform;
				matrix4x3_from_hkTransform(&phantom_transform, &m_phantom_transform);
				match_assert_valid_real_matrix4x3(THIS_FILE, 5683, &phantom_transform);
			}
#endif
		}
	}

	hkRigidBody *rigid_body = new hkRigidBody(body_info);
	match_assert(THIS_FILE, 5692, rigid_body!=NULL);
	return rigid_body;
}

bool c_havok_component::rigid_body_calculate_fixed_position_along_z(long rigid_body_index, e_havok_group havok_group, hkShape const *shape, real dz, long iterations_count, long *ending_iteration_index)
{
	hkTransform transform;
	bool result = false;

	match_assert(THIS_FILE, 4338, havok_can_modify_state());
	match_assert(THIS_FILE, 4339, ending_iteration_index!=NULL);

	havok_prepare_fpu_for_update();
	hkSimpleShapePhantom *simple_shape_phantom;
	{
		hkSimpleShapePhantomCinfo info;
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		transform = rigid_body->getTransform();
		info.m_shape = shape;
		info.m_transform = transform;
		transform.getTranslation()(2) += iterations_count * dz;
		info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(havok_group, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
		simple_shape_phantom = new hkSimpleShapePhantom(info);
	}
	g_havok_world->addPhantom(simple_shape_phantom);

	c_penetration_collector penetration_collector;
	bool const positive = iterations_count > 0;
	for (long iteration_index = iterations_count - (positive ? 1 : -1); positive ? iteration_index >= 0 : iteration_index <= 0; positive ? --iteration_index : ++iteration_index)
	{
		penetration_collector.reset();
		simple_shape_phantom->setTransform(transform);
		simple_shape_phantom->getPenetrations(penetration_collector);
		if (!penetration_collector.getEarlyOut())
		{
			*ending_iteration_index = iterations_count - iteration_index;
			real_matrix4x3 matrix;
			matrix4x3_from_hkTransform(&matrix, &transform);
			set_rigid_body_transform(rigid_body_index, &matrix);
			result = true;
			break;
		}
		transform.getTranslation()(2) += dz * (positive ? -1.0f : 1.0f);
	}

	g_havok_world->removePhantom(simple_shape_phantom);
	match_assert(THIS_FILE, 4387, simple_shape_phantom->getReferenceCount()==1);
	simple_shape_phantom->removeReference();
	simple_shape_phantom = NULL;
	havok_restore_fpu_from_update();

	return result;
}

hkRigidBody *c_havok_component::build_sweep_shape(hkRigidBody *rigid_body, real maximum_linear_velocity)
{
	match_assert(THIS_FILE, 5701, havok_can_modify_state());
	match_assert(THIS_FILE, 5702, rigid_body!=NULL);

	if (get_havok_constants()->havok_enable_sweep_shapes && rigid_body->getMotionType() != hkRigidBodyCinfo::MOTION_FIXED && rigid_body->getMotionType() != hkRigidBodyCinfo::MOTION_KEYFRAMED)
	{
		hkShape const *shape = rigid_body->getCollidable()->getShape();
#ifdef OPENH2_NATIVE
		/* port: neither caller has transferred the new body to the component yet. */
		struct s_pending_sweep_body
		{
			hkRigidBody *body;

			~s_pending_sweep_body()
			{
				if (body)
					body->removeReference();
			}
		} pending = {rigid_body};
#endif
		hkShape const *sweep_shape = build_sweep_shape(shape, rigid_body, maximum_linear_velocity);
#ifdef OPENH2_NATIVE
		/* port: the caller can now keep the body. */
		pending.body = NULL;
#endif

		match_assert(THIS_FILE, 5711, sweep_shape->getType()!=HK_SHAPE_UTILITY_CONVEX_SWEEP || sweep_shape->getReferenceCount()==1);

		shape->removeReference();
		rigid_body->getCollidable()->setShape((hkShape *)sweep_shape);

		match_assert(THIS_FILE, 5719, sweep_shape->getType()!=HK_SHAPE_UTILITY_CONVEX_SWEEP || sweep_shape->getReferenceCount()==1);

		SET_BIT(m_flags, _has_sweep_shape_bit, true);
	}

	return rigid_body;
}

#ifdef OPENH2_NATIVE
/* port: the transform only retains its child on successful construction. */
static hkTransformShape *build_sweep_transform(hkShape const *child)
{
	try
	{
		return new hkTransformShape(child);
	}
	catch (...)
	{
		child->removeReference();
		throw;
	}
}
#endif

hkShape const *c_havok_component::build_sweep_shape(hkShape const *shape, hkRigidBody *rigid_body, real velocity_scale)
{
	match_assert(THIS_FILE, 5750, havok_can_modify_state());
	match_assert(THIS_FILE, 5751, shape != NULL);

	real minimum_dimension;
	real mimimum_dimension_of_largest_shape;
	calculate_havok_shape_bounding_sphere_radius(shape, &minimum_dimension, &mimimum_dimension_of_largest_shape);
	real maximum_distance = 0.5f * mimimum_dimension_of_largest_shape * velocity_scale + get_havok_constants()->havok_collision_tolerance;
	real maximum_velocity = game_tick_rate() * maximum_distance;
	real maximum_linear_velocity = maximum_velocity;
	hkShape const *result_shape = NULL;

	if (is_havok_shape_collection(shape))
	{
		long const k_maximum_shape_collection_child_shapes = 32;
		hkShapeCollection const *shape_collection = static_cast<hkShapeCollection const *>(shape);
		hkShape *children[k_maximum_shape_collection_child_shapes];
		long child_shape_count = 0;

#ifdef OPENH2_NATIVE
		/* port: a nested collection can fail after earlier children were built.
		   Bounding volumes are borrowed from the original collection. */
		struct s_pending_sweep_children
		{
			hkShape **children;
			long &count;

			~s_pending_sweep_children()
			{
				for (long i = 0; children && i < count; i++)
					if (children[i]->getType() != HK_SHAPE_BV)
						children[i]->removeReference();
			}
		} pending = {children, child_shape_count};
#endif
		for (hkShapeKey key = shape_collection->getFirstKey(); key != HK_INVALID_SHAPE_KEY; key = shape_collection->getNextKey(key))
		{
#ifdef OPENH2_NATIVE
			/* port: check the slot before fetching or creating the next child. */
			if (child_shape_count >= k_maximum_shape_collection_child_shapes)
				throw std::runtime_error("Too many sweep shapes");
#endif
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = shape_collection->getChildShape(key, buffer);
			if (child_shape->getType() == HK_SHAPE_BV)
			{
				match_assert(THIS_FILE, 5775, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
				children[child_shape_count] = const_cast<hkShape *>(child_shape);
			}
			else if (child_shape->getType() == HK_SHAPE_TRANSFORM)
			{
				hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(child_shape);
				if (is_havok_convex_shape(transform_shape->getChildShape()))
				{
					hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(transform_shape->getChildShape());
					hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
#ifdef OPENH2_NATIVE
					/* port: release the temporary child if the transform fails. */
					hkTransformShape *new_transform = build_sweep_transform(convex_sweep_shape);
#else
					hkTransformShape *new_transform = new hkTransformShape(convex_sweep_shape);
#endif
					new_transform->setTransform(transform_shape->getTransform());
					convex_sweep_shape->removeReference();

					match_assert(THIS_FILE, 5793, convex_sweep_shape->getReferenceCount()==1);
					match_assert(THIS_FILE, 5794, new_transform->getReferenceCount()==1);
					match_assert(THIS_FILE, 5796, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
					children[child_shape_count] = new_transform;
				}
				else
				{
					match_assert(THIS_FILE, 5801, is_havok_shape_collection(transform_shape->getChildShape()));
					hkShape const *transform_child = build_sweep_shape(transform_shape->getChildShape(), rigid_body, velocity_scale);
#ifdef OPENH2_NATIVE
					/* port: release the temporary child if the transform fails. */
					hkTransformShape *new_transform = build_sweep_transform(transform_child);
#else
					hkTransformShape *new_transform = new hkTransformShape(transform_child);
#endif
					new_transform->setTransform(transform_shape->getTransform());
					match_assert(THIS_FILE, 5808, transform_child->getReferenceCount()>1);
					transform_child->removeReference();
					children[child_shape_count] = new_transform;
				}
			}
			else if (is_havok_convex_shape(child_shape))
			{
				hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(child_shape);
				hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
				match_assert(THIS_FILE, 5821, convex_sweep_shape->getReferenceCount() == 1);
				match_assert(THIS_FILE, 5823, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
				children[child_shape_count] = convex_sweep_shape;
			}
			else
			{
				match_assert(THIS_FILE, 5828, is_havok_shape_collection(child_shape));
				children[child_shape_count] = const_cast<hkShape *>(build_sweep_shape(child_shape, rigid_body, velocity_scale));
			}

			child_shape_count++;
			match_assert(THIS_FILE, 5835, child_shape_count<=k_maximum_shape_collection_child_shapes);
		}

		result_shape = new hkListShape(children, child_shape_count);
#ifdef OPENH2_NATIVE
		/* port: after a successful handoff the original loop releases the temporary references. */
		pending.children = NULL;
#endif
		for (long child_shape_index = 0; child_shape_index < child_shape_count; child_shape_index++)
		{
#ifdef OPENH2_NATIVE
			/* port: a full list still has a valid last index. */
			match_assert(THIS_FILE, 5843, IN_RANGE(child_shape_index, 0, k_maximum_shape_collection_child_shapes-1));
#else
			match_assert(THIS_FILE, 5843, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
#endif
			if (children[child_shape_index]->getType() != HK_SHAPE_BV)
			{
				match_assert(THIS_FILE, 5846, children[child_shape_index]->getReferenceCount()==2);
				children[child_shape_index]->removeReference();
			}
		}
	}
	else if (shape->getType() == HK_SHAPE_BV)
	{
		result_shape = shape;
	}
	else if (shape->getType() == HK_SHAPE_TRANSFORM)
	{
		hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);
		match_assert(THIS_FILE, 5861, is_havok_convex_shape(transform_shape->getChildShape()));
		hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(transform_shape->getChildShape());
		hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
#ifdef OPENH2_NATIVE
		/* port: release the temporary child if the transform fails. */
		hkTransformShape *new_transform = build_sweep_transform(convex_sweep_shape);
#else
		hkTransformShape *new_transform = new hkTransformShape(convex_sweep_shape);
#endif
		new_transform->setTransform(transform_shape->getTransform());
		convex_sweep_shape->removeReference();
		match_assert(THIS_FILE, 5872, convex_sweep_shape->getReferenceCount()==1);
		match_assert(THIS_FILE, 5873, new_transform->getReferenceCount()==1);
		result_shape = new_transform;
	}
	else
	{
		match_assert(THIS_FILE, 5879, is_havok_convex_shape(shape));
		hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(shape);
		hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
		match_assert(THIS_FILE, 5884, convex_sweep_shape->getReferenceCount() == 1);
		result_shape = convex_sweep_shape;
	}

	match_assert(THIS_FILE, 5890, result_shape != NULL);
	return result_shape;
}

static hkConvexSweepShape *build_sweep_shape(hkConvexShape const *convex_shape, hkRigidBody *rigid_body, real maximum_linear_velocity)
{
	hkConvexSweepShape *sweep_shape = new hkConvexSweepShape(convex_shape, rigid_body, 10.0f);
	hkConvexSweepShapeCinfo construction_info;
	match_assert(THIS_FILE, 5735, havok_can_modify_state());

	construction_info.m_childShape = convex_shape;
	construction_info.m_maxLinearVelocity = maximum_linear_velocity;
	construction_info.m_linearVelocityClipDiff = maximum_linear_velocity * k_sweep_shape_linear_velocity_clip_fraction;
	sweep_shape->updateFromCinfo(construction_info);
	return sweep_shape;
}

void c_havok_component::build_constraints(s_physics_model_instance const *instance)
{
	s_physics_model_constraint_bodies const *bodies = NULL;
	c_runtime_node_to_havok_component_rigid_body_index_mapping mapping(get_object_index());
	match_assert(THIS_FILE, 5901, instance!=NULL);
	match_assert(THIS_FILE, 5902, havok_can_modify_state());

	c_physics_model_constraint_bodies_iterator iterator(instance->model->physics_model.index);
	for (; (bodies = iterator.get()) != NULL; iterator.next())
	{
		if (!object_constraint_is_broken(get_object_index(), iterator.get_constraint_type(), iterator.get_constraint_type_index()))
		{
			match_assert(THIS_FILE, 5908, bodies->node_index_a==NONE || IN_RANGE(bodies->node_index_a, 0, MAXIMUM_NODES_PER_MODEL-1));
			match_assert(THIS_FILE, 5909, bodies->node_index_b==NONE || IN_RANGE(bodies->node_index_b, 0, MAXIMUM_NODES_PER_MODEL-1));

			if (bodies->node_index_a != NONE)
			{
				long rigid_body_index_a = mapping.get_rigid_body_index(bodies->node_index_a);
				long rigid_body_index_b = mapping.get_rigid_body_index(bodies->node_index_b);

				if (rigid_body_index_a != rigid_body_index_b &&
					rigid_body_index_a != NONE &&
					!get_rigid_body(rigid_body_index_a)->isFixed() &&
					(rigid_body_index_b == NONE) == (bodies->node_index_b == NONE))
				{
					s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->node_constraint_edges, bodies->node_edge_index, s_physics_model_node_constraint_edge);
					hkTransform havok_transform_a;
					hkTransform havok_transform_b;
					hkConstraint *constraint = NULL;
					real friction = 0.0f;
					hkRigidBody *rigid_body_b;
					hkRigidBody *rigid_body_a;

					calculate_constraint_transforms(instance, &mapping, &havok_transform_a, &havok_transform_b, &rigid_body_a, &rigid_body_b, bodies);

					for (long index = 0; index < edge->constraint_references.count; index++)
					{
						s_physics_model_node_constraint_edge_constraint *edge_constraint = TAG_BLOCK_GET_ELEMENT(&edge->constraint_references, index, s_physics_model_node_constraint_edge_constraint);
						if (edge_constraint->constraint_reference.constraint_type == iterator.get_constraint_type() && edge_constraint->constraint_reference.constraint_type_index == iterator.get_constraint_type_index())
						{
							friction = edge_constraint->friction;
							break;
						}
					}

					switch (iterator.get_constraint_type())
					{
					case _physics_model_constraint_type_hinge:
					{
						hkHingeConstraintCinfo construction_info;
						short const axis_column = 2;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(axis_column),
							havok_transform_b.getRotation().getColumn(axis_column));
						constraint = new hkHingeConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_limited_hinge:
					{
						s_physics_model_limited_hinge_constraint *limited_hinge = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->limited_hinge_constraints, iterator.get_constraint_type_index(), s_physics_model_limited_hinge_constraint);
						hkLimitedHingeConstraintCinfo construction_info;
						long const axis_column = 2;
						long const perpendicular_column = 1;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(axis_column),
							havok_transform_b.getRotation().getColumn(axis_column),
							havok_transform_a.getRotation().getColumn(perpendicular_column),
							havok_transform_b.getRotation().getColumn(perpendicular_column));
						construction_info.setMaxFrictionTorque(friction != 0.0f ? friction : limited_hinge->limit_friction);
						construction_info.setMinAngularLimit(k_degrees_to_radians * MIN(-limited_hinge->limit_min_angle, -limited_hinge->limit_max_angle));
						construction_info.setMaxAngularLimit(k_degrees_to_radians * MAX(-limited_hinge->limit_min_angle, -limited_hinge->limit_max_angle));
						constraint = new hkLimitedHingeConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_ragdoll:
					{
						s_physics_model_ragdoll_constraint *ragdoll = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->ragdoll_constraints, iterator.get_constraint_type_index(), s_physics_model_ragdoll_constraint);
						hkRagdollConstraintCinfo construction_info;
						short const plane_column = 2;
						short const twist_column = 1;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(plane_column),
							havok_transform_b.getRotation().getColumn(plane_column),
							havok_transform_a.getRotation().getColumn(twist_column),
							havok_transform_b.getRotation().getColumn(twist_column));
						construction_info.setTwistMinAngularLimit(k_degrees_to_radians * MIN(ragdoll->min_twist, ragdoll->max_twist));
						construction_info.setTwistMaxAngularLimit(k_degrees_to_radians * MAX(ragdoll->min_twist, ragdoll->max_twist));
						construction_info.setPlaneMinAngularLimit(k_degrees_to_radians * MIN(ragdoll->min_plane, ragdoll->max_plane));
						construction_info.setPlaneMaxAngularLimit(k_degrees_to_radians * MAX(ragdoll->min_plane, ragdoll->max_plane));
						construction_info.setConeMinAngularLimit(k_degrees_to_radians * MAX(ragdoll->min_cone, ragdoll->max_cone));
						construction_info.setMaxFrictionTorque(friction != 0.0f ? friction : ragdoll->max_friction_torque);
						constraint = new hkRagdollConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_stiff_spring:
					{
						s_physics_model_stiff_spring_constraint *stiff_spring = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->stiff_spring_constraints, iterator.get_constraint_type_index(), s_physics_model_stiff_spring_constraint);
						hkStiffSpringConstraintCinfo construction_info;

						construction_info.setInBodySpace(rigid_body_a, rigid_body_b, havok_transform_a.getTranslation(), havok_transform_b.getTranslation());
						construction_info.setSpringLength(stiff_spring->spring_length);
						constraint = new hkStiffSpringConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_ball_and_socket:
					{
						hkBallAndSocketConstraintCinfo construction_info;

						construction_info.setInBodySpace(rigid_body_a, rigid_body_b, havok_transform_a.getTranslation(), havok_transform_b.getTranslation());
						constraint = new hkBallAndSocketConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_prismatic:
					{
						s_physics_model_prismatic_constraint *prismatic = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->prismatic_constraints, iterator.get_constraint_type_index(), s_physics_model_prismatic_constraint);
						hkPrismaticConstraintCinfo construction_info;
						short const axis_column = 2;
						short const perpendicular_column = 1;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(axis_column),
							havok_transform_b.getRotation().getColumn(axis_column),
							havok_transform_a.getRotation().getColumn(perpendicular_column),
							havok_transform_b.getRotation().getColumn(perpendicular_column));
						construction_info.setMaxLinearLimit(prismatic->max_limit);
						construction_info.setMinLinearLimit(prismatic->min_limit);
						construction_info.setMaxFrictionForce(prismatic->max_friction_force);
						constraint = new hkPrismaticConstraint(construction_info);
						break;
					}
					default:
						match_unreachable(THIS_FILE, 6070);
						break;
					}

					match_assert(THIS_FILE, 6073, constraint!=NULL);
					add_constraint(constraint, iterator.get_constraint_type(), iterator.get_constraint_type_index());
				}
			}
		}
	}

	SET_BIT(m_flags, _is_constrained_to_world_bit, false);
	for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
	{
		match_assert(THIS_FILE, 6087, get_constraint(constraint_index)->get_constraint()->getEntityA()!=g_havok_world->getFixedRigidBody());

		if (get_constraint(constraint_index)->get_constraint()->getEntityB() == g_havok_world->getFixedRigidBody())
		{
			if (m_object_postion_controlling_rigid_body_index != NONE)
			{
				c_rigid_body *rigid_body = &m_havok_rigid_bodies[m_object_postion_controlling_rigid_body_index];
				if (rigid_body->get_rigid_body() == get_constraint(constraint_index)->get_constraint()->getEntityA())
				{
					m_object_postion_controlling_rigid_body_index = NONE;
					m_object_postion_controlling_node_index = NONE;
				}
			}
			SET_BIT(m_flags, _is_constrained_to_world_bit, true);
			break;
		}
	}
}

long c_havok_component::calculate_rigid_body_index_from_node_index(long node_index)
{
	object_datum *object = object_get(get_object_index());
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
	s_physics_model_definition *physics_model_definition = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model_definition->physics_model.index);
	long physics_model_rigid_body_parent_of_node_index = NONE;

	match_assert(THIS_FILE, 931, havok_can_modify_state());

	if (node_index < physics_model_definition->nodes.count)
	{
		long current_node_index = node_index;
		s_physics_model_node *physics_model_node = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->nodes, current_node_index, s_physics_model_node);
		do
		{
			for (long rigid_body_index = 0; rigid_body_index < physics_model_definition->rigid_bodies.count; rigid_body_index++)
			{
				s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
				if (physics_model_rigid_body->node_index == current_node_index)
				{
					physics_model_rigid_body_parent_of_node_index = rigid_body_index;
					break;
				}
			}
			current_node_index = physics_model_node->parent_node_index;
		}
		while (physics_model_node->parent_node_index != NONE && physics_model_rigid_body_parent_of_node_index == NONE);
	}

	if (physics_model_rigid_body_parent_of_node_index == NONE)
	{
		for (long rigid_body_index = 0; rigid_body_index < physics_model_definition->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
			if (rigid_body->node_index == NONE)
			{
				physics_model_rigid_body_parent_of_node_index = rigid_body_index;
				break;
			}
		}
	}

	return find_rigid_body_index_from_physics_model_rigid_body_index(physics_model_rigid_body_parent_of_node_index);
}

void c_havok_component::get_rigid_body_transform(long rigid_body_index, real_matrix4x3 *matrix)
{
	hkTransform havok_transform(get_rigid_body(rigid_body_index)->getTransform());
#ifdef DEBUG
	real_matrix4x3 test_transform;
	matrix4x3_from_hkTransform(&test_transform, &havok_transform);
	match_assert_valid_real_matrix4x3(THIS_FILE, 1768, &test_transform);
#endif

	if (has_phantom_transform())
	{
		havok_transform.setMulEq(*get_phantom_transform());
	}
	matrix4x3_from_hkTransform(matrix, &havok_transform);
}

static real calculate_acceleration_magnitude_from_phantom(bool unlimited_velocity, bool acceleration_is_force, real mass, real distance, real base_acceleration, real current_velocity, real maximum_velocity, real stop_distance, real falloff_exponent, bool ignore_distance, real *scale)
{
	real acceleration = falloff_exponent > _valid_real_epsilon ? power(ABS(distance), falloff_exponent) * base_acceleration : base_acceleration;
	real velocity_delta = (acceleration_is_force && mass > _valid_real_epsilon) ? (acceleration / mass) * game_tick_length() : acceleration * game_tick_length();
	real maximum_change = ABS(velocity_delta);
	real distance_traveled = current_velocity * game_tick_length();
	real target_velocity = current_velocity;
	distance = distance - stop_distance;
	match_assert(THIS_FILE, 2937, scale!=NULL);

	if (velocity_delta > _valid_real_epsilon)
	{
		real speed_ratio = current_velocity / velocity_delta + 1.0f;
		real stopping_distance = 0.5f * speed_ratio * distance_traveled;
		if (ignore_distance)
		{
			target_velocity = target_velocity + velocity_delta;
		}
		else if (distance > stopping_distance && distance > velocity_delta)
		{
			target_velocity = target_velocity + velocity_delta;
		}
		else if (distance < 0.0f)
		{
			target_velocity = current_velocity;
		}
		else
		{
			target_velocity = square_root(2.0f * distance * velocity_delta);
		}
		target_velocity = PIN(target_velocity, unlimited_velocity ? k_real_min : current_velocity, maximum_velocity);
	}
	else
	{
		target_velocity = PIN(target_velocity + velocity_delta, -maximum_velocity, unlimited_velocity ? k_real_max : current_velocity);
	}

	*scale = ABS(maximum_velocity) > _valid_real_epsilon ? ABS(current_velocity / maximum_velocity) : 0.0f;
	return PIN(target_velocity - current_velocity, -maximum_change, maximum_change);
}
