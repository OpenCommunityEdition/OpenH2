/* ---------- headers */

/* Takes the place of hkShapeCollection.h of the SDK: before all other Havok headers. */
#include "physics/havok_shape_collection.h"

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <ctype.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "cache/cache_files.h"
#include "editor/editor_stubs.h"
#include "game/materials.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_bsp_physics_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "physics/physics_models.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <hkbase/hkBase.h>
#include <hkmath2/hkMath.h>
#include <hkmath2/basetypes/hkGeometry.h>
#include <hkmath2/basetypes/hkSphere.h>
#include <hkcollide2/algorithms/util/hkAabbUtil.h>
#include <hkcollide2/shape/hkShape.h>
#include <hkcollide2/shape/hkShapeRayCastInput.h>
#include <hkcollide2/shape/hkShapeRayCastOutput.h>
#include <hkcollide2/shape/collection/hkShapeCollection.h>
#include <hkcollide2/shape/convex/hkConvexShape.h>
#include <hkcollide2/shape/mopp/hkMoppBvTreeShape.h>
#include <hkcollide2/shape/transform/hkTransformShape.h>
#include <hkutilities2/visualdebugger/display/hkDisplayConvex.h>
#include <hkutilities2/visualdebugger/viewer/hkShapeDisplayBuilder.h>

/* ---------- constants */

#define THIS_FILE "..\\physics\\havok_shapes.cpp"

enum
{
	MAXIMUM_SCENERY_DATUMS_PER_SCENARIO = 2000
};

enum
{
	k_vertices_per_triangle_count = 3
};

enum
{
	k_sub_index_key_maximum_count = 1 << k_shape_key_sub_index_bits
};

/* ---------- macros */

#ifdef TAG_BUILD
#define NOT_BUILDING_MOPP_CODE() (!m_building_mopp_code)
#else
#define NOT_BUILDING_MOPP_CODE() (true)
#endif

/* ---------- types */

struct s_havok_shape_globals
{
	long object_indexes_in_mopp[MAXIMUM_SCENERY_DATUMS_PER_SCENARIO];
};

/* ---------- prototypes */

#ifdef TAG_BUILD
bool runtime_platform_building_for_cache_file(void);
#endif

void havok_shapes_clear_mopp_object_index_array();
void havok_shapes_initialize_for_new_bsp();
void havok_shapes_dispose_from_old_bsp();
#ifdef DEBUG
void havok_shapes_notify_scenery_placements_dirty();
#endif
long havok_environment_surface_index_from_shape_key_index(hkShapeKey environment_shape_key);
static long get_bsp_surface_count(collision_bsp const *bsp);

/* ---------- globals */

s_havok_shape_globals *g_havok_shape_globals = NULL;
c_environment_surface_shape *c_environment_surface_shape::g_environment_surface_shape = NULL;
c_environment_mopp_bv_tree_shape *c_environment_mopp_bv_tree_shape::g_environment_mopp_bv_tree_shape = NULL;
#ifdef DEBUG
static bool g_scenery_placements_dirty = false;
#endif

/* ---------- code */

void havok_shapes_initialize()
{
	if (g_havok_shape_globals == NULL)
	{
		g_havok_shape_globals = (s_havok_shape_globals *)game_state_malloc("havok shape globals", NULL, sizeof(s_havok_shape_globals));
	}
}

void havok_shapes_dispose()
{
	match_assert(THIS_FILE, 77, g_havok_shape_globals!=NULL);
}

void havok_shapes_clear_mopp_object_index_array()
{
	match_assert(THIS_FILE, 85, g_havok_shape_globals!=NULL);
	match_assert(THIS_FILE, 86, c_environment_surface_shape::get_environement_surface_shape_singleton()==NULL);

	csmemset(g_havok_shape_globals, NONE, sizeof(s_havok_shape_globals));
}

void havok_shapes_initialize_for_new_map()
{
	match_assert(THIS_FILE, 96, g_havok_shape_globals!=NULL);
	match_assert(THIS_FILE, 97, c_environment_surface_shape::get_environement_surface_shape_singleton()==NULL);

	csmemset(g_havok_shape_globals, NONE, sizeof(s_havok_shape_globals));

#ifdef TAG_BUILD
	struct scenario const *scenario = global_scenario_get();

	for (long scenery_index = 0; scenery_index < scenario->scenery.count; scenery_index++)
	{
		s_scenario_scenery *scenario_scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 107, scenario)->scenery, scenery_index, s_scenario_scenery);

		scenario_scenery->scenery.havok_mopp_index = 0;
	}
#endif
}

void havok_shapes_dispose_from_old_map()
{
}

void havok_shapes_initialize_for_new_bsp()
{
	hkUserShapeDisplayBuilder::getInstance().registerUserShapeDisplayBuilder(c_collision_surface_shape::build_shape_display, HK_SHAPE_COLLISION_SURFACE);
}

void havok_shapes_dispose_from_old_bsp()
{
	match_assert(THIS_FILE, 134, g_havok_shape_globals!=NULL);
	match_assert(THIS_FILE, 135, c_environment_surface_shape::get_environement_surface_shape_singleton()==NULL);
}

void havok_shapes_initialize_mopp_object_index_array()
{
	struct scenario const *scenario = global_scenario_get();
	c_data_iterator<object_header_datum> object_header_iterator;

	csmemset(g_havok_shape_globals, NONE, sizeof(s_havok_shape_globals));
	object_header_iterator.begin(object_header_data);

	match_assert(THIS_FILE, 150, IN_RANGE(scenario->scenery.count, 0, MAXIMUM_SCENERY_DATUMS_PER_SCENARIO));

#ifdef TAG_BUILD
	c_static_flags<MAXIMUM_SCENERY_DATUMS_PER_SCENARIO> scenery_mopp_indexes_in_use_bit_vector;
	long next_mopp_index = 0;

	scenery_mopp_indexes_in_use_bit_vector.clear();

	for (long scenery_index = 0; scenery_index < scenario->scenery.count; scenery_index++)
	{
		s_scenario_scenery *scenario_scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 161, scenario)->scenery, scenery_index, s_scenario_scenery);

		if (g_scenery_placements_dirty)
		{
			match_assert(THIS_FILE, 166, !runtime_platform_building_for_cache_file());
			scenario_scenery->scenery.havok_mopp_index = 0;
		}
		else
		{
			long havok_mopp_index = scenario_scenery->scenery.havok_mopp_index - 1;

			if (havok_mopp_index != NONE)
			{
				match_assert(THIS_FILE, 176, IN_RANGE(havok_mopp_index, 0, scenario->scenery.count-1));
				match_assert(THIS_FILE, 177, !scenery_mopp_indexes_in_use_bit_vector.test(havok_mopp_index));
				scenery_mopp_indexes_in_use_bit_vector.set(havok_mopp_index, true);
			}
		}
	}
