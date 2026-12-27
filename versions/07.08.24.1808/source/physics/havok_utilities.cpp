/* ---------- headers */

#include "physics/havok.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "math/real_math.h"
#include "memory/byte_swapping.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/havok_memory.h"
#include "physics/physics_model_definitions.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"

#include <hkbase/hkBase.h>
#include <hkmath2/hkMath.h>
#include <hkmath2/basetypes/hkAabb.h>
#include <hkcollide2/agent/hkCdBody.h>
#include <hkcollide2/algorithms/mopp/code/hkMoppCode.h>
#include <hkcollide2/agent/hkCdPoint.h>
#include <hkcollide2/agent/hkCdPointCollector.h>
#include <hkcollide2/castutil/hkWorldRayCastInput.h>
#include <hkcollide2/shape/hkRayHitCollector.h>
#include <hkcollide2/shape/hkShapeRayCastOutput.h>
#include <hkcollide2/shape/convex/hkConvexShape.h>
#include <hkcollide2/shape/multisphere/hkMultiSphereShape.h>
#include <hkutilities2/simulation/hkConvexSweepShape.h>
#include <hkcollide2/shape/box/hkBoxShape.h>
#include <hkcollide2/shape/bv/hkBvShape.h>
#include <hkcollide2/shape/capsule/hkCapsuleShape.h>
#include <hkcollide2/shape/collection/hkShapeCollection.h>
#include <hkcollide2/shape/convexwelder/hkConvexWelderShape.h>
#include <hkcollide2/shape/mopp/hkMoppBvTreeShape.h>
#include <hkcollide2/shape/sphere/hkSphereShape.h>
#include <hkcollide2/shape/transform/hkTransformShape.h>
#include <hkcollide2/shape/triangle/hkTriangleShape.h>
#include <hkcollide2/collector/pointcollector/hkAllCdPointCollector.h>
#include <hkcollide2/dispatch/hkCollisionDispatcher.h>
#include "physics/havok_rigid_body.h"
#include <hkdynamics2/phantom/hkSimpleShapePhantomCinfo.h>
#include <hkdynamics2/world/hkWorld.h>
#include <hkdynamics2/phantom/hkAabbPhantom.h>
#include <hkdynamics2/phantom/hkSimpleShapePhantom.h>

#ifndef TAG_BUILD
/* Its declarations give the register reload order of the original closest-point query. */
#include "physics/havok_entity_iterator.h"
#endif

/* ---------- constants */

#define THIS_FILE "..\\physics\\havok_utilities.cpp"

/* ---------- prototypes */

static real calculate_bounding_sphere_recursive(hkShape const *shape, real current_radius, hkTransform const &transform, real *minimum_dimension, real *mimimum_dimension_of_largest_shape);

/* ---------- globals */

static real const k_havok_minimum_rigid_body_mass = 0.1f;
static real const k_havok_maximum_rigid_body_mass = 80000.0f;
static real const k_havok_internal_mass_scale = 1.0f;
static real const k_havok_maximum_mass_scale = 16.0f;
static real k_havok_maximum_mass_scale_inverse = 1.0f / k_havok_maximum_mass_scale;

/* ---------- code */

c_runtime_node_to_physics_model_rigid_body_index_mapping::c_runtime_node_to_physics_model_rigid_body_index_mapping(long object_index, bool include_all_permutations)
{
	object_datum *object = object_get(object_index);
	match_assert(THIS_FILE, 79, object);

	object_definition *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 81, object_definition);

	long model_definition_index = object_definition->object.model.index;

	m_node_count = 0;

	if (model_definition_index != NONE)
	{
		s_model_definition *model = model_definition_get(model_definition_index);
		if (model->physics_model.index != NONE)
		{
			long region_count;
			char *region_permutation_indices;
			s_physics_model_definition *physics_model = physics_model_definition_get(model->physics_model.index);

			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

			match_assert(THIS_FILE, 98, physics_model->nodes.count<NUMBEROF(m_node_to_rigid_body_mapping));

			m_node_count = physics_model->nodes.count;

			for (long node_index = 0; node_index < m_node_count; node_index++)
			{
				m_node_to_rigid_body_mapping[node_index].rigid_body_count = 0;
			}
			m_object_space_node_to_rigid_body_mapping.rigid_body_count = 0;

			for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
			{
				s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
				long node_index = rigid_body->node_index;

				match_assert(THIS_FILE, 114, _tmpl_IN_RANGE<long>(m_node_count, 0, static_cast<long>(NUMBEROF(m_node_to_rigid_body_mapping))));
				match_assert(THIS_FILE, 115, node_index==NONE || IN_RANGE(node_index, 0, m_node_count-1));

				s_node_to_rigid_body_mapping *mapping = node_index == NONE ? &m_object_space_node_to_rigid_body_mapping : &m_node_to_rigid_body_mapping[node_index];
				bool add_rigid_body = true;

				if (!include_all_permutations)
				{
					long model_region_index;
					long model_permutation_index;

					calculate_model_region_and_permutation_from_physics_model_region_and_permutation(object_index, model_definition_index, rigid_body->region_index, rigid_body->permutation_index, &model_region_index, &model_permutation_index);
					add_rigid_body = model_region_index != NONE && model_permutation_index != NONE;
				}

				if (add_rigid_body)
				{
					match_assert(THIS_FILE, 132, _tmpl_IN_RANGE<long>(mapping->rigid_body_count, 0, static_cast<long>(NUMBEROF(mapping->rigid_body_indices))-1));

					mapping->rigid_body_indices[mapping->rigid_body_count] = static_cast<char>(rigid_body_index);
					mapping->rigid_body_count++;
				}
			}
		}
	}
}

c_runtime_node_to_havok_component_rigid_body_index_mapping::c_runtime_node_to_havok_component_rigid_body_index_mapping(long object_index)
{
	object_datum *object = object_get(object_index);
	match_assert(THIS_FILE, 147, object);

	object_definition *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 149, object_definition);

	long model_definition_index = object_definition->object.model.index;

	m_node_count = 0;
	m_object_space_node_to_rigid_body_mapping = NONE;

	if (model_definition_index != NONE)
	{
		s_model_definition *model = model_definition_get(model_definition_index);
		if (model->physics_model.index != NONE)
		{
			s_physics_model_definition *physics_model = physics_model_definition_get(model->physics_model.index);
			c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);

			m_node_count = physics_model->nodes.count;

			match_assert(THIS_FILE, 165, _tmpl_IN_RANGE<long>(m_node_count, 0, static_cast<long>(NUMBEROF(m_node_to_rigid_body_mapping))));

			csmemset(m_node_to_rigid_body_mapping, NONE, sizeof(m_node_to_rigid_body_mapping));

			for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
			{
				for (long physics_model_rigid_body_iterator_index = 0; physics_model_rigid_body_iterator_index < havok_component->get_physics_model_rigid_body_index_count(rigid_body_index); physics_model_rigid_body_iterator_index++)
				{
					long physics_model_rigid_body_index = havok_component->get_physics_model_rigid_body_index(rigid_body_index, physics_model_rigid_body_iterator_index);
					if (physics_model_rigid_body_index != NONE)
					{
						long node_index = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body)->node_index;
						if (node_index != NONE)
						{
							match_assert(THIS_FILE, 180, _tmpl_IN_RANGE<long>(node_index, 0, static_cast<long>(NUMBEROF(m_node_to_rigid_body_mapping))-1));
							match_assert(THIS_FILE, 181, _tmpl_IN_RANGE<long>(node_index, 0, static_cast<long>(NUMBEROF(m_node_to_rigid_body_mapping))-1));

							m_node_to_rigid_body_mapping[node_index] = static_cast<char>(rigid_body_index);
						}
						else
						{
							m_object_space_node_to_rigid_body_mapping = static_cast<char>(rigid_body_index);
						}
					}
				}
			}
		}
	}
}

