/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/collision_bsp.h"
#include "physics/havok.h"
#include "physics/havok_constants.h"
#include "physics/havok_math.h"
#include "physics/havok_sdk_dynamics.h"
#include "physics/havok_sdk_shapes.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "physics/physics_models.h"
#include "render/old_render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"

#include <float.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\havok.cpp"

#define HAVOK_TIME_STEP (1.0f/30.0f)
#define HAVOK_UPDATES_PER_SECOND 30.0f
#define ENVIRONMENT_MOPP_FIT_TOLERANCE (1.0f / 16.0f)

/* ---------- prototypes */

static void havok_build_environment_list();
static void havok_build_environment_mopp();
static void havok_build_environment_bsp();

/* ---------- globals */

real g_havok_collision_tolerance = 0.05f;
long g_havok_debug_mode = _havok_debug_mode_network;
long g_havok_environment_type = _havok_environment_type_surface_mopp;
real g_havok_shape_radius = 0.01f;

/* The key of Havok's license. */
extern char const *HK_KEYCODE;
extern unsigned int const HK_KEYVALUE;
char const *HK_KEYCODE = "Bungie";
unsigned int const HK_KEYVALUE = 0x880fff49;

static hkVisualDebugger *g_debugger;
static hkWorld *g_world;
bool g_havok_memory_statistics;
bool g_havok_jumping_beans;
static hkArray<hkRigidBody *> g_environment_bodies;
static hkArray<long> g_object_indices;

/* ---------- code */

void havok_initialize()
{
	hkBaseSystem::init();
}

void havok_dispose()
{
	match_assert(THIS_FILE, 116, !g_debugger);
	match_assert(THIS_FILE, 117, !g_world);

	hkBaseSystem::quit();
}

void havok_initialize_for_new_map()
{
	match_assert(THIS_FILE, 128, !g_world);

	hkWorldConstructionInfo world_info;
	world_info.m_gravity = hkVector4(0.0f, 0.0f, -9.78f / 3.048f);
	world_info.setBroadPhaseWorldSize(256.0f);
	world_info.setupSolverInfo(HK_SOLVER_TYPE_4ITERS_MEDIUM);
	world_info.m_collisionTolerance = g_havok_collision_tolerance;

	g_world = new hkWorld(world_info);
	match_assert(THIS_FILE, 139, g_world);

	match_assert(THIS_FILE, 143, !g_debugger);
	if (g_havok_debug_mode != _havok_debug_mode_none)
	{
		g_debugger = hkVisualDebugger::create(g_world);
		match_assert(THIS_FILE, 147, g_debugger);

		if (g_havok_debug_mode == _havok_debug_mode_movie)
		{
			g_debugger->capture("test.hkm");
		}
		if (g_havok_debug_mode == _havok_debug_mode_network)
		{
			g_debugger->serve();
		}
	}

	hkAgentRegisterUtil::registerAllAgents(g_world->getCollisionDispatcher());

	hkGroupCollisionFilter *filter = new hkGroupCollisionFilter();
	match_assert(THIS_FILE, 159, filter);
	filter->disableCollisionGroups(0xffffffff, 0xffffffff);
	g_world->setCollisionFilter(filter);
	filter->removeReference();
}

void havok_dispose_from_old_map()
{
	g_object_indices.clearAndDeallocate();

	if (g_debugger)
	{
		delete g_debugger;
		g_debugger = NULL;
	}

	if (g_world)
	{
		g_world->removeReference();
		g_world = NULL;
	}
}

void havok_initialize_for_new_structure_bsp()
{
	switch (PIN(g_havok_environment_type, 0, k_havok_environment_type_count))
	{
	case _havok_environment_type_list:
		havok_build_environment_list();
		break;
	case _havok_environment_type_surface_mopp:
		havok_build_environment_mopp();
		break;
	case _havok_environment_type_bsp:
		havok_build_environment_bsp();
		break;
	}
}

void havok_dispose_from_old_structure_bsp()
{
	for (long body_index = 0; body_index < g_environment_bodies.getSize(); body_index++)
	{
		g_environment_bodies[body_index]->removeReference();
	}

	g_environment_bodies.clearAndDeallocate();
}

