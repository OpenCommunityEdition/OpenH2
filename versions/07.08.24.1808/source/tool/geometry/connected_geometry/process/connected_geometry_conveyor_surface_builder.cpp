/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_conveyor_surface_builder.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\process\\connected_geometry_conveyor_surface_builder.cpp"

/* ---------- code */

connected_conveyor_surface_builder::connected_conveyor_surface_builder(connected_geometry *geometry)
{
	this->geometry = geometry;
	match_vassert(THIS_FILE, 20, this->geometry, "geometry");
}

/* A conveyor moves along the axes of its texture: every direction of them gets a material of its own. */
bool connected_conveyor_surface_builder::build(void)
{
	bool success = true;

	match_assert(THIS_FILE, 30, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_geometry_bit));
	match_assert(THIS_FILE, 31, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_planes_bit));
	match_assert(THIS_FILE, 32, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_conveyor_surfaces_bit));

	if (geometry->triangles.count > 0)
	{
		array_template<array_template<long> > conveyor_material_map;

		conveyor_material_map.resize(geometry->materials.count);
		for (long triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
		{
			connected_triangle *triangle = geometry->triangles.get_element(triangle_index);

			if (TEST_FLAG(geometry->materials.get_element(triangle->material_index)->flags, _connected_material_collision_conveyor_bit))
			{
				long new_material_index = NONE;
				real_vector3d u;
				real_vector3d v;
				connected_vertex *vertex0 = geometry->vertices.get_element(triangle->vertex_indices[0]);
				connected_vertex *vertex1 = geometry->vertices.get_element(triangle->vertex_indices[1]);
				connected_vertex *vertex2 = geometry->vertices.get_element(triangle->vertex_indices[2]);
				connected_point *point0 = geometry->points.get_element(vertex0->point_index);
				connected_point *point1 = geometry->points.get_element(vertex1->point_index);
				connected_point *point2 = geometry->points.get_element(vertex2->point_index);
				real_vector2d e0_2d;
				real_vector2d e1_2d;
				real_vector3d e0_3d;
				real_vector3d e1_3d;
				real determinant;

				vector_from_points2d(&vertex0->texcoords[0], &vertex1->texcoords[0], &e0_2d);
				vector_from_points2d(&vertex0->texcoords[0], &vertex2->texcoords[0], &e1_2d);
				vector_from_points3d(&point0->position, &point1->position, &e0_3d);
				vector_from_points3d(&point0->position, &point2->position, &e1_3d);
				determinant = cross_product2d(&e0_2d, &e1_2d);
				if (!realcmp(determinant, 0.0f))
				{
					real scale = 1.0f / determinant;

					u.i = (e1_2d.j * e0_3d.i - e0_2d.j * e1_3d.i) * scale;
					v.i = (e0_2d.i * e1_3d.i - e1_2d.i * e0_3d.i) * scale;
					u.j = (e1_2d.j * e0_3d.j - e0_2d.j * e1_3d.j) * scale;
					v.j = (e0_2d.i * e1_3d.j - e1_2d.i * e0_3d.j) * scale;
					u.k = (e1_2d.j * e0_3d.k - e0_2d.j * e1_3d.k) * scale;
					v.k = (e0_2d.i * e1_3d.k - e1_2d.i * e0_3d.k) * scale;
				}
				else
				{
					error(_error_silent, c_string_resource(3512).c_str(), c_string_converter(geometry->materials.get_element(triangle->material_index)->name).get_wide());
					u = *global_zero_vector3d;
					v = *global_zero_vector3d;
				}

				array_template<long> *indices = conveyor_material_map.get_element(triangle->material_index);
				for (long index = 0; index < indices->count; index++)
				{
					long material_index = indices->element(index);
					connected_material *material = geometry->materials.get_element(material_index);

					if (_realcmp(material->conveyor_u.i, u.i, k_valid_real_epsilon) &&
						_realcmp(material->conveyor_u.j, u.j, k_valid_real_epsilon) &&
						_realcmp(material->conveyor_u.k, u.k, k_valid_real_epsilon) &&
						_realcmp(material->conveyor_v.i, v.i, k_valid_real_epsilon) &&
						_realcmp(material->conveyor_v.j, v.j, k_valid_real_epsilon) &&
						_realcmp(material->conveyor_v.k, v.k, k_valid_real_epsilon))
					{
						new_material_index = material_index;
						break;
					}
				}

				if (new_material_index == NONE)
				{
					connected_material *new_material;
					connected_material *material;

					new_material_index = geometry->materials.new_element_index();
					new_material = geometry->materials.get_element(new_material_index);
					material = geometry->materials.get_element(triangle->material_index);
					geometry->copy_material_data(new_material, material);
					new_material->breakable_surface_index = material->breakable_surface_index;
					new_material->conveyor_u = u;
					new_material->conveyor_v = v;
					indices->new_element() = new_material_index;
				}
				triangle->material_index = new_material_index;
			}
		}

		progress_new(c_string_resource(0x1416).c_str());
		for (long vertex_index = 0; vertex_index < geometry->vertices.count; vertex_index++)
		{
			connected_vertex *vertex = geometry->vertices.get_element(vertex_index);

			progress_update(vertex_index, geometry->vertices.count);
			vertex->material_index = geometry->compute_vertex_material_index(vertex_index);
		}
		progress_done();
	}

	SET_FLAG(geometry->status_flags, _connected_geometry_status_built_conveyor_surfaces_bit, true);

	return success;
}
