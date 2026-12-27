/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_entity_iterator.h"
#include "physics/havok_listeners.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "physics/impacts.h"
#include "simulation/game_interface/simulation_game_action.h"

#include <hkbase/hkBase.h>
#include <hkcollide2/agent/hkCdBody.h>
#include <hkcollide2/agent/hkCollidable.h>
#include <hkcollide2/shape/hkShape.h>
#include <hkdynamics2/collide/hkCollisionListener.h>
#include <hkdynamics2/collide/hkResponseModifier.h>
#include <hkdynamics2/common/hkMaterial.h>
#include <hkdynamics2/entity/hkEntityActivationListener.h>
#include <hkdynamics2/entity/hkRigidBody.h>
#include <hkdynamics2/phantom/hkAabbPhantom.h>
#include <hkdynamics2/phantom/hkAabbPhantomCinfo.h>
#include <hkdynamics2/phantom/hkPhantomOverlapListener.h>
#include <hkdynamics2/world/hkWorld.h>
#include <hkdynamics2/world/listener/hkWorldDeletionListener.h>
#include <hkdynamics2/world/listener/hkWorldPairwiseBackstepFilter.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\havok_listeners.cpp"

static real const k_minimum_frictionless_contact_vehicle_speed = 1.0f;

/* ---------- globals */

c_entity_listener *c_entity_listener::g_entity_listener;
c_world_entity_listener *c_world_entity_listener::g_entity_listener;

/* ---------- public code */

c_entity_listener::c_entity_listener()
{
	m_world_pairwise_backstep_filter.set_entity_listener(this);
	m_deactivated_entity_current_queue_index = NONE;
	m_deactivated_entity_queue_active = false;
	clear_deactivated_entity_queue();
}

inline c_entity_listener::c_world_pairwise_backstep_filter::c_world_pairwise_backstep_filter()
{
	m_entity_listener = NULL;
}

inline void c_entity_listener::c_world_pairwise_backstep_filter::set_entity_listener(c_entity_listener const *entity_listener)
{
	m_entity_listener = entity_listener;
}

void c_entity_listener::entityDeactivatedCallback(hkEntity *entity)
{
	queue_deactivated_entity(entity);
	c_havok_entity_iterator::notify_entity_activation_change();

	long havok_component_index = havok_entity_get_havok_component_index(entity);
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		havok_component->notify_deactivated();
	}
}

void c_entity_listener::entityActivatedCallback(hkEntity *entity)
{
	c_havok_entity_iterator::notify_entity_activation_change();

	long havok_component_index = havok_entity_get_havok_component_index(entity);
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		havok_component->notify_activated(havok_component_index);
	}
}

void c_entity_listener::contactPointAddedCallback(hkContactPointAddedEvent &event)
{
	if (event.m_status != HK_CONTACT_POINT_REJECT)
	{
		hkRigidBody *rigid_body_a = hkGetRigidBody(event.m_bodyA.getRootCollidable());
		hkRigidBody *rigid_body_b = hkGetRigidBody(event.m_bodyB.getRootCollidable());

		if (rigid_body_a != NULL && rigid_body_b != NULL)
		{
			real mass_scale_a = 1.0f;
			real mass_scale_b = 1.0f;
			long contact_point_index;

			if (rigid_body_a->getMaterial().getResponseType() == hkEntityCinfo::RESPONSE_SIMPLE_CONTACT &&
				rigid_body_b->getMaterial().getResponseType() == hkEntityCinfo::RESPONSE_SIMPLE_CONTACT &&
				rigid_body_a->getMotionType() != hkRigidBodyCinfo::MOTION_KEYFRAMED &&
				rigid_body_a->getMotionType() != hkRigidBodyCinfo::MOTION_FIXED &&
				rigid_body_b->getMotionType() != hkRigidBodyCinfo::MOTION_KEYFRAMED &&
				rigid_body_b->getMotionType() != hkRigidBodyCinfo::MOTION_FIXED &&
				havok_masses_out_of_range(rigid_body_a->getMass(), rigid_body_b->getMass()))
			{
				havok_calculate_mass_scales(rigid_body_a, rigid_body_b, &mass_scale_a, &mass_scale_b);
				hkResponseModifier::setInvMassScalingForContact(&event.m_contactMgr, rigid_body_a, rigid_body_b, mass_scale_a, mass_scale_b);
			}

			if (event.m_callbackFiredFrom == rigid_body_a)
			{
				contact_point_index = add_contact_point_to_havok_component(false, mass_scale_a, &event.m_contactMgr, event.m_contactPointProperties, event.m_contactPointId, &event.m_bodyA, &event.m_bodyB, rigid_body_a, rigid_body_b, &event.m_bodyB);
			}
			else
			{
				match_assert(THIS_FILE, 130, event.m_callbackFiredFrom==rigid_body_b);
				contact_point_index = add_contact_point_to_havok_component(true, mass_scale_b, &event.m_contactMgr, event.m_contactPointProperties, event.m_contactPointId, &event.m_bodyB, &event.m_bodyA, rigid_body_b, rigid_body_a, &event.m_bodyA);
			}
		}
	}
}

