/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_seam_sealer_remover.h"
#include "tool/geometry/connected_geometry/utilities/connected_geometry_segment_finder.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\process\\connected_geometry_seam_sealer_remover.cpp"

/* ---------- code */

connected_seam_sealer_remover::connected_seam_sealer_remover(connected_geometry *geometry, error_report_state *error_state)
{
	match_assert(THIS_FILE, 17, geometry);
	this->geometry = geometry;
	this->error_state = error_state;
	verbose = TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_verbose_bit);
}

connected_seam_sealer_remover::~connected_seam_sealer_remover(void)
{
}

/* A seam sealer is a closed volume. One that has a side without a neighbor in the same volume is only a loose sheet, which stays. */
bool connected_seam_sealer_remover::remove(void)
{
	bool success = true;

	begin();

	if (geometry->triangles.count > 0)
	{
		connected_segment_finder segment_finder;

		segment_finder.setup(geometry);
		segment_finder.find_connected_segments(0, NONE, NONE, _connected_material_type_seamsealer, 0, "seam sealer", NULL, NULL);
		if (segment_finder.segment_count > 0)
		{
			long seam_sealer_count = segment_finder.segment_count;
			long open_seam_sealer_count = 0;
			array_template<unsigned long> seam_sealer_keep_flags;
			long triangle_index;

			seam_sealer_keep_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(seam_sealer_count), 0);

			progress_new(c_string_resource(0x130d).c_str());
			for (triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
			{
				long segment_index = segment_finder.triangle_segment_indices.element(triangle_index);

				progress_update(triangle_index, geometry->triangles.count);
				if (segment_index != NONE)
				{
					match_assert(THIS_FILE, 77, segment_index>=0 && segment_index<seam_sealer_count);
					if (seam_sealer_keep_flags.bit_vector_test_flag(segment_index))
					{
						/* already known to stay */
					}
					else
					{
						connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
						bool open_edge_found = false;

						for (long triangle_edge = 0; triangle_edge < k_edges_per_triangle_count; triangle_edge++)
						{
							long edge_designator = triangle->edge_designators[triangle_edge];
							long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
							connected_edge const *edge = geometry->edges.get_element(edge_index);
							bool found_neighbor = false;

							for (long i = 0; i < edge->adjacent_triangle_designators.count; i++)
							{
								long neighbor_triangle_designator = edge->adjacent_triangle_designators.element(i);
								long neighbor_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(neighbor_triangle_designator);

								if (neighbor_triangle_index != triangle_index)
								{
									long neighbor_segment_index = segment_finder.triangle_segment_indices.element(neighbor_triangle_index);

									if (neighbor_segment_index == segment_index)
									{
										found_neighbor = true;
										break;
									}
								}
							}

							if (!found_neighbor)
							{
								open_edge_found = true;
								break;
							}
						}

						if (open_edge_found)
						{
							seam_sealer_keep_flags.bit_vector_set_flag(segment_index, true);
							open_seam_sealer_count++;
						}
					}
				}
			}
			progress_done();

			if (open_seam_sealer_count < seam_sealer_count)
			{
				progress_new(c_string_resource(0x130e).c_str());
				for (triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
				{
					long segment_index = segment_finder.triangle_segment_indices.element(triangle_index);

					progress_update(triangle_index, geometry->triangles.count);
					if (segment_index != NONE)
					{
						match_assert(THIS_FILE, 148, segment_index>=0 && segment_index<seam_sealer_count);
						if (!seam_sealer_keep_flags.bit_vector_test_flag(segment_index))
						{
							geometry->remove_triangle(triangle_index, NONE, true, true);
						}
					}
				}
				progress_done();
			}
		}
	}

	end();

	return success;
}

void connected_seam_sealer_remover::begin(void)
{
	match_assert(THIS_FILE, 176, geometry);
	match_assert(THIS_FILE, 178, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_geometry_bit));
	match_assert(THIS_FILE, 180, !TEST_BIT(geometry->status_flags, _connected_geometry_status_removed_seam_sealers_bit));

	csmemset(&diagnostics, 0, sizeof(diagnostics));
}

void connected_seam_sealer_remover::end(void)
{
	match_assert(THIS_FILE, 190, geometry);

	SET_FLAG(geometry->status_flags, _connected_geometry_status_removed_seam_sealers_bit, true);
	geometry->flush_discarded_geometry();

	if (verbose)
	{
		print_diagnostics();
	}
}

void connected_seam_sealer_remover::print_diagnostics(void)
{
	match_assert(THIS_FILE, 206, geometry);
	match_assert(THIS_FILE, 207, TEST_BIT(geometry->status_flags, _connected_geometry_status_removed_seam_sealers_bit));
}