void calculate_model_region_and_permutation_from_physics_model_region_and_permutation(long object_index, long model_definition_index, long physics_model_region_index, long physics_model_permutation_index, long *model_region_index, long *model_perumtation_index)
{
	match_assert(THIS_FILE, 206, model_region_index!=NULL);
	match_assert(THIS_FILE, 207, model_perumtation_index!=NULL);

	s_model_definition *model = model_definition_get(model_definition_index);
	long region_count;
	char *region_permutation_indices;

	match_assert(THIS_FILE, 210, model);

	object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

	*model_region_index = NONE;
	*model_perumtation_index = NONE;

	for (long region_index = 0; region_index < model->runtime_regions.count; region_index++)
	{
		s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);
		if (region->physics_region_index == physics_model_region_index)
		{
			*model_region_index = region_index;
			if (IN_RANGE(region_index, 0, region_count - 1) && region_permutation_indices[region_index] != NONE)
			{
				s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, region_permutation_indices[region_index], s_model_permutation);
				if (permutation->physics_permutation_index == physics_model_permutation_index)
				{
					*model_perumtation_index = region_permutation_indices[region_index];
					break;
				}
			}
			break;
		}
	}
}

bool calculate_conveyor_surface_velocity(long material_index, real_vector3d *surface_velocity)
{
	structure_collision_material const *material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 252, global_structure_bsp_get())->collision_materials, material_index, structure_collision_material);
	bool result = false;

	match_assert(THIS_FILE, 255, surface_velocity!=NULL);
	match_assert(THIS_FILE, 257, material);

	if (material->conveyor_surface_index != NONE && global_structure_bsp_get()->conveyor_surfaces.count > material->conveyor_surface_index)
	{
		structure_conveyor_surface const *conveyor = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 262, global_structure_bsp_get())->conveyor_surfaces, material->conveyor_surface_index, structure_conveyor_surface);
		real u_animation;
		real v_animation;
		real_vector3d u_vector;
		real_vector3d v_vector;

		result = shader_get_bitmap_2D_animation_slope(material->shader.index, _shader_bitmap_property_diffuse_map, &u_animation, &v_animation);
		if (!result)
		{
			result = shader_get_bitmap_2D_animation_slope(material->shader.index, _shader_bitmap_property_lightmap_emissive_map, &u_animation, &v_animation);
		}

		if (result)
		{
			match_assert(THIS_FILE, 277, valid_real(u_animation));
			match_assert(THIS_FILE, 278, valid_real(v_animation));
			match_assert_valid_real_vector3d(THIS_FILE, 279, &conveyor->u);
			match_assert_valid_real_vector3d(THIS_FILE, 280, &conveyor->v);

			scale_vector3d(&conveyor->u, -u_animation, &u_vector);
			scale_vector3d(&conveyor->v, -v_animation, &v_vector);
			add_vectors3d(&u_vector, &v_vector, surface_velocity);
		}
	}

	return result;
}

bool havok_masses_out_of_range(real mass_a, real mass_b)
{
	bool out_of_range = false;

	if (mass_a < 0.001f || mass_b < 0.001f)
	{
		out_of_range = false;
	}
	else
	{
		real ratio = mass_a / mass_b;
		out_of_range = PIN(ratio, k_havok_maximum_mass_scale_inverse, k_havok_maximum_mass_scale) != ratio;
	}

	return out_of_range;
}

real havok_masses_get_maximum_scale(void)
{
	return k_havok_maximum_mass_scale;
}

void __cdecl havok_calculate_mass_scales(hkRigidBody const *rigid_body_a, hkRigidBody const *rigid_body_b, real *mass_scale_a, real *mass_scale_b)
{
	match_assert(THIS_FILE, 324, rigid_body_a!=NULL);
	match_assert(THIS_FILE, 325, rigid_body_b!=NULL);
	match_assert(THIS_FILE, 326, mass_scale_a!=NULL);
	match_assert(THIS_FILE, 327, mass_scale_b!=NULL);

	real mass_a = rigid_body_a->getMass();
	real mass_b = rigid_body_b->getMass();

	*mass_scale_a = 1.0f;
	*mass_scale_b = 1.0f;

	if (mass_a < 0.001f || mass_b < 0.001f)
	{
	}
	else
	{
		real ratio = mass_a / mass_b;
		if (ratio > 0.001f)
		{
			if (ratio < k_havok_maximum_mass_scale_inverse)
			{
				*mass_scale_a = ratio / k_havok_maximum_mass_scale_inverse;
				*mass_scale_b = 1.0f;
			}
			else if (ratio > k_havok_maximum_mass_scale)
			{
				*mass_scale_a = k_havok_maximum_mass_scale / ratio;
				*mass_scale_b = 1.0f;
			}
		}
	}
}

void real_point3d_from_hkVector4(real_point3d *p, hkVector4 const *v)
{
	match_assert(THIS_FILE, 366, p && v);

	set_real_point3d(p, (*v)(0), (*v)(1), (*v)(2));
	match_assert_valid_real_point3d(THIS_FILE, 370, p);
}

void real_vector3d_from_hkVector4(real_vector3d *v, hkVector4 const *w)
{
	match_assert(THIS_FILE, 379, v && w);

	set_real_vector3d(v, (*w)(0), (*w)(1), (*w)(2));
	match_assert_valid_real_vector3d(THIS_FILE, 383, v);
}

void real_rectangle3d_from_hkVector4_half_extents(real_rectangle3d *b, hkVector4 const *v)
{
	match_assert(THIS_FILE, 392, b && v);

	real x = (*v)(0);
	real y = (*v)(1);
	real z = (*v)(2);

	set_real_rectangle3d(b, -x, x, -y, y, -z, z);
}