void havok_save_to_game_state()
{
	while (g_object_indices.getSize())
	{
		havok_object_delete(g_object_indices.back());
	}
}

void havok_load_from_game_state()
{
	c_object_iterator<object_datum *> iterator;

	iterator.begin(0, 0);
	while (iterator.next())
	{
		havok_object_new(iterator.get_index());
	}
}

static void havok_build_environment_list()
{
	collision_bsp const *bsp = global_collision_bsp_get();

	for (long surface_index = 0; surface_index < bsp->surfaces.count; surface_index++)
	{
		real_point3d points[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
		long point_count = collision_surface_polygon(bsp, surface_index, points);

		for (long point_index = 1; point_index + 1 < point_count; point_index++)
		{
			real_point3d const *point0 = &points[0];
			real_point3d const *point1 = &points[point_index];
			real_point3d const *point2 = &points[point_index + 1];

			hkTriangleShape *shape = new hkTriangleShape(
				hkVector4(point0->x, point0->y, point0->z),
				hkVector4(point1->x, point1->y, point1->z),
				hkVector4(point2->x, point2->y, point2->z));
			match_vassert(THIS_FILE, 269, shape, "havok couldn't create triangle shape for global collision bsp");
			shape->setRadius(g_havok_shape_radius);

			hkRigidBodyConstructionInfo info;
			info.m_shape = shape;
			info.m_collisionFilterInfo = _havok_group_environment;
			info.m_motionType = HK_MOTION_FIXED;

			hkRigidBody *body = new hkRigidBody(info);
			match_vassert(THIS_FILE, 277, body, "havok couldn't create rigid body for global collision bsp");
			g_environment_bodies.pushBack(body);

			match_assert(THIS_FILE, 280, g_world);
			g_world->addEntity(body);

			shape->removeReference();
		}
	}
}

static void havok_build_environment_mopp()
{
	c_environment_shape *environment_shape = new c_environment_shape();
	match_vassert(THIS_FILE, 294, environment_shape, "havok couldn't create a shape for the global collision bsp");

#ifdef TAG_BUILD
	{
		hkMoppFitToleranceRequirements requirements;
		requirements.setAbsoluteFitToleranceOfTriangles(ENVIRONMENT_MOPP_FIT_TOLERANCE);

		hkMoppCode *mopp_code = hkMoppUtility::buildCode(environment_shape, requirements);
		match_vassert(THIS_FILE, 303, mopp_code, "havok couldn't create mopp code for global collision bsp");

		scenario *scenario = global_scenario_get();
		match_vassert(THIS_FILE, 310, scenario->old_structure_physics.count == scenario->structure_bsp_references.count || tag_block_resize(&scenario->old_structure_physics, scenario->structure_bsp_references.count), "couldn't resize scenario structure physics");

		tag_data *mopp_code_data = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->old_structure_physics, global_structure_bsp_index, tag_data);
		match_vassert(THIS_FILE, 317, tag_data_resize(mopp_code_data, 0) && mopp_code_data_append_mopp_code(mopp_code_data, mopp_code) != NONE, "couldn't write the mopp code data to the structure physics");

		mopp_code->removeReference();
	}
#endif

	hkMoppBvTreeShape *mopp_shape = new hkMoppBvTreeShape(environment_shape, mopp_code_data_get_mopp_code(TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->old_structure_physics, global_structure_bsp_index, tag_data), 0));
	match_vassert(THIS_FILE, 325, mopp_shape, "havok couldn't create mopp shape for global collision bsp");

	hkRigidBodyConstructionInfo info;
	info.m_shape = mopp_shape;
	info.m_collisionFilterInfo = _havok_group_environment;
	info.m_motionType = HK_MOTION_FIXED;

	hkRigidBody *body = new hkRigidBody(info);
	match_vassert(THIS_FILE, 332, body, "havok couldn't create rigid body for global collision bsp");
	g_environment_bodies.pushBack(body);

	match_assert(THIS_FILE, 335, g_world);
	g_world->addEntity(body);

	mopp_shape->removeReference();
	environment_shape->removeReference();
}