#endif

	while (object_header_iterator.next())
	{
		long object_index = object_header_iterator.get_index();
		object_header_datum *object_header = object_header_iterator.get_datum();

		if (object_header->cluster_index != NONE && TEST_BIT(_object_mask_scenery, object_header->type) && !TEST_BIT(object_header->flags, _object_header_being_deleted_bit))
		{
			scenery_datum *scenery = scenery_get(object_index);
			if (scenery->object.scenario_datum_index != NONE)
			{
				s_scenario_scenery *scenario_scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 200, scenario)->scenery, scenery->object.scenario_datum_index, s_scenario_scenery);

				if (scenario_object_can_be_placed_in_active_bsp(_object_type_scenery, (s_scenario_object const *)scenario_scenery, 1))
				{
					long havok_mopp_index = scenario_scenery->scenery.havok_mopp_index - 1;

#ifdef TAG_BUILD
					match_assert(THIS_FILE, 207, havok_mopp_index==NONE || scenery_mopp_indexes_in_use_bit_vector.test(havok_mopp_index));

					if (havok_mopp_index == NONE)
					{
						while (next_mopp_index < scenario->scenery.count && scenery_mopp_indexes_in_use_bit_vector.test(next_mopp_index))
						{
							next_mopp_index++;
						}

						match_assert(THIS_FILE, 217, IN_RANGE(next_mopp_index, 0, scenario->scenery.count-1) && !scenery_mopp_indexes_in_use_bit_vector.test(next_mopp_index));

						scenery_mopp_indexes_in_use_bit_vector.set(next_mopp_index, true);
						havok_mopp_index = next_mopp_index;
						scenario_scenery->scenery.havok_mopp_index = (short)(next_mopp_index + 1);
					}
#endif

					if (havok_mopp_index != NONE)
					{
						match_assert(THIS_FILE, 227, c_environment_surface_shape::get_object_array_index(havok_mopp_index)==NONE);
						c_environment_surface_shape::set_object_array_index(havok_mopp_index, object_index);
					}
				}
			}
		}
	}

#ifdef DEBUG
	g_scenery_placements_dirty = false;
#endif
}

void havok_shapes_dispose_mopp_object_index_array()
{
}

bool object_is_in_mopp_objects_list(long object_index)
{
	bool found = false;

	for (long array_index = 0; array_index < c_environment_surface_shape::get_object_array_count(); array_index++)
	{
		long mopp_object_index = c_environment_surface_shape::get_object_array_index(array_index);

		if (mopp_object_index == object_index)
		{
			found = true;
			break;
		}
	}

	return found;
}

#ifdef DEBUG
void havok_shapes_notify_scenery_placements_dirty()
{
	match_assert(THIS_FILE, 275, game_in_editor());

	g_scenery_placements_dirty = true;
}
#endif

#ifdef DEBUG
void verify_mopp_objects_list()
{
	for (long array_index = 0; array_index < c_environment_surface_shape::get_object_array_count(); array_index++)
	{
		long object_index = c_environment_surface_shape::get_object_array_index(array_index);

		if (object_index != NONE)
		{
			object_header_datum *object_header = object_header_get(object_index);

			match_assert(THIS_FILE, 293, TEST_BIT(_object_mask_scenery, object_header->type));
		}
	}

	struct scenario const *scenario = global_scenario_get();
	c_data_iterator<object_header_datum> object_header_iterator;
	c_static_flags<MAXIMUM_SCENERY_DATUMS_PER_SCENARIO> scenery_mopp_indexes_in_use_bit_vector;

	scenery_mopp_indexes_in_use_bit_vector.clear();
	object_header_iterator.begin(object_header_data);

	while (object_header_iterator.next())
	{
		long object_index = object_header_iterator.get_index();
		object_header_datum *object_header = object_header_iterator.get_datum();

		if (TEST_BIT(_object_mask_scenery, object_header->type) && !TEST_BIT(object_header->flags, _object_header_being_deleted_bit))
		{
			scenery_datum *scenery = scenery_get(object_index);
			if (scenery->object.scenario_datum_index != NONE)
			{
				s_scenario_scenery *scenario_scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 316, scenario)->scenery, scenery->object.scenario_datum_index, s_scenario_scenery);
				long havok_mopp_index = scenario_scenery->scenery.havok_mopp_index - 1;

				if (havok_mopp_index != NONE && c_environment_surface_shape::get_object_array_index(havok_mopp_index) == NONE)
				{
					if (scenery_mopp_indexes_in_use_bit_vector.test(havok_mopp_index))
					{
						match_vassert(THIS_FILE, 327, false, csnzprintf(temporary, sizeof(temporary), "found at least two objects with the same havok_mopp_index {%d: %s}", object_index, object_describe(object_index)));
					}

					scenery_mopp_indexes_in_use_bit_vector.set(havok_mopp_index, true);
				}
			}
		}
	}
}
#endif

#ifdef TAG_BUILD
/* whether the scenery that never moves is not the scenery of the mopp any more */
bool c_environment_surface_shape::scenery_changed()
{
	bool changed = false;
	c_object_iterator<scenery_datum> iterator;

	iterator.begin(_object_mask_scenery, 0);

	long array_index = 0;
	long object_array_count = c_environment_surface_shape::get_object_array_count();

	while (!changed && iterator.next())
	{
		changed = scenery_is_fixed_rigid_body(iterator.get_index());

		if (changed && array_index < object_array_count)
		{
			long object_index = c_environment_surface_shape::get_object_array_index(array_index);

			changed = object_index != iterator.get_index();
			array_index++;
		}
	}

	return changed;
}
#endif

long havok_environment_shape_object_index_from_shape_key(hkShapeKey environment_shape_key)
{
	match_assert(THIS_FILE, 342, environment_shape_key!=HK_INVALID_SHAPE_KEY);

	long object_index = NONE;
	long index_value;
	long sub_index_value;
	long identifier_value;

	values_from_shape_key(&index_value, &sub_index_value, &identifier_value, environment_shape_key);

	if (identifier_value == c_environment_surface_shape::_identifier_key_physics_model || identifier_value == c_environment_surface_shape::_identifier_key_collision_model)
	{
		object_index = c_environment_surface_shape::get_object_array_index(index_value);
	}

	return object_index;
}

long havok_environment_surface_index_from_shape_key_index(hkShapeKey environment_shape_key)
{
	match_assert(THIS_FILE, 363, environment_shape_key!=HK_INVALID_SHAPE_KEY);

	long index_value;
	long sub_index_value;
	long identifier_value;

	values_from_shape_key(&index_value, &sub_index_value, &identifier_value, environment_shape_key);

	return identifier_value == c_environment_surface_shape::_identifier_key_surface ? index_value : NONE;
}

static long get_bsp_surface_count(collision_bsp const *bsp)
{
	match_assert(THIS_FILE, 377, bsp != NULL);

	long surface_count = bsp->surfaces.count;

	if (bsp->surfaces.count > 0)
	{
		collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, bsp->surfaces.count - 1, collision_surface);

		if (TEST_BIT(surface->flags, _collision_surface_invalid_bit))
		{
			surface_count--;
		}
	}

	return surface_count;
}

void __cdecl c_collision_surface_shape::build_shape_display(hkShape const *shape, hkTransform const &transform, hkArray<hkDisplayGeometry *> &display_geometries, hkShapeDisplayBuilder *builder)
{
	c_collision_surface_shape const *collision_surface_shape = static_cast<c_collision_surface_shape const *>(shape);
	hkGeometry *geometry = new hkGeometry;
	hkArray<hkTriangle> triangles_indices;

	match_assert(THIS_FILE, 404, IN_RANGE(collision_surface_shape->m_point_count, 0, MAXIMUM_VERTICES_PER_COLLISION_SURFACE));

	triangles_indices.setSize(collision_surface_shape->m_point_count - 2);
	for (long triangle_index = 0; triangle_index < triangles_indices.getSize(); triangle_index++)
	{
		triangles_indices[triangle_index].set(0, triangle_index + 1, triangle_index + 2);
	}

	geometry->m_vertices.setSize(collision_surface_shape->m_point_count, collision_surface_shape->m_points[0]);
	geometry->m_triangles.setSize(triangles_indices.getSize(), triangles_indices[0]);

	hkDisplayConvex *display_geometry = new hkDisplayConvex(geometry);
	((hkArray<hkDisplayConvex *> &)display_geometries).pushBack(display_geometry);
}