void real_rectangle3d_from_hkAabb(real_rectangle3d *bounds, hkAabb const *aabb)
{
	match_assert(THIS_FILE, 407, bounds && aabb);

	bounds->x0 = aabb->m_min(0);
	bounds->x1 = aabb->m_max(0);
	bounds->y0 = aabb->m_min(1);
	bounds->y1 = aabb->m_max(1);
	bounds->z0 = aabb->m_min(2);
	bounds->z1 = aabb->m_max(2);
}

void matrix3x3_from_hkMatrix3(real_matrix3x3 *matrix, hkMatrix3 const *rotation)
{
	match_assert(THIS_FILE, 420, matrix && rotation);

	real_vector3d_from_hkVector4(&matrix->forward, &rotation->getColumn(0));
	real_vector3d_from_hkVector4(&matrix->left, &rotation->getColumn(1));
	real_vector3d_from_hkVector4(&matrix->up, &rotation->getColumn(2));
}

void matrix4x3_from_hkTransform(real_matrix4x3 *matrix, hkTransform const *transform)
{
	match_assert(THIS_FILE, 433, matrix && transform);

	matrix->scale = 1.0f;
	matrix3x3_from_hkMatrix3(&matrix->matrix3x3, &transform->getRotation());
	real_point3d_from_hkVector4(&matrix->position, &transform->getTranslation());
	match_assert_valid_real_matrix4x3(THIS_FILE, 438, matrix);
}

void real_quaternion_from_hkQuaternion(real_quaternion *quaternion, hkQuaternion const *havok_quaternion)
{
	match_assert(THIS_FILE, 447, quaternion && havok_quaternion);

	quaternion->v.i = (*havok_quaternion)(0);
	quaternion->v.j = (*havok_quaternion)(1);
	quaternion->v.k = (*havok_quaternion)(2);
	quaternion->w = (*havok_quaternion)(3);

	if (quaternion->w < 0.0f)
	{
		quaternion->w = -quaternion->w;
		negate_vector3d(&quaternion->v, &quaternion->v);
	}
}

void hkVector4_from_real_point3d(hkVector4 *v, real_point3d const *p)
{
	match_assert(THIS_FILE, 478, v && p);
	match_assert_valid_real_point3d(THIS_FILE, 479, p);

	v->set(p->x, p->y, p->z);
}

void hkVector4_from_real_vector3d(hkVector4 *v, real_vector3d const *w)
{
	match_assert(THIS_FILE, 490, v && w);
	match_assert_valid_real_vector3d(THIS_FILE, 491, w);

	v->set(w->i, w->j, w->k);
}

void hkVector4_from_real_rectangle3d_center(hkVector4 *v, real_rectangle3d const *b)
{
	match_assert(THIS_FILE, 502, v && b);

	v->set((b->x0 + b->x1) * 0.5f, (b->y0 + b->y1) * 0.5f, (b->z0 + b->z1) * 0.5f);
}

void hkVector4_from_real_rectangle3d_half_extents(hkVector4 *v, real_rectangle3d const *b)
{
	match_assert(THIS_FILE, 513, v && b);

	v->set((b->x1 - b->x0) * 0.5f, (b->y1 - b->y0) * 0.5f, (b->z1 - b->z0) * 0.5f);
}

void hkAabb_from_real_rectangle3d(hkAabb *aabb, real_rectangle3d const *bounds)
{
	match_assert(THIS_FILE, 524, aabb && bounds);

	aabb->m_min.set(bounds->x0, bounds->y0, bounds->z0);
	aabb->m_max.set(bounds->x1, bounds->y1, bounds->z1);
}

void hkTransform_from_matrix4x3(hkTransform *transform, real_matrix4x3 const *matrix)
{
	match_assert(THIS_FILE, 536, transform && matrix);
	match_assert_valid_real_matrix4x3(THIS_FILE, 537, matrix);

	hkMatrix3_from_matrix3x3(&transform->getRotation(), &matrix->matrix3x3);
	transform->setTranslation(hkVector4(matrix->position.x, matrix->position.y, matrix->position.z));
}

void hkMatrix3_from_matrix3x3(hkMatrix3 *rotation, real_matrix3x3 const *matrix)
{
	match_assert(THIS_FILE, 549, rotation && matrix);

	hkVector4_from_real_vector3d(&rotation->getColumn(0), &matrix->forward);
	hkVector4_from_real_vector3d(&rotation->getColumn(1), &matrix->left);
	hkVector4_from_real_vector3d(&rotation->getColumn(2), &matrix->up);
}

void hkQuaternion_from_real_quaternion(hkQuaternion *havok_quaternion, real_quaternion const *quaternion)
{
	match_assert(THIS_FILE, 562, havok_quaternion && quaternion);

	real_matrix4x3 matrix;
	hkRotation rotation;

	matrix4x3_rotation_from_quaternion(&matrix, quaternion);
	hkMatrix3_from_matrix3x3(&rotation, &matrix.matrix3x3);
	new (havok_quaternion) hkQuaternion(rotation);
}

bool calculate_localized_physics_space_linear_velocity(long localized_physics_havok_component_index, long localized_physics_rigid_body_index, real_point3d const *world_position, real_matrix4x3 const *last_support_havok_component_matrix, real_matrix4x3 *next_support_havok_component_matrix, real_vector3d *last_localized_physics_velocity, real_vector3d *linear_velocity, real_vector3d *space_acceleration, real_matrix3x3 *rotation)
{
	bool has_velocity = false;

	match_assert(THIS_FILE, 589, world_position!=NULL);
	match_assert(THIS_FILE, 590, last_support_havok_component_matrix!=NULL);
	match_assert(THIS_FILE, 591, next_support_havok_component_matrix!=NULL);
	match_assert(THIS_FILE, 592, last_localized_physics_velocity!=NULL);
	match_assert(THIS_FILE, 593, space_acceleration!=NULL);
	match_assert(THIS_FILE, 594, space_acceleration!=NULL);
	match_assert(THIS_FILE, 595, rotation!=NULL);

	if (localized_physics_havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(localized_physics_havok_component_index);
		long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();

		if (IN_RANGE(rigid_body_index, 0, havok_component->get_rigid_body_count() - 1))
		{
			real_vector3d point_linear_velocity;
			real_matrix4x3 current_transform;
			real_matrix4x3 matrix_b_inverse;
			real_matrix4x3 translation_matrix;

			havok_component->get_rigid_body_transform(rigid_body_index, &current_transform);
			matrix4x3_inverse(&current_transform, &matrix_b_inverse);
			matrix4x3_multiply(last_support_havok_component_matrix, &matrix_b_inverse, &translation_matrix);
			matrix4x3_inverse(&translation_matrix, &translation_matrix);
			*rotation = translation_matrix.matrix3x3;

			havok_component->get_rigid_body_linear_velocity_at_point(rigid_body_index, &point_linear_velocity, world_position);
			*linear_velocity = point_linear_velocity;
			/* this throws the rotation from above away: characters do not turn with the object that carries them (Halo 3 does without this line) */
			*rotation = global_identity4x3->matrix3x3;
			subtract_vectors3d(&point_linear_velocity, last_localized_physics_velocity, space_acceleration);
			*last_localized_physics_velocity = point_linear_velocity;
			*next_support_havok_component_matrix = current_transform;

			has_velocity = true;
		}
	}

	return has_velocity;
}