long c_entity_listener::add_contact_point_to_havok_component(bool reversed, real inverse_mass_scale, hkDynamicsContactMgr *dynamics_contact_mgr, hkContactPointProperties *contact_point_properties, unsigned short contact_point_id, hkCdBody const *body_a, hkCdBody const *body_b, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, hkCdBody const *contact_body)
{
	match_assert(THIS_FILE, 152, contact_body != NULL);

	long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
	long havok_component_rigid_body_index_a = havok_entity_get_havok_component_rigid_body_index(rigid_body_a);
	long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);
	long havok_component_rigid_body_index_b = havok_entity_get_havok_component_rigid_body_index(rigid_body_b);
	c_havok_component *havok_component = havok_component_get(havok_component_index_a);
	long contact_point_index = NONE;

	if (!havok_component->is_outside_broadphase())
	{
#ifdef DEBUG
		for (long index = 0; index < havok_component->get_contact_point_count(); index++)
		{
			c_havok_contact_point *contact_point = havok_component->get_contact_point(index);
			match_assert(THIS_FILE, 169, !contact_point->matches_contact_description(contact_point_id, havok_component_index_b, havok_component_rigid_body_index_a, havok_component_rigid_body_index_b));
		}
#endif

		c_havok_component *havok_component_b = havok_component_index_b == NONE ? NULL : havok_component_get(havok_component_index_b);
		long object_index_b = havok_component_b ? havok_component_b->get_object_index() : NONE;
		byte surface_flags = 0;
		long surface_index = NONE;
		c_global_material_type global_material_type_a = k_global_material_type_default;
		c_global_material_type global_material_type_b = k_global_material_type_default;
		real friction = 1.0f;
		real restitution = 0.0f;

		calculate_contact_point_properties(&friction, &restitution, &global_material_type_a, &global_material_type_b, body_a, body_b, havok_component_index_a, havok_component_index_b, rigid_body_a, rigid_body_b);

		if (contact_body->getShape()->getType() == HK_SHAPE_COLLISION_SURFACE)
		{
			c_collision_surface_shape const *collision_surface_shape = static_cast<c_collision_surface_shape const *>(contact_body->getShape());
			surface_flags = collision_surface_shape->get_collision_surface_flags();
			surface_index = collision_surface_shape->get_surface_index();
		}

		contact_point_index = havok_component->notify_contact_point_added(contact_point_id, inverse_mass_scale, havok_get_environment_shape_key_from_cd_body(body_b), surface_index, object_index_b, surface_flags, rigid_body_a, rigid_body_b, friction, restitution, global_material_type_a, global_material_type_b);
		if (contact_point_index != NONE)
		{
			long component_rigid_body_index = havok_entity_get_havok_component_rigid_body_index(rigid_body_a);
			c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);

			contact_point->update(true, dynamics_contact_mgr, contact_body->getShape(), reversed, havok_component_index_a, component_rigid_body_index);

			c_impact::s_contact_description contact_description;
			c_impact::initialize_contact_description(&contact_description, true, havok_component_index_a, havok_component_rigid_body_index_a, global_material_type_a, havok_component_index_b, havok_component_rigid_body_index_b, global_material_type_b, contact_point->get_position(), contact_point->get_normal(), NONE, NULL);

			long impact_datum_index = NONE;
			impact_datum_index = havok_component->find_impact_which_includes_contact(&contact_description, true);
			if (impact_datum_index == NONE)
			{
				if (havok_component_b == NULL || havok_component_b->find_impact_which_includes_contact(&contact_description, false) == NONE)
				{
					if (c_impact::passes_the_biped_test(contact_description.havok_component_index_a, contact_description.havok_component_index_b, &contact_description.world_space_position, &contact_description.normal))
					{
						c_impact::e_states const state = c_impact::_state_contact;
						real score = c_impact::calculate_score(&contact_description.world_space_position, state);

						if (havok_component->make_space_for_new_impact(score, contact_description.rigid_body_index_a))
						{
							impact_datum_index = impact_new(&contact_description, state);
							havok_component->add_impact(impact_datum_index);
						}
					}
				}
			}

			if (impact_datum_index != NONE)
			{
				c_impact *impact = impact_get(impact_datum_index);

				match_assert(THIS_FILE, 226, contact_point->get_impact_datum_index()==NONE);
				contact_point->set_impact_datum_index(impact_datum_index);
				impact->add_reference(impact_datum_index);
				match_assert(THIS_FILE, 231, havok_component_index_a==impact->get_havok_component_index_a());
				match_assert(THIS_FILE, 232, contact_point->get_contact_havok_component_index()==impact->get_havok_component_index_b());
			}
		}
	}

	return contact_point_index;
}