static void havok_build_environment_bsp()
{
	c_collision_geometry_shape *geometry_shape = new c_collision_geometry_shape(global_collision_bsp_get());
	match_vassert(THIS_FILE, 348, geometry_shape, "havok couldn't create geometry shape for global collision bsp");

	c_collision_bsp_shape *bsp_shape = new c_collision_bsp_shape(geometry_shape);
	match_vassert(THIS_FILE, 351, bsp_shape, "havok couldn't create bsp shape for global collision bsp");

	hkRigidBodyConstructionInfo info;
	info.m_shape = bsp_shape;
	info.m_collisionFilterInfo = _havok_group_environment;
	info.m_motionType = HK_MOTION_FIXED;

	hkRigidBody *body = new hkRigidBody(info);
	match_vassert(THIS_FILE, 358, body, "havok couldn't create rigid body for global collision bsp");
	g_environment_bodies.pushBack(body);

	match_assert(THIS_FILE, 361, g_world);
	g_world->addEntity(body);

	bsp_shape->removeReference();
	geometry_shape->removeReference();
}

void havok_update(real dt)
{
	static profile_section profile_section_havok_update_object = { "havok_update_object", NONE, true };
	static profile_section profile_section_havok = { "havok", NONE, true };

	profile_enter(profile_section_havok);

	if (g_world)
	{
		match_assert(THIS_FILE, 376, realcmp(dt, 1.0f/30.0f));

		if (g_havok_jumping_beans)
		{
			for (long index = 0; index < g_object_indices.getSize(); index++)
			{
				object_datum *object = object_get(g_object_indices[index]);
				hkRigidBody *entity = object->object.havok_entity;

				if (!entity->isActive())
				{
					hkVector4 linear_impulse;
					hkVector4 angular_impulse;
					hkMatrix3 inertia;
					real_vector3d direction;

					_random_vector_in_cone3d(get_global_local_random_seed_address(), THIS_FILE, 395, global_up3d, 0.0f, 0.25f * _pi, &direction);
					hkVector4_from_real_vector3d(&linear_impulse, &direction);
					real mass = entity->getMass();
					linear_impulse.mul4(_random_range(get_global_random_seed_address(), THIS_FILE, 397, 4, 8) * mass);
					entity->applyLinearImpulse(linear_impulse);

					_random_direction3d(get_global_local_random_seed_address(), THIS_FILE, 400, &direction);
					hkVector4_from_real_vector3d(&angular_impulse, &direction);
					entity->getInertiaWorld(inertia);
					angular_impulse.mul4(_random_range(get_global_random_seed_address(), THIS_FILE, 403, 0, 0));
					angular_impulse.setMul3(inertia, angular_impulse);
					entity->applyAngularImpulse(angular_impulse);
				}
			}

			for (long index = 0; index < g_object_indices.getSize(); index++)
			{
				object_datum *object = object_get(g_object_indices[index]);
				hkRigidBody *entity = object->object.havok_entity;

				entity->forceActivate();
			}
		}

		_control87(_CW_DEFAULT, _MCW_EM);

		g_world->stepDeltaTime(0.5f * dt);
		if (g_havok_debug_mode != _havok_debug_mode_none)
		{
			hkVisualDebugger::step();
		}

		g_world->stepDeltaTime(0.5f * dt);
		if (g_havok_debug_mode != _havok_debug_mode_none)
		{
			hkVisualDebugger::step();
		}

		_clearfp();
		real_math_reset_precision();

		long object_count = g_object_indices.getSize();
		for (long index = 0; index < object_count; index++)
		{
			long object_index = g_object_indices[index];
			object_datum *object = object_get(object_index);
			hkRigidBody *entity = object->object.havok_entity;
			bool active = entity->isActive();

			if (active)
			{
				profile_enter(profile_section_havok_update_object);

				havok_object_disconnect_entity(object_index);
				match_assert(THIS_FILE, 452, object_get(object_index)->object.parent_object_index==NONE);

				real_matrix4x3 matrix;
				matrix4x3_from_hkTransform(&matrix, &entity->getTransform());
				object_set_position(object_index, &matrix.position, &matrix.forward, &matrix.up);

				real_vector3d translational_velocity;
				real_vector3d angular_velocity;
				real_vector3d_from_hkVector4(&translational_velocity, &entity->getLinearVelocity());
				scale_vector3d(&translational_velocity, HAVOK_TIME_STEP, &translational_velocity);
				real_vector3d_from_hkVector4(&angular_velocity, &entity->getAngularVelocity());
				scale_vector3d(&angular_velocity, HAVOK_TIME_STEP, &angular_velocity);
				object_set_velocities(object_index, &translational_velocity, &angular_velocity);

				havok_object_connect_entity(object_index, entity);

				profile_exit(profile_section_havok_update_object);
			}
		}
	}

	profile_exit(profile_section_havok);
}