c_collision_surface_shape::c_collision_surface_shape(collision_bsp const *bsp, bool structure_bsp_surface, long model_definition_index, long surface_index, real_matrix4x3 const *transform, long user_data) :
	hkConvexShape(get_havok_constants()->havok_shape_radius),
	m_surface_index(surface_index),
	m_point_count(0),
	m_structure_bsp_surface(structure_bsp_surface),
	m_model_definition_index(model_definition_index)
{
	collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
	match_assert(THIS_FILE, 440, surface);

	long first_edge_index = surface->first_edge_index;
	long edge_index = first_edge_index;

	do
	{
		collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);
		bool edge_is_reversed = edge->surface_indices[1] == surface_index;
		match_assert(THIS_FILE, 448, edge);

		real_point3d const *p = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[edge_is_reversed], collision_vertex)->point;
		real_point3d q;
		match_assert(THIS_FILE, 450, p);

		if (transform != NULL)
		{
			p = matrix4x3_transform_point(transform, p, &q);
		}

		match_assert(THIS_FILE, 456, m_point_count<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);
		m_points[m_point_count].set(p->x, p->y, p->z, 0.0f);
		m_points[m_point_count].setInt24W(m_point_count);
		m_point_count++;

		edge_index = edge->edge_indices[edge_is_reversed];
	}
	while (edge_index != first_edge_index);

	m_material_index = surface->material_index;
	m_collision_surface_flags = surface->flags;

	match_assert(THIS_FILE, 468, m_point_count >= k_vertices_per_triangle_count);

	setUserData(user_data);
}

hkShapeType c_collision_surface_shape::getType() const
{
	return HK_SHAPE_COLLISION_SURFACE;
}

void c_collision_surface_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkVector4 transformed_vertices[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];

	match_assert(THIS_FILE, 487, IN_RANGE(m_point_count, 0, MAXIMUM_VERTICES_PER_COLLISION_SURFACE));

	for (long point_index = 0; point_index < m_point_count; point_index++)
	{
		transformed_vertices[point_index].setTransformedPos(local_to_world, m_points[point_index]);
	}

	hkAabbUtil::calcAabb(&transformed_vertices[0](0), m_point_count, sizeof(hkVector4), out);
}

hkSphere const *c_collision_surface_shape::getCollisionSpheres(hkSphere *sphere_buffer) const
{
	match_unreachable(THIS_FILE, 504);

	return NULL;
}

void c_collision_surface_shape::getCollisionSpheresInfo(hkCollisionSpheresInfo &info) const
{
	match_unreachable(THIS_FILE, 523);
}

hkBool c_collision_surface_shape::castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const
{
	hkBool result(false);
	real_point3d point0;
	real_point3d point1;
	real_point3d point2;
	real_vector3d vector0;
	real_vector3d vector1;
	real_plane3d plane;
	real_point3d localized_ray_start;
	real_point3d ray_start;
	real_point3d ray_end;
	real_vector3d ray_vector;

	real_point3d_from_hkVector4(&ray_start, &input.m_from);
	real_point3d_from_hkVector4(&ray_end, &input.m_to);
	vector_from_points3d(&ray_start, &ray_end, &ray_vector);

	match_assert(THIS_FILE, 546, get_vertex_count()>=3);

	real_point3d_from_hkVector4(&point0, get_vertex(0));
	real_point3d_from_hkVector4(&point1, get_vertex(1));
	real_point3d_from_hkVector4(&point2, get_vertex(2));
	vector_from_points3d(&point0, &point1, &vector0);
	vector_from_points3d(&point0, &point2, &vector1);
	cross_product3d(&vector0, &vector1, &plane.n);
	normalize3d(&plane.n);
	plane.d = 0.0f;

	localized_ray_start.x = ray_start.x - point0.x;
	localized_ray_start.y = ray_start.y - point0.y;
	localized_ray_start.z = ray_start.z - point0.z;

	real t = vector_intersect_plane3d(&localized_ray_start, &ray_vector, &plane);

	if (t < output.m_hitFraction && PIN(t, 0.0f, 1.0f) == t)
	{
		long projection_axis = projection_from_vector3d(&plane.n);
		bool projection_sign = projection_sign_from_vector3d(&plane.n, projection_axis);
		real_point3d contact_point;
		real_point2d convex_hull[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
		real_point2d contact_point2d;

		point_from_line3d(&ray_start, &ray_vector, t, &contact_point);
		project_point3d(&contact_point, projection_axis, projection_sign, &contact_point2d);

		for (long vertex_index = 0; vertex_index < get_vertex_count(); vertex_index++)
		{
			project_point3d(real_point3d_from_hkVector4_in_place(get_vertex(vertex_index)), projection_axis, projection_sign, &convex_hull[vertex_index]);
		}

		if (convex_hull2d_test_point((short)get_vertex_count(), convex_hull, &contact_point2d, 0.0f))
		{
			output.m_hitFraction = t;
			hkVector4_from_real_vector3d(&output.m_normal, &plane.n);
			result = true;
		}
	}

	return result;
}

void c_collision_surface_shape::getFirstVertex(hkVector4 &vertex) const
{
	match_assert(THIS_FILE, 596, m_points[0].getInt24W()==0);

	vertex = m_points[0];
}

void c_collision_surface_shape::getSupportingVertex(hkVector4 const &direction, hkCdVertex &supporting_vertex_out) const
{
	real best_projection = -k_real_max;
	long best_point_index = 0;

	match_assert(THIS_FILE, 610, IN_RANGE(m_point_count, 0, MAXIMUM_VERTICES_PER_COLLISION_SURFACE));

	for (long point_index = 0; point_index < m_point_count; point_index++)
	{
		real projection = m_points[point_index].dot3(direction);

		if (projection > best_projection)
		{
			best_projection = projection;
			best_point_index = point_index;
		}
	}

	match_assert(THIS_FILE, 623, IN_RANGE(best_point_index, 0, m_point_count-1));
	static_cast<hkVector4 &>(supporting_vertex_out) = m_points[best_point_index];
	match_assert(THIS_FILE, 625, supporting_vertex_out.getInt24W()==best_point_index);
}

void c_collision_surface_shape::convertVertexIdsToVertices(hkVertexId const *ids, int id_count, hkCdVertex *vertices_out) const
{
	for (long id_index = id_count - 1; id_index >= 0; id_index--)
	{
		long vertex_id = ids[id_index];

		match_assert(THIS_FILE, 639, IN_RANGE(vertex_id, 0, m_point_count-1));
		match_assert(THIS_FILE, 640, m_points[vertex_id].getInt24W()==vertex_id);
		static_cast<hkVector4 &>(vertices_out[id_index]) = m_points[vertex_id];
	}
}

bool c_collision_surface_shape::is_structure_bsp_surface() const
{
	return m_structure_bsp_surface;
}

long c_collision_surface_shape::get_surface_index() const
{
	return m_surface_index;
}

c_global_material_type c_collision_surface_shape::get_global_material_type() const
{
	c_global_material_type global_material_type = k_global_material_type_default;

	if (m_model_definition_index != NONE)
	{
		s_model_definition const *model = model_definition_get(m_model_definition_index);
		s_model_material const *material = TAG_BLOCK_GET_ELEMENT(&model->materials, m_material_index, s_model_material);

		global_material_type = material->runtime_material_type;
	}
	else if (m_material_index != NONE)
	{
		structure_collision_material const *collision_material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 675, global_structure_bsp_get())->collision_materials, m_material_index, structure_collision_material);

		global_material_type = collision_material->runtime_global_material_type;
	}

	return global_material_type;
}

byte c_collision_surface_shape::get_collision_surface_flags() const
{
	return m_collision_surface_flags;
}

