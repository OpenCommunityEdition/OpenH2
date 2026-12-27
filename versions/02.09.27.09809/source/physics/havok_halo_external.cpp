/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "main/console.h"
#include "memory/data.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/havok_component.h"
#include "physics/havok_halo_external.h"
#include "physics/havok_shapes.h"
#include "physics/physics_model_definitions.h"
#include "units/bipeds.h"

#include <hkbase/hkBase.h>
#include <hkmath2/hkMath.h>
#include <hkcollide2/shape/hkShape.h>
#include <hkdynamics2/collide/hkCollisionListener.h>
#include <hkdynamics2/entity/hkRigidBody.h>
#include <hkpreprocess/convexhull/hkGeometryUtility.h>
#include <hkserialize2/registry/hkDefaultClassRegistry.h>
#include <hkserialize2/packet/hkPacket.h>
#include <hkserialize2/packet/hkObjectPacket.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\physics\\havok_halo_external.cpp"

#ifdef _XBOX
static long const k_tag_cache_base_address = 0x80061000;
#endif

/* ---------- prototypes */

void __cdecl halo_external_message_error(char const *string);
void __cdecl halo_external_message_message(char const *string);
void __cdecl halo_external_message_assert(char const *string);
void __cdecl halo_external_message_warning(char const *string);
static bool should_biped_use_projected_velocity_test(hkRigidBody *rigid_body, hkContactPointAddedEvent *event);

/* ---------- code */

void __cdecl halo_external_breakpoint()
{
	match_vassert(THIS_FILE, 23, false, "havok breakpoint :-)");
}

void __cdecl halo_external_message_error(char const *string)
{
	char buffer[1024];

	match_assert(THIS_FILE, 34, string);
	match_vassert(THIS_FILE, 36, false, csnzprintf(buffer, sizeof(buffer), "havok error: %s", string));
}

void __cdecl halo_external_message_message(char const *string)
{
	match_assert(THIS_FILE, 45, string);
	console_printf("havok message: %s", string);
}

void __cdecl halo_external_message_assert(char const *string)
{
#ifdef DEBUG
	char buffer[1024];

	if (strstr(string, "CI != - 1") || strstr(string, "0x57333157") || strstr(string, "0x145de132") || strstr(string, "0x10887742"))
	{
		error(_error_delayed, "havok warning: %s", string);
	}
	else if (strstr(string, "m_shapeKey is set in hkCdBody, but no hkShapeCollection can be found as a parent"))
	{
	}
	else
	{
		match_assert(THIS_FILE, 72, string);
		match_vassert(THIS_FILE, 74, false, csnzprintf(buffer, sizeof(buffer), "havok assert: %s", string));
	}
#endif
}

void __cdecl halo_external_message_warning(char const *string)
{
	match_assert(THIS_FILE, 84, string);
}

bool __cdecl halo_update_rigid_body_clip_velocity(hkContactPointAddedEvent *event, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, real velocity_threshold, real velocity_reduction, real maximum_velocity)
{
	match_assert(THIS_FILE, 154, rigid_body_a != NULL);
	match_assert(THIS_FILE, 155, rigid_body_b != NULL);

	long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
	long rigid_body_index_a = havok_entity_get_havok_component_rigid_body_index(rigid_body_a);
	long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);
	c_havok_component *havok_component_a = havok_component_get(havok_component_index_a);
	object_datum *object_a = object_get(havok_component_a->get_object_index());
	/* An original bug: this is component a again. */
	c_havok_component *havok_component_b = havok_component_index_b != NONE ? havok_component_get(havok_component_index_a) : NULL;
	object_datum *object_b = havok_component_b ? object_get(havok_component_b->get_object_index()) : NULL;
	bool result = false;
	real speed = rigid_body_a->getLinearVelocity().length3();

	if (rigid_body_b->getMotionType() != hkRigidBodyCinfo::MOTION_FIXED)
	{
		hkVector4 relative_velocity;
		relative_velocity.setSub4(rigid_body_a->getLinearVelocity(), rigid_body_b->getLinearVelocity());
		real relative_speed = relative_velocity.length3();
		if (relative_speed < speed)
		{
			speed = relative_speed;
		}
	}

	switch (object_a->object.object_identifier.get_type())
	{
	case _object_type_biped:
	{
		biped_datum *biped = biped_get(havok_component_a->get_object_index());
		if (biped->biped.physics.is_immune_to_collision_damage() && object_b && object_b->object.object_identifier.get_type() == _object_type_biped)
		{
		}
		else if (biped->biped.relaxation_state == _biped_relaxation_state_none)
		{
			result = MIN(maximum_velocity, speed) > velocity_threshold;
			if (!result && speed > velocity_threshold && !should_biped_use_projected_velocity_test(rigid_body_a, event))
			{
				result = true;
			}
		}
		else
		{
			result = speed > velocity_threshold;
		}
	}
	break;
	default:
	{
		result = speed > velocity_threshold;
	}
	break;
	}

	if (result)
	{
		real change_in_speed = speed - velocity_reduction;
		havok_component_a->notify_velocity_clipped(change_in_speed, rigid_body_index_a, event);
	}

	return result;
}