bool is_havok_shape_collection(hkShape const *shape)
{
	match_assert(THIS_FILE, 633, shape);

	hkShapeType type = shape->getType();
	bool is_collection = false;

	switch (type)
	{
	case HK_SHAPE_COLLECTION:
	case HK_SHAPE_LIST:
	case HK_SHAPE_TRIANGLE_COLLECTION:
		is_collection = true;
		break;
	}

	return is_collection;
}

bool is_havok_convex_shape(hkShape const *shape)
{
	match_assert(THIS_FILE, 653, shape);

	hkShapeType type = shape->getType();
	bool is_convex = false;

	switch (type)
	{
	case HK_SHAPE_CONVEX:
	case HK_SHAPE_SPHERE:
	case HK_SHAPE_TRIANGLE:
	case HK_SHAPE_BOX:
	case HK_SHAPE_CAPSULE:
	case HK_SHAPE_CONVEX_VERTICES:
	case HK_SHAPE_COLLISION_SURFACE:
		is_convex = true;
		break;
	}

	return is_convex;
}

void havok_calculate_features_in_simple_shape_phantom(long havok_component_index, real minimum_k, s_havok_sphere_test *havok_sphere_tests, long sphere_test_count)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	hkSimpleShapePhantom *simple_shape_phantom = havok_component->get_simple_shape_phantom();

	for (long sphere_test_index = 0; sphere_test_index < sphere_test_count; sphere_test_index++)
	{
		havok_sphere_tests[sphere_test_index].hit = false;
		havok_sphere_tests[sphere_test_index].distance = k_real_max;
		havok_sphere_tests[sphere_test_index].havok_component_index = NONE;
		havok_sphere_tests[sphere_test_index].rigid_body_index = NONE;
		havok_sphere_tests[sphere_test_index].global_material_type = k_global_material_type_default;
		havok_sphere_tests[sphere_test_index].is_moving_surface = false;
	}

	if (simple_shape_phantom != NULL)
	{
		class c_point_collector :
			public hkCdPointCollector
		{
		public:
			c_point_collector(long havok_component_to_ignore, real minimum_k, s_havok_sphere_test *havok_sphere_tests, long sphere_test_count) :
				m_havok_sphere_tests(havok_sphere_tests),
				m_minimum_k(minimum_k),
				m_sphere_test_count(sphere_test_count),
				m_havok_component_to_ignore(havok_component_to_ignore)
			{
			}

			virtual void addCdPoint(hkCdPoint const &point)
			{
				hkCdBody const &body_a = point.m_cdBodyA;
				hkCdBody const &body_b = point.m_cdBodyB;
				hkRigidBody *contact_rigid_body = hkGetRigidBody(body_b.getRootCollidable());

				if (contact_rigid_body != NULL)
				{
					long havok_component_index = havok_entity_get_havok_component_index(contact_rigid_body);
					bool phantom = false;
					bool skip = false;

					if (!body_b.getRootCollidable())
					{
						skip = true;
					}
					else if (havok_component_index != NONE &&
						body_b.getShape()->getType() != HK_SHAPE_COLLISION_SURFACE &&
						body_b.getShape()->getUserData() &&
						!HAVOK_USER_DATA_IS_INDEX(body_b.getShape()->getUserData()))
					{
						s_physics_model_primitive const *primitive = hkShape_get_primitive(body_b.getShape());
						phantom = primitive->phantom_block_index != NONE;
					}

					if (!skip && !phantom &&
						body_a.getShape()->getType() == HK_SHAPE_SPHERE &&
						(m_havok_component_to_ignore == NONE || m_havok_component_to_ignore != havok_component_index))
					{
						long sphere_index = body_a.getShapeKey();

						if (body_a.getParent() &&
							body_a.getParent()->getShape() &&
							body_a.getParent()->getShape()->getType() == HK_SHAPE_MULTI_SPHERE &&
							HAVOK_USER_DATA_IS_INDEX(body_b.getShape()->getUserData()))
						{
							sphere_index += (body_a.getParent()->getShape()->getUserData() - 1) * hkMultiSphereShape::MAX_SPHERES;
						}

						if (IN_RANGE(sphere_index, 0, m_sphere_test_count - 1))
						{
							hkConvexShape const *sphere_shape = static_cast<hkConvexShape const *>(body_a.getShape());
							real_point3d sphere_position;
							real_point3d_from_hkVector4(&sphere_position, &body_a.getTransform().getTranslation());

							hkContactPoint const *contact_point = &point.m_contact;
							real_point3d contact_point_position;
							real_point3d_from_hkVector4(&contact_point_position, &contact_point->getPosition());

							real distance = contact_point->getDistance() + sphere_shape->getRadius();
							if (distance < m_havok_sphere_tests[sphere_index].distance)
							{
								bool valid = true;
								long contact_havok_component_index = NONE;
								long contact_rigid_body_index = NONE;

								if (body_b.getShape()->getType() == HK_SHAPE_COLLISION_SURFACE)
								{
									c_collision_surface_shape const *collision_surface_shape = static_cast<c_collision_surface_shape const *>(body_b.getShape());
									unsigned int user_data = collision_surface_shape->getUserData();
									if (user_data)
									{
										long index_value;
										long sub_index_value;
										long identifier_value;

										values_from_shape_key(&index_value, &sub_index_value, &identifier_value, user_data);
										switch (identifier_value)
										{
										case c_environment_surface_shape::_identifier_key_surface:
										{
											collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&global_collision_bsp_get()->surfaces, index_value, collision_surface);
											real_plane3d plane;

											bsp3d_get_plane_from_designator(&global_collision_bsp_get()->bsp3d, surface->plane_designator, &plane);
											if (TEST_FLAG(surface->flags, _collision_surface_conveyor_bit))
											{
												m_havok_sphere_tests[sphere_index].is_moving_surface = calculate_conveyor_surface_velocity(surface->material_index, &m_havok_sphere_tests[sphere_index].moving_surface_velocity);
											}

											if (plane3d_distance_to_point(&plane, &sphere_position) > 0.0f)
											{
												m_havok_sphere_tests[sphere_index].collision_normal = plane.n;
											}
											else
											{
												valid = false;
											}
											break;
										}
										case c_environment_surface_shape::_identifier_key_virtual_poop_surface:
										{
											structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, index_value, structure_instanced_geometry_instance);
											structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);
											collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp.surfaces, sub_index_value, collision_surface);
											real_plane3d plane;

											bsp3d_get_plane_from_designator(&instanced_geometry_definition->bsp.bsp3d, surface->plane_designator, &plane);
											matrix4x3_transform_plane(&instance->world_transform, &plane, &plane);
											if (plane3d_distance_to_point(&plane, &sphere_position) > 0.0f)
											{
												m_havok_sphere_tests[sphere_index].collision_normal = plane.n;
											}
											else
											{
												valid = false;
											}
											break;
										}
										default:
											match_unreachable(THIS_FILE, 836);
										}
									}
									m_havok_sphere_tests[sphere_index].global_material_type = collision_surface_shape->get_global_material_type();
								}
								else
								{
									hkRigidBody const *rigid_body = hkGetRigidBody(body_b.getRootCollidable());
									real friction;
									real restitution;

									calculate_havok_shape_properties(body_b.getShape(), rigid_body, &friction, &restitution, &m_havok_sphere_tests[sphere_index].global_material_type);
									if (rigid_body)
									{
										contact_havok_component_index = havok_entity_get_havok_component_index(rigid_body);
										contact_rigid_body_index = havok_entity_get_havok_component_rigid_body_index(rigid_body);
									}
								}

								if (valid && contact_point->getNormal()(2) > m_minimum_k)
								{
									m_havok_sphere_tests[sphere_index].hit = true;
									m_havok_sphere_tests[sphere_index].collision_point = contact_point_position;
									real_vector3d_from_hkVector4(&m_havok_sphere_tests[sphere_index].collision_normal, &contact_point->getNormal());
									m_havok_sphere_tests[sphere_index].distance = distance;
									m_havok_sphere_tests[sphere_index].havok_component_index = contact_havok_component_index;
									m_havok_sphere_tests[sphere_index].rigid_body_index = contact_rigid_body_index;
								}
							}
						}
					}
				}
			}

		private:
			s_havok_sphere_test *m_havok_sphere_tests;
			real const m_minimum_k;
			long const m_sphere_test_count;
			long const m_havok_component_to_ignore;
		};

		c_point_collector point_collector(havok_component_index, minimum_k, havok_sphere_tests, sphere_test_count);

		havok_prepare_fpu_for_update();
		simple_shape_phantom->getClosestPoints(point_collector);
		havok_restore_fpu_from_update();
	}
}