long c_collision_surface_shape::get_vertex_count() const
{
	match_assert(THIS_FILE, 692, IN_RANGE(m_point_count, 0, MAXIMUM_VERTICES_PER_COLLISION_SURFACE));

	return m_point_count;
}

hkVector4 const *c_collision_surface_shape::get_vertex(long vertex_index) const
{
	match_assert(THIS_FILE, 700, _tmpl_IN_RANGE<long>(vertex_index, 0, get_vertex_count()-1));

	return &m_points[vertex_index];
}

c_collision_geometry_shape::c_collision_geometry_shape(collision_bsp const *bsp, long model_definition_index) :
	hkShapeCollection(),
	m_bsp(bsp),
	m_model_definition_index(model_definition_index)
{
	update_physics_referenced_object_to_minimum_reference_count(this);

	real_rectangle3d b = *global_null_rectangle3d;

	for (long vertex_index = 0; vertex_index < m_bsp->vertices.count; vertex_index++)
	{
		real_rectangle3d_enclose_point(&b, &TAG_BLOCK_GET_ELEMENT(&m_bsp->vertices, vertex_index, collision_vertex)->point);
	}

	m_center.set((b.x0 + b.x1) * 0.5f, (b.y0 + b.y1) * 0.5f, (b.z0 + b.z1) * 0.5f, 0.0f);
	m_half_extent.set((b.x1 - b.x0) * 0.5f, (b.y1 - b.y0) * 0.5f, (b.z1 - b.z0) * 0.5f, 0.0f);
}

c_collision_geometry_shape::c_collision_geometry_shape(bool finish_loaded_object, collision_bsp const *bsp) :
	hkShapeCollection(finish_loaded_object),
	m_bsp(bsp)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

void c_collision_geometry_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkAabbUtil::calcAabb(local_to_world, m_half_extent, m_center, tolerance, out);
}

int c_collision_geometry_shape::getNumChildShapes() const
{
	return get_bsp_surface_count(m_bsp);
}

hkShapeKey c_collision_geometry_shape::getFirstKey() const
{
	return getNumChildShapes() > 0 ? 0 : HK_INVALID_SHAPE_KEY;
}

hkShapeKey c_collision_geometry_shape::getNextKey(hkShapeKey old_key) const
{
	return old_key != HK_INVALID_SHAPE_KEY && old_key < getNumChildShapes() - 1 ? old_key + 1 : HK_INVALID_SHAPE_KEY;
}

hkShape const *c_collision_geometry_shape::getChildShape(hkShapeKey key, AllocBuffer &buffer) const
{
	match_assert(THIS_FILE, 767, sizeof(c_collision_surface_shape)<=HK_GET_SHAPE_BUFFER_SIZE);

	return new (buffer) c_collision_surface_shape(m_bsp, false, m_model_definition_index, key, NULL, 0);
}

hkShape const *c_collision_geometry_shape::get_child_shape(hkShapeKey key, AllocBuffer &buffer, real_matrix4x3 const *transform, long user_data) const
{
	match_assert(THIS_FILE, 778, sizeof(c_collision_surface_shape)<=HK_GET_SHAPE_BUFFER_SIZE);

	return new (buffer) c_collision_surface_shape(m_bsp, false, m_model_definition_index, key, transform, user_data);
}

c_environment_mopp_bv_tree_shape::c_environment_mopp_bv_tree_shape(c_environment_surface_shape const *environment_surface_shape, hkMoppCode const *code) :
	hkMoppBvTreeShape(environment_surface_shape, code),
	m_environment_surface_shape(environment_surface_shape)
{
	m_environment_surface_shape->addReference();

	match_assert(THIS_FILE, 791, g_environment_mopp_bv_tree_shape==NULL);
	g_environment_mopp_bv_tree_shape = this;
}

c_environment_mopp_bv_tree_shape::~c_environment_mopp_bv_tree_shape()
{
	match_assert(THIS_FILE, 799, m_environment_surface_shape!=NULL);
	match_assert(THIS_FILE, 800, m_environment_surface_shape->getReferenceCount()>1);

	m_environment_surface_shape->removeReference();
	m_environment_surface_shape = NULL;

	match_assert(THIS_FILE, 805, g_environment_mopp_bv_tree_shape==this);
	g_environment_mopp_bv_tree_shape = NULL;
}

c_environment_mopp_bv_tree_shape *c_environment_mopp_bv_tree_shape::get_environment_mopp_bv_tree_shape_singleton()
{
	match_assert(THIS_FILE, 813, g_environment_mopp_bv_tree_shape!=NULL);

	return g_environment_mopp_bv_tree_shape;
}

void c_environment_mopp_bv_tree_shape::query_sphere(hkSphere const &sphere, hkArray<hkShapeKey> &hits, bool stitch_virtual_poop_surfaces, bool filter) const
{
	hkMoppBvTreeShape::querySphere(sphere, hits);

	if (filter)
	{
		filter_hits(hits);
	}

	if (stitch_virtual_poop_surfaces)
	{
		for (long hit_index = 0; hit_index < hits.getSize(); hit_index++)
		{
			long index_value;
			long sub_index_value;
			long identifier_value;

			values_from_shape_key(&index_value, &sub_index_value, &identifier_value, hits[hit_index]);

			if (identifier_value == c_environment_surface_shape::_identifier_key_poop)
			{
				structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, index_value, structure_instanced_geometry_instance);
				match_assert(THIS_FILE, 844, instanced_geometry_instance);
				structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
				match_assert(THIS_FILE, 846, instanced_geometry_definition);

				if (instanced_geometry_definition->bsp.surfaces.count <= k_sub_index_key_maximum_count)
				{
					s_collision_bsp_physics_definition const *bsp_physics = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp_physics, 0, s_collision_bsp_physics_definition);
					hkTransform instanced_geometry_transform;
					hkVector4 sphere_position(sphere.getPosition());

					hkTransform_from_matrix4x3(&instanced_geometry_transform, &instanced_geometry_instance->world_transform);
					sphere_position.setTransformedInversePos(instanced_geometry_transform, sphere_position);

					hits.removeAtAndCopy(hit_index);
					hit_index--;

					long first_instance_hit_index = hits.getSize();
					((hkMoppBvTreeShape const *)&bsp_physics->mopp_bv_tree_shape)->querySphere(hkSphere(sphere_position, sphere.getRadius()), hits);

					for (long instance_hit_index = first_instance_hit_index; instance_hit_index < hits.getSize(); instance_hit_index++)
					{
						hkShapeKey key = shape_key_from_values(index_value, hits[instance_hit_index], c_environment_surface_shape::_identifier_key_virtual_poop_surface);

						if (m_environment_surface_shape->is_key_alive(key))
						{
							hits[instance_hit_index] = key;
						}
						else
						{
							hits.removeAtAndCopy(instance_hit_index);
							instance_hit_index--;
						}
					}
				}
			}
		}
	}
}

void c_environment_mopp_bv_tree_shape::querySphere(hkSphere const &sphere, hkArray<hkShapeKey> &hits) const
{
	query_sphere(sphere, hits, true, true);
}

