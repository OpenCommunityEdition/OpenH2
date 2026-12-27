#include "mcc/vista.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "havok_shape_layout.h"
#include "physics_model_layout.h"
#include "physics/physics_model_definitions.h"
#include "physics/havok_utilities.h"
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

static real const k_havok_minimum_rigid_body_mass = 0.1f;
static real const k_havok_maximum_rigid_body_mass = 80000.0f;
static real const k_havok_internal_mass_scale = 1.0f;
static real const k_havok_maximum_mass_scale = 16.0f;
static real const k_havok_maximum_mass_scale_inverse = 1.0f / k_havok_maximum_mass_scale;

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_utilities.cpp"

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

real havok_compute_runtime_mass_from_definition_mass(real definition_mass)
{
	return PIN(definition_mass * k_havok_internal_mass_scale, k_havok_internal_mass_scale * k_havok_minimum_rigid_body_mass, k_havok_internal_mass_scale * k_havok_maximum_rigid_body_mass);
}

long havok_object_compute_rigid_body_index_of_node(long object_index, long node_index)
{
	long best_parent_node_index = NONE;
	long best_parent_rigid_body_index = NONE;

	if (node_index != NONE)
	{
		object_datum *object = object_get(object_index);
		match_assert(THIS_FILE, 1509, object);
		object_definition *object_definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 1511, object_definition);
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

void real_vector3d_from_hkVector4(real_vector3d *v, hkVector4 const *w)
{
	match_assert(THIS_FILE, 379, v && w);

	real const *components = reinterpret_cast<real const *>(w);
	set_real_vector3d(v, components[0], components[1], components[2]);
	match_assert_valid_real_vector3d(THIS_FILE, 383, v);
}

void real_point3d_from_hkVector4(real_point3d *p, hkVector4 const *v)
{
	match_assert(THIS_FILE, 366, p && v);

	real const *components = reinterpret_cast<real const *>(v);
	set_real_point3d(p, components[0], components[1], components[2]);
	match_assert_valid_real_point3d(THIS_FILE, 370, p);
}

// The game passes four floats per vector, with the fourth component
// cleared for 3D points and directions.
static inline void store_vector_components(real *components, real x, real y, real z)
{
	components[0] = x;
	components[1] = y;
	components[2] = z;
	components[3] = 0.0f;
}

void real_rectangle3d_from_hkVector4_half_extents(real_rectangle3d *b, hkVector4 const *v)
{
	match_assert(THIS_FILE, 392, b && v);

	real x = reinterpret_cast<real const *>(v)[0];
	real y = reinterpret_cast<real const *>(v)[1];
	real z = reinterpret_cast<real const *>(v)[2];

	set_real_rectangle3d(b, -x, x, -y, y, -z, z);
}

void real_rectangle3d_from_hkAabb(real_rectangle3d *bounds, hkAabb const *aabb)
{
	match_assert(THIS_FILE, 407, bounds && aabb);

	real const *minimum = reinterpret_cast<real const *>(aabb);
	real const *maximum = minimum + 4;
	bounds->x0 = minimum[0];
	bounds->x1 = maximum[0];
	bounds->y0 = minimum[1];
	bounds->y1 = maximum[1];
	bounds->z0 = minimum[2];
	bounds->z1 = maximum[2];
}

void matrix3x3_from_hkMatrix3(real_matrix3x3 *matrix, hkMatrix3 const *rotation)
{
	match_assert(THIS_FILE, 420, matrix && rotation);

	real_vector3d_from_hkVector4(&matrix->forward, reinterpret_cast<hkVector4 const *>(rotation));
	real_vector3d_from_hkVector4(&matrix->left, reinterpret_cast<hkVector4 const *>(reinterpret_cast<real const *>(rotation) + 4));
	real_vector3d_from_hkVector4(&matrix->up, reinterpret_cast<hkVector4 const *>(reinterpret_cast<real const *>(rotation) + 8));
}

void real_quaternion_from_hkQuaternion(real_quaternion *quaternion, hkQuaternion const *havok_quaternion)
{
	match_assert(THIS_FILE, 447, quaternion && havok_quaternion);

	quaternion->v.i = reinterpret_cast<real const *>(havok_quaternion)[0];
	quaternion->v.j = reinterpret_cast<real const *>(havok_quaternion)[1];
	quaternion->v.k = reinterpret_cast<real const *>(havok_quaternion)[2];
	quaternion->w = reinterpret_cast<real const *>(havok_quaternion)[3];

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

	store_vector_components(reinterpret_cast<real *>(v), p->x, p->y, p->z);
}

void hkVector4_from_real_vector3d(hkVector4 *v, real_vector3d const *w)
{
	match_assert(THIS_FILE, 490, v && w);
	match_assert_valid_real_vector3d(THIS_FILE, 491, w);

	store_vector_components(reinterpret_cast<real *>(v), w->i, w->j, w->k);
}

void hkVector4_from_real_rectangle3d_center(hkVector4 *v, real_rectangle3d const *b)
{
	match_assert(THIS_FILE, 502, v && b);

	store_vector_components(reinterpret_cast<real *>(v), (b->x0 + b->x1) * 0.5f, (b->y0 + b->y1) * 0.5f, (b->z0 + b->z1) * 0.5f);
}

void hkVector4_from_real_rectangle3d_half_extents(hkVector4 *v, real_rectangle3d const *b)
{
	match_assert(THIS_FILE, 513, v && b);

	store_vector_components(reinterpret_cast<real *>(v), (b->x1 - b->x0) * 0.5f, (b->y1 - b->y0) * 0.5f, (b->z1 - b->z0) * 0.5f);
}

void hkAabb_from_real_rectangle3d(hkAabb *aabb, real_rectangle3d const *bounds)
{
	match_assert(THIS_FILE, 524, aabb && bounds);

	store_vector_components(reinterpret_cast<real *>(aabb), bounds->x0, bounds->y0, bounds->z0);
	store_vector_components(reinterpret_cast<real *>(aabb) + 4, bounds->x1, bounds->y1, bounds->z1);
}

void hkMatrix3_from_matrix3x3(hkMatrix3 *rotation, real_matrix3x3 const *matrix)
{
	match_assert(THIS_FILE, 549, rotation && matrix);

	hkVector4_from_real_vector3d(reinterpret_cast<hkVector4 *>(rotation), &matrix->forward);
	hkVector4_from_real_vector3d(reinterpret_cast<hkVector4 *>(reinterpret_cast<real *>(rotation) + 4), &matrix->left);
	hkVector4_from_real_vector3d(reinterpret_cast<hkVector4 *>(reinterpret_cast<real *>(rotation) + 8), &matrix->up);
}

// MCC uses 0x30 bytes for the code header and reads its size at +0x20.
struct s_mopp_code_layout
{
	byte opaque[0x20];
	long size;
	byte reserved[0xC];
};

hkMoppCode *mopp_code_data_get_mopp_code(tag_data *data, long offset)
{
	hkMoppCode *mopp_code = TAG_DATA_GET_POINTER(data, offset, sizeof(s_mopp_code_layout), hkMoppCode);

	match_vassert(THIS_FILE, 1545, offset + reinterpret_cast<s_mopp_code_layout const *>(mopp_code)->size <= data->size, "offset+mopp_code->getSize()<=data->size");

	return mopp_code;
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