bool havok_ray_cast_in_aabb_phantom(long havok_component_index, s_havok_ray_test *ray_test)
{
	bool result = false;

	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		hkAabbPhantom *aabb_phantom = havok_component->get_aabb_phantom();
		if (aabb_phantom != NULL)
		{
			result = havok_ray_cast_in_aabb_phantom(aabb_phantom, ray_test, NONE);
		}
	}

	return result;
}

bool havok_ray_cast_in_aabb_phantom(hkAabbPhantom *aabb_phantom, s_havok_ray_test *ray_test, long havok_component_to_ignore)
{
	hkAabb const &phantom_aabb = aabb_phantom->getAabb();
	real_point3d end_point;
	hkWorldRayCastInput input;

	point_from_line3d(&ray_test->start_point, &ray_test->vector, 1.0f, &end_point);

	match_assert(THIS_FILE, 925, aabb_phantom!=NULL);

	class c_collector :
		public hkRayHitCollector
	{
	public:
		c_collector(s_havok_ray_test *ray_test, long havok_component_to_ignore) :
			m_ray_test(ray_test),
			m_havok_component_to_ignore(havok_component_to_ignore),
			m_hit(false)
		{
			m_ray_test->t = k_real_max;
			m_hit = false;
		}

		virtual void addRayHit(hkCdBody const &body, hkShapeRayCastOutput const &output)
		{
			if (output.hasHit())
			{
				real t = output.m_hitFraction;

				match_assert(THIS_FILE, 951, m_ray_test!=NULL);

				if (t < m_ray_test->t)
				{
					hkRigidBody const *rigid_body = m_havok_component_to_ignore != NONE ? hkGetRigidBody(body.getRootCollidable()) : NULL;
					if (rigid_body == NULL || havok_entity_get_havok_component_index(rigid_body) != m_havok_component_to_ignore)
					{
						real_vector3d collision_normal;

						real_vector3d_from_hkVector4(&collision_normal, &output.m_normal);
						if (dot_product3d(&collision_normal, &m_ray_test->vector) < 0.0f)
						{
							m_hit = true;
							m_ray_test->t = t;
							m_ray_test->collision_normal = collision_normal;
							m_earlyOutHitFraction = t;
						}
					}
				}
			}
		}

		s_havok_ray_test *m_ray_test;
		long m_havok_component_to_ignore;
		bool m_hit;
	};

	c_collector collector(ray_test, havok_component_to_ignore);

	hkVector4_from_real_point3d(&input.m_from, &ray_test->start_point);
	hkVector4_from_real_point3d(&input.m_to, &end_point);

	for (long dimension = 0; dimension < 3; dimension++)
	{
		input.m_from(dimension) = PIN(input.m_from(dimension), phantom_aabb.m_min(dimension), phantom_aabb.m_max(dimension));
		input.m_to(dimension) = PIN(input.m_to(dimension), phantom_aabb.m_min(dimension), phantom_aabb.m_max(dimension));
	}

#ifdef DEBUG
	hkAabb test_aabb;
	test_aabb.m_min.setMin4(input.m_from, input.m_to);
	test_aabb.m_max.setMax4(input.m_from, input.m_to);

	match_assert(THIS_FILE, 999, aabb_phantom->getAabb().contains(test_aabb));
#endif

	havok_prepare_fpu_for_update();
	aabb_phantom->castRay(input, collector);
	havok_restore_fpu_from_update();

	return collector.m_hit;
}

real calculate_havok_shape_bounding_sphere_radius(hkShape const *shape)
{
	real minimum_dimension;
	real mimimum_dimension_of_largest_shape;

	return calculate_havok_shape_bounding_sphere_radius(shape, &minimum_dimension, &mimimum_dimension_of_largest_shape);
}

real calculate_havok_shape_bounding_sphere_radius(hkShape const *shape, real *minimum_dimension, real *mimimum_dimension_of_largest_shape)
{
	hkTransform transform;
	hkTransform_from_matrix4x3(&transform, global_identity4x3);

	match_assert(THIS_FILE, 1028, shape!=NULL);
	match_assert(THIS_FILE, 1029, minimum_dimension!=NULL);
	match_assert(THIS_FILE, 1030, mimimum_dimension_of_largest_shape!=NULL);

	*minimum_dimension = k_real_max;
	*mimimum_dimension_of_largest_shape = k_real_min;

	real result_radius = calculate_bounding_sphere_recursive(shape, 0.0f, transform, minimum_dimension, mimimum_dimension_of_largest_shape);

	match_assert(THIS_FILE, 1037, *minimum_dimension!=REAL_MAX);
	match_assert(THIS_FILE, 1038, *mimimum_dimension_of_largest_shape!=REAL_MIN);

	return result_radius;
}