void c_entity_listener::calculate_contact_point_properties(real *friction, real *restitution, c_global_material_type *global_material_type_a, c_global_material_type *global_material_type_b, hkCdBody const *body_a, hkCdBody const *body_b, long havok_component_index_a, long havok_component_index_b, hkRigidBody const *rigid_body_a, hkRigidBody const *rigid_body_b)
{
	match_assert(THIS_FILE, 254, global_material_type_a != NULL);
	match_assert(THIS_FILE, 255, global_material_type_b != NULL);

	long const k_maximum_bodies = 2;
	c_global_material_type *materials[k_maximum_bodies] = { global_material_type_a, global_material_type_b };
	hkCdBody const *bodies[k_maximum_bodies] = { body_a, body_b };
	real frictions[k_maximum_bodies];
	real restitutions[k_maximum_bodies];
	bool frictionless_contact = false;

	for (long body_index = 0; body_index < k_maximum_bodies; body_index++)
	{
		hkCdBody const *body = bodies[body_index];
		hkShape const *shape = body->getShape();

		calculate_havok_shape_properties(shape, hkGetRigidBody(body->getRootCollidable()), &frictions[body_index], &restitutions[body_index], materials[body_index]);
	}

	if (havok_component_index_a != NONE && havok_component_index_b != NONE)
	{
		c_havok_component *havok_component_a = havok_component_get(havok_component_index_a);
		c_havok_component *havok_component_b = havok_component_get(havok_component_index_b);
		e_object_type object_type_a = object_get_type(havok_component_a->get_object_index());
		e_object_type object_type_b = object_get_type(havok_component_b->get_object_index());

		if ((object_type_a == _object_type_biped && object_type_b == _object_type_vehicle) ||
			(object_type_b == _object_type_biped && object_type_a == _object_type_vehicle))
		{
			c_havok_component *vehicle_havok_component = object_type_a == _object_type_vehicle ? havok_component_a : havok_component_b;
			real_vector3d vehicle_translational_velocity;

			object_get_velocities(vehicle_havok_component->get_object_index(), &vehicle_translational_velocity, NULL);
			if (magnitude_squared3d(&vehicle_translational_velocity) > k_minimum_frictionless_contact_vehicle_speed * k_minimum_frictionless_contact_vehicle_speed)
			{
				frictionless_contact = true;
			}
		}
	}

	if (frictionless_contact)
	{
		*friction = 0.0f;
		*restitution = 1.0f;
	}
	else
	{
		*friction = hkMaterial::getCombinedFriction(frictions[0], frictions[1]);
		*restitution = hkMaterial::getCombinedRestitution(restitutions[0], restitutions[1]);
	}
}

