/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/utilities/geometry_subclusterizer.h"
#include "tool/geometry/structure_geometry/structure_builder.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\structure_build_subclusters.cpp"

/* ---------- globals */

long g_maximum_structure_subcluster_volume = 4;

/* ---------- code */

bool structure_builder::build_subclusters()
{
	bool success = true;

	match_assert(THIS_FILE, 32, !TEST_BIT(status_flags, _structure_builder_status_built_subclusters_bit));

	build_geometry_subclusters(&clusters, &connected_triangle_subcluster_indices, connected, g_maximum_structure_subcluster_volume, not_in_world_section_index, true, TEST_BIT(parameter_flags, _structure_builder_parameter_verbose_bit));
	SET_FLAG(status_flags, _structure_builder_status_built_subclusters_bit, true);

	return success;
}

bool structure_builder::divide_geometry_by_subclusters()
{
	bool success = true;

	match_assert(THIS_FILE, 47, !TEST_BIT(status_flags, _structure_builder_status_divided_triangles_by_subsection_bit));

	success = success && ::divide_geometry_by_subclusters(&clusters, &connected_triangle_subcluster_indices, connected);
	SET_FLAG(status_flags, _structure_builder_status_divided_triangles_by_subsection_bit, true);
	connected->assert_meta_info_is_valid();
	connected->assert_geometry_is_valid();

	return success;
}