void calculate_havok_shape_properties(hkShape const *shape, hkRigidBody const *rigid_body, real *friction, real *restitution, c_global_material_type *global_material_type)
{
	match_assert(THIS_FILE, 1050, shape!=NULL);
	match_assert(THIS_FILE, 1051, friction!=NULL);
	match_assert(THIS_FILE, 1052, restitution!=NULL);
	match_assert(THIS_FILE, 1053, global_material_type!=NULL);

	if (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
	{
		shape = static_cast<hkConvexSweepShape const *>(shape)->getChildShape();
	}

	if (shape->getType() == HK_SHAPE_COLLISION_SURFACE)
	{
		c_collision_surface_shape const *collision_surface_shape = static_cast<c_collision_surface_shape const *>(shape);
		s_global_material_definition const *global_material_definition = global_get_material(collision_surface_shape->get_global_material_type());

		match_assert(THIS_FILE, 1065, global_material_definition!=NULL);

		*global_material_type = collision_surface_shape->get_global_material_type();
		*friction = global_material_definition->physics_properties.friction;
		*restitution = global_material_definition->physics_properties.restitution;
	}
	else if (shape->getUserData() && !HAVOK_USER_DATA_IS_INDEX(shape->getUserData()))
	{
		s_physics_model_primitive const *physics_model_primitive = reinterpret_cast<s_physics_model_primitive const *>(shape->getUserData());

		*global_material_type = physics_model_primitive->material_type;
		*friction = physics_model_primitive->friction;
		*restitution = physics_model_primitive->restitution;
	}
	else if (rigid_body == NULL)
	{
		*global_material_type = k_global_material_type_default;
		*friction = 1.0f;
		*restitution = 0.0f;
	}
	else
	{
		long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
		if (havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(havok_component_index);
			e_object_type object_type = object_get_type(havok_component->get_object_index());

			if (object_type == _object_type_biped)
			{
				biped_datum *biped = biped_get(havok_component->get_object_index());
				match_assert(THIS_FILE, 1100, biped);
				biped_definition *biped_definition = (struct biped_definition *)tag_get(BIPED_DEFINITION_TAG, biped->definition_index);
				match_assert(THIS_FILE, 1102, biped_definition);
				bool is_dead = biped->object.damage_flags.test(_object_dead_bit);

				*friction = rigid_body->getMaterial().getFriction();
				*restitution = rigid_body->getMaterial().getRestitution();
				*global_material_type = is_dead ? biped_definition->biped.physics.dead_collision_global_material_type : biped_definition->biped.physics.collision_global_material_type;
			}
			else if (object_type == _object_type_creature)
			{
				creature_datum *creature = creature_get(havok_component->get_object_index());
				match_assert(THIS_FILE, 1112, creature);
				creature_definition *creature_definition = (struct creature_definition *)tag_get(CREATURE_DEFINITION_TAG, creature->definition_index);
				match_assert(THIS_FILE, 1114, creature_definition);
				bool is_dead = creature->object.damage_flags.test(_object_dead_bit);

				*friction = rigid_body->getMaterial().getFriction();
				*restitution = rigid_body->getMaterial().getRestitution();
				*global_material_type = is_dead ? creature_definition->creature.physics.dead_collision_global_material_type : creature_definition->creature.physics.collision_global_material_type;
			}
			else
			{
				*global_material_type = k_global_material_type_default;
				*friction = 1.0f;
				*restitution = 0.0f;
			}
		}
		else
		{
			*global_material_type = k_global_material_type_default;
			*friction = 1.0f;
			*restitution = 0.0f;
		}
	}
}

static real calculate_bounding_sphere_recursive(hkShape const *shape, real current_radius, hkTransform const &transform, real *minimum_dimension, real *mimimum_dimension_of_largest_shape)
{
	real result_radius = current_radius;
	hkTransform current_transform(transform);

	match_assert(THIS_FILE, 1150, shape!=NULL);
	match_assert(THIS_FILE, 1151, minimum_dimension!=NULL);
	match_assert(THIS_FILE, 1152, mimimum_dimension_of_largest_shape!=NULL);

	if (shape->getType() == HK_SHAPE_TRANSFORM)
	{
		hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);
		hkTransform compound_transform;

		compound_transform.setMul(current_transform, transform_shape->getTransform());
		result_radius = calculate_bounding_sphere_recursive(transform_shape->getChildShape(), current_radius, compound_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
	}
	else if (shape->getType() == HK_SHAPE_MULTI_SPHERE)
	{
		hkMultiSphereShape const *multi_sphere_shape = static_cast<hkMultiSphereShape const *>(shape);
		for (long sphere_index = 0; sphere_index < multi_sphere_shape->getNumSpheres(); sphere_index++)
		{
			hkVector4 const *sphere = &multi_sphere_shape->getSpheres()[sphere_index];
			real radius = static_cast<real>(sphere->length3()) + (*sphere)(3);

			result_radius = MAX(radius, result_radius);
			*minimum_dimension = MIN(*minimum_dimension, 2.0f * radius);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, 2.0f * radius);
		}
	}
	else if (is_havok_shape_collection(shape))
	{
		hkShapeCollection const *shape_collection = static_cast<hkShapeCollection const *>(shape);
		for (hkShapeKey key = shape_collection->getFirstKey(); key != HK_INVALID_SHAPE_KEY; key = shape_collection->getNextKey(key))
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = shape_collection->getChildShape(key, buffer);

			result_radius = calculate_bounding_sphere_recursive(child_shape, result_radius, current_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
		}
	}
	else if (shape->getType() == HK_SHAPE_MOPP)
	{
		hkMoppBvTreeShape const *mopp_shape = static_cast<hkMoppBvTreeShape const *>(shape);
		result_radius = calculate_bounding_sphere_recursive(mopp_shape->getShapeCollection(), result_radius, current_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
	}
	else if (shape->getType() == HK_SHAPE_BV)
	{
		hkBvShape const *bv_shape = static_cast<hkBvShape const *>(shape);
		result_radius = calculate_bounding_sphere_recursive(bv_shape->getBoundingVolumeShape(), result_radius, current_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
	}
	else if (shape->getType() == HK_SHAPE_CONVEX_WELDER)
	{
		hkConvexWelderShape const *convex_welder_shape = static_cast<hkConvexWelderShape const *>(shape);
		result_radius = calculate_bounding_sphere_recursive(convex_welder_shape->m_compoundShapeToBeWelded, result_radius, current_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
	}
	else if (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
	{
		hkConvexSweepShape const *convex_sweep_shape = static_cast<hkConvexSweepShape const *>(shape);
		result_radius = calculate_bounding_sphere_recursive(convex_sweep_shape->getChildShape(), result_radius, current_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
	}
	else
	{
		match_assert(THIS_FILE, 1215, is_havok_convex_shape(shape));

		switch (shape->getType())
		{
		case HK_SHAPE_SPHERE:
		{
			hkSphereShape const *sphere_shape = static_cast<hkSphereShape const *>(shape);

			result_radius = sphere_shape->getRadius() + static_cast<real>(current_transform.getTranslation().length3());
			*minimum_dimension = MIN(*minimum_dimension, sphere_shape->getRadius());
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, 2.0f * sphere_shape->getRadius());
		}
		break;
		case HK_SHAPE_TRIANGLE:
		{
			hkTriangleShape const *triangle_shape = static_cast<hkTriangleShape const *>(shape);
			real radius = 0.0f;

			for (long vertex_index = 0; vertex_index < triangle_shape->getNumVertices(); vertex_index++)
			{
				real length = triangle_shape->getVertex(vertex_index).length3();
				radius = MAX(radius, length);
			}

			result_radius = radius + static_cast<real>(current_transform.getTranslation().length3());
			*minimum_dimension = MIN(*minimum_dimension, 0.0f);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, 0.0f);
		}
		break;
		case HK_SHAPE_BOX:
		{
			hkBoxShape const *box_shape = static_cast<hkBoxShape const *>(shape);
			real length = box_shape->getHalfExtents().length3();
			real center_length = current_transform.getTranslation().length3();
			real min_extents_dimension = 2.0f * MIN(box_shape->getHalfExtents()(0), MIN(box_shape->getHalfExtents()(1), box_shape->getHalfExtents()(2)));

			result_radius = length + center_length;
			*minimum_dimension = MIN(*minimum_dimension, min_extents_dimension);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, min_extents_dimension);
		}
		break;
		case HK_SHAPE_CAPSULE:
		{
			hkCapsuleShape const *capsule_shape = static_cast<hkCapsuleShape const *>(shape);
			real capsule_radius = capsule_shape->getRadius();
			hkVector4 distance_vector;

			distance_vector.setSub4(capsule_shape->getVertex(0), capsule_shape->getVertex(1));
			real length = static_cast<real>(distance_vector.length3());

			result_radius = length * 0.5f + capsule_radius + static_cast<real>(current_transform.getTranslation().length3());
			*minimum_dimension = MIN(*minimum_dimension, 2.0f * capsule_radius);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, 2.0f * capsule_radius);
		}
		break;
		case HK_SHAPE_CONVEX_VERTICES:
		{
			hkConvexVerticesShape const *convex_vertices_shape = static_cast<hkConvexVerticesShape const *>(shape);
			hkVector4 center(convex_vertices_shape->m_aabbCenter);
			real min_extents_dimension = 2.0f * MIN(convex_vertices_shape->m_aabbHalfExtents(0), MIN(convex_vertices_shape->m_aabbHalfExtents(1), convex_vertices_shape->m_aabbHalfExtents(2)));
			real length = convex_vertices_shape->m_aabbHalfExtents.length3();

			center.add4(current_transform.getTranslation());
			result_radius = length + static_cast<real>(center.length3());
			*minimum_dimension = MIN(*minimum_dimension, min_extents_dimension);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, min_extents_dimension);
		}
		break;
		case HK_SHAPE_COLLISION_SURFACE:
		{
			c_collision_surface_shape const *surface = static_cast<c_collision_surface_shape const *>(shape);
			hkTransform identity_transform;
			hkAabb aabb;
			hkVector4 extents;

			identity_transform.setIdentity();
			surface->getAabb(identity_transform, 0.0f, aabb);
			extents.setSub4(aabb.m_max, aabb.m_min);

			real surface_dimension = MAX(extents(0), MAX(extents(1), extents(2)));

			*minimum_dimension = MIN(*minimum_dimension, surface_dimension);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, surface_dimension);
			result_radius = surface_dimension + static_cast<real>(current_transform.getTranslation().length3());
		}
		break;
		default:
			match_unreachable(THIS_FILE, 1313);
			break;
		}
	}

	match_assert(THIS_FILE, 1318, result_radius>=0.0f);

	return result_radius;
}