void c_environment_mopp_bv_tree_shape::queryObb(hkTransform const &bounding_volume_to_world, hkVector4 const &extent, hkReal tolerance, hkArray<hkShapeKey> &hits) const
{
	hkMoppBvTreeShape::queryObb(bounding_volume_to_world, extent, tolerance, hits);
	filter_hits(hits);

	for (long hit_index = 0; hit_index < hits.getSize(); hit_index++)
	{
		long index_value;
		long sub_index_value;
		long identifier_value;

		values_from_shape_key(&index_value, &sub_index_value, &identifier_value, hits[hit_index]);

		if (identifier_value == c_environment_surface_shape::_identifier_key_poop)
		{
			structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, index_value, structure_instanced_geometry_instance);
			match_assert(THIS_FILE, 914, instanced_geometry_instance);
			structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
			match_assert(THIS_FILE, 916, instanced_geometry_definition);

			if (instanced_geometry_definition->bsp.surfaces.count <= k_sub_index_key_maximum_count)
			{
				s_collision_bsp_physics_definition const *bsp_physics = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp_physics, 0, s_collision_bsp_physics_definition);
				hkTransform instanced_geometry_transform;
				hkTransform obb_transform;

				hkTransform_from_matrix4x3(&instanced_geometry_transform, &instanced_geometry_instance->world_transform);
				obb_transform.setMulInverseMul(instanced_geometry_transform, bounding_volume_to_world);

				hits.removeAtAndCopy(hit_index);
				hit_index--;

				long first_instance_hit_index = hits.getSize();
				((hkMoppBvTreeShape const *)&bsp_physics->mopp_bv_tree_shape)->queryObb(obb_transform, extent, tolerance, hits);

				for (long instance_hit_index = first_instance_hit_index; instance_hit_index < hits.getSize(); instance_hit_index++)
				{
					hkShapeKey key = shape_key_from_values(index_value, hits[instance_hit_index], c_environment_surface_shape::_identifier_key_virtual_poop_surface);

					if (m_environment_surface_shape->is_key_alive(key))
					{
						hits[instance_hit_index] = key;
					}
					else
					{
						hits.removeAtAndCopy(instance_hit_index);
						instance_hit_index--;
					}
				}
			}
		}
	}
}

void c_environment_mopp_bv_tree_shape::queryAabb(hkAabb const &aabb, hkArray<hkShapeKey> &hits) const
{
	hkMoppBvTreeShape::queryAabb(aabb, hits);
	filter_hits(hits);

	for (long hit_index = 0; hit_index < hits.getSize(); hit_index++)
	{
		long index_value;
		long sub_index_value;
		long identifier_value;

		values_from_shape_key(&index_value, &sub_index_value, &identifier_value, hits[hit_index]);

		if (identifier_value == c_environment_surface_shape::_identifier_key_poop)
		{
			structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, index_value, structure_instanced_geometry_instance);
			match_assert(THIS_FILE, 972, instanced_geometry_instance);
			structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
			match_assert(THIS_FILE, 974, instanced_geometry_definition);

			if (instanced_geometry_definition->bsp.surfaces.count <= k_sub_index_key_maximum_count)
			{
				s_collision_bsp_physics_definition const *bsp_physics = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp_physics, 0, s_collision_bsp_physics_definition);
				hkTransform instanced_geometry_transform;
				hkTransform aabb_transform;
				hkTransform obb_transform;
				hkVector4 extent;
				hkVector4 half_extent;

				hkTransform_from_matrix4x3(&instanced_geometry_transform, &instanced_geometry_instance->world_transform);
				extent.setSub4(aabb.m_max, aabb.m_min);
				half_extent.setMul4(0.5f, extent);
				aabb_transform.setIdentity();
				aabb_transform.getTranslation().setAdd4(aabb.m_min, half_extent);
				obb_transform.setMulInverseMul(instanced_geometry_transform, aabb_transform);

				hits.removeAtAndCopy(hit_index);
				hit_index--;

				long first_instance_hit_index = hits.getSize();
				((hkMoppBvTreeShape const *)&bsp_physics->mopp_bv_tree_shape)->queryObb(obb_transform, half_extent, 0.0001f, hits);

				for (long instance_hit_index = first_instance_hit_index; instance_hit_index < hits.getSize(); instance_hit_index++)
				{
					hkShapeKey key = shape_key_from_values(index_value, hits[instance_hit_index], c_environment_surface_shape::_identifier_key_virtual_poop_surface);

					if (m_environment_surface_shape->is_key_alive(key))
					{
						hits[instance_hit_index] = key;
					}
					else
					{
						hits.removeAtAndCopy(instance_hit_index);
						instance_hit_index--;
					}
				}
			}
		}
	}
}

void c_environment_mopp_bv_tree_shape::filter_hits(hkArray<hkShapeKey> &hits) const
{
	match_assert(THIS_FILE, 1024, m_environment_surface_shape!=NULL);

	for (long hit_index = 0; hit_index < hits.getSize(); hit_index++)
	{
		if (!m_environment_surface_shape->is_key_alive(hits[hit_index]))
		{
			hits.removeAtAndCopy(hit_index);
			hit_index--;
		}
	}
}

c_environment_surface_shape::c_environment_surface_shape() :
	hkShapeCollection()
{
	match_assert(THIS_FILE, 1041, c_environment_surface_shape::get_environement_surface_shape_singleton()==NULL);
	g_environment_surface_shape = this;

	collision_bsp const *bsp = global_collision_bsp_get();
	real_rectangle3d b = *global_null_rectangle3d;

	for (long vertex_index = 0; vertex_index < bsp->vertices.count; vertex_index++)
	{
		real_rectangle3d_enclose_point(&b, &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, vertex_index, collision_vertex)->point);
	}

	m_center.set((b.x0 + b.x1) * 0.5f, (b.y0 + b.y1) * 0.5f, (b.z0 + b.z1) * 0.5f, 0.0f);
	m_half_extent.set((b.x1 - b.x0) * 0.5f, (b.y1 - b.y0) * 0.5f, (b.z1 - b.z0) * 0.5f, 0.0f);

#ifdef TAG_BUILD
	struct scenario const *scenario = global_scenario_get();

	match_assert(THIS_FILE, 1069, g_havok_shape_globals!=NULL);

	m_scenery_shape_count = 0;
	m_building_mopp_code = false;

	for (long scenario_scenery_index = 0; scenario_scenery_index < scenario->scenery.count; scenario_scenery_index++)
	{
		s_scenario_scenery *scenario_scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1076, scenario)->scenery, scenario_scenery_index, s_scenario_scenery);

		long havok_mopp_index = scenario_scenery->scenery.havok_mopp_index - 1;

		if (havok_mopp_index != NONE)
		{
			long scenery_index = get_object_array_index(havok_mopp_index);

			match_assert(THIS_FILE, 1083, scenery_index==NONE || scenery_index==scenario_scenery->object.object_identifier.find_object_index());

			if (scenery_index != NONE)
			{
				m_scenery_shape_count += get_shapes_in_mopp_count_for_scenery_index(scenery_index);
			}
		}
	}

	m_poop_shape_count = 0;

	for (long instance_index = 0; instance_index < global_structure_bsp_get()->instanced_geometry_instances.count; instance_index++)
	{
		structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance);
		structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);

		if (instanced_geometry_definition->bsp.surfaces.count > 0)
		{
			m_poop_shape_count++;
		}
	}
#endif
}

c_environment_surface_shape::~c_environment_surface_shape()
{
	match_assert(THIS_FILE, 1113, g_havok_shape_globals!=NULL);
	match_assert(THIS_FILE, 1114, c_environment_surface_shape::get_environement_surface_shape_singleton()==this);

	g_environment_surface_shape = NULL;
}

c_environment_surface_shape *c_environment_surface_shape::get_environement_surface_shape_singleton()
{
	return g_environment_surface_shape;
}

void c_environment_surface_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkAabbUtil::calcAabb(local_to_world, m_half_extent, m_center, tolerance, out);
}

