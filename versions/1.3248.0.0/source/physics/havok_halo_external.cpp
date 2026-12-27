#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "main/console.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "objects/object_early_movers.h"
#include "physics/havok_component.h"
#include "havok_entity_layout.h"
#include "units/bipeds.h"
#include <string.h>

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_halo_external.cpp"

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

void __cdecl halo_external_message_warning(char const *string)
{
	match_assert(THIS_FILE, 84, string);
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

enum { k_minimum_physics_model_shape_reference_count = 128 };

__declspec(noinline) bool __cdecl halo_managed_memory_address(hkReferencedObject const *object)
{
	byte *base = (byte *)tag_address_from_offset(0);
	return _tmpl_IN_RANGE<byte const *>((byte const *)object, base, base + g_tags_working_set.size);
}

void halo_verify_reference_count(hkReferencedObject const *object, long new_reference_count)
{
	if (!halo_managed_memory_address(object))
	{
		return;
	}

	match_assert(THIS_FILE, 289, new_reference_count>=k_minimum_physics_model_shape_reference_count);
}

void __cdecl halo_external_message_assert(char const *string)
{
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
}

bool should_biped_use_projected_velocity_test(hkRigidBody *rigid_body, hkContactPointAddedEvent *event);

static inline real velocity_length(real_vector3d const &velocity)
{
	return sqrtf(velocity.i * velocity.i + velocity.j * velocity.j + velocity.k * velocity.k);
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
	real_vector3d const &velocity = *reinterpret_cast<real_vector3d const *>(rigid_body_a->motion->linear_velocity);
	real const i_squared = velocity.i * velocity.i;
	real const j_squared = velocity.j * velocity.j;
	real const k_squared = velocity.k * velocity.k;
	real speed = sqrtf(i_squared + j_squared + k_squared);

	enum { k_motion_fixed = 7 };
	if (rigid_body_b->motion->get_motion_type() != k_motion_fixed)
	{
		real_vector3d relative_velocity;
		subtract_vectors3d(reinterpret_cast<real_vector3d const *>(rigid_body_a->motion->linear_velocity),
			reinterpret_cast<real_vector3d const *>(rigid_body_b->motion->linear_velocity), &relative_velocity);
		real relative_speed = velocity_length(relative_velocity);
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