void c_entity_listener::contactPointRemovedCallback(hkContactPointRemovedEvent &event)
{
	hkRigidBody *rigid_body_a = static_cast<hkRigidBody *>(event.m_entityA);
	hkRigidBody *rigid_body_b = static_cast<hkRigidBody *>(event.m_entityB);
	long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
	long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);

	if (event.m_callbackFiredFrom == rigid_body_a)
	{
		havok_component_get(havok_component_index_a)->notify_contact_point_removed(&event, rigid_body_a, rigid_body_b);
	}
	else
	{
		match_assert(THIS_FILE, 323, event.m_callbackFiredFrom==rigid_body_b);
		havok_component_get(havok_component_index_b)->notify_contact_point_removed(&event, rigid_body_b, rigid_body_a);
	}
}

void c_entity_listener::contactProcessCallback(hkContactProcessEvent &event)
{
	hkRigidBody *rigid_body_a = hkGetRigidBody(event.m_collidableA.getRootCollidable());
	hkRigidBody *rigid_body_b = hkGetRigidBody(event.m_collidableB.getRootCollidable());

	if (rigid_body_a != NULL && rigid_body_b != NULL)
	{
		long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
		long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);
		long rigid_body_index_a = havok_entity_get_havok_component_rigid_body_index(rigid_body_a);
		long rigid_body_index_b = havok_entity_get_havok_component_rigid_body_index(rigid_body_b);

		if (event.m_callbackFiredFrom == rigid_body_a)
		{
			havok_component_get(havok_component_index_a)->notify_contact_point_process(&event, havok_component_index_a, havok_component_index_b, rigid_body_index_a, rigid_body_index_b);
		}
		else
		{
			match_assert(THIS_FILE, 351, event.m_callbackFiredFrom == rigid_body_b);
			havok_component_get(havok_component_index_b)->notify_contact_point_process(&event, havok_component_index_b, havok_component_index_a, rigid_body_index_b, rigid_body_index_a);
		}
	}
}

bool c_entity_listener::should_backstep(hkCollidable const *collidable_a, hkCollidable const *collidable_b) const
{
	match_assert(THIS_FILE, 379, collidable_a != NULL);
	match_assert(THIS_FILE, 380, collidable_b != NULL);

	hkRigidBody *rigid_body_a = hkGetRigidBody(collidable_a);
	hkRigidBody *rigid_body_b = hkGetRigidBody(collidable_b);
	bool result = false;

	if (rigid_body_a != NULL && rigid_body_b != NULL)
	{
		if (rigid_body_a->isFixed() || rigid_body_b->isFixed() ||
			rigid_body_a->getMotionType() == hkRigidBodyCinfo::MOTION_KEYFRAMED ||
			rigid_body_b->getMotionType() == hkRigidBodyCinfo::MOTION_KEYFRAMED)
		{
			result = true;
		}
		else
		{
			long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
			long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);

			if (havok_component_index_a != NONE && havok_component_index_b != NONE)
			{
				c_havok_component *havok_component_a = havok_component_get(havok_component_index_a);
				/* An original bug: this is component a again. */
				c_havok_component *havok_component_b = havok_component_get(havok_component_index_a);
				object_header_datum *object_header_a = DATUM_GET(object_header_data, havok_component_a->get_object_index(), object_header_datum);
				object_header_datum *object_header_b = DATUM_GET(object_header_data, havok_component_b->get_object_index(), object_header_datum);
				bool no_vehicles = object_header_a->type != _object_type_vehicle && object_header_b->type != _object_type_vehicle ? true : false;
				bool one_vehicle_only = (object_header_a->type == _object_type_vehicle || object_header_b->type == _object_type_vehicle) && object_header_a->type != object_header_b->type ? true : false;

				result = one_vehicle_only || no_vehicles;
			}
		}
	}

	return result;
}

void c_entity_listener::clear_deactivated_entity_queue()
{
	while (!is_deactivated_entity_queue_empty())
	{
		dequeue_deactivated_entity();
	}

	m_deactivated_entity_current_queue_index = NONE;
	m_deactivated_entity_array.clear();
}