hkShape const *c_environment_surface_shape::get_child_object_shape(hkShapeKey key, AllocBuffer &buffer) const
{
	hkShape const *child_shape = NULL;
	long index_key;
	long sub_index_key;
	long identifier_key;
	long region_index;
	long permutation_index;

	values_from_shape_key(&index_key, &sub_index_key, &identifier_key, key);
	decode_scenery_shape_sub_index(sub_index_key, &region_index, &permutation_index);

	long object_index = get_object_array_index(index_key);
	object_datum *object = object_get(object_index);
	object_definition const *object_defintion = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 1157, object_defintion);
	s_model_definition const *model = model_definition_get(object_defintion->object.model.index);
	s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);
	s_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);

	if (identifier_key == _identifier_key_collision_model)
	{
		match_assert(THIS_FILE, 1164, object_header_get(object_index)->cluster_index!=NONE);
		match_assert(THIS_FILE, 1165, scenery_is_fixed_rigid_body(object_index));

		collision_model_definition const *collision_model = (collision_model_definition const *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model->collision_model.index);
		collision_model_region const *collision_region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region->collision_region_index, collision_model_region);
		collision_model_permutation const *collision_permutation = TAG_BLOCK_GET_ELEMENT(&collision_region->permutations, permutation->collision_permutation_index, collision_model_permutation);
		s_collision_bsp_physics_definition const *bsp_physics = TAG_BLOCK_GET_ELEMENT(&collision_permutation->bsp_physics, 0, s_collision_bsp_physics_definition);
		hkShape const *sub_shape = &bsp_physics->convex_welder_shape;
		hkTransformShape *transform_shape = new (buffer) hkTransformShape(sub_shape);

		match_assert(THIS_FILE, 1176, sub_shape->getReferenceCount() > 1);
		sub_shape->removeReference();

		hkTransform transform;
		real_matrix4x3 const *node_matrix = object_get_node_matrix(object_index, 0);

		hkTransform_from_matrix4x3(&transform, node_matrix);
		transform_shape->setTransform(transform);
		transform_shape->setUserData(key);

		child_shape = transform_shape;
	}
	else
	{
		match_assert(THIS_FILE, 1190, identifier_key == _identifier_key_physics_model);

		s_physics_model_instance instance;
		bool result = false;

		result = physics_model_instance_new(&instance, object_index);

		match_assert(THIS_FILE, 1198, result);

		s_physics_model_region const *physics_region = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->regions, region->physics_region_index, s_physics_model_region);
		s_physics_model_permutation const *physics_permutation = TAG_BLOCK_GET_ELEMENT(&physics_region->permutations, permutation->physics_permutation_index, s_physics_model_permutation);
		short rigid_body_index = *TAG_BLOCK_GET_ELEMENT(&physics_permutation->rigid_body_indices, 0, short);

		match_assert(THIS_FILE, 1204, object_header_get(object_index)->cluster_index!=NONE);
		match_assert(THIS_FILE, 1205, scenery_is_fixed_rigid_body(object_index));

		s_physics_model_rigid_body const *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
		hkTransformShape *transform_shape = new (buffer) hkTransformShape(rigid_body->shape);

		match_assert(THIS_FILE, 1211, rigid_body->shape->getReferenceCount() > 1);
		rigid_body->shape->removeReference();

		hkTransform transform;

		hkTransform_from_matrix4x3(&transform, instance.get_node_matrix(rigid_body->node_index));
		transform_shape->setTransform(transform);
		transform_shape->setUserData(key);

		child_shape = transform_shape;
	}

	return child_shape;
}

inline long c_environment_surface_shape::get_object_array_count()
{
	long scenario_scenery_datum_element_size;
	tag_block *scenario_scenery_datums = scenario_get_object_type_scenario_datums(global_scenario_get(), _object_type_scenery, &scenario_scenery_datum_element_size);

	match_assert(THIS_FILE, 1231, _tmpl_IN_RANGE<long>(scenario_scenery_datums->count, 0, static_cast<long>(NUMBEROF(g_havok_shape_globals->object_indexes_in_mopp))));

	return scenario_scenery_datums->count;
}

long c_environment_surface_shape::get_object_array_index(long array_index)
{
	match_assert(THIS_FILE, 1239, _tmpl_IN_RANGE<long>(array_index, 0, static_cast<long>(NUMBEROF(g_havok_shape_globals->object_indexes_in_mopp))));

	return g_havok_shape_globals->object_indexes_in_mopp[array_index];
}

inline void c_environment_surface_shape::set_object_array_index(long array_index, long object_index)
{
	match_assert(THIS_FILE, 1248, _tmpl_IN_RANGE<long>(array_index, 0, static_cast<long>(NUMBEROF(g_havok_shape_globals->object_indexes_in_mopp))));

	g_havok_shape_globals->object_indexes_in_mopp[array_index] = object_index;
}

bool c_environment_surface_shape::is_key_alive(hkShapeKey key) const
{
	long index_key;
	long sub_index_key;
	long identifier_key;
	bool alive = true;

	values_from_shape_key(&index_key, &sub_index_key, &identifier_key, key);

	switch (identifier_key)
	{
	case _identifier_key_virtual_poop_surface:
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();
		structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, index_key, structure_instanced_geometry_instance);
		match_assert(THIS_FILE, 1271, instanced_geometry_instance);
		structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
		collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp.surfaces, sub_index_key, collision_surface);

		if (!NOT_BUILDING_MOPP_CODE())
		{
			break;
		}

		if (TEST_BIT(surface->flags, _collision_surface_breakable_bit))
		{
			if (!breakable_surface_extant(index_key, surface->breakable_surface_index))
			{
				alive = false;
			}
		}
	}
	break;
	case _identifier_key_poop:
		break;
	case _identifier_key_surface:
	{
		collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&global_collision_bsp_get()->surfaces, index_key, collision_surface);

		if (!NOT_BUILDING_MOPP_CODE())
		{
			break;
		}
		match_assert(THIS_FILE, 1296, surface);

		if (TEST_BIT(surface->flags, _collision_surface_breakable_bit))
		{
			if (!breakable_surface_extant(NONE, surface->breakable_surface_index))
			{
				alive = false;
			}
		}
	}
	break;
	case _identifier_key_physics_model:
	case _identifier_key_collision_model:
	{
		long object_index = get_object_array_index(index_key);

#ifdef DEBUG
		match_assert(THIS_FILE, 1310, !g_scenery_placements_dirty||game_in_editor());

		if (g_scenery_placements_dirty)
		{
			alive = false;
			break;
		}
#endif

		if (object_index == NONE || TEST_BIT(object_header_get(object_index)->flags, _object_header_being_deleted_bit))
		{
			alive = false;
		}
		else if (NOT_BUILDING_MOPP_CODE())
		{
			long region_count;
			char *region_permutation_indices;
			long region_index;
			long permutation_index;

			match_assert(THIS_FILE, 1331, index_key==scenery_get_mopp_index(object_index));

			decode_scenery_shape_sub_index(sub_index_key, &region_index, &permutation_index);
			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

			match_assert(THIS_FILE, 1342, IN_RANGE(region_index, 0, region_count-1));

			if (region_permutation_indices[region_index] != permutation_index)
			{
				alive = false;
			}
		}
	}
	break;
	default:
		match_unreachable(THIS_FILE, 1354);
		break;
	}

	return alive;
}

void c_environment_surface_shape::notify_mopp_object_deleted(long object_index, long havok_mopp_index)
{
	set_object_array_index(havok_mopp_index, NONE);
}

void c_environment_surface_shape::notify_mopp_object_created(long object_index, long havok_mopp_index)
{
	set_object_array_index(havok_mopp_index, object_index);
}

#ifdef TAG_BUILD
void c_environment_surface_shape::begin_building_mopp_code()
{
	match_assert(THIS_FILE, 1382, !m_building_mopp_code);

	m_building_mopp_code = true;
}