void havok_debug_render()
{
	if (g_havok_memory_statistics)
	{
		char string[1024];
		hkMemoryStatistics statistics;

		hkMemory::getInstance().getStatSynopsis(&statistics);
		sprintf(string, "|n|n|npool total %5d|n pool used %5d|n  os total %5d|n   os peak %5d|n     total %5d|n",
			statistics.m_poolMemoryTotal,
			statistics.m_poolMemoryUsed,
			statistics.m_osMemoryTotal,
			statistics.m_osHighMark,
			statistics.m_poolMemoryTotal + statistics.m_osMemoryTotal);
		OLD_render_debug_string(string);
	}
}

void havok_physics_definition_new(physics_definition *physics)
{
}

void havok_physics_definition_delete(physics_definition *physics)
{
}

void havok_collision_model_new(collision_model *model)
{
}

void havok_collision_model_delete(collision_model *model)
{
}

void havok_object_new(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 652, object->object.havok_entity==HK_NULL);

	switch (object->object.type)
	{
	case _object_type_scenery:
	{
		scenery_datum *scenery = scenery_get(object_index);

		if (scenery->scenery.rigid_body_index != NONE)
		{
			scenery_definition *definition = scenery_definition_get(scenery->definition_index);

			if (TEST_FLAG(definition->scenery.flags, _scenery_physically_simulated_bit))
			{
				s_physics_model_instance instance;

				if (physics_model_instance_new(&instance, object_index))
				{
					s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->rigid_bodies, scenery->scenery.rigid_body_index, s_physics_model_rigid_body);
					hkTransform transform;
					real_matrix4x3 matrix;

					match_assert(THIS_FILE, 731, rigid_body->node_index==NONE);

					object_get_origin(object_index, &matrix.position);
					object_get_orientation(object_index, &matrix.forward, &matrix.up);
					cross_product3d(&matrix.up, &matrix.forward, &matrix.left);
					hkTransform_from_matrix4x3(&transform, &matrix);

					hkQuaternion rotation(transform.getRotation());

					hkRigidBodyConstructionInfo info;
					info.m_shape = rigid_body->shape;
					info.m_position = hkVector4(matrix.position.x, matrix.position.y, matrix.position.z);
					info.m_rotation = rotation;
					info.m_inertiaTensor = rigid_body->inertia_tensor;
					info.m_centerOfMass = rigid_body->center_of_mass;
					info.m_mass = rigid_body->mass;
					info.m_friction = 0.5f;
					info.m_restitution = 0.5f;
					info.m_motionType = HK_MOTION_STABILIZED_BOX_INERTIA;

					havok_object_connect_entity(object_index, new hkRigidBody(info));

					match_assert(THIS_FILE, 751, g_world);
					g_world->addEntity(havok_object_get_entity(object_index));
					g_object_indices.pushBack(object_index);
				}
			}
		}
		break;
	}
	}
}