hkEntity *c_entity_listener::dequeue_deactivated_entity()
{
	match_assert(THIS_FILE, 438, !is_deactivated_entity_queue_empty());

	m_deactivated_entity_current_queue_index++;
	hkEntity *entity = m_deactivated_entity_array[m_deactivated_entity_current_queue_index];

	match_assert(THIS_FILE, 443, entity!=NULL);
	match_assert(THIS_FILE, 444, entity->getReferenceCount()>1 || (entity->getReferenceCount()==1&&havok_entity_get_havok_component_index(entity)==NONE));

	entity->removeReference();

	return entity;
}

void c_entity_listener::activate_deactivated_entity_queue()
{
	match_assert(THIS_FILE, 466, !m_deactivated_entity_queue_active);
	m_deactivated_entity_queue_active = true;
}

void c_entity_listener::deactivate_deactivated_entity_queue()
{
	m_deactivated_entity_queue_active = false;
}

bool c_entity_listener::is_deactivated_entity_queue_empty()
{
	return m_deactivated_entity_current_queue_index + 1 >= m_deactivated_entity_array.getSize();
}

c_entity_listener *c_entity_listener::get_global_entity_listener()
{
	match_assert(THIS_FILE, 490, g_entity_listener != NULL);
	return g_entity_listener;
}

void c_entity_listener::intialize_for_new_map()
{
	match_assert(THIS_FILE, 498, g_entity_listener == NULL);
	g_entity_listener = new c_entity_listener();
}

void c_entity_listener::dispose_from_old_map()
{
	match_assert(THIS_FILE, 506, g_entity_listener != NULL);
	delete g_entity_listener;
	g_entity_listener = NULL;
}

hkWorldPairwiseBackstepFilter *c_entity_listener::get_world_pairwise_backstep_filter()
{
	return &m_world_pairwise_backstep_filter;
}

void c_world_entity_listener::contactPointAddedCallback(hkContactPointAddedEvent &event)
{
	hkRigidBody *entity_a = hkGetRigidBody(event.m_bodyA.getRootCollidable());
	hkRigidBody *entity_b = hkGetRigidBody(event.m_bodyB.getRootCollidable());

	if (entity_a != NULL && entity_b != NULL &&
		entity_a->getMaterial().getResponseType() == hkEntityCinfo::RESPONSE_SIMPLE_CONTACT &&
		entity_b->getMaterial().getResponseType() == hkEntityCinfo::RESPONSE_SIMPLE_CONTACT &&
		(event.m_bodyA.getShape()->getType() == HK_SHAPE_COLLISION_SURFACE || event.m_bodyB.getShape()->getType() == HK_SHAPE_COLLISION_SURFACE))
	{
		bool const reversed = event.m_bodyA.getShape()->getType() != HK_SHAPE_COLLISION_SURFACE;
		c_collision_surface_shape const *collision_surface_shape = static_cast<c_collision_surface_shape const *>(reversed ? event.m_bodyB.getShape() : event.m_bodyA.getShape());
		hkRigidBody *rigid_body = reversed ? entity_a : entity_b;
		long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
		c_havok_component *havok_component = havok_component_get(havok_component_index);

		if (!havok_component->automatic_conveyor_motion_disabled())
		{
			match_assert(THIS_FILE, 541, collision_surface_shape->getType()==HK_SHAPE_COLLISION_SURFACE);

			if (TEST_BIT(collision_surface_shape->get_collision_surface_flags(), _collision_surface_conveyor_bit) && collision_surface_shape->is_structure_bsp_surface())
			{
				static hkVector4 zero_velocity(0.0f, 0.0f, 0.0f, 0.0f);
				hkResponseModifier::setSurfaceVelocity(&event.m_contactMgr, static_cast<hkRigidBody *>(event.m_callbackFiredFrom), &zero_velocity);
			}
		}
	}
}

void c_world_entity_listener::contactPointRemovedCallback(hkContactPointRemovedEvent &event)
{
}

void c_world_entity_listener::contactProcessCallback(hkContactProcessEvent &event)
{
}

c_world_entity_listener *c_world_entity_listener::get_global_entity_listener()
{
	match_assert(THIS_FILE, 576, g_entity_listener!=NULL);
	return g_entity_listener;
}

void c_world_entity_listener::intialize_for_new_map()
{
	match_assert(THIS_FILE, 584, g_entity_listener == NULL);
	g_entity_listener = new c_world_entity_listener();
}