void c_environment_surface_shape::end_building_mopp_code()
{
	match_assert(THIS_FILE, 1390, m_building_mopp_code);

	m_building_mopp_code = false;
}

void c_environment_surface_shape::verify_child_shapes()
{
	long child_shape_count = getNumChildShapes();
	long current_child_shape_count = 0;

	for (hkShapeKey key = getFirstKey(); key != HK_INVALID_SHAPE_KEY; key = getNextKey(key))
	{
		AllocBuffer buffer;
		hkShape const *shape = getChildShape(key, buffer);
		hkTransform identity_transform;
		real_rectangle3d rectangle;
		hkAabb aabb;

		identity_transform.setIdentity();
		shape->getAabb(identity_transform, 0.0f, aabb);
		real_rectangle3d_from_hkAabb(&rectangle, &aabb);
		real dimension_sum = 0.0f;

		if (is_havok_convex_shape(shape))
		{
			hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(shape);
			hkVector4 first_vertex;
			real_vector3d halo_first_vertex;

			convex_shape->getFirstVertex(first_vertex);
			real_vector3d_from_hkVector4(&halo_first_vertex, &first_vertex);
		}

		for (long dimension = 0; dimension < 3; dimension++)
		{
			match_assert_valid_real(THIS_FILE, 1428, rectangle.m[dimension][0]);
			match_assert_valid_real(THIS_FILE, 1429, rectangle.m[dimension][1]);
			match_assert(THIS_FILE, 1430, rectangle.m[dimension][1]>=rectangle.m[dimension][0]);

			dimension_sum += rectangle.m[dimension][1] - rectangle.m[dimension][0];
		}

		match_assert(THIS_FILE, 1435, dimension_sum>=_valid_real_epsilon);

		switch (shape->getType())
		{
		case HK_SHAPE_COLLISION_SURFACE:
		{
			c_collision_surface_shape const *surface_shape = static_cast<c_collision_surface_shape const *>(shape);

			for (long vertex_index = 0; vertex_index < surface_shape->get_vertex_count(); vertex_index++)
			{
				real_vector3d vertex;

				real_vector3d_from_hkVector4(&vertex, surface_shape->get_vertex(vertex_index));
			}
		}
		break;
		case HK_SHAPE_USER3:
			break;
		default:
		{
			real radius = calculate_havok_shape_bounding_sphere_radius(shape);

			match_assert_valid_real(THIS_FILE, 1461, radius);
			match_assert(THIS_FILE, 1462, radius>=_valid_real_epsilon);
		}
		break;
		}

		match_assert(THIS_FILE, 1467, current_child_shape_count<child_shape_count);
		current_child_shape_count++;
	}

	match_assert(THIS_FILE, 1471, current_child_shape_count==child_shape_count);
}
#endif

int c_environment_surface_shape::getNumChildShapes() const
{
#ifdef TAG_BUILD
	return get_bsp_surface_count(global_collision_bsp_get()) + m_poop_shape_count + m_scenery_shape_count;
#else
	match_unreachable(THIS_FILE, 1517);

	return 0;
#endif
}

hkShapeKey c_environment_surface_shape::getFirstKey() const
{
	hkShapeKey key = HK_INVALID_SHAPE_KEY;

#ifdef TAG_BUILD
	if (get_bsp_surface_count(global_collision_bsp_get()) > 0)
	{
		key = shape_key_from_values(0, 0, _identifier_key_surface);
	}
	else if (m_poop_shape_count > 0)
	{
		for (long instance_index = 0; instance_index < global_structure_bsp_get()->instanced_geometry_instances.count; instance_index++)
		{
			structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance);
			structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);

			if (instanced_geometry_definition->bsp.surfaces.count > 0)
			{
				key = shape_key_from_values(instance_index, 0, _identifier_key_poop);
				break;
			}
		}

		match_assert(THIS_FILE, 1548, key!=HK_INVALID_SHAPE_KEY);
	}
	else if (get_object_array_count() > 0)
	{
		long index_value = get_next_valid_scenery_index(NONE);

		if (index_value != NONE)
		{
			match_assert(THIS_FILE, 1556, get_object_array_index(index_value)!=NONE);

			/* an original bug: the key has index 0 instead of index_value */
			key = shape_key_from_values(0, 0, scenery_has_physics_model(get_object_array_index(index_value)) ? _identifier_key_physics_model : _identifier_key_collision_model);
		}
	}
#else
	match_unreachable(THIS_FILE, 1561);
#endif

	return key;
}

inline long c_environment_surface_shape::get_next_valid_scenery_sub_index(long object_index, long sub_index)
{
	long next_sub_index = NONE;
	long region_index;
	long permutation_index;

	if (sub_index == NONE)
	{
		region_index = 0;
		permutation_index = NONE;
	}
	else
	{
		decode_scenery_shape_sub_index(sub_index, &region_index, &permutation_index);
	}

	if (scenery_has_physics_model(object_index))
	{
		s_physics_model_instance instance;
		bool result = false;

		result = physics_model_instance_new(&instance, object_index);

		match_assert(THIS_FILE, 1592, result);

		for (; next_sub_index == NONE && region_index < instance.model->runtime_regions.count; region_index++)
		{
			s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&instance.model->runtime_regions, region_index, s_model_region);

			if (region->physics_region_index != NONE)
			{
				for (permutation_index++; next_sub_index == NONE && permutation_index < region->permutations.count; permutation_index++)
				{
					s_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);

					if (permutation->physics_permutation_index != NONE)
					{
						s_physics_model_region const *physics_region = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->regions, region->physics_region_index, s_physics_model_region);
						s_physics_model_permutation const *physics_model_permutation = TAG_BLOCK_GET_ELEMENT(&physics_region->permutations, permutation->physics_permutation_index, s_physics_model_permutation);

						if (physics_model_permutation->rigid_body_indices.count > 0)
						{
							short rigid_body_index = *TAG_BLOCK_GET_ELEMENT(&physics_model_permutation->rigid_body_indices, 0, short);
							s_physics_model_rigid_body const *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

							if (rigid_body->rigid_body_size > _rigid_body_size_tiny)
							{
								next_sub_index = encode_scenery_shape_sub_index(region_index, permutation_index);
							}
						}
					}
				}
			}

			permutation_index = NONE;
		}
	}
	else
	{
		scenery_datum *scenery = scenery_get(object_index);
		object_definition const *scenery_definition = (object_definition const *)tag_get(SCENERY_DEFINITION_TAG, scenery->definition_index);
		s_model_definition const *model = model_definition_get(scenery_definition->object.model.index);

		for (; next_sub_index == NONE && region_index < model->runtime_regions.count; region_index++)
		{
			s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);

			if (region->collision_region_index != NONE)
			{
				for (permutation_index++; next_sub_index == NONE && permutation_index < region->permutations.count; permutation_index++)
				{
					s_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);

					if (permutation->collision_permutation_index != NONE)
					{
						next_sub_index = encode_scenery_shape_sub_index(region_index, permutation_index);
						break;
					}
				}
			}

			permutation_index = NONE;
		}
	}

	return next_sub_index;
}

