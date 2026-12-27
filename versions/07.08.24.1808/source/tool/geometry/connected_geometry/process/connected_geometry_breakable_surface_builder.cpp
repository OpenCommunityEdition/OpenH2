/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_breakable_surface_builder.h"
#include "tool/geometry/connected_geometry/utilities/connected_geometry_segment_finder.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\process\\connected_geometry_breakable_surface_builder.cpp"

/* ---------- code */

connected_breakable_surface_builder::connected_breakable_surface_builder(connected_geometry *geometry, error_report_state *error_state)
{
	match_assert(THIS_FILE, 17, geometry);
	this->geometry = geometry;
	this->error_state = error_state;
	verbose = TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_verbose_bit);
}

connected_breakable_surface_builder::~connected_breakable_surface_builder(void)
{
}

/* Every breakable surface gets a material of its own. */
bool connected_breakable_surface_builder::build(void)
{
	bool success = true;

	begin();

	if (geometry->triangles.count > 0)
	{
		connected_segment_finder segment_finder;

		segment_finder.setup(geometry);
		segment_finder.find_connected_segments(FLAG(_connected_segment_finder_separate_materials_bit), NONE, NONE, _connected_material_type_normal, FLAG(_connected_material_collision_breakable_bit), "breakable surfaces", NULL, NULL);
		if (segment_finder.segment_count > 0)
		{
			{
				array_template<long> breakable_surface_material_indices;
				long breakable_surface_count = segment_finder.segment_count;

				progress_new(c_string_resource(0x12ef).c_str());
				breakable_surface_material_indices.resize_fill(breakable_surface_count, NONE);
				for (long triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
				{
					long breakable_surface_index = segment_finder.triangle_segment_indices.element(triangle_index);

					progress_update(triangle_index, geometry->triangles.count);
					if (breakable_surface_index != NONE)
					{
						connected_triangle *triangle = geometry->triangles.get_element(triangle_index);
						long new_material_index = breakable_surface_material_indices.element(breakable_surface_index);

						if (new_material_index == NONE)
						{
							connected_material *new_material;

							if (geometry->materials.get_element(triangle->material_index)->breakable_surface_index == NONE)
							{
								new_material_index = triangle->material_index;
								new_material = geometry->materials.get_element(triangle->material_index);
							}
							else
							{
								new_material_index = geometry->materials.new_element_index();
								new_material = geometry->materials.get_element(new_material_index);
								geometry->copy_material_data(new_material, geometry->materials.get_element(triangle->material_index));
							}

							match_assert(THIS_FILE, 103, new_material_index!=NONE);
							new_material->breakable_surface_index = breakable_surface_index;
							breakable_surface_material_indices.element(breakable_surface_index) = new_material_index;
						}

						triangle->material_index = new_material_index;
					}
				}
				geometry->breakable_surface_count = breakable_surface_count;
				progress_done();
			}

			progress_new(c_string_resource(0x12f0).c_str());
			for (long vertex_index = 0; vertex_index < geometry->vertices.count; vertex_index++)
			{
				connected_vertex *vertex = geometry->vertices.get_element(vertex_index);

				progress_update(vertex_index, geometry->vertices.count);
				vertex->material_index = geometry->compute_vertex_material_index(vertex_index);
			}
			progress_done();
		}
	}

	end();

	return success;
}

void connected_breakable_surface_builder::begin(void)
{
	match_assert(THIS_FILE, 148, geometry);
	match_assert(THIS_FILE, 150, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_geometry_bit));
	match_assert(THIS_FILE, 152, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_breakable_surfaces_bit));

	csmemset(&diagnostics, 0, sizeof(diagnostics));
}

void connected_breakable_surface_builder::end(void)
{
	match_assert(THIS_FILE, 162, geometry);

	SET_FLAG(geometry->status_flags, _connected_geometry_status_built_breakable_surfaces_bit, true);

	if (verbose)
	{
		print_diagnostics();
	}
}

void connected_breakable_surface_builder::print_diagnostics(void)
{
	match_assert(THIS_FILE, 176, geometry);
	match_assert(THIS_FILE, 177, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_breakable_surfaces_bit));
}