void c_world_entity_listener::dispose_from_old_map()
{
	match_assert(THIS_FILE, 594, g_entity_listener != NULL);
	delete g_entity_listener;
	g_entity_listener = NULL;
}

c_broad_phase_border_listener::c_broad_phase_border_listener(hkWorld *world)
{
	m_world = world;
	addReference();
	m_world->addWorldDeletionListener(this);

	hkAabbPhantomCinfo info;
	hkVector4 const &world_min = m_world->m_broadPhaseExtents[0];
	hkVector4 const &world_max = m_world->m_broadPhaseExtents[1];
	real const k_local_real_min = -1.0e8f;
	real const k_local_real_max = 1.0e8f;

	match_assert(THIS_FILE, 616, world_min(0)<=world_max(0) && world_min(1)<=world_max(1) && world_min(2)<=world_max(2));
	match_assert(THIS_FILE, 617, IN_RANGE(world_min(0), k_local_real_min, k_local_real_max)&&IN_RANGE(world_min(1), k_local_real_min, k_local_real_max)&&IN_RANGE(world_min(2), k_local_real_min, k_local_real_max));
	match_assert(THIS_FILE, 618, IN_RANGE(world_max(0), k_local_real_min, k_local_real_max)&&IN_RANGE(world_max(1), k_local_real_min, k_local_real_max)&&IN_RANGE(world_max(2), k_local_real_min, k_local_real_max));

	{
		info.m_min.set(world_max(0), k_local_real_min, k_local_real_min);
		info.m_max.set(k_local_real_max, k_local_real_max, k_local_real_max);
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
	{
		info.m_min.set(k_local_real_min, k_local_real_min, k_local_real_min);
		info.m_max.set(world_min(0), k_local_real_max, k_local_real_max);
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
	{
		info.m_min.set(k_local_real_min, k_local_real_min, k_local_real_min);
		info.m_max.set(k_local_real_max, world_min(1), k_local_real_max);
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
	{
		info.m_min.set(k_local_real_min, world_max(1), k_local_real_min);
		info.m_max.set(k_local_real_max, k_local_real_max, k_local_real_max);
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
	{
		info.m_min.set(k_local_real_min, k_local_real_min, k_local_real_min);
		info.m_max.set(k_local_real_max, k_local_real_max, world_min(2));
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
	{
		info.m_min.set(k_local_real_min, k_local_real_min, world_max(2));
		info.m_max.set(k_local_real_max, k_local_real_max, k_local_real_max);
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
}

void c_broad_phase_border_listener::collidableAddedCallback(hkCollidableAddedEvent const &event)
{
	hkRigidBody *rigid_body = hkGetRigidBody(event.m_collidable);
	if (rigid_body != NULL)
	{
		long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
		if (havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(havok_component_index);
			long object_index = havok_component->get_object_index();

			havok_component->set_is_outside_broadphase(true);
			if (simulation_query_object_is_predicted(object_index))
			{
			}
			else
			{
				object_datum *object = object_get(havok_component->get_object_index());
				error(_error_category_objects, _error_delayed, "rigid body has exited broadphase at (%f %f %f).  The associated object has been deleted. %s",
					object->object.relative_position.x,
					object->object.relative_position.y,
					object->object.relative_position.z,
					object_describe(havok_component->get_object_index()));
				object_delete(havok_component->get_object_index());
			}
		}
	}
}

void c_broad_phase_border_listener::collidableRemovedCallback(hkCollidableRemovedEvent const &event)
{
	hkRigidBody *rigid_body = hkGetRigidBody(event.m_collidable);
	if (rigid_body != NULL)
	{
		long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
		if (havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(havok_component_index);
			havok_component->set_is_outside_broadphase(false);
		}
	}
}

void c_broad_phase_border_listener::worldDeletedCallback(hkWorld *world)
{
	m_world->removeWorldDeletionListener(this);
	match_assert(THIS_FILE, 728, getReferenceCount()==2);
	removeReference();
}

void c_entity_listener::queue_deactivated_entity(hkEntity *entity)
{
	if (m_deactivated_entity_queue_active)
	{
		entity->addReference();
		m_deactivated_entity_array.pushBack(entity);
	}
}