hkShapeKey c_environment_surface_shape::getNextKey(hkShapeKey old_key) const
{
	hkShapeKey key = HK_INVALID_SHAPE_KEY;
	long surface_count = get_bsp_surface_count(global_collision_bsp_get());
	long index_key;
	long sub_index_key;
	long identifier_key;
	bool found = false;

	values_from_shape_key(&index_key, &sub_index_key, &identifier_key, old_key);

	if (identifier_key == _identifier_key_surface)
	{
		match_assert(THIS_FILE, 1672, index_key<surface_count);

		if (index_key < surface_count - 1)
		{
			key = shape_key_from_values(index_key + 1, 0, _identifier_key_surface);
			match_assert(THIS_FILE, 1677, key!=HK_INVALID_SHAPE_KEY);
			found = true;
		}

		if (!found)
		{
			identifier_key++;
			index_key = NONE;
			sub_index_key = NONE;
		}
	}

	if (identifier_key == _identifier_key_poop)
	{
		match_assert(THIS_FILE, 1691, index_key<global_structure_bsp_get()->instanced_geometry_instances.count);

		if (global_structure_bsp_get()->instanced_geometry_instances.count > 0)
		{
			while (index_key < global_structure_bsp_get()->instanced_geometry_instances.count - 1)
			{
				structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, index_key + 1, structure_instanced_geometry_instance);
				structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
				match_assert(THIS_FILE, 1699, instanced_geometry_definition);

				if (instanced_geometry_definition->bsp.surfaces.count > 0)
				{
					key = shape_key_from_values(index_key + 1, 0, _identifier_key_poop);
					match_assert(THIS_FILE, 1704, key!=HK_INVALID_SHAPE_KEY);
					found = true;
					break;
				}

				index_key++;
			}
		}

		if (!found)
		{
			identifier_key++;
			index_key = NONE;
			sub_index_key = NONE;
		}
	}

	if (!found)
	{
		match_assert(THIS_FILE, 1724, index_key < get_object_array_count());

		bool found_sub_index = false;

		if (index_key != NONE && get_object_array_index(index_key) != NONE)
		{
			long object_index = get_object_array_index(index_key);

			sub_index_key = get_next_valid_scenery_sub_index(object_index, sub_index_key);
			if (sub_index_key != NONE)
			{
				key = shape_key_from_values(index_key, sub_index_key, scenery_has_physics_model(object_index) ? _identifier_key_physics_model : _identifier_key_collision_model);
				match_assert(THIS_FILE, 1738, key != HK_INVALID_SHAPE_KEY);
				found_sub_index = true;
			}
		}

		if (!found_sub_index)
		{
			long next_index_key = get_next_valid_scenery_index(index_key);

			if (next_index_key != NONE)
			{
				long object_index = get_object_array_index(next_index_key);

				sub_index_key = get_next_valid_scenery_sub_index(object_index, NONE);
				match_assert(THIS_FILE, 1753, sub_index_key!=NONE);

				key = shape_key_from_values(next_index_key, sub_index_key, scenery_has_physics_model(object_index) ? _identifier_key_physics_model : _identifier_key_collision_model);
				match_assert(THIS_FILE, 1756, key != HK_INVALID_SHAPE_KEY);
			}
		}
	}

	return key;
}

inline long c_environment_surface_shape::get_shapes_in_mopp_count_for_scenery_index(long object_index)
{
	long shape_count = 0;

	if (scenery_is_fixed_rigid_body(object_index))
	{
		scenery_datum *scenery = scenery_get(object_index);
		object_definition const *scenery_definition = (object_definition const *)tag_get(SCENERY_DEFINITION_TAG, scenery->definition_index);
		s_model_definition const *model = model_definition_get(scenery_definition->object.model.index);

		if (model->runtime_regions.count > 0)
		{
			for (long sub_index = get_next_valid_scenery_sub_index(object_index, NONE); sub_index != NONE; sub_index = get_next_valid_scenery_sub_index(object_index, sub_index))
			{
				shape_count++;
			}
		}
	}

	return shape_count;
}

inline long c_environment_surface_shape::get_next_valid_scenery_index(long index)
{
	index++;

	match_assert(THIS_FILE, 1769, index>=0);

	if (index < get_object_array_count())
	{
		while ((get_object_array_index(index) == NONE || get_shapes_in_mopp_count_for_scenery_index(get_object_array_index(index)) == 0 || object_header_get(get_object_array_index(index))->cluster_index == NONE) &&
			index + 1 < get_object_array_count())
		{
			index++;
		}
	}

	if (index >= get_object_array_count() || get_object_array_index(index) == NONE || get_shapes_in_mopp_count_for_scenery_index(get_object_array_index(index)) == 0 || object_header_get(get_object_array_index(index))->cluster_index == NONE)
	{
		index = NONE;
	}

	return index;
}

hkShape const *c_environment_surface_shape::getChildShape(hkShapeKey key, AllocBuffer &buffer) const
{
	hkShape const *shape = NULL;

	if (is_key_alive(key))
	{
		long index_key;
		long sub_index_key;
		long identifier_key;

		values_from_shape_key(&index_key, &sub_index_key, &identifier_key, key);

		if (identifier_key == _identifier_key_surface)
		{
			match_assert(THIS_FILE, 1833, sizeof(c_collision_surface_shape)<=HK_GET_SHAPE_BUFFER_SIZE);

			collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&global_collision_bsp_get()->surfaces, index_key, collision_surface);
			match_assert(THIS_FILE, 1837, surface);

#ifdef TAG_BUILD
			match_assert(THIS_FILE, 1841, m_building_mopp_code || !TEST_BIT(surface->flags, _collision_surface_breakable_bit) || breakable_surface_extant(NONE, surface->breakable_surface_index));
#else
			match_assert(THIS_FILE, 1843, !TEST_BIT(surface->flags, _collision_surface_breakable_bit) || breakable_surface_extant(NONE, surface->breakable_surface_index));
#endif

			shape = new (buffer) c_collision_surface_shape(global_collision_bsp_get(), true, NONE, index_key, NULL, key);
		}
		else if (identifier_key == _identifier_key_poop)
		{
			structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, index_key, structure_instanced_geometry_instance);
			match_assert(THIS_FILE, 1851, instanced_geometry_instance);
			structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
			s_collision_bsp_physics_definition const *collision_bsp_physics_definition = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp_physics, 0, s_collision_bsp_physics_definition);
			hkShape const *sub_shape = &collision_bsp_physics_definition->convex_welder_shape;
			hkTransformShape *transform_shape = new (buffer) hkTransformShape(sub_shape);

			match_assert(THIS_FILE, 1857, sub_shape->getReferenceCount()>1);
			sub_shape->removeReference();

			hkTransform_from_matrix4x3(&transform_shape->getTransform(), &instanced_geometry_instance->world_transform);
			shape = transform_shape;
		}
		else if (identifier_key == _identifier_key_virtual_poop_surface)
		{
			structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, index_key, structure_instanced_geometry_instance);
			structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
			c_collision_geometry_shape const *geometry_shape_collection = &TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp_physics, 0, s_collision_bsp_physics_definition)->collision_geometry_shape;

			shape = geometry_shape_collection->get_child_shape(sub_index_key, buffer, &instanced_geometry_instance->world_transform, key);
		}
		else
		{
			match_assert(THIS_FILE, 1875, identifier_key==_identifier_key_physics_model || identifier_key==_identifier_key_collision_model);

			shape = get_child_object_shape(key, buffer);
		}
	}
	else
	{
		class c_null_shape :
			public hkShape
		{
		public:
			/* for the asserts of the allocator */
#line 1885 "..\\physics\\havok_shapes.cpp"
			HK_DECLARE_NONVIRTUAL_CLASS_ALLOCATOR(HK_MEMORY_CLASS_CDINFO, c_null_shape);

			virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
			{
			}

			virtual hkReal getMaximumProjection(hkVector4 const &direction) const
			{
				return 0.0f;
			}

			virtual hkShapeType getType() const
			{
				return HK_SHAPE_USER3;
			}

			virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const
			{
				return false;
			}

			virtual void castRay(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const
			{
			}

			virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const
			{
			}
		};

		shape = new (buffer) c_null_shape();
	}

	match_assert(THIS_FILE, 1899, shape!=NULL);

	return shape;
}