void havok_object_update(long object_index)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_entity)
	{
		switch (object->object.type)
		{
		case _object_type_biped:
		{
			biped_definition *definition = biped_definition_get(object->definition_index);
			real radius = definition->biped.collision_radius;
			hkVector4 velocity;
			real_point3d origin;

			object_get_origin(object_index, &origin);
			velocity.setSub4(hkVector4(origin.x, origin.y, origin.z + radius), object->object.havok_entity->getPosition());
			velocity.mul4(HAVOK_UPDATES_PER_SECOND);

			if (!velocity.equals3(hkVector4::getZero()))
			{
				object->object.havok_entity->setLinearVelocity(velocity);
				object->object.havok_entity->forceActivate();
			}
			break;
		}
		case _object_type_vehicle:
		{
			real_point3d origin;
			object_get_origin(object_index, &origin);

			hkVector4 linear_velocity;
			linear_velocity.setSub4(hkVector4(origin.x, origin.y, origin.z), object->object.havok_entity->getPosition());
			linear_velocity.mul4(HAVOK_UPDATES_PER_SECOND);

			real_vector3d up;
			real_vector3d forward;
			real_vector3d left;
			object_get_orientation(object_index, &forward, &up);
			cross_product3d(&up, &forward, &left);

			hkRotation rotation;
			hkRotation delta;
			hkVector4_from_real_vector3d(&rotation.getColumn(0), &forward);
			hkVector4_from_real_vector3d(&rotation.getColumn(1), &left);
			hkVector4_from_real_vector3d(&rotation.getColumn(2), &up);
			delta.setMulInverse(rotation, object->object.havok_entity->getTransform().getRotation());

			hkQuaternion quaternion(delta);
			real cosine = hkMath::fabs(quaternion.getReal());
			real angle = 2.0f * hkMath::acos(cosine > 1.0f ? 1.0f : cosine);
			hkVector4 angular_velocity;

			if (angle != 0.0f)
			{
				quaternion.getAxis(angular_velocity);
			}
			else
			{
				angular_velocity.setZero4();
			}
			angular_velocity.mul4(HAVOK_UPDATES_PER_SECOND * angle);

			if (!linear_velocity.equals3(hkVector4::getZero()) || !angular_velocity.equals3(hkVector4::getZero()))
			{
				object->object.havok_entity->setLinearVelocity(linear_velocity);
				object->object.havok_entity->setAngularVelocity(angular_velocity);
				object->object.havok_entity->forceActivate();
			}
			break;
		}
		}
	}
}

void havok_object_delete(long object_index)
{
	if (havok_object_get_entity(object_index))
	{
		hkRigidBody *entity = havok_object_disconnect_entity(object_index);
		long index;

		match_assert(THIS_FILE, 856, g_world);
		g_world->removeEntity(entity);
		entity->removeReference();

		for (index = g_object_indices.getSize() - 1; index >= 0; index--)
		{
			if (g_object_indices[index] == object_index)
			{
				g_object_indices.removeAt(index);
				break;
			}
		}
	}
}

hkRigidBody *havok_object_get_entity(long object_index)
{
	return object_get(object_index)->object.havok_entity;
}

void havok_object_connect_entity(long object_index, hkRigidBody *entity)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 885, object->object.havok_entity==NULL);
	object->object.havok_entity = entity;
	match_assert(THIS_FILE, 887, object->object.havok_entity!=NULL);
}

hkRigidBody *havok_object_disconnect_entity(long object_index)
{
	object_datum *object = object_get(object_index);
	hkRigidBody *entity = object->object.havok_entity;

	match_assert(THIS_FILE, 898, object->object.havok_entity!=NULL);
	object->object.havok_entity = NULL;

	return entity;
}

void havok_object_set_position(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up)
{
	hkRigidBody *entity = havok_object_get_entity(object_index);

	if (entity)
	{
		match_assert(THIS_FILE, 914, (forward!=NULL)==(up!=NULL));

		if (position && forward)
		{
			hkTransform transform;
			real_matrix4x3 matrix;

			matrix4x3_from_point_and_vectors(&matrix, position, forward, up);
			hkTransform_from_matrix4x3(&transform, &matrix);
			entity->setTransform(transform);
		}
		else if (position)
		{
			hkVector4 havok_position;

			hkVector4_from_real_point3d(&havok_position, position);
			entity->setPosition(havok_position);
		}
		else if (forward)
		{
			match_vassert(THIS_FILE, 934, false, "crap, tell chucky that someone tried to only rotate a havok object");
		}
	}
}

void havok_object_set_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity)
{
	hkRigidBody *entity = havok_object_get_entity(object_index);

	if (entity)
	{
		if (translational_velocity)
		{
			hkVector4 velocity;

			hkVector4_from_real_vector3d(&velocity, translational_velocity);
			velocity.mul4(HAVOK_UPDATES_PER_SECOND);
			entity->setLinearVelocity(velocity);
		}

		if (angular_velocity)
		{
			hkVector4 velocity;

			hkVector4_from_real_vector3d(&velocity, angular_velocity);
			velocity.mul4(HAVOK_UPDATES_PER_SECOND);
			entity->setAngularVelocity(velocity);
		}
	}
}