static bool should_biped_use_projected_velocity_test(hkRigidBody *rigid_body, hkContactPointAddedEvent *event)
{
	hkShape const *shape_a = event->m_bodyA.getShape();
	bool const body_a_is_collision_surface = shape_a->getType() == HK_SHAPE_COLLISION_SURFACE;
	hkShape const *shape_b = event->m_bodyB.getShape();
	bool const body_b_is_collision_surface = shape_b->getType() == HK_SHAPE_COLLISION_SURFACE;
	bool result = true;

	if (body_a_is_collision_surface || body_b_is_collision_surface)
	{
		hkCdBody const &surface_body = body_a_is_collision_surface ? event->m_bodyA : event->m_bodyB;
		c_collision_surface_shape const *surface_shape = static_cast<c_collision_surface_shape const *>(surface_body.getShape());
		hkVector4 edge0;
		hkVector4 edge1;
		hkVector4 normal;

		match_vassert(THIS_FILE, 107, surface_shape->get_vertex_count() > 2, "Weird: Should have >2 point in c_collision_surface_shape");
		edge0.setSub4(*surface_shape->get_vertex(1), *surface_shape->get_vertex(0));
		edge1.setSub4(*surface_shape->get_vertex(2), *surface_shape->get_vertex(0));
		normal.setCross(edge0, edge1);
		normal.setTransformedPos(surface_body.getTransform(), normal);
		hkVector4 vel(rigid_body->getLinearVelocity());
		normal.normalize3();
		if (hkMath::fabs(normal.dot3(event->m_contactPoint->getNormal())) < 0.577)
		{
			result = false;
		}
	}

	return result;
}

bool __cdecl havok_should_sweep_rigid_body_vertices(hkRigidBody *rigid_body)
{
	long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
	bool result = true;

	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		object_datum *object = object_get(havok_component->get_object_index());
		if (object->object.physics_flags.test(_object_was_in_local_physics_bit) || object->object.physics_flags.test(_object_in_local_physics_bit))
		{
			result = !object_is_valid_early_mover(object->object.local_physics_space_object_index, false);
		}
	}

	return result;
}

void havok_notify_rigid_bodies_backstepped(hkRigidBody const *rigid_body_a, hkRigidBody const *rigid_body_b)
{
	long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
	long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);

	if (havok_component_index_a != NONE)
	{
		havok_component_get(havok_component_index_a)->notify_back_stepped();
	}
	if (havok_component_index_b != NONE)
	{
		havok_component_get(havok_component_index_b)->notify_back_stepped();
	}
}

bool __cdecl halo_managed_memory_address(hkReferencedObject const *object)
{
#ifdef _XBOX
	return IN_RANGE((long)object, k_tag_cache_base_address, k_tag_cache_base_address + cache_files_get_total_tags_size());
#else
	return false;
#endif
}

#ifdef DEBUG
void halo_verify_reference_count(hkReferencedObject const *object, long new_reference_count)
{
	if (!halo_managed_memory_address(object))
	{
		return;
	}

	match_assert(THIS_FILE, 288, new_reference_count>=k_minimum_physics_model_shape_reference_count);
}
#endif

void HK_CALL hkGeometryUtility::createConvexGeometry(hkStridedVertices const &stridedVertsIn, hkGeometry &geometryOut)
{
	match_unreachable(THIS_FILE, 301);
}

void HK_CALL hkGeometryUtility::createConvexGeometry(hkStridedVertices const &stridedVertsIn, hkGeometry &geometryOut, hkArray<hkVector4> &planeEquationsOut)
{
	match_unreachable(THIS_FILE, 311);
}

hkDefaultClassRegistry::hkDefaultClassRegistry()
{
	match_unreachable(THIS_FILE, 320);
}

hkDefaultClassRegistry::~hkDefaultClassRegistry()
{
	match_unreachable(THIS_FILE, 328);
}

void hkDefaultClassRegistry::registerClass(hkClass const *klass, char const *name)
{
	match_unreachable(THIS_FILE, 337);
}

hkClass const *hkDefaultClassRegistry::getClassFromName(char const *name) const
{
	match_unreachable(THIS_FILE, 345);
	return NULL;
}

char const *hkDefaultClassRegistry::getNameFromClass(hkClass const *klass) const
{
	match_unreachable(THIS_FILE, 353);
	return NULL;
}

void hkDefaultClassRegistry::getClasses(hkArray<hkClass const *> &classesOut) const
{
	match_unreachable(THIS_FILE, 361);
}

hkObjectPacket::hkObjectPacket(hkString const &name, hkClass const *klass) :
	hkPacket(OBJECT, name)
{
	match_unreachable(THIS_FILE, 373);
}

hkObjectPacket::~hkObjectPacket()
{
	match_unreachable(THIS_FILE, 381);
}