real havok_compute_runtime_mass_from_definition_mass(real definition_mass)
{
	return PIN(definition_mass * k_havok_internal_mass_scale, k_havok_internal_mass_scale * k_havok_minimum_rigid_body_mass, k_havok_internal_mass_scale * k_havok_maximum_rigid_body_mass);
}

real havok_compute_definition_mass_from_runtime_mass(real runtime_mass)
{
	return runtime_mass / k_havok_internal_mass_scale;
}

bool calculate_closest_points_between_havok_components(long havok_component_index_a, long havok_component_index_b, real_point3d *point_in_a, real_point3d *point_in_b, real *distance)
{
	match_assert(THIS_FILE, 1342, g_havok_world!=NULL);
	match_assert(THIS_FILE, 1343, distance!=NULL);
	match_assert(THIS_FILE, 1344, point_in_a!=NULL);
	match_assert(THIS_FILE, 1345, point_in_b!=NULL);

	bool found = false;

	if (havok_component_index_a != NONE && havok_component_index_b != NONE)
	{
		c_havok_component *havok_component_a = havok_component_get(havok_component_index_a);
		c_havok_component *havok_component_b = havok_component_get(havok_component_index_b);

		if (havok_component_a->is_connected_to_world() && havok_component_b->is_connected_to_world())
		{
			hkCollisionInput query_input = *g_havok_world->getCollisionInput();

			havok_prepare_fpu_for_update();
			query_input.setTolerance(k_real_max);
			*distance = k_real_max;

			for (long rigid_body_index_a = 0; rigid_body_index_a < havok_component_a->get_rigid_body_count(); rigid_body_index_a++)
			{
				for (long rigid_body_index_b = 0; rigid_body_index_b < havok_component_b->get_rigid_body_count(); rigid_body_index_b++)
				{
					hkAllCdPointCollector point_collector;
					hkCollidable *collidable_a = havok_component_a->get_rigid_body_collidable(rigid_body_index_a);
					hkCollidable *collidable_b = havok_component_b->get_rigid_body_collidable(rigid_body_index_b);

					match_assert(THIS_FILE, 1374, collidable_a!=NULL);
					match_assert(THIS_FILE, 1375, collidable_b!=NULL);

					hkShape const *shape_a = collidable_a->getShape();
					hkShape const *shape_b = collidable_b->getShape();

					match_assert(THIS_FILE, 1380, shape_a!=NULL);
					match_assert(THIS_FILE, 1381, shape_b!=NULL);

					hkCollisionDispatcher::GetClosestPointsFunc get_closest_points_function = query_input.m_dispatcher->getGetClosestPointsFunc(shape_a->getType(), shape_b->getType());
					get_closest_points_function(*collidable_a, *collidable_b, query_input, point_collector);

					for (long contact_point_index = 0; contact_point_index < point_collector.getHits().getSize(); contact_point_index++)
					{
						hkContactPoint const &contact_point = point_collector.getHits()[contact_point_index].m_contact;
						if (contact_point.getDistance() < *distance)
						{
							real_vector3d vector;

							*distance = contact_point.getDistance();
							real_point3d_from_hkVector4(point_in_b, &contact_point.getPosition());
							real_vector3d_from_hkVector4(&vector, &contact_point.getNormal());
							point_from_line3d(point_in_b, &vector, *distance, point_in_a);
							found = true;
						}
					}
				}
			}

			havok_restore_fpu_from_update();
		}

		match_assert(THIS_FILE, 1409, !found || valid_real(*distance));
		match_assert(THIS_FILE, 1410, !found || valid_real_point3d(point_in_a));
		match_assert(THIS_FILE, 1411, !found || valid_real_point3d(point_in_b));
	}

	return found;
}

bool calculate_closest_point_and_normal_on_havok_component(long havok_component_index, real_point3d const *origin, real_point3d *closest_point, real_vector3d *closest_normal)
{
	match_assert(THIS_FILE, 1423, g_havok_world!=NULL);
	match_assert(THIS_FILE, 1424, origin!=NULL);

	hkCollisionInput query_input = *g_havok_world->getCollisionInput();
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	bool found = false;

	if (havok_component->is_connected_to_world())
	{
		havok_prepare_fpu_for_update();

		hkSphereShape sphere(0.05f);
		hkSimpleShapePhantomCinfo construction_info;

		construction_info.m_transform.getRotation().setIdentity();
		hkVector4_from_real_point3d(&construction_info.m_transform.getTranslation(), origin);
		construction_info.m_shape = &sphere;

		hkSimpleShapePhantom phantom(construction_info);
		hkCollidable *origin_collidable = phantom.getCollidable();
		hkShape const *origin_shape = origin_collidable->getShape();
		real distance = k_real_max;

		query_input.setTolerance(k_real_max);

		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			if (!havok_component->get_rigid_body_is_fixed(rigid_body_index))
			{
				hkAllCdPointCollector point_collector;
				hkCollidable *collidable = havok_component->get_rigid_body_collidable(rigid_body_index);

				match_assert(THIS_FILE, 1458, collidable!=NULL);

				hkShape const *rigid_body_shape = collidable->getShape();

				match_assert(THIS_FILE, 1462, rigid_body_shape!=NULL);

				hkCollisionDispatcher::GetClosestPointsFunc get_closest_points_function = query_input.m_dispatcher->getGetClosestPointsFunc(origin_shape->getType(), rigid_body_shape->getType());
				get_closest_points_function(*origin_collidable, *collidable, query_input, point_collector);

				for (long contact_point_index = 0; contact_point_index < point_collector.getHits().getSize(); contact_point_index++)
				{
					hkContactPoint const &contact_point = point_collector.getHits()[contact_point_index].m_contact;
					if (contact_point.getDistance() < distance)
					{
						distance = contact_point.getDistance();
						real_point3d_from_hkVector4(closest_point, &contact_point.getPosition());
						real_vector3d_from_hkVector4(closest_normal, &contact_point.getNormal());
						if (distance < 0.0f)
						{
							/* the original has a test against 0 here without anything in it; which comparison it is does not show */
						}
						found = true;
					}
				}
			}
		}

		havok_restore_fpu_from_update();

		match_assert(THIS_FILE, 1491, !found || valid_real(distance));
		match_assert(THIS_FILE, 1492, !found || valid_real_point3d(closest_point));
	}

	return found;
}

long havok_object_compute_rigid_body_index_of_node(long object_index, long node_index)
{
	long best_parent_node_index = NONE;
	long best_parent_rigid_body_index = NONE;

	if (node_index != NONE)
	{
		object_datum *object = object_get(object_index);
		match_assert(THIS_FILE, 1508, object);
		object_definition *object_definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 1510, object_definition);
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
		s_physics_model_definition *physics_model_definition = physics_model_definition_get(model_definition->physics_model.index);
		c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);

		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			for (long physics_model_rigid_body_iterator_index = 0; physics_model_rigid_body_iterator_index < havok_component->get_physics_model_rigid_body_index_count(rigid_body_index); physics_model_rigid_body_iterator_index++)
			{
				long physics_model_rigid_body_index = havok_component->get_physics_model_rigid_body_index(rigid_body_index, physics_model_rigid_body_iterator_index);
				s_physics_model_rigid_body *definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body);

				if (definition_rigid_body->node_index != NONE &&
					(best_parent_node_index == NONE || (definition_rigid_body->node_index <= node_index && definition_rigid_body->node_index > best_parent_node_index)))
				{
					best_parent_node_index = definition_rigid_body->node_index;
					best_parent_rigid_body_index = rigid_body_index;
				}
			}
		}
	}

	return best_parent_rigid_body_index;
}

hkMoppCode *mopp_code_data_get_mopp_code(tag_data *data, long offset)
{
	hkMoppCode *mopp_code = TAG_DATA_GET_POINTER(data, offset, sizeof(hkMoppCode), hkMoppCode);

	match_assert(THIS_FILE, 1544, offset+mopp_code->getSize()<=data->size);

	return mopp_code;
}

#ifdef TAG_BUILD
void mopp_code_data_release_references(tag_data *data, long offset)
{
	hkMoppCode *mopp_code = mopp_code_data_get_mopp_code(data, offset);

	while (mopp_code->getReferenceCount() > 1)
	{
		mopp_code->removeReference();
	}
}

long mopp_code_data_add_mopp_code(tag_data *data, hkMoppCode const *mopp_code)
{
	long offset = data->size;
	long size = mopp_code->getSize();
	long new_size = offset + align_address(size, 4);

	if (tag_data_resize(data, new_size))
	{
		csmemcpy(tag_data_get_pointer(data, offset, size), mopp_code, size);
	}
	else
	{
		offset = NONE;
	}

	return offset;
}

void mopp_code_data_byte_swap(void *block_element, void *address, long size)
{
	long offset = 0;

	match_assert(THIS_FILE, 1577, sizeof(hkMoppCode)%sizeof(long)==0);

	while (offset < size)
	{
		hkMoppCode *mopp_code = (hkMoppCode *)offset_pointer(address, offset);

		byte_swap_memory(mopp_code, 12, _4byte);
		offset += align_address(mopp_code->getSize(), 4);
	}

	match_assert(THIS_FILE, 1588, offset==size);
}
#endif
