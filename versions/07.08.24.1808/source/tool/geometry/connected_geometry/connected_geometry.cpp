/* ---------- headers */

#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "geometry/geometry_definitions_new.h"
#include "models/render_model_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_breakable_surface_builder.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_conveyor_surface_builder.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_edge_builder.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_plane_builder.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_point_welder.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_seam_sealer_remover.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_tangent_space_builder.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_vertex_welder.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\connected_geometry.cpp"

/* how far a point may lie from a plane it belongs to */
#define PLANE_POINT_EPSILON (1.0f / 4096.0f)

/* ---------- globals */

static connected_material_tangent_space_info const global_material_tangent_space_info[NUMBER_OF_CONNECTED_MATERIAL_TEXCOORD_USAGES][MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY] =
{
	/* default */
	{
		{ _connected_tangent_space_type_2d, 0, false },
		{ _connected_tangent_space_type_none, 0, false }
	},

	/* none */
	{
		{ _connected_tangent_space_type_none, 0, false },
		{ _connected_tangent_space_type_none, 0, false }
	},

	/* anisotropic */
	{
		{ _connected_tangent_space_type_2d, 0, false },
		{ _connected_tangent_space_type_1d, 1, true }
	}
};

static struct
{
	long vertices_separated_by_section;
	long vertices_separated_by_material;
} separation_diagnostics;

/* ---------- code */

connected_geometry::connected_geometry(void)
{
	csstrnzcpy(name, L"", NUMBEROF(name));
	csstrnzcpy(tag_path, L"", NUMBEROF(tag_path));
	error_state = NULL;
	status_flags = 0;
	parameter_flags = 0;
	intermediate_geometry_count = 0;
	intermediate_geometry_failed_count = 0;
	load_parameter_flags = 0;
	forced_geometry_classification = NONE;
	world_bounds = *global_null_rectangle3d;
	orientation_to_model_space = *global_identity_orientation;
	breakable_surface_count = 0;
	shader_collections_initialized = false;
}

void connected_geometry::setup(wchar_t const *name, wchar_t const *tag_path, real_orientation const *orientation_to_model_space, error_report_state *error_state, unsigned long parameter_flags)
{
	match_assert(THIS_FILE, 66, name && wcscmp(name, L"")!=0 && wcscmp(this->name, L"")==0);
	match_assert(THIS_FILE, 67, error_state && !this->error_state);
	match_assert(THIS_FILE, 68, VALID_BITS(parameter_flags, NUMBER_OF_CONNECTED_GEOMETRY_PARAMETER_FLAGS));

	this->error_state = error_state;
	this->parameter_flags = parameter_flags;
	this->orientation_to_model_space = *orientation_to_model_space;
	csstrnzcpy(this->name, name, NUMBEROF(this->name));

	if (tag_path)
	{
		csstrnzcpy(this->tag_path, tag_path, NUMBEROF(this->tag_path));
	}
}

connected_geometry::~connected_geometry(void)
{
	delete_shader_collections();
}

/* not called; the name is a guess */
bool connected_geometry::compare_longs(long const *a, long const *b, void const *data)
{
	long value0 = *a;
	long value1 = *b;

	return value0 > value1;
}

bool connected_geometry::check_designator_reference_exists(array_template<long> const *designators, long designator_primary_index_mask, long reference_index) const
{
	bool exists = false;
	long designator_index;

	match_assert(THIS_FILE, 113, designators);
	match_assert(THIS_FILE, 114, reference_index>=0 || designator_primary_index_mask==NONE);

	for (designator_index = 0; designator_index < designators->count; designator_index++)
	{
		long designator = designators->element(designator_index);
		long designator_primary_index = designator & designator_primary_index_mask;

		if (designator_primary_index == reference_index)
		{
			exists = true;
			break;
		}
	}

	return exists;
}

bool connected_geometry::check_designators_are_valid(array_template<long> const *designators, long designator_primary_index_range, long designator_secondary_index_bits, long designator_secondary_index_range, long designator_has_flag) const
{
	bool valid = true;

	match_assert(THIS_FILE, 140, designators);
	match_assert(THIS_FILE, 141, designator_primary_index_range==NONE || designator_primary_index_range>=0);
	match_assert(THIS_FILE, 142, designator_secondary_index_range==NONE || designator_secondary_index_range>=0);
	match_assert(THIS_FILE, 145, designator_secondary_index_bits + (designator_has_flag ? 1 : 0)>0);
	match_assert(THIS_FILE, 146, designator_secondary_index_bits + (designator_has_flag ? 1 : 0)<LONG_BITS);

	if (designators->count > 0)
	{
		long designator_index;

		for (designator_index = 0; valid && designator_index < designators->count; designator_index++)
		{
			long designator = designators->element(designator_index);
			long primary_index = designator & MASK(LONG_BITS - designator_secondary_index_bits - (designator_has_flag ? 1 : 0));
			long secondary_index = static_cast<unsigned long>(designator & (MASK(designator_secondary_index_bits) << (LONG_BITS - designator_secondary_index_bits - (designator_has_flag ? 1 : 0)))) >> (LONG_BITS - designator_secondary_index_bits - (designator_has_flag ? 1 : 0));
			long other_designator_index;

			if (primary_index < 0 || (designator_primary_index_range != NONE && primary_index >= designator_primary_index_range))
			{
				valid = false;
			}

			if (secondary_index < 0 || (designator_secondary_index_range != NONE && secondary_index > designator_secondary_index_range))
			{
				valid = false;
			}

			for (other_designator_index = designator_index + 1; valid && other_designator_index < designators->count; other_designator_index++)
			{
				long other_designator = designators->element(other_designator_index);
				long other_primary_index = other_designator & MASK(LONG_BITS - designator_secondary_index_bits - (designator_has_flag ? 1 : 0));

				if (other_primary_index == primary_index)
				{
					valid = false;
				}
			}
		}
	}

	return valid;
}

long connected_geometry::remap_designator(long designator, long designator_primary_index_mask, array_template<long> const *remap_table) const
{
	long primary_index = designator & designator_primary_index_mask;

	match_assert(THIS_FILE, 200, remap_table);

	designator &= ~designator_primary_index_mask;
	designator |= remap_table->element(primary_index);

	return designator;
}

void connected_geometry::remap_designator_array(array_template<long> *designators, long designator_primary_index_mask, array_template<long> const *remap_table) const
{
	long designator_index;

	match_assert(THIS_FILE, 216, designators);
	match_assert(THIS_FILE, 217, remap_table);

	for (designator_index = 0; designator_index < designators->count; designator_index++)
	{
		long designator = designators->element(designator_index);

		designators->element(designator_index) = remap_designator(designator, designator_primary_index_mask, remap_table);
	}
}

bool connected_geometry::check_index_reference_exists(array_template<long> const *indices, long reference_index) const
{
	return check_designator_reference_exists(indices, NONE, reference_index);
}

bool connected_geometry::check_indices_are_valid(array_template<long> const *indices, long index_range, bool check_for_duplicates) const
{
	bool valid = true;

	match_assert(THIS_FILE, 243, indices);
	match_assert(THIS_FILE, 244, index_range==NONE || index_range>=0);

	if (indices->count > 0)
	{
		long index_index;

		for (index_index = 0; valid && index_index < indices->count; index_index++)
		{
			long index = indices->element(index_index);

			if (index < 0 || (index_range != NONE && index >= index_range))
			{
				valid = false;
			}

			if (check_for_duplicates)
			{
				long other_index_index;

				for (other_index_index = index_index + 1; valid && other_index_index < indices->count; other_index_index++)
				{
					long other_index = indices->element(other_index_index);

					if (other_index == index)
					{
						valid = false;
					}
				}
			}
		}
	}

	return valid;
}

/* the name is a guess */
void connected_geometry::remap_index_array(array_template<long> *indices, array_template<long> const *remap_table) const
{
	remap_designator_array(indices, NONE, remap_table);
}

bool connected_geometry::process(connected_geometry_process_parameters const *parameters)
{
	bool success = true;

	match_assert(THIS_FILE, 297, parameters);
	match_assert(THIS_FILE, 298, VALID_BITS(parameters->flags, NUMBER_OF_CONNECTED_GEOMETRY_PROCESS_FLAGS));

	if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_remove_duplicate_markers_bit))
	{
		remove_duplicate_markers();
		assert_meta_info_is_valid();
	}

	if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_transform_points_node_relative_bit))
	{
		success = transform_points_node_relative();

		if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_compute_world_bounds_bit))
		{
			invalidate_world_bounds();
			compute_world_bounds();
		}

		assert_meta_info_is_valid();
		assert_geometry_is_valid();
	}

	if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_weld_points_bit))
	{
		connected_point_welder point_welder(this, error_state);

		success = point_welder.weld(parameters->point_precise_position_tolerance, parameters->point_coarse_position_tolerance, parameters->point_node_weight_tolerance);

		if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_compute_world_bounds_bit))
		{
			invalidate_world_bounds();
			compute_world_bounds();
		}

		assert_meta_info_is_valid();
		assert_geometry_is_valid();
	}

	if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_remove_degenerate_triangles_bit))
	{
		success = remove_degenerate_triangles(false);

		if (success)
		{
			assert_meta_info_is_valid();
			assert_geometry_is_valid();
		}
	}

	if (success && (TEST_FLAG(parameters->flags, _connected_geometry_process_build_tangent_space_bit) ||
		TEST_FLAG(parameters->flags, _connected_geometry_process_weld_vertices_bit) ||
		TEST_FLAG(parameters->flags, _connected_geometry_process_build_tangent_space_bit)))
	{
		connected_tangent_space_builder tangent_space_builder(this, error_state);
		real textured_triangle_ratio = 0.0f;

		if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_build_tangent_space_bit))
		{
			success = tangent_space_builder.build_triangle_tangent_space(parameters->triangle_tangent_space_tolerance, &textured_triangle_ratio);

			if (success)
			{
				assert_meta_info_is_valid();
				assert_geometry_is_valid();
			}
		}

		if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_weld_vertices_bit))
		{
			connected_vertex_welder vertex_welder(this, error_state);
			real texcoord_tolerances[MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX];

			csmemset(texcoord_tolerances, 0, sizeof(texcoord_tolerances));
			texcoord_tolerances[0] = parameters->vertex_texcoord_tolerances[0];
			texcoord_tolerances[1] = parameters->vertex_texcoord_tolerances[1];

			success = vertex_welder.weld(texcoord_tolerances, parameters->vertex_normal_tolerance);

			if (success)
			{
				assert_meta_info_is_valid();
				assert_geometry_is_valid();
			}
		}

		if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_build_tangent_space_bit))
		{
			if (textured_triangle_ratio >= 0.5f)
			{
				success = tangent_space_builder.build_vertex_tangent_space(parameters->vertex_tangent_space_tolerance);

				if (success)
				{
					assert_meta_info_is_valid();
					assert_geometry_is_valid();
				}
			}
			else
			{
				match_report_warning(THIS_FILE, 408)(error_state, "*untextured geometry", "partially untextured geometry (skipping tangent-space calculations)");
				SET_FLAG(status_flags, _connected_geometry_status_built_vertex_tangent_space_bit, true);
				tangent_space_builder.clear_error_reports();
			}
		}
	}

	if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_build_edges_bit))
	{
		bool check_edges = TEST_FLAG(parameters->flags, _connected_geometry_process_check_edges_bit);
		connected_edge_builder edge_builder(this, error_state, check_edges);

		success = edge_builder.build();

		if (success)
		{
			assert_meta_info_is_valid();
			assert_geometry_is_valid();
		}
	}

	if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_remove_seam_sealers_bit))
	{
		connected_seam_sealer_remover seam_sealer_remover(this, error_state);

		success = seam_sealer_remover.remove();

		if (success)
		{
			assert_meta_info_is_valid();
			assert_geometry_is_valid();
		}
	}

	if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_build_breakable_surfaces_bit))
	{
		connected_breakable_surface_builder breakable_surface_builder(this, error_state);

		success = breakable_surface_builder.build();

		if (success)
		{
			assert_meta_info_is_valid();
			assert_geometry_is_valid();
		}
	}

	if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_build_planes_bit))
	{
		connected_plane_builder plane_builder(this, error_state);

		invalidate_world_bounds();

		success = plane_builder.build(
			parameters->plane_builder_flags,
			parameters->tiny_geometry_size,
			parameters->tiny_add_point_distance_tolerance,
			parameters->tiny_move_point_distance_tolerance,
			parameters->large_geometry_size,
			parameters->large_add_point_distance_tolerance,
			parameters->large_move_point_distance_tolerance,
			parameters->add_triangle_normal_angle_tolerance,
			parameters->merge_plane_normal_angle_tolerance,
			parameters->merge_plane_tolerance_scale,
			parameters->node_weight_epsilon);

		if (success)
		{
			assert_meta_info_is_valid();
			assert_geometry_is_valid();
		}
	}

	if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_compute_world_bounds_bit) && !TEST_FLAG(status_flags, _connected_geometry_status_built_world_bounds_bit))
	{
		compute_world_bounds();
		assert_meta_info_is_valid();
		assert_geometry_is_valid();
	}

	if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_report_degenerate_triangles_bit))
	{
		success = remove_degenerate_triangles(true);

		if (success)
		{
			assert_meta_info_is_valid();
			assert_geometry_is_valid();
		}
	}

	if (success && TEST_FLAG(parameters->flags, _connected_geometry_process_build_conveyor_surfaces_bit))
	{
		connected_conveyor_surface_builder conveyor_surface_builder(this);

		success = conveyor_surface_builder.build();

		if (success)
		{
			assert_meta_info_is_valid();
			assert_geometry_is_valid();
		}
	}

	return success;
}

void connected_geometry::reapply_geometry_classifications(void)
{
	long point_index;

	progress_new(c_string_resource(5077).c_str());

	for (point_index = 0; point_index < points.count; point_index++)
	{
		connected_point *point = points.get_element(point_index);
		long rigid_node_index = NONE;
		long nodes_per_point = MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT;
		long vertex_index_index;

		progress_update(point_index, points.count);

		for (vertex_index_index = 0; vertex_index_index < point->associated_vertex_indices.count; vertex_index_index++)
		{
			long vertex_index = point->associated_vertex_indices.element(vertex_index_index);
			connected_vertex const *vertex = vertices.get_element(vertex_index);
			connected_section const *section = sections.get_element(vertex->section_index);

			switch (section->geometry_classification)
			{
			case _geometry_classification_world:
			{
				nodes_per_point = 0;
				break;
			}

			case _geometry_classification_rigid:
			{
				if (rigid_node_index == NONE)
				{
					match_assert(THIS_FILE, 561, section->most_influential_node_index!=NONE);
					rigid_node_index = section->most_influential_node_index;
				}

				match_assert(THIS_FILE, 567, section->most_influential_node_index==rigid_node_index);
				nodes_per_point = MIN(1, nodes_per_point);
				break;
			}

			case _geometry_classification_rigid_boned:
			{
				long triangle_designator_index;

				for (triangle_designator_index = 0; triangle_designator_index < vertex->associated_triangle_designators.count; triangle_designator_index++)
				{
					long triangle_designator = vertex->associated_triangle_designators.element(triangle_designator_index);
					long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
					connected_triangle const *triangle = triangles.get_element(triangle_index);

					if (rigid_node_index == NONE)
					{
						match_assert(THIS_FILE, 584, triangle->most_influential_node_index!=NONE);
						rigid_node_index = triangle->most_influential_node_index;
					}

					match_assert(THIS_FILE, 590, triangle->most_influential_node_index==rigid_node_index);
				}

				nodes_per_point = MIN(1, nodes_per_point);
				break;
			}

			case _geometry_classification_skinned:
			{
				nodes_per_point = MIN(MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT, nodes_per_point);
				break;
			}

			default:
			{
				match_unreachable(THIS_FILE, 603);
				break;
			}
			}
		}

		if (nodes_per_point < MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT)
		{
			point_mash_node_weighting(point, rigid_node_index, nodes_per_point);
		}
	}

	progress_done();
}

void connected_geometry::point_mash_node_weighting(connected_point *point, long rigid_node_index, long nodes_per_point) const
{
	if (rigid_node_index != NONE)
	{
		match_assert(THIS_FILE, 627, rigid_node_index==point->node_indices[0]);
		match_assert(THIS_FILE, 628, rigid_node_index!=NONE);
		match_assert(THIS_FILE, 629, nodes_per_point==1);

		point->node_weights[0] = 1.0f;

		for (long node_num = 1; node_num < MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT; node_num++)
		{
			point->node_indices[node_num] = NONE;
			point->node_weights[node_num] = 0.0f;
		}
	}
	else if (nodes_per_point < MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT)
	{
		real total_weight = 0.0f;
		long node_num;

		for (node_num = 0; node_num < MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT; node_num++)
		{
			if (node_num < nodes_per_point)
			{
				total_weight += point->node_weights[node_num];
			}
			else
			{
				point->node_indices[node_num] = NONE;
				point->node_weights[node_num] = 0.0f;
			}
		}

		if (total_weight != 0.0f)
		{
			for (node_num = 0; node_num < nodes_per_point; node_num++)
			{
				point->node_weights[node_num] /= total_weight;
			}
		}
	}
}

void connected_geometry::remove_duplicate_markers(void)
{
	long marker_index;

	for (marker_index = 0; marker_index < markers.count; marker_index++)
	{
		connected_marker const *marker = markers.get_element(marker_index);
		long other_marker_count = 0;
		long other_marker_index;

		for (other_marker_index = markers.count - 1; other_marker_index > marker_index; other_marker_index--)
		{
			connected_marker const *other_marker = markers.get_element(other_marker_index);

			if (wcscmp(other_marker->name, marker->name) == 0)
			{
				if (other_marker->region_index == marker->region_index &&
					other_marker->permutation_index == marker->permutation_index &&
					other_marker->node_index == marker->node_index &&
					realcmp(other_marker->orientation.rotation.w, marker->orientation.rotation.w) &&
					realcmp(other_marker->orientation.rotation.v.i, marker->orientation.rotation.v.i) &&
					realcmp(other_marker->orientation.rotation.v.j, marker->orientation.rotation.v.j) &&
					realcmp(other_marker->orientation.rotation.v.k, marker->orientation.rotation.v.k) &&
					realcmp(other_marker->orientation.translation.x, marker->orientation.translation.x) &&
					realcmp(other_marker->orientation.translation.y, marker->orientation.translation.y) &&
					realcmp(other_marker->orientation.translation.z, marker->orientation.translation.z) &&
					realcmp(other_marker->orientation.scale, marker->orientation.scale))
				{
					error(_error_silent, c_string_resource(3470).c_str(), c_string_converter(other_marker->name).get_wide(), c_string_converter(other_marker->jms_filename).get_wide(), c_string_converter(marker->jms_filename).get_wide());
					markers.delete_element(other_marker_index);
				}
				else
				{
					other_marker_count++;
				}
			}
		}

		if (other_marker_count > 0)
		{
			error(_error_silent, c_string_resource(3471).c_str(), other_marker_count + 1, c_string_converter(marker->name).get_wide());
		}
	}
}

bool connected_geometry::transform_points_node_relative(void)
{
	bool success = true;
	long point_index;

	match_assert(THIS_FILE, 721, TEST_BIT(status_flags, _connected_geometry_status_points_separated_by_section_bit));

	for (point_index = 0; point_index < points.count; point_index++)
	{
		connected_point *point = points.get_element(point_index);
		connected_section const *section = sections.get_element(point->section_index);
		connected_node const *node = nodes.get_element(section->node_index);

		match_assert(THIS_FILE, 729, point->node_indices[0]==section->node_index);
		match_assert(THIS_FILE, 730, point->node_indices[1]==NONE);
		match_assert(THIS_FILE, 731, realcmp(point->node_weights[0], 1.0f));

		matrix4x3_inverse_transform_point(&node->default_transformation_from_root, &point->position, &point->position);
	}

	SET_FLAG(status_flags, _connected_geometry_status_points_node_relative_bit, true);

	return success;
}

void connected_geometry::compute_world_bounds(void)
{
	if (points.count > 0)
	{
		long point_index;

		world_bounds = *global_null_rectangle3d;

		for (point_index = 0; point_index < points.count; point_index++)
		{
			connected_point const *point = points.get_element(point_index);

			real_rectangle3d_enclose_point(&world_bounds, &point->position);
		}
	}
	else
	{
		world_bounds = *global_zero_rectangle3d;
	}

	SET_FLAG(status_flags, _connected_geometry_status_built_world_bounds_bit, true);
}

void connected_geometry::mark_precise_geometry(void)
{
	long triangle_index;

	for (triangle_index = 0; triangle_index < triangles.count; triangle_index++)
	{
		connected_triangle const *triangle = triangles.get_element(triangle_index);
		connected_material const *material = materials.get_element(triangle->material_index);

		if (TEST_FLAG(material->flags, _connected_material_precise_bit))
		{
			long triangle_vertex;

			for (triangle_vertex = 0; triangle_vertex < k_vertices_per_triangle_count; triangle_vertex++)
			{
				connected_vertex *vertex = vertices.get_element(triangle->vertex_indices[triangle_vertex]);
				connected_point *point = points.get_element(vertex->point_index);

				vertex->precise = true;
				point->precise = true;
			}
		}
	}

	SET_FLAG(status_flags, _connected_geometry_status_marked_precise_geometry_bit, true);
}

void connected_geometry::invalidate_world_bounds(void)
{
	world_bounds = *global_null_rectangle3d;
	SET_FLAG(status_flags, _connected_geometry_status_built_world_bounds_bit, false);
}

bool connected_geometry::remove_degenerate_triangles(bool report_only)
{
	for (long triangle_index = 0; triangle_index < triangles.count; triangle_index++)
	{
		connected_triangle *triangle = triangles.get_element(triangle_index);
		bool valid = true;
		bool duplicate = false;
		long point_indices[k_vertices_per_triangle_count];
		real_point3d point_positions[k_vertices_per_triangle_count];

		for (long i = 0; i < k_vertices_per_triangle_count; i++)
		{
			connected_vertex *vertex = vertices.get_element(triangle->vertex_indices[i]);
			connected_point *point = points.get_element(vertex->point_index);

			point_indices[i] = vertex->point_index;
			point_positions[i] = point->position;
		}

		if (point_indices[0] == point_indices[1] || point_indices[0] == point_indices[2] || point_indices[1] == point_indices[2])
		{
			valid = false;
		}

		real_vector3d v0;
		real_vector3d v1;

		vector_from_points3d(&point_positions[0], &point_positions[1], &v0);
		vector_from_points3d(&point_positions[0], &point_positions[2], &v1);
		if (normalize3d(&v0) == 0.0f || normalize3d(&v1) == 0.0f)
		{
			valid = false;
		}
		else
		{
			real_vector3d cross;

			cross_product3d(&v0, &v1, &cross);
			if (normalize3d(&cross) == 0.0f)
			{
				valid = false;
			}
		}

		for (long i = 0; i < k_vertices_per_triangle_count; i++)
		{
			connected_point const *point = points.get_element(point_indices[i]);

			for (long j = 0; j < point->associated_vertex_indices.count; j++)
			{
				long vertex_index = point->associated_vertex_indices.element(j);
				connected_vertex const *vertex = vertices.get_element(vertex_index);

				for (long k = 0; k < vertex->associated_triangle_designators.count; k++)
				{
					long other_triangle_designator = vertex->associated_triangle_designators.element(k);
					long other_triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(other_triangle_designator);

					if (triangle_index != other_triangle_index)
					{
						connected_triangle *other_triangle = triangles.get_element(other_triangle_index);

						if (other_triangle->material_index == triangle->material_index && other_triangle->section_index == triangle->section_index)
						{
							long other_point_indices[k_vertices_per_triangle_count];

							for (long l = 0; l < k_vertices_per_triangle_count; l++)
							{
								connected_vertex const *other_vertex = vertices.get_element(other_triangle->vertex_indices[l]);

								other_point_indices[l] = other_vertex->point_index;
							}

							if ((point_indices[0] == other_point_indices[0] && point_indices[1] == other_point_indices[1] && point_indices[2] == other_point_indices[2]) ||
								(point_indices[0] == other_point_indices[1] && point_indices[1] == other_point_indices[2] && point_indices[2] == other_point_indices[0]) ||
								(point_indices[0] == other_point_indices[2] && point_indices[1] == other_point_indices[0] && point_indices[2] == other_point_indices[1]))
							{
								valid = false;
								duplicate = true;
							}
						}
					}
				}
			}
		}

		if (!valid)
		{
			long report_index = match_report_warning(THIS_FILE, 946)(error_state, report_only ? "importer created invalid triangle" : duplicate ? "duplicate triangle" : "degenerate triangle", "triangle #%d was degenerate (this may cause open edges)", triangle_index);

			error_add_triangle(report_index, error_state, triangle_index, global_real_argb_red, false);

			if (!report_only || duplicate)
			{
				remove_triangle(triangle_index, NONE, true, true);
			}
		}
	}

	if (!report_only)
	{
		flush_discarded_geometry();
	}

	return true;
}

bool connected_geometry::organize(long organize_flags, array_template<long> *point_remap_table, array_template<long> *vertex_remap_table, array_template<long> *edge_remap_table, array_template<long> *triangle_remap_table)
{
	unsigned long new_status_flags = 0;
	bool success = true;

	match_assert(THIS_FILE, 983, VALID_BITS(organize_flags, NUMBER_OF_CONNECTED_GEOMETRY_ORGANIZE_FLAGS));

	if (TEST_FLAG(organize_flags, _connected_geometry_organize_sort_by_section_bit))
	{
		new_status_flags |= FLAG(_connected_geometry_status_points_sorted_by_section_bit);
		new_status_flags |= FLAG(_connected_geometry_status_vertices_sorted_by_section_bit);
		new_status_flags |= FLAG(_connected_geometry_status_edges_sorted_by_section_bit);
		new_status_flags |= FLAG(_connected_geometry_status_triangles_sorted_by_section_bit);
	}

	if (TEST_FLAG(organize_flags, _connected_geometry_organize_separate_vertices_by_section_bit))
	{
		new_status_flags |= FLAG(_connected_geometry_status_vertices_separated_by_section_bit);
	}

	if (TEST_FLAG(organize_flags, _connected_geometry_organize_separate_vertices_by_material_bit))
	{
		new_status_flags |= FLAG(_connected_geometry_status_vertices_separated_by_material_bit);
	}

	if (new_status_flags)
	{
		reorganize_section_status_relation(new_status_flags, point_remap_table, vertex_remap_table, edge_remap_table, triangle_remap_table);
		assert_meta_info_is_valid();
		assert_geometry_is_valid();
	}

	return success;
}

long connected_geometry::add_material(long type, unsigned long flags, long texcoord_usage, wchar_t const *name, long shader_group_tag, wchar_t const *shader_path, long permutation_index, array_template<connected_material_property> const *properties)
{
	long material_index = materials.new_element_index();
	connected_material *material = materials.get_element(material_index);

	material->type = type;
	material->flags = flags;
	material->texcoord_usage = texcoord_usage;
	csstrnzcpy(material->name, name, NUMBEROF(material->name));
	material->shader_group_tag = shader_group_tag;
	if (shader_path)
	{
		csstrnzcpy(material->shader_tag_path, shader_path, NUMBEROF(material->shader_tag_path));
	}
	material->material_permutation_index = permutation_index;
	material->breakable_surface_index = NONE;
	material->plane_designator = NONE;
	material->properties.copy_from(properties);

	return material_index;
}

long connected_geometry::get_material(long type, unsigned long flags, long texcoord_usage, wchar_t const *name, long shader_group_tag, wchar_t const *shader_path, long permutation_index, array_template<connected_material_property> const *properties, bool create, bool *created)
{
	long material_index;
	bool material_created = false;

	for (material_index = 0; material_index < materials.count; material_index++)
	{
		connected_material const *material = materials.get_element(material_index);

		bool matches = true;

		matches = matches && material->type == type;
		matches = matches && material->flags == flags;
		matches = matches && material->texcoord_usage == texcoord_usage;
		matches = matches && wcsncmp(material->name, name, NUMBEROF(material->name)) == 0;
		matches = matches && permutation_index == material->material_permutation_index;
		matches = matches && shader_group_tag == material->shader_group_tag;

		if (matches && shader_path)
		{
			matches = matches && wcsncmp(material->shader_tag_path, shader_path, NUMBEROF(material->shader_tag_path)) == 0;
		}

		if (matches && properties)
		{
			matches = matches && material->properties.count == properties->count;

			for (long i = 0; matches && i < properties->count; i++)
			{
				connected_material_property const *a = material->properties.get_element(i);
				connected_material_property const *b = properties->get_element(i);

				matches = matches && a->property_type == b->property_type;
				matches = matches && a->property_integer_value == b->property_integer_value;
				matches = matches && a->property_real_value == b->property_real_value;
			}
		}

		if (matches)
		{
			break;
		}
	}

	if (material_index < materials.count)
	{
		/* found */
	}
	else
	{
		if (create)
		{
			material_index = add_material(type, flags, texcoord_usage, name, shader_group_tag, shader_path, permutation_index, properties);
			material_created = true;
		}
		else
		{
			material_index = NONE;
		}
	}

	if (created)
	{
		*created = material_created;
	}

	return material_index;
}

connected_material_tangent_space_info const *connected_geometry::material_get_tangent_space(long material_index, long tangent_space_index) const
{
	connected_material_tangent_space_info const *tangent_space_info = NULL;

	match_assert(THIS_FILE, 1162, tangent_space_index>=0 && tangent_space_index<MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY);

	if (material_index != NONE)
	{
		connected_material const *material = materials.get_element(material_index);

		match_assert(THIS_FILE, 1168, material->texcoord_usage>=0 && material->texcoord_usage<NUMBER_OF_CONNECTED_MATERIAL_TEXCOORD_USAGES);
		tangent_space_info = &global_material_tangent_space_info[material->texcoord_usage][tangent_space_index];
	}

	return tangent_space_info;
}

long connected_geometry::add_region(wchar_t const *region_name)
{
	long region_index = regions.new_element_index();
	connected_region *region = regions.get_element(region_index);

	match_assert(THIS_FILE, 1183, wcscmp(region_name, L"")!=0);
	csstrnzcpy(region->name, region_name, NUMBEROF(region->name));

	return region_index;
}

long connected_geometry::get_region(wchar_t const *region_name, bool create, bool *created)
{
	long region_index;
	bool region_created = false;

	for (region_index = 0; region_index < regions.count; region_index++)
	{
		connected_region *region = regions.get_element(region_index);

		if (wcsncmp(region->name, region_name, NUMBEROF(region->name)) == 0)
		{
			break;
		}
	}

	if (region_index < regions.count)
	{
		/* found */
	}
	else
	{
		if (create)
		{
			region_index = add_region(region_name);
			region_created = true;
		}
		else
		{
			region_index = NONE;
		}
	}

	if (created)
	{
		*created = region_created;
	}

	return region_index;
}

long connected_geometry::region_add_permutation(long region_index, wchar_t const *permutation_name)
{
	connected_region *region = regions.get_element(region_index);
	long permutation_index = region->permutations.new_element_index();
	connected_permutation *permutation = region->permutations.get_element(permutation_index);

	match_assert(THIS_FILE, 1244, wcscmp(permutation_name, L"")!=0);
	csstrnzcpy(permutation->name, permutation_name, NUMBEROF(permutation->name));
	permutation->section_indices.clear();

	return permutation_index;
}

long connected_geometry::region_get_permutation(long region_index, wchar_t const *permutation_name, bool create, bool *created)
{
	connected_region *region = regions.get_element(region_index);
	long permutation_index;
	bool permutation_created = false;

	for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
	{
		connected_permutation *permutation = region->permutations.get_element(permutation_index);

		if (wcsncmp(permutation->name, permutation_name, NUMBEROF(permutation->name)) == 0)
		{
			break;
		}
	}

	if (permutation_index < region->permutations.count)
	{
		/* found */
	}
	else
	{
		if (create)
		{
			permutation_index = region_add_permutation(region_index, permutation_name);
			permutation_created = true;
		}
		else
		{
			permutation_index = NONE;
		}
	}

	if (created)
	{
		*created = permutation_created;
	}

	return permutation_index;
}

long connected_geometry::section_add_jms_file(long section_index, s_file_reference const *file)
{
	connected_section *section = sections.get_element(section_index);
	long jms_file_index = section->jms_files.new_element_index();
	s_file_reference *jms_file = section->jms_files.get_element(jms_file_index);

	file_reference_copy(jms_file, file);

	return jms_file_index;
}

long connected_geometry::section_get_jms_file(long section_index, s_file_reference const *file, bool create, bool *created)
{
	connected_section *section = sections.get_element(section_index);
	long file_index;
	bool file_created = false;

	for (file_index = 0; file_index < section->jms_files.count; file_index++)
	{
		s_file_reference const *section_file = section->jms_files.get_element(file_index);

		if (file_references_equal(file, section_file))
		{
			break;
		}
	}

	if (file_index < section->jms_files.count)
	{
		/* found */
	}
	else
	{
		if (create)
		{
			file_index = section_add_jms_file(section_index, file);
			file_created = true;
		}
		else
		{
			file_index = NONE;
		}
	}

	if (created)
	{
		*created = file_created;
	}

	return file_index;
}

long connected_geometry::add_section(long region_index, long permutation_index, long highest_LOD_index, long node_index)
{
	long section_index = sections.new_element_index();
	connected_section *section = sections.get_element(section_index);

	section->region_index = region_index;
	section->permutation_index = permutation_index;
	section->highest_LOD_index = highest_LOD_index;
	section->node_index = node_index;
	section->desired_geometry_classification = NONE;
	section->most_influential_node_index = NONE;
	section->valid_LOD_flags = 0;
	section->subsection_count = 0;

	if (section->region_index == NONE)
	{
		match_assert(THIS_FILE, 1384, section->permutation_index==NONE);
	}
	else
	{
		connected_region *region = regions.get_element(section->region_index);
		connected_permutation *permutation = region->permutations.get_element(section->permutation_index);

		permutation->section_indices.new_element() = section_index;
	}

	section->first_point_index = NONE;
	section->first_vertex_index = NONE;
	section->first_edge_index = NONE;
	section->first_triangle_index = NONE;
	section->point_count = 0;
	section->vertex_count = 0;
	section->edge_count = 0;
	section->triangle_count = 0;

	return section_index;
}

long connected_geometry::get_section(long region_index, long permutation_index, long highest_LOD_index, long node_index, bool create, bool *created)
{
	long section_index;
	bool section_created = false;

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		connected_section *section = sections.get_element(section_index);

		if (section->region_index == region_index &&
			section->permutation_index == permutation_index &&
			section->highest_LOD_index == highest_LOD_index &&
			section->node_index == node_index)
		{
			break;
		}
	}

	if (section_index < sections.count)
	{
		/* found */
	}
	else
	{
		if (create)
		{
			section_index = add_section(region_index, permutation_index, highest_LOD_index, node_index);
			section_created = true;
		}
		else
		{
			section_index = NONE;
		}
	}

	if (created)
	{
		*created = section_created;
	}

	return section_index;
}

/* names of this function and of section_get_jms_file: guesses */
long connected_geometry::duplicate_section(long section_index, wchar_t const *name)
{
	connected_section *section = sections.get_element(section_index);
	connected_section *new_section;
	long new_section_index = add_section(section->region_index, section->permutation_index, section->highest_LOD_index, section->node_index);

	new_section = sections.get_element(new_section_index);
	section = sections.get_element(section_index);
	copy_section_data(new_section, section);
	csstrnzcpy(new_section->name, name, NUMBEROF(new_section->name));

	return new_section_index;
}

void connected_geometry::divide_section_into_clusters(long section_index, long region_count, long cluster_count)
{
	connected_section *section = sections.get_element(section_index);

	match_assert(THIS_FILE, 1498, sections.count==1);
	match_assert(THIS_FILE, 1499, regions.count==0);

	/* the last two are the sky and the outside of the world */
	match_assert(THIS_FILE, 1502, region_count==(cluster_count + 2));

	match_assert(THIS_FILE, 1504, TEST_BIT(status_flags, _connected_geometry_status_built_geometry_bit));
	match_assert(THIS_FILE, 1505, !TEST_BIT(status_flags, _connected_geometry_status_built_clusters_bit));

	for (long region_index = 0; region_index < region_count; region_index++)
	{
		wchar_t new_region_name[256];
		long new_region_index;
		long new_permutation_index;
		long new_section_index;
		connected_region *new_region = NULL;
		connected_permutation *new_permutation = NULL;
		connected_section *new_section = NULL;

		csnzprintf(new_region_name, NUMBEROF(new_region_name), L"region %d", region_index);

		new_region_index = add_region(new_region_name);
		new_region = regions.get_element(new_region_index);

		match_assert(THIS_FILE, 1523, new_region_index==region_index);

		new_permutation_index = region_add_permutation(new_region_index, L"permutation 0");
		new_permutation = new_region->permutations.get_element(new_permutation_index);

		match_assert(THIS_FILE, 1528, new_permutation_index==0);

		if (region_index == 0)
		{
			new_section_index = section_index;
			new_section = section;
			new_section->region_index = new_region_index;
			new_section->permutation_index = new_permutation_index;
			new_permutation->section_indices.new_element() = new_section_index;
		}
		else
		{
			new_section_index = add_section(new_region_index, new_permutation_index, section->highest_LOD_index, section->node_index);

			match_assert(THIS_FILE, 1550, new_section_index==new_region_index);

			section = sections.get_element(section_index);
			new_section = sections.get_element(new_section_index);
			copy_section_data(new_section, section);
			new_section->region_index = new_region_index;
			new_section->permutation_index = new_permutation_index;
		}

		match_assert(THIS_FILE, 1564, new_permutation->section_indices.count==1);

		if (TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_LODs_bit))
		{
			for (long LOD_index = 0; LOD_index < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; LOD_index++)
			{
				new_permutation->LOD_section_indices[LOD_index] = NONE;
			}

			match_assert(THIS_FILE, 1575, new_section->highest_LOD_index==NONE);
		}
		else
		{
			match_vassert(THIS_FILE, 1580, false, "divide_section_into_clusters called on LOD geometry");
		}

		csstrnzcpy(new_section->name, new_region_name, NUMBEROF(new_section->name));
	}

	for (long cluster_index = 0; cluster_index < cluster_count; cluster_index++)
	{
		wchar_t name[32];

		csnzprintf(name, NUMBEROF(name), L"cluster %d", cluster_index);
		name_region_recursive(cluster_index, name);
	}
	name_region_recursive(cluster_count, L"sky");
	name_region_recursive(cluster_count + 1, L"outside-world");

	SET_FLAG(status_flags, _connected_geometry_status_built_clusters_bit, true);
	assert_meta_info_is_valid();
	assert_geometry_is_valid();
}

void connected_geometry::name_region_recursive(long region_index, wchar_t const *name)
{
	connected_region *region = regions.get_element(region_index);
	long permutation_index;

	match_assert(THIS_FILE, 1621, name);

	csstrnzcpy(region->name, name, NUMBEROF(region->name));

	for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
	{
		connected_permutation *permutation = region->permutations.get_element(permutation_index);
		long section_index_index;

		csstrnzcpy(permutation->name, name, NUMBEROF(permutation->name));

		for (section_index_index = 0; section_index_index < permutation->section_indices.count; section_index_index++)
		{
			connected_section *section = sections.get_element(permutation->section_indices.element(section_index_index));

			csstrnzcpy(section->name, name, NUMBEROF(section->name));
		}
	}
}

bool connected_geometry::create_rendered_sky_geometry(long section_index)
{
	array_template<long> new_sky_material_indices;
	bool success = true;
	long material_index;
	long original_material_count;

	match_assert(THIS_FILE, 1649, !TEST_BIT(status_flags, _connected_geometry_status_separated_sky_bit));

	/* the sky is a hole in the structure; what is drawn there are copies of its materials and triangles */
	new_sky_material_indices.resize_fill(materials.count, NONE);

	original_material_count = materials.count;

	for (material_index = 0; material_index < original_material_count; material_index++)
	{
		if (materials.get_element(material_index)->type == _connected_material_type_sky)
		{
			long sky_material_index = materials.new_element_index();
			connected_material *material = materials.get_element(material_index);
			connected_material *sky_material = materials.get_element(sky_material_index);

			copy_material_data(sky_material, material);

			sky_material->flags &= ~(FLAG(_connected_material_structure_bit) |
				FLAG(_connected_material_collision_bsp_bit) |
				FLAG(_connected_material_collision_bit) |
				FLAG(_connected_material_collision_ladder_bit) |
				FLAG(_connected_material_collision_two_sided_bit) |
				FLAG(_connected_material_collision_breakable_bit) |
				FLAG(_connected_material_collision_invisible_bit) |
				FLAG(_connected_material_collision_separate_sides_bit));
			sky_material->flags |= FLAG(_connected_material_render_bit) |
				FLAG(_connected_material_render_visible_bit) |
				FLAG(_connected_material_render_shadow_casting_bit);
			material->flags &= ~(FLAG(_connected_material_render_bit) |
				FLAG(_connected_material_render_visible_bit) |
				FLAG(_connected_material_render_two_sided_bit) |
				FLAG(_connected_material_render_shadow_casting_bit));

			new_sky_material_indices.element(material_index) = sky_material_index;
		}
	}

	long triangle_index;
	long original_triangle_count = triangles.count;

	for (triangle_index = 0; triangle_index < original_triangle_count; triangle_index++)
	{
		long triangle_material_index = triangles.get_element(triangle_index)->material_index;
		long sky_material_index = new_sky_material_indices.element(triangle_material_index);

		if (sky_material_index != NONE)
		{
			long sky_triangle_index = triangles.new_element_index();
			connected_triangle *triangle = triangles.get_element(triangle_index);
			connected_triangle *sky_triangle = triangles.get_element(sky_triangle_index);
			long vertex_num;
			long edge_num;

			*sky_triangle = *triangle;
			sky_triangle->section_index = section_index;
			sky_triangle->material_index = sky_material_index;

			for (vertex_num = 0; vertex_num < k_vertices_per_triangle_count; vertex_num++)
			{
				connected_vertex *vertex = vertices.get_element(sky_triangle->vertex_indices[vertex_num]);
				connected_point *point = points.get_element(vertex->point_index);

				vertex->associated_triangle_designators.new_element() = VERTEX_TRIANGLE_DESIGNATOR(sky_triangle_index, vertex_num);
				vertex->material_index = NONE;
				vertex->section_index = NONE;
				point->section_index = NONE;
			}

			for (edge_num = 0; edge_num < k_edges_per_triangle_count; edge_num++)
			{
				long edge_designator = sky_triangle->edge_designators[edge_num];
				long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
				bool edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(edge_designator);
				connected_edge *edge = edges.get_element(edge_index);

				edge->adjacent_triangle_designators.new_element() = EDGE_TRIANGLE_DESIGNATOR(sky_triangle_index, edge_num, edge_reversed);
				edge->section_index = NONE;
			}
		}
	}

	if (triangles.count > original_triangle_count)
	{
		if (TEST_FLAG(status_flags, _connected_geometry_status_triangles_sorted_by_section_bit))
		{
			connected_section *section = sections.get_element(section_index);

			section->first_triangle_index = original_triangle_count;
			section->triangle_count = triangles.count - original_triangle_count;
		}

		status_flags &= ~(FLAG(_connected_geometry_status_vertices_separated_by_section_bit) |
			FLAG(_connected_geometry_status_vertices_separated_by_material_bit) |
			FLAG(_connected_geometry_status_vertices_sorted_by_section_bit) |
			FLAG(_connected_geometry_status_edges_separated_by_section_bit) |
			FLAG(_connected_geometry_status_edges_sorted_by_section_bit));
	}

	SET_FLAG(status_flags, _connected_geometry_status_separated_sky_bit, true);
	assert_meta_info_is_valid();
	assert_geometry_is_valid();

	return success;
}

void connected_geometry::copy_section_data(connected_section *dest, connected_section const *src) const
{
	csstrnzcpy(dest->name, src->name, NUMBEROF(dest->name));
	csstrnzcpy(dest->intermediate_material_name, src->intermediate_material_name, NUMBEROF(dest->intermediate_material_name));
	dest->region_index = src->region_index;
	dest->permutation_index = src->permutation_index;
	dest->highest_LOD_index = src->highest_LOD_index;
	dest->node_index = src->node_index;
	dest->most_influential_node_index = src->most_influential_node_index;
	dest->desired_geometry_classification = src->desired_geometry_classification;
	dest->geometry_classification = src->geometry_classification;

	dest->jms_files.resize(src->jms_files.count);
	for (long i = 0; i < src->jms_files.count; i++)
	{
		s_file_reference const *src_file = src->jms_files.get_element(i);
		s_file_reference *dest_file = dest->jms_files.get_element(i);

		file_reference_copy(dest_file, src_file);
	}
}

void connected_geometry::copy_material_data(connected_material *dest, connected_material const *src) const
{
	dest->type = src->type;
	dest->flags = src->flags;
	dest->texcoord_usage = src->texcoord_usage;
	dest->breakable_surface_index = NONE;
	dest->conveyor_u = src->conveyor_u;
	dest->conveyor_v = src->conveyor_v;
	dest->plane_designator = src->plane_designator;
	csstrnzcpy(dest->name, src->name, NUMBEROF(dest->name));
	dest->shader_group_tag = src->shader_group_tag;
	csstrnzcpy(dest->shader_tag_path, src->shader_tag_path, NUMBEROF(dest->shader_tag_path));
	dest->material_permutation_index = src->material_permutation_index;
	dest->properties.copy_from(&src->properties);
	dest->original_parsed_intermediate_material_index = src->original_parsed_intermediate_material_index;
	csstrnzcpy(dest->original_material_name, src->original_material_name, NUMBEROF(dest->original_material_name));
	csstrnzcpy(dest->original_shader_name, src->original_shader_name, NUMBEROF(dest->original_shader_name));
}

bool connected_geometry::split_triangle_by_plane(long triangle_index, real_plane3d const *plane, real epsilon)
{
	connected_triangle *triangle = triangles.get_element(triangle_index);
	long edge0_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[0]);
	long edge1_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[1]);
	long edge2_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[2]);
	bool edge0_split = split_edge_by_plane(edge0_index, plane, epsilon);
	bool edge1_split = split_edge_by_plane(edge1_index, plane, epsilon);
	bool edge2_split = split_edge_by_plane(edge2_index, plane, epsilon);

	bool split = edge0_split || edge1_split || edge2_split;

	return split;
}

void connected_geometry::interpolate_vertex(long new_vertex_index, long vertex0_index, long vertex1_index, real t)
{
	connected_vertex *new_vertex = vertices.get_element(new_vertex_index);
	connected_vertex const *vertex0 = vertices.get_element(vertex0_index);
	connected_vertex const *vertex1 = vertices.get_element(vertex1_index);

	match_assert(THIS_FILE, 1936, t>=0.0f && t<=1.0f);

	for (long texcoord_index = 0; texcoord_index < MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX; texcoord_index++)
	{
		new_vertex->texcoords[texcoord_index].x = (vertex1->texcoords[texcoord_index].x - vertex0->texcoords[texcoord_index].x) * t + vertex0->texcoords[texcoord_index].x;
		new_vertex->texcoords[texcoord_index].y = (vertex1->texcoords[texcoord_index].y - vertex0->texcoords[texcoord_index].y) * t + vertex0->texcoords[texcoord_index].y;
	}

	normals_interpolate(&vertex0->normal, &vertex1->normal, t, &new_vertex->normal);

	for (long tangent_space_index = 0; tangent_space_index < MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY; tangent_space_index++)
	{
		connected_vertex_tangent_space const *tangent_space0 = &vertex0->tangent_spaces[tangent_space_index];
		connected_vertex_tangent_space const *tangent_space1 = &vertex1->tangent_spaces[tangent_space_index];
		connected_vertex_tangent_space *new_tangent_space = &new_vertex->tangent_spaces[tangent_space_index];
		real_vector3d new_binormal;
		real_vector3d new_tangent;
		real_vector3d sum;

		/* an original bug: type and texcoord index are cleared at once */
		new_tangent_space->tangent_space_type = tangent_space0->tangent_space_type == tangent_space1->tangent_space_type ? tangent_space0->tangent_space_type : NONE;
		new_tangent_space->texcoord_index = tangent_space0->texcoord_index == tangent_space1->texcoord_index ? tangent_space0->texcoord_index : NONE;
		csmemset(new_tangent_space, 0, sizeof(*new_tangent_space));

		normals_interpolate(&tangent_space0->binormal, &tangent_space1->binormal, t, &new_binormal);
		normals_interpolate(&tangent_space0->tangent, &tangent_space1->tangent, t, &new_tangent);

		/* put the vector between tangent and binormal back into the tangent plane, and take the two from there again */
		add_vectors3d(&new_binormal, &new_tangent, &sum);
		if (normalize3d(&sum) != 0.0f)
		{
			real_vector3d cross;

			cross_product3d(&sum, &new_vertex->normal, &cross);
			cross_product3d(&new_vertex->normal, &cross, &sum);

			if (normalize3d(&sum) != 0.0f && normalize3d(&cross) != 0.0f)
			{
				if (dot_product3d(&cross, &new_tangent) > dot_product3d(&cross, &new_binormal))
				{
					add_vectors3d(&sum, &cross, &new_tangent);
					subtract_vectors3d(&sum, &cross, &new_binormal);
				}
				else
				{
					subtract_vectors3d(&sum, &cross, &new_tangent);
					add_vectors3d(&sum, &cross, &new_binormal);
				}

				if (normalize3d(&new_binormal) != 0.0f && normalize3d(&new_tangent) != 0.0f)
				{
					new_tangent_space->binormal = new_binormal;
					new_tangent_space->tangent = new_tangent;
				}
			}
		}
	}
}

bool connected_geometry::split_edge_by_plane(long edge_index, real_plane3d const *plane, real epsilon)
{
	long point0_index;
	long point1_index;
	long new_point_index = NONE;
	array_template<long> opposite_point_indices;
	real distance0;
	real distance1;
	bool reversed = false;
	bool split = false;

	match_assert(THIS_FILE, 2055, epsilon>=0.0f);

	{
		connected_edge const *edge = edges.get_element(edge_index);

		point0_index = edge->point_indices[0];
		point1_index = edge->point_indices[1];
	}

	distance0 = plane3d_distance_to_point(plane, &points.get_element(point0_index)->position);
	distance1 = plane3d_distance_to_point(plane, &points.get_element(point1_index)->position);

	/* point 0 is in front of the plane */
	if (distance1 > distance0)
	{
		long point_index;
		real distance;

		distance = distance0;
		distance0 = distance1;
		distance1 = distance;

		point_index = point0_index;
		point0_index = point1_index;
		point1_index = point_index;

		reversed = true;
	}

	if ((distance0 < -epsilon || distance1 < -epsilon) && (distance0 > epsilon || distance1 > epsilon))
	{
		real t = distance0 / (distance0 - distance1);
		long triangle_count = edges.get_element(edge_index)->adjacent_triangle_designators.count;
		connected_point *new_point;
		long new_edge_index = edges.new_element_index();
		long first_new_edge_index = edges.grow(triangle_count);
		long actual_new_edge_count = 0;
		connected_edge *edge = edges.get_element(edge_index);
		connected_edge *new_edge = edges.get_element(new_edge_index);
		long first_new_vertex_index = vertices.grow(triangle_count);
		array_template<connected_vertex_edge> vertex_edges;
		long first_new_triangle_index = triangles.grow(triangle_count);

		new_point_index = points.new_element_index();
		new_point = points.get_element(new_point_index);

		connected_point *point0 = points.get_element(point0_index);
		connected_point *point1 = points.get_element(point1_index);
		real_vector3d vector;

		new_point->section_index = point0->section_index == point1->section_index ? point0->section_index : NONE;
		vector_from_points3d(&point0->position, &point1->position, &vector);
		point_from_line3d(&point0->position, &vector, t, &new_point->position);

		if (!point_on_all_edge_planes(&new_point->position, edge_index) && !force_point_on_all_edge_planes(&new_point->position, edge_index))
		{
			match_vassert(THIS_FILE, 2117, false, "splitting an edge resulted in a point which wasn't on a plane that the original edge was on");
		}

		match_assert(THIS_FILE, 2122, memcmp(point0->node_indices, point1->node_indices, sizeof(point0->node_indices))==0);
		csmemcpy(new_point->node_indices, point0->node_indices, sizeof(new_point->node_indices));
		match_assert(THIS_FILE, 2125, memcmp(point0->node_weights, point1->node_weights, sizeof(point0->node_weights))==0);
		csmemcpy(new_point->node_weights, point0->node_weights, sizeof(new_point->node_weights));

		new_point->adjacent_edge_designators.new_element() = POINT_EDGE_DESIGNATOR(edge_index, !reversed);
		new_point->adjacent_edge_designators.new_element() = POINT_EDGE_DESIGNATOR(new_edge_index, reversed);
		opposite_point_indices.resize(edge->adjacent_triangle_designators.count);

		update_point_edge(point1_index, edge_index, !reversed, new_edge_index);
		edge->point_indices[!reversed] = new_point_index;
		new_edge->section_index = edge->section_index;
		new_edge->point_indices[reversed] = new_point_index;
		new_edge->point_indices[!reversed] = point1_index;
		new_edge->adjacent_triangle_designators.resize(triangle_count);

		for (long triangle_designator_index = 0; triangle_designator_index < edge->adjacent_triangle_designators.count; triangle_designator_index++)
		{
			long triangle_designator = edge->adjacent_triangle_designators.element(triangle_designator_index);
			bool triangle_edge_reversed = EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator);
			bool triangle_reversed = triangle_edge_reversed ^ reversed;
			long triangle_edge_index = EDGE_TRIANGLE_DESIGNATOR_EDGE(triangle_designator);
			long triangle_edge0_index = (triangle_edge_index + !triangle_reversed + 1) % k_edges_per_triangle_count;
			long triangle_edge1_index = (triangle_edge_index + (triangle_reversed ? 1 : 0) + 1) % k_edges_per_triangle_count;
			long triangle_vertex0_index = (triangle_edge_index + (triangle_reversed ? 1 : 0)) % k_vertices_per_triangle_count;
			long triangle_vertex1_index = (triangle_edge_index + !triangle_reversed) % k_vertices_per_triangle_count;
			long triangle_opposite_vertex_index = (triangle_edge_index + 2) % k_vertices_per_triangle_count;
			long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
			long new_triangle_index = first_new_triangle_index + triangle_designator_index;

			connected_triangle *triangle = triangles.get_element(triangle_index);
			connected_triangle *new_triangle = triangles.get_element(new_triangle_index);
			long vertex0_index = triangle->vertex_indices[triangle_vertex0_index];
			long vertex1_index = triangle->vertex_indices[triangle_vertex1_index];
			long opposite_vertex_index = triangle->vertex_indices[triangle_opposite_vertex_index];
			bool new_vertex_created = false;
			long new_vertex_index = find_or_add_vertex(first_new_vertex_index, vertex_edges, vertex0_index, vertex1_index, &new_vertex_created);
			connected_vertex *vertex0 = vertices.get_element(vertex0_index);
			connected_vertex *vertex1 = vertices.get_element(vertex1_index);
			connected_vertex *opposite_vertex = vertices.get_element(opposite_vertex_index);
			long opposite_point_index = opposite_vertex->point_index;
			connected_point *opposite_point = points.get_element(opposite_point_index);
			long edge0_designator = triangle->edge_designators[triangle_edge0_index];
			bool edge0_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(edge0_designator);
			long edge0_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge0_designator);
			long edge1_designator = triangle->edge_designators[triangle_edge1_index];
			bool edge1_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(edge1_designator);
			long edge1_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge1_designator);
			bool new_edge_created = false;
			long split_edge_index = find_or_add_edge(first_new_edge_index, actual_new_edge_count, new_point_index, opposite_point_index, &new_edge_created);

			opposite_point_indices.element(triangle_designator_index) = opposite_point_index;

			/* the edges: the new triangle gets the half beyond the plane and edge 1 */
			new_edge->adjacent_triangle_designators.element(triangle_designator_index) = EDGE_TRIANGLE_DESIGNATOR(new_triangle_index, triangle_edge_index, triangle_edge_reversed);
			update_edge_triangle(edge1_index, triangle_index, triangle_edge1_index, edge1_reversed, new_triangle_index);

			connected_edge *new_edge = edges.get_element(split_edge_index);

			if (new_edge_created)
			{
				new_edge->section_index = triangle->section_index;
				new_edge->point_indices[0] = new_point_index;
				new_edge->point_indices[1] = opposite_point_index;
			}
			else
			{
				if (new_edge->section_index != triangle->section_index)
				{
					new_edge->section_index = NONE;
				}

				match_assert(THIS_FILE, 2265, new_edge->point_indices[0]==new_point_index);
				match_assert(THIS_FILE, 2266, new_edge->point_indices[1]==opposite_point_index);
			}

			new_edge->adjacent_triangle_designators.new_element() = EDGE_TRIANGLE_DESIGNATOR(triangle_index, triangle_edge1_index, triangle_reversed);
			new_edge->adjacent_triangle_designators.new_element() = EDGE_TRIANGLE_DESIGNATOR(new_triangle_index, triangle_edge0_index, !triangle_reversed);

			if (new_edge_created)
			{
				new_point->adjacent_edge_designators.new_element() = POINT_EDGE_DESIGNATOR(split_edge_index, 0);
				opposite_point->adjacent_edge_designators.new_element() = POINT_EDGE_DESIGNATOR(split_edge_index, 1);
			}

			/* the vertices */
			update_vertex_triangle(vertex1_index, triangle_index, triangle_vertex1_index, new_triangle_index);
			opposite_vertex->associated_triangle_designators.new_element() = VERTEX_TRIANGLE_DESIGNATOR(new_triangle_index, triangle_opposite_vertex_index);

			connected_vertex *new_vertex = vertices.get_element(new_vertex_index);

			if (new_vertex_created)
			{
				new_vertex->section_index = NONE;
				new_vertex->material_index = NONE;
				new_vertex->point_index = new_point_index;
				interpolate_vertex(new_vertex_index, vertex0_index, vertex1_index, t);
				new_point->associated_vertex_indices.new_element() = new_vertex_index;
			}
			else
			{
				match_assert(THIS_FILE, 2314, new_vertex->point_index==new_point_index);
			}

			new_vertex->associated_triangle_designators.new_element() = VERTEX_TRIANGLE_DESIGNATOR(triangle_index, triangle_vertex1_index);
			new_vertex->associated_triangle_designators.new_element() = VERTEX_TRIANGLE_DESIGNATOR(new_triangle_index, triangle_vertex0_index);

			/* the triangles */
			triangle->vertex_indices[triangle_vertex1_index] = new_vertex_index;
			match_assert(THIS_FILE, 2325, triangle->vertex_indices[triangle_vertex0_index]==vertex0_index);
			match_assert(THIS_FILE, 2326, triangle->vertex_indices[triangle_opposite_vertex_index]==opposite_vertex_index);
			triangle->edge_designators[triangle_edge1_index] = TRIANGLE_EDGE_DESIGNATOR(split_edge_index, triangle_reversed);

			new_triangle->section_index = triangle->section_index;
			new_triangle->subsection_index = triangle->subsection_index;
			new_triangle->material_index = triangle->material_index;
			new_triangle->vertex_indices[triangle_vertex0_index] = new_vertex_index;
			new_triangle->vertex_indices[triangle_vertex1_index] = vertex1_index;
			new_triangle->vertex_indices[triangle_opposite_vertex_index] = opposite_vertex_index;
			new_triangle->edge_designators[triangle_edge0_index] = TRIANGLE_EDGE_DESIGNATOR(split_edge_index, !triangle_reversed);
			new_triangle->edge_designators[triangle_edge_index] = TRIANGLE_EDGE_DESIGNATOR(new_edge_index, triangle_edge_reversed);
			new_triangle->edge_designators[triangle_edge1_index] = edge1_designator;
			new_triangle->plane_designator = triangle->plane_designator;
		}

		/* triangles can share vertices and edges */
		edges.resize(first_new_edge_index + actual_new_edge_count);
		vertices.resize(first_new_vertex_index + vertex_edges.count);

		match_assert(THIS_FILE, 2400, new_point->associated_vertex_indices.count==vertex_edges.count);
		match_assert(THIS_FILE, 2401, new_point->adjacent_edge_designators.count==2+actual_new_edge_count);

		update_point_associated_section_indices(new_point_index);

		assert_point_is_valid(point0_index);
		assert_point_is_valid(point1_index);

		if (new_point_index != NONE)
		{
			assert_point_is_valid(new_point_index);
		}

		for (long i = 0; i < opposite_point_indices.count; i++)
		{
			assert_point_is_valid(opposite_point_indices.element(i));
		}

		split = true;
	}

	return split;
}

bool connected_geometry::point_on_all_edge_planes(real_point3d const *point, long edge_index)
{
	connected_edge const *edge = edges.get_element(edge_index);
	long triangle_designator_index;

	for (triangle_designator_index = 0; triangle_designator_index < edge->adjacent_triangle_designators.count; triangle_designator_index++)
	{
		connected_triangle const *triangle = triangles.get_element(EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->adjacent_triangle_designators.element(triangle_designator_index)));
		connected_plane const *plane = planes.get_element(TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator));

		if (!plane3d_passes_through_point(&plane->plane, point, PLANE_POINT_EPSILON))
		{
			return false;
		}
	}

	return true;
}

bool connected_geometry::force_point_on_all_edge_planes(real_point3d *point, long edge_index)
{
	array_template<real_plane3d> unique_planes;
	connected_edge const *edge = edges.get_element(edge_index);

	{
		array_template<long> unique_plane_indices;

		for (long i = 0; i < edge->adjacent_triangle_designators.count; i++)
		{
			long plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(triangles.get_element(EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->adjacent_triangle_designators.element(i)))->plane_designator);
			long j;

			for (j = 0; j < unique_plane_indices.count; j++)
			{
				if (unique_plane_indices.element(j) == plane_index)
				{
					break;
				}
			}

			if (j >= unique_plane_indices.count)
			{
				unique_plane_indices.new_element() = plane_index;
				unique_planes.new_element() = planes.get_element(plane_index)->plane;
			}
		}
	}

	switch (unique_planes.count)
	{
	case 1:
		return find_closest_point_on_1plane(point, unique_planes.get_element(0), NULL, point) != false;
	case 2:
		return find_closest_point_on_2planes(point, unique_planes.get_element(0), unique_planes.get_element(1), NULL, NULL, point) != false;
	case 3:
		return find_closest_point_on_3planes(point, unique_planes.get_element(0), unique_planes.get_element(1), unique_planes.get_element(2), NULL, NULL, NULL, point, NULL) != false;
	}

	return false;
}

void connected_geometry::update_point_edge(long point_index, long old_edge_index, long edge_endpoint, long new_edge_index)
{
	connected_point *point = points.get_element(point_index);
	long edge_designator_index;

	for (edge_designator_index = 0; edge_designator_index < point->adjacent_edge_designators.count; edge_designator_index++)
	{
		long edge_designator = point->adjacent_edge_designators.element(edge_designator_index);
		long edge_index = POINT_EDGE_DESIGNATOR_INDEX(edge_designator);

		if (edge_index == old_edge_index)
		{
			match_assert(THIS_FILE, 2512, POINT_EDGE_DESIGNATOR_ENDPOINT(edge_designator)==edge_endpoint);
			point->adjacent_edge_designators.element(edge_designator_index) = POINT_EDGE_DESIGNATOR(new_edge_index, edge_endpoint);
			break;
		}
	}

	match_vassert(THIS_FILE, 2519, edge_designator_index<point->adjacent_edge_designators.count, "point didn't reference old edge");
}

void connected_geometry::update_edge_triangle(long edge_index, long old_triangle_index, long triangle_edge_index, bool triangle_edge_reversed, long new_triangle_index)
{
	connected_edge *edge = edges.get_element(edge_index);
	long triangle_designator_index;

	for (triangle_designator_index = 0; triangle_designator_index < edge->adjacent_triangle_designators.count; triangle_designator_index++)
	{
		long triangle_designator = edge->adjacent_triangle_designators.element(triangle_designator_index);
		long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);

		if (triangle_index == old_triangle_index)
		{
			match_assert(THIS_FILE, 2540, EDGE_TRIANGLE_DESIGNATOR_EDGE(triangle_designator)==triangle_edge_index);
			match_assert(THIS_FILE, 2541, EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator)==triangle_edge_reversed);
			edge->adjacent_triangle_designators.element(triangle_designator_index) = EDGE_TRIANGLE_DESIGNATOR(new_triangle_index, triangle_edge_index, triangle_edge_reversed);
			break;
		}
	}

	match_vassert(THIS_FILE, 2548, triangle_designator_index<edge->adjacent_triangle_designators.count, "edge didn't reference old triangle");
}

void connected_geometry::update_vertex_triangle(long vertex_index, long old_triangle_index, long triangle_vertex_index, long new_triangle_index)
{
	connected_vertex *vertex = vertices.get_element(vertex_index);
	long triangle_designator_index;

	for (triangle_designator_index = 0; triangle_designator_index < vertex->associated_triangle_designators.count; triangle_designator_index++)
	{
		long triangle_designator = vertex->associated_triangle_designators.element(triangle_designator_index);
		long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);

		if (triangle_index == old_triangle_index)
		{
			match_assert(THIS_FILE, 2568, VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator)==triangle_vertex_index);
			vertex->associated_triangle_designators.element(triangle_designator_index) = VERTEX_TRIANGLE_DESIGNATOR(new_triangle_index, triangle_vertex_index);
			break;
		}
	}

	match_vassert(THIS_FILE, 2575, triangle_designator_index<vertex->associated_triangle_designators.count, "vertex didn't reference old triangle");
}

/* the new edges are the edge_count edges from first_edge_index on: their elements already exist */
long connected_geometry::find_or_add_edge(long first_edge_index, long &edge_count, long point0_index, long point1_index, bool *added)
{
	long edge_index;

	for (edge_index = first_edge_index; edge_index < first_edge_index + edge_count; edge_index++)
	{
		connected_edge const *edge = edges.get_element(edge_index);

		if (edge->point_indices[0] == point0_index && edge->point_indices[1] == point1_index)
		{
			*added = false;
			return edge_index;
		}
	}

	*added = true;
	return first_edge_index + edge_count++;
}

long connected_geometry::find_or_add_vertex(long first_vertex_index, array_template<connected_vertex_edge> &vertex_edges, long vertex0_index, long vertex1_index, bool *added)
{
	long vertex_index = NONE;
	long vertex_edge_index;

	for (vertex_edge_index = 0; vertex_edge_index < vertex_edges.count; vertex_edge_index++)
	{
		connected_vertex_edge const *vertex_edge = vertex_edges.get_element(vertex_edge_index);

		if (vertex_edge->vertex0_index == vertex0_index && vertex_edge->vertex1_index == vertex1_index)
		{
			*added = false;
			vertex_index = first_vertex_index + vertex_edge_index;
			break;
		}
	}

	if (vertex_index == NONE)
	{
		long new_vertex_edge_index = vertex_edges.new_element_index();
		connected_vertex_edge *vertex_edge = vertex_edges.get_element(new_vertex_edge_index);

		vertex_edge->vertex0_index = vertex0_index;
		vertex_edge->vertex1_index = vertex1_index;
		vertex_index = first_vertex_index + new_vertex_edge_index;
		*added = true;
	}

	return vertex_index;
}

/* not called; the name is a guess */
real connected_geometry::compute_triangle_area(long triangle_index) const
{
	connected_triangle const *triangle = triangles.get_element(triangle_index);
	real_point3d const *position0 = &points.get_element(vertices.get_element(triangle->vertex_indices[0])->point_index)->position;
	real_point3d const *position1 = &points.get_element(vertices.get_element(triangle->vertex_indices[1])->point_index)->position;
	real_point3d const *position2 = &points.get_element(vertices.get_element(triangle->vertex_indices[2])->point_index)->position;
	real_vector3d vector0;
	real_vector3d vector1;

	vector_from_points3d(position0, position1, &vector0);
	vector_from_points3d(position0, position2, &vector1);

	return cross_product_magnitude3d(&vector0, &vector1) * 0.5f;
}

long connected_geometry::compute_point_section_index(long point_index) const
{
	connected_point const *point = points.get_element(point_index);
	long section_index = NONE;

	match_assert(THIS_FILE, 2673, !is_point_discarded(point_index));
	match_assert(THIS_FILE, 2674, point->associated_vertex_indices.count>0);

	for (long i = 0; i < point->associated_vertex_indices.count; i++)
	{
		long vertex_index = point->associated_vertex_indices.element(i);
		connected_vertex const *vertex = vertices.get_element(vertex_index);

		match_assert(THIS_FILE, 2681, !is_vertex_discarded(vertex_index));
		match_assert(THIS_FILE, 2682, vertex->section_index==NONE || sections.is_valid_index(vertex->section_index));

		if (i == 0)
		{
			section_index = vertex->section_index;
		}

		if (section_index != vertex->section_index)
		{
			section_index = NONE;
		}
	}

	return section_index;
}

long connected_geometry::compute_vertex_section_index(long vertex_index) const
{
	connected_vertex const *vertex = vertices.get_element(vertex_index);
	long section_index = NONE;

	match_assert(THIS_FILE, 2739, !is_vertex_discarded(vertex_index));
	match_assert(THIS_FILE, 2740, vertex->associated_triangle_designators.count>0);

	for (long i = 0; i < vertex->associated_triangle_designators.count; i++)
	{
		long triangle_designator = vertex->associated_triangle_designators.element(i);
		long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
		connected_triangle const *triangle = triangles.get_element(triangle_index);

		match_assert(THIS_FILE, 2748, !is_triangle_discarded(triangle_index));
		match_assert(THIS_FILE, 2749, sections.is_valid_index(triangle->section_index));

		if (i == 0)
		{
			section_index = triangle->section_index;
		}

		if (section_index != triangle->section_index)
		{
			section_index = NONE;
		}
	}

	return section_index;
}

long connected_geometry::compute_vertex_material_index(long vertex_index) const
{
	connected_vertex const *vertex = vertices.get_element(vertex_index);
	long material_index = NONE;

	match_assert(THIS_FILE, 2773, !is_vertex_discarded(vertex_index));
	match_assert(THIS_FILE, 2774, vertex->associated_triangle_designators.count>0);

	for (long i = 0; i < vertex->associated_triangle_designators.count; i++)
	{
		long triangle_designator = vertex->associated_triangle_designators.element(i);
		long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
		connected_triangle const *triangle = triangles.get_element(triangle_index);

		match_assert(THIS_FILE, 2782, !is_triangle_discarded(triangle_index));
		match_assert(THIS_FILE, 2783, materials.is_valid_index(triangle->material_index));

		if (i == 0)
		{
			material_index = triangle->material_index;
		}

		if (material_index != triangle->material_index)
		{
			material_index = NONE;
		}
	}

	return material_index;
}

long connected_geometry::compute_edge_section_index(long edge_index) const
{
	connected_edge const *edge = edges.get_element(edge_index);
	long section_index = NONE;

	match_assert(THIS_FILE, 2807, !is_edge_discarded(edge_index));
	match_assert(THIS_FILE, 2808, edge->adjacent_triangle_designators.count>0);

	for (long i = 0; i < edge->adjacent_triangle_designators.count; i++)
	{
		long triangle_designator = edge->adjacent_triangle_designators.element(i);
		long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
		connected_triangle const *triangle = triangles.get_element(triangle_index);

		match_assert(THIS_FILE, 2816, !is_triangle_discarded(triangle_index));
		match_assert(THIS_FILE, 2817, sections.is_valid_index(triangle->section_index));

		if (i == 0)
		{
			section_index = triangle->section_index;
		}

		if (section_index != triangle->section_index)
		{
			section_index = NONE;
		}
	}

	return section_index;
}

void connected_geometry::update_point_associated_section_indices(long point_index)
{
	connected_point *point = points.get_element(point_index);

	for (long i = 0; i < point->associated_vertex_indices.count; i++)
	{
		long vertex_index = point->associated_vertex_indices.element(i);

		update_vertex_associated_indices(vertex_index);
	}

	if (TEST_FLAG(status_flags, _connected_geometry_status_built_edges_bit))
	{
		match_assert(THIS_FILE, 2866, !is_point_discarded(point_index));
		match_assert(THIS_FILE, 2867, point->adjacent_edge_designators.count>0);

		for (long i = 0; i < point->adjacent_edge_designators.count; i++)
		{
			long edge_designator = point->adjacent_edge_designators.element(i);
			long edge_index = POINT_EDGE_DESIGNATOR_INDEX(edge_designator);
			connected_edge *edge = edges.get_element(edge_index);

			edge->section_index = compute_edge_section_index(edge_index);
		}
	}

	point->section_index = compute_point_section_index(point_index);
}

void connected_geometry::update_triangle_associated_section_indices(long triangle_index)
{
	connected_triangle const *triangle = triangles.get_element(triangle_index);

	if (TEST_FLAG(status_flags, _connected_geometry_status_built_edges_bit))
	{
		for (long i = 0; i < k_edges_per_triangle_count; i++)
		{
			long edge_designator = triangle->edge_designators[i];
			long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
			connected_edge *edge = edges.get_element(edge_index);

			edge->section_index = compute_edge_section_index(edge_index);
		}
	}

	for (long i = 0; i < k_vertices_per_triangle_count; i++)
	{
		long vertex_index = triangle->vertex_indices[i];
		connected_vertex *vertex = vertices.get_element(vertex_index);
		connected_point *point = points.get_element(vertex->point_index);

		update_vertex_associated_indices(vertex_index);
		point->section_index = compute_point_section_index(vertex->point_index);
	}
}

void connected_geometry::remove_section_status_relation(unsigned long status_flags)
{
	long section_index;

	match_assert(THIS_FILE, 2930, VALID_BITS(status_flags, NUMBER_OF_CONNECTED_GEOMETRY_STATUS_RELATION_FLAGS));

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		connected_section *section = sections.get_element(section_index);

		if (TEST_FLAG(status_flags, _connected_geometry_status_points_sorted_by_section_bit))
		{
			section->first_point_index = NONE;
			section->point_count = 0;
		}

		if (TEST_FLAG(status_flags, _connected_geometry_status_vertices_sorted_by_section_bit))
		{
			section->first_vertex_index = NONE;
			section->vertex_count = 0;
		}

		if (TEST_FLAG(status_flags, _connected_geometry_status_edges_sorted_by_section_bit))
		{
			section->first_edge_index = NONE;
			section->edge_count = 0;
		}

		if (TEST_FLAG(status_flags, _connected_geometry_status_triangles_sorted_by_section_bit))
		{
			section->first_triangle_index = NONE;
			section->triangle_count = 0;
		}
	}

	this->status_flags &= ~status_flags;
}

void connected_geometry::reorganize_section_status_relation(unsigned long status_flags, array_template<long> *point_remap_table, array_template<long> *vertex_remap_table, array_template<long> *edge_remap_table, array_template<long> *triangle_remap_table)
{
	unsigned long new_status_flags = status_flags & ~this->status_flags;
	array_template<long> inverse_map_table;
	array_template<long> forward_map_table;
	long index;

	match_assert(THIS_FILE, 3009, VALID_BITS(status_flags, NUMBER_OF_CONNECTED_GEOMETRY_STATUS_RELATION_FLAGS));
	match_vassert(THIS_FILE, 3014, !TEST_FLAG(status_flags, _connected_geometry_status_points_separated_by_section_bit) &&
		!TEST_FLAG(status_flags, _connected_geometry_status_edges_separated_by_section_bit) &&
		!TEST_FLAG(status_flags, _connected_geometry_status_triangles_separated_by_section_bit), "unsupported: don't know how to do separation-by-section here");

	progress_new(c_string_resource(5078).c_str());
	csmemset(&separation_diagnostics, 0, sizeof(separation_diagnostics));

	if (TEST_FLAG(new_status_flags, _connected_geometry_status_vertices_separated_by_section_bit))
	{
		long original_vertex_count = vertices.count;

		for (long vertex_index = 0; vertex_index < vertices.count; vertex_index++)
		{
			connected_vertex *vertex = vertices.get_element(vertex_index);
			long new_vertex_index = NONE;

			if (vertex->section_index == NONE)
			{
				connected_point *point = points.get_element(vertex->point_index);
				long section_index = NONE;
				long first_section_index = NONE;
				long i;

				vertex->associated_triangle_designators.sort(compare_triangle_designators_by_section, this);

				for (i = 0; i < vertex->associated_triangle_designators.count; i++)
				{
					long triangle_designator = vertex->associated_triangle_designators.element(i);
					long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
					long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);
					connected_triangle *triangle = triangles.get_element(triangle_index);

					match_assert(THIS_FILE, 3048, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);

					if (section_index != triangle->section_index)
					{
						if (section_index != NONE)
						{
							connected_vertex *new_vertex;

							new_vertex_index = vertices.new_element_index();
							new_vertex = vertices.get_element(new_vertex_index);
							vertex = vertices.get_element(vertex_index);
							copy_vertex_data(new_vertex, vertex);
							new_vertex->section_index = triangle->section_index;
							point->associated_vertex_indices.new_element() = new_vertex_index;
						}
						else
						{
							vertex->section_index = triangle->section_index;
							first_section_index = triangle->section_index;
						}

						section_index = triangle->section_index;
					}

					if (new_vertex_index != NONE)
					{
						connected_vertex *new_vertex = vertices.get_element(new_vertex_index);

						match_assert(THIS_FILE, 3085, triangle->vertex_indices[triangle_vertex]==vertex_index);
						triangle->vertex_indices[triangle_vertex] = new_vertex_index;
						new_vertex->associated_triangle_designators.new_element() = triangle_designator;
					}
				}

				match_assert(THIS_FILE, 3091, sections.is_valid_index(first_section_index));

				for (i = vertex->associated_triangle_designators.count - 1; i >= 0; i--)
				{
					long triangle_designator = vertex->associated_triangle_designators.element(i);
					long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
					connected_triangle const *triangle = triangles.get_element(triangle_index);

					if (triangle->section_index != first_section_index)
					{
						vertex->associated_triangle_designators.delete_element(i);
					}
				}

				update_vertex_associated_indices(vertex_index);
			}
			else if (vertex_index >= original_vertex_count)
			{
				update_vertex_associated_indices(vertex_index);
			}
		}

		if (vertices.count > original_vertex_count)
		{
			unsigned long invalid_status_flags = FLAG(_connected_geometry_status_vertices_sorted_by_section_bit) |
				FLAG(_connected_geometry_status_edges_sorted_by_section_bit) |
				FLAG(_connected_geometry_status_triangles_sorted_by_section_bit);

			remove_section_status_relation(invalid_status_flags);
			new_status_flags |= status_flags & invalid_status_flags;
			separation_diagnostics.vertices_separated_by_section += vertices.count - original_vertex_count;
		}
	}

	if (TEST_FLAG(new_status_flags, _connected_geometry_status_vertices_separated_by_material_bit))
	{
		long original_vertex_count = vertices.count;
		long vertex_index;

		/* a transparent material gets a copy for each plane, for sorting */
		if (TEST_FLAG(parameter_flags, _connected_geometry_parameter_separate_transparent_materials_by_plane_bit) && triangles.count > 0)
		{
			long i = 0;
			long material_index = NONE;
			long plane_designator = NONE;
			array_template<long> inverse_mapping;

			inverse_mapping.resize(triangles.count);
			for (i = 0; i < triangles.count; i++)
			{
				*inverse_mapping.get_element(i) = i;
			}
			inverse_mapping.sort(compare_triangle_indices_by_transparent_material, this);

			material_index = triangles.get_element(inverse_mapping.element(0))->material_index;
			plane_designator = triangles.get_element(inverse_mapping.element(0))->plane_designator;
			long new_material_index = material_index;

			for (i = 0; i < triangles.count; i++)
			{
				connected_triangle *triangle = triangles.get_element(inverse_mapping.element(i));
				connected_material *material = materials.get_element(triangle->material_index);

				if (TEST_FLAG(material->flags, _connected_material_render_transparent_bit))
				{
					if (material_index == triangle->material_index)
					{
						if (plane_designator != triangle->plane_designator)
						{
							connected_material temporary_material;

							copy_material_data(&temporary_material, material);
							new_material_index = add_material(temporary_material.type, temporary_material.flags, temporary_material.texcoord_usage, temporary_material.name, temporary_material.shader_group_tag, temporary_material.shader_tag_path, temporary_material.material_permutation_index, &temporary_material.properties);
							material = materials.get_element(new_material_index);
						}

						material_index = triangle->material_index;
						plane_designator = triangle->plane_designator;

						if (new_material_index != triangle->material_index)
						{
							for (unsigned long triangle_vertex = 0; triangle_vertex < k_vertices_per_triangle_count; triangle_vertex++)
							{
								if (triangle->vertex_indices[triangle_vertex] != NONE)
								{
									connected_vertex *vertex = vertices.get_element(triangle->vertex_indices[triangle_vertex]);

									vertex->material_index = NONE;
								}
							}

							triangle->material_index = new_material_index;
						}
					}
					else
					{
						material_index = triangle->material_index;
						plane_designator = triangle->plane_designator;
						new_material_index = material_index;
					}

					material->plane_designator = plane_designator;
				}
				else
				{
					break;
				}
			}
		}

		for (vertex_index = 0; vertex_index < vertices.count; vertex_index++)
		{
			connected_vertex *vertex = vertices.get_element(vertex_index);
			long new_vertex_index = NONE;

			if (vertex->material_index == NONE)
			{
				connected_point *point = points.get_element(vertex->point_index);
				long material_index = NONE;
				long first_material_index = NONE;
				long i;

				vertex->associated_triangle_designators.sort(compare_triangle_designators_by_material, this);

				for (i = 0; i < vertex->associated_triangle_designators.count; i++)
				{
					long triangle_designator = vertex->associated_triangle_designators.element(i);
					long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
					long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);
					connected_triangle *triangle = triangles.get_element(triangle_index);

					match_assert(THIS_FILE, 3244, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);

					if (material_index != triangle->material_index)
					{
						if (material_index != NONE)
						{
							connected_vertex *new_vertex;

							new_vertex_index = vertices.new_element_index();
							new_vertex = vertices.get_element(new_vertex_index);
							vertex = vertices.get_element(vertex_index);
							copy_vertex_data(new_vertex, vertex);
							new_vertex->material_index = triangle->material_index;
							point->associated_vertex_indices.new_element() = new_vertex_index;
						}
						else
						{
							vertex->material_index = triangle->material_index;
							first_material_index = triangle->material_index;
						}

						material_index = triangle->material_index;
					}

					if (new_vertex_index != NONE)
					{
						connected_vertex *new_vertex = vertices.get_element(new_vertex_index);

						match_assert(THIS_FILE, 3281, triangle->vertex_indices[triangle_vertex]==vertex_index);
						triangle->vertex_indices[triangle_vertex] = new_vertex_index;
						new_vertex->associated_triangle_designators.new_element() = triangle_designator;
					}
				}

				match_assert(THIS_FILE, 3287, materials.is_valid_index(first_material_index));

				for (i = vertex->associated_triangle_designators.count - 1; i >= 0; i--)
				{
					long triangle_designator = vertex->associated_triangle_designators.element(i);
					long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
					connected_triangle const *triangle = triangles.get_element(triangle_index);

					if (triangle->material_index != first_material_index)
					{
						vertex->associated_triangle_designators.delete_element(i);
					}
				}

				update_vertex_associated_indices(vertex_index);
			}
			else if (vertex_index >= original_vertex_count)
			{
				update_vertex_associated_indices(vertex_index);
			}
		}

		if (vertices.count > original_vertex_count)
		{
			unsigned long invalid_status_flags = FLAG(_connected_geometry_status_vertices_sorted_by_section_bit) |
				FLAG(_connected_geometry_status_edges_sorted_by_section_bit) |
				FLAG(_connected_geometry_status_triangles_sorted_by_section_bit);

			remove_section_status_relation(invalid_status_flags);
			new_status_flags |= status_flags & invalid_status_flags;
			/* an original bug: this counts them as separated by section */
			separation_diagnostics.vertices_separated_by_section += vertices.count - original_vertex_count;
		}
	}

	if (TEST_FLAG(new_status_flags, _connected_geometry_status_points_sorted_by_section_bit))
	{
		connected_section *section = NULL;
		long section_index = NONE;

		inverse_map_table.resize(points.count);
		forward_map_table.resize(points.count);
		points.map_sort(compare_points_by_section, this, &inverse_map_table, &forward_map_table);

		for (index = 0; index < points.count; index++)
		{
			connected_point *point = points.get_element(index);

			match_assert(THIS_FILE, 3341, point->section_index>=section_index);

			if (point->section_index > section_index)
			{
				do
				{
					section_index++;
					section = sections.get_element(section_index);
					section->first_point_index = NONE;
					section->point_count = 0;
				} while (section_index < point->section_index);

				match_assert(THIS_FILE, 3353, section);

				section->first_point_index = index;
				section->point_count = 0;
			}

			if (section)
			{
				section->point_count++;
			}

			if (point->section_index != NONE)
			{
				connected_section const *point_section = sections.get_element(point->section_index);

				match_assert(THIS_FILE, 3368, section->first_point_index!=NONE && section->first_point_index<=index);
				match_assert(THIS_FILE, 3369, index<section->first_point_index + section->point_count);
			}
		}

		for (index = 0; index < vertices.count; index++)
		{
			connected_vertex *vertex = vertices.get_element(index);

			vertex->point_index = forward_map_table.element(vertex->point_index);
		}

		for (index = 0; index < edges.count; index++)
		{
			connected_edge *edge = edges.get_element(index);

			edge->point_indices[0] = forward_map_table.element(edge->point_indices[0]);
			edge->point_indices[1] = forward_map_table.element(edge->point_indices[1]);
		}

		if (point_remap_table)
		{
			point_remap_table->swap(&forward_map_table);
		}
	}

	if (TEST_FLAG(new_status_flags, _connected_geometry_status_vertices_sorted_by_section_bit))
	{
		connected_section *section = NULL;
		long section_index = NONE;

		inverse_map_table.resize(vertices.count);
		forward_map_table.resize(vertices.count);
		vertices.map_sort(compare_vertices_by_section, this, &inverse_map_table, &forward_map_table);

		for (index = 0; index < vertices.count; index++)
		{
			connected_vertex *vertex = vertices.get_element(index);

			match_assert(THIS_FILE, 3410, vertex->section_index>=section_index);

			if (vertex->section_index > section_index)
			{
				do
				{
					section_index++;
					section = sections.get_element(section_index);
					section->first_vertex_index = NONE;
					section->vertex_count = 0;
				} while (section_index < vertex->section_index);

				match_assert(THIS_FILE, 3422, section);

				section->first_vertex_index = index;
				section->vertex_count = 0;
			}

			if (section)
			{
				section->vertex_count++;
			}

			if (vertex->section_index != NONE)
			{
				connected_section const *vertex_section = sections.get_element(vertex->section_index);

				match_assert(THIS_FILE, 3437, section->first_vertex_index!=NONE && section->first_vertex_index<=index);
				match_assert(THIS_FILE, 3438, index<section->first_vertex_index + section->vertex_count);
			}
		}

		for (index = 0; index < points.count; index++)
		{
			connected_point *point = points.get_element(index);

			remap_index_array(&point->associated_vertex_indices, &forward_map_table);
		}

		for (index = 0; index < triangles.count; index++)
		{
			connected_triangle *triangle = triangles.get_element(index);

			triangle->vertex_indices[0] = forward_map_table.element(triangle->vertex_indices[0]);
			triangle->vertex_indices[1] = forward_map_table.element(triangle->vertex_indices[1]);
			triangle->vertex_indices[2] = forward_map_table.element(triangle->vertex_indices[2]);
		}

		if (vertex_remap_table)
		{
			vertex_remap_table->swap(&forward_map_table);
		}
	}

	if (TEST_FLAG(new_status_flags, _connected_geometry_status_edges_sorted_by_section_bit))
	{
		connected_section *section = NULL;
		long section_index = NONE;

		inverse_map_table.resize(edges.count);
		forward_map_table.resize(edges.count);
		edges.map_sort(compare_edges_by_section, this, &inverse_map_table, &forward_map_table);

		for (index = 0; index < edges.count; index++)
		{
			connected_edge *edge = edges.get_element(index);

			match_assert(THIS_FILE, 3480, edge->section_index>=section_index);

			if (edge->section_index > section_index)
			{
				do
				{
					section_index++;
					section = sections.get_element(section_index);
					section->first_edge_index = NONE;
					section->edge_count = 0;
				} while (section_index < edge->section_index);

				match_assert(THIS_FILE, 3492, section);

				section->first_edge_index = index;
				section->edge_count = 0;
			}

			if (section)
			{
				section->edge_count++;
			}

			if (edge->section_index != NONE)
			{
				connected_section const *edge_section = sections.get_element(edge->section_index);

				match_assert(THIS_FILE, 3507, section->first_edge_index!=NONE && section->first_edge_index<=index);
				match_assert(THIS_FILE, 3508, index<section->first_edge_index + section->edge_count);
			}
		}

		for (index = 0; index < points.count; index++)
		{
			connected_point *point = points.get_element(index);

			remap_designator_array(&point->adjacent_edge_designators, POINT_EDGE_DESIGNATOR_INDEX_MASK, &forward_map_table);
		}

		for (index = 0; index < triangles.count; index++)
		{
			connected_triangle *triangle = triangles.get_element(index);

			triangle->edge_designators[0] = remap_designator(triangle->edge_designators[0], TRIANGLE_EDGE_DESIGNATOR_INDEX_MASK, &forward_map_table);
			triangle->edge_designators[1] = remap_designator(triangle->edge_designators[1], TRIANGLE_EDGE_DESIGNATOR_INDEX_MASK, &forward_map_table);
			triangle->edge_designators[2] = remap_designator(triangle->edge_designators[2], TRIANGLE_EDGE_DESIGNATOR_INDEX_MASK, &forward_map_table);
		}

		if (edge_remap_table)
		{
			edge_remap_table->swap(&forward_map_table);
		}
	}

	if (TEST_FLAG(new_status_flags, _connected_geometry_status_triangles_sorted_by_section_bit))
	{
		connected_section *section = NULL;
		long section_index = NONE;

		inverse_map_table.resize(triangles.count);
		forward_map_table.resize(triangles.count);
		triangles.map_sort(compare_triangles_by_section, this, &inverse_map_table, &forward_map_table);

		for (index = 0; index < triangles.count; index++)
		{
			connected_triangle *triangle = triangles.get_element(index);

			match_assert(THIS_FILE, 3550, triangle->section_index>=section_index);

			if (triangle->section_index > section_index)
			{
				do
				{
					section_index++;
					section = sections.get_element(section_index);
					section->first_triangle_index = NONE;
					section->triangle_count = 0;
				} while (section_index < triangle->section_index);

				match_assert(THIS_FILE, 3562, section);

				section->first_triangle_index = index;
				section->triangle_count = 0;
			}

			if (section)
			{
				section->triangle_count++;
			}

			if (triangle->section_index != NONE)
			{
				connected_section const *triangle_section = sections.get_element(triangle->section_index);

				match_assert(THIS_FILE, 3577, (section->first_triangle_index!=NONE && section->first_triangle_index<=index));
				match_assert(THIS_FILE, 3578, index<section->first_triangle_index + section->triangle_count);
			}
		}

		for (index = 0; index < vertices.count; index++)
		{
			connected_vertex *vertex = vertices.get_element(index);

			remap_designator_array(&vertex->associated_triangle_designators, VERTEX_TRIANGLE_DESIGNATOR_INDEX_MASK, &forward_map_table);
		}

		for (index = 0; index < edges.count; index++)
		{
			connected_edge *edge = edges.get_element(index);

			remap_designator_array(&edge->adjacent_triangle_designators, EDGE_TRIANGLE_DESIGNATOR_INDEX_MASK, &forward_map_table);
		}

		if (triangle_remap_table)
		{
			triangle_remap_table->swap(&forward_map_table);
		}
	}

	this->status_flags |= status_flags;
	progress_done();

	if (TEST_FLAG(parameter_flags, _connected_geometry_parameter_verbose_bit))
	{
		wprintf(c_string_resource(3472).c_str(),
			separation_diagnostics.vertices_separated_by_section,
			separation_diagnostics.vertices_separated_by_material);
	}
}

/* the transparent ones first, by material and plane */
bool connected_geometry::compare_triangle_indices_by_transparent_material(long const *a, long const *b, void const *_this)
{
	connected_geometry const *geometry = static_cast<connected_geometry const *>(_this);
	connected_triangle const *triangle_a = geometry->triangles.get_element(*a);
	connected_triangle const *triangle_b = geometry->triangles.get_element(*b);
	connected_material const *material_a = geometry->materials.get_element(triangle_a->material_index);
	connected_material const *material_b = geometry->materials.get_element(triangle_b->material_index);

	if (TEST_FLAG(material_a->flags, _connected_material_render_transparent_bit) != TEST_FLAG(material_b->flags, _connected_material_render_transparent_bit))
	{
		return TEST_FLAG(material_b->flags, _connected_material_render_transparent_bit);
	}
	if (triangle_a->material_index != triangle_b->material_index)
	{
		return triangle_a->material_index > triangle_b->material_index;
	}

	return triangle_a->plane_designator > triangle_b->plane_designator;
}

bool connected_geometry::compare_regions(connected_region const *a, connected_region const *b, void const *data)
{
	return wcscmp(a->name, b->name) > 0;
}

bool connected_geometry::compare_points_by_section(connected_point const *a, connected_point const *b, void const *_this)
{
	return a->section_index > b->section_index;
}

bool connected_geometry::compare_vertices_by_section(connected_vertex const *a, connected_vertex const *b, void const *_this)
{
	return a->section_index > b->section_index;
}

bool connected_geometry::compare_edges_by_section(connected_edge const *a, connected_edge const *b, void const *_this)
{
	return a->section_index > b->section_index;
}

bool connected_geometry::compare_triangles_by_section(connected_triangle const *a, connected_triangle const *b, void const *_this)
{
	return a->section_index > b->section_index;
}

bool connected_geometry::compare_triangle_designators_by_section(long const *a, long const *b, void const *data)
{
	connected_geometry const *_this = static_cast<connected_geometry const *>(data);
	long triangle_index_a = VERTEX_TRIANGLE_DESIGNATOR_INDEX(*a);
	long triangle_index_b = VERTEX_TRIANGLE_DESIGNATOR_INDEX(*b);

	match_assert(THIS_FILE, 3671, _this);

	connected_triangle const *triangle_a = _this->triangles.get_element(triangle_index_a);
	connected_triangle const *triangle_b = _this->triangles.get_element(triangle_index_b);

	return triangle_a->section_index > triangle_b->section_index;
}

bool connected_geometry::compare_triangle_designators_by_material(long const *a, long const *b, void const *data)
{
	connected_geometry const *_this = static_cast<connected_geometry const *>(data);
	long triangle_index_a = VERTEX_TRIANGLE_DESIGNATOR_INDEX(*a);
	long triangle_index_b = VERTEX_TRIANGLE_DESIGNATOR_INDEX(*b);

	match_assert(THIS_FILE, 3690, _this);

	connected_triangle const *triangle_a = _this->triangles.get_element(triangle_index_a);
	connected_triangle const *triangle_b = _this->triangles.get_element(triangle_index_b);

	return triangle_a->material_index > triangle_b->material_index;
}

void connected_geometry::copy_point_data(connected_point *dest, connected_point const *src) const
{
	match_assert(THIS_FILE, 3704, dest);
	match_assert(THIS_FILE, 3705, src);

	dest->section_index = src->section_index;
	dest->position = src->position;
	csmemcpy(dest->node_indices, src->node_indices, sizeof(dest->node_indices));
	csmemcpy(dest->node_weights, src->node_weights, sizeof(dest->node_weights));
	dest->precise = src->precise;
}

void connected_geometry::copy_vertex_data(connected_vertex *dest, connected_vertex const *src) const
{
	match_assert(THIS_FILE, 3720, dest);
	match_assert(THIS_FILE, 3721, src);

	dest->section_index = src->section_index;
	dest->material_index = src->material_index;
	dest->point_index = src->point_index;
	dest->normal = src->normal;
	csmemcpy(dest->texcoords, src->texcoords, sizeof(dest->texcoords));
	csmemcpy(dest->tangent_spaces, src->tangent_spaces, sizeof(dest->tangent_spaces));
	dest->precise = src->precise;
}

void connected_geometry::copy_edge_data(connected_edge *dest, connected_edge const *src) const
{
	match_assert(THIS_FILE, 3738, dest);
	match_assert(THIS_FILE, 3739, src);

	dest->section_index = src->section_index;
	csmemcpy(dest->point_indices, src->point_indices, sizeof(dest->point_indices));
}

void connected_geometry::copy_triangle_data(connected_triangle *dest, connected_triangle const *src) const
{
	match_assert(THIS_FILE, 3751, dest);
	match_assert(THIS_FILE, 3752, src);

	dest->section_index = src->section_index;
	dest->subsection_index = src->subsection_index;
	dest->most_influential_node_index = src->most_influential_node_index;
	dest->material_index = src->material_index;
	dest->plane_designator = src->plane_designator;
	csmemcpy(dest->vertex_indices, src->vertex_indices, sizeof(dest->vertex_indices));
	csmemcpy(dest->edge_designators, src->edge_designators, sizeof(dest->edge_designators));
}

void connected_geometry::move_point(connected_point *dest, connected_point *src) const
{
	match_assert(THIS_FILE, 3769, dest);
	match_assert(THIS_FILE, 3770, src);

	copy_point_data(dest, src);
	src->associated_vertex_indices.move_from(&dest->associated_vertex_indices);
	src->adjacent_edge_designators.move_from(&dest->adjacent_edge_designators);
}

void connected_geometry::move_vertex(connected_vertex *dest, connected_vertex *src) const
{
	match_assert(THIS_FILE, 3783, dest);
	match_assert(THIS_FILE, 3784, src);

	copy_vertex_data(dest, src);
	src->associated_triangle_designators.move_from(&dest->associated_triangle_designators);
}

void connected_geometry::move_edge(connected_edge *dest, connected_edge *src) const
{
	match_assert(THIS_FILE, 3796, dest);
	match_assert(THIS_FILE, 3797, src);

	copy_edge_data(dest, src);
	src->adjacent_triangle_designators.move_from(&dest->adjacent_triangle_designators);
}

void connected_geometry::move_triangle(connected_triangle *dest, connected_triangle *src) const
{
	match_assert(THIS_FILE, 3809, dest);
	match_assert(THIS_FILE, 3810, src);

	copy_triangle_data(dest, src);
}

void connected_geometry::connect_triangle_to_vertex(long triangle_designator, long from_vertex_index, long to_vertex_index)
{
	long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
	long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);
	connected_triangle *triangle = triangles.get_element(triangle_index);
	connected_vertex *from_vertex = vertices.get_element(from_vertex_index);
	connected_vertex *to_vertex = vertices.get_element(to_vertex_index);
	bool deleted;

	match_assert(THIS_FILE, 3832, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);
	match_assert(THIS_FILE, 3833, triangle->vertex_indices[triangle_vertex]==from_vertex_index);

	deleted = delete_vertex_triangle_designator(from_vertex_index, triangle_designator);
	match_assert(THIS_FILE, 3836, deleted);

	to_vertex->associated_triangle_designators.new_element() = triangle_designator;
	triangle->vertex_indices[triangle_vertex] = to_vertex_index;
}

void connected_geometry::merge_point(long from_point_index, long to_point_index)
{
	connected_point const *from_point = points.get_element(from_point_index);
	connected_point *to_point = points.get_element(to_point_index);
	long to_vertex_count = to_point->associated_vertex_indices.count;
	long to_edge_count = to_point->adjacent_edge_designators.count;
	long vertex_number;
	long edge_number;

	match_assert(THIS_FILE, 3856, !is_point_discarded(from_point_index));
	match_assert(THIS_FILE, 3857, !is_point_discarded(to_point_index));

	to_point->associated_vertex_indices.resize_fill(to_vertex_count + from_point->associated_vertex_indices.count, NONE);
	for (vertex_number = 0; vertex_number < from_point->associated_vertex_indices.count; vertex_number++)
	{
		long vertex_index = from_point->associated_vertex_indices.element(vertex_number);
		connected_vertex *vertex = vertices.get_element(vertex_index);

		match_assert(THIS_FILE, 3868, vertex->point_index==from_point_index);
		match_assert(THIS_FILE, 3869, !check_index_reference_exists(&to_point->associated_vertex_indices, vertex_index));

		vertex->point_index = to_point_index;
		to_point->associated_vertex_indices.element(to_vertex_count + vertex_number) = vertex_index;
		if (to_point->section_index != from_point->section_index)
		{
			to_point->section_index = NONE;
		}
	}

	to_point->adjacent_edge_designators.resize(to_edge_count + from_point->adjacent_edge_designators.count);
	for (edge_number = 0; edge_number < from_point->adjacent_edge_designators.count; edge_number++)
	{
		unsigned long edge_designator = from_point->adjacent_edge_designators.element(edge_number);
		long edge_index = POINT_EDGE_DESIGNATOR_INDEX(edge_designator);
		long edge_endpoint = POINT_EDGE_DESIGNATOR_ENDPOINT(edge_designator);
		connected_edge *edge = edges.get_element(edge_index);

		match_assert(THIS_FILE, 3892, edge_endpoint>=0 && edge_endpoint<k_vertices_per_line_count);
		match_assert(THIS_FILE, 3893, edge->point_indices[edge_endpoint]==from_point_index);
		match_assert(THIS_FILE, 3894, !check_designator_reference_exists(&to_point->adjacent_edge_designators, POINT_EDGE_DESIGNATOR_INDEX_MASK, edge_index));

		if (edge->point_indices[1 - edge_endpoint] != to_point_index)
		{
			edge->point_indices[edge_endpoint] = to_point_index;
			to_point->adjacent_edge_designators.element(to_edge_count + edge_number) = edge_designator;
		}
		else
		{
			match_vassert(THIS_FILE, 3905, false, "unsupported use of weld_point after edges have been built");
		}
	}

	if (from_point->precise)
	{
		to_point->precise = true;
	}

	mark_point_as_discarded(from_point_index);
}

void connected_geometry::merge_vertex(long from_vertex_index, long to_vertex_index)
{
	connected_vertex const *from_vertex = vertices.get_element(from_vertex_index);
	connected_vertex *to_vertex = vertices.get_element(to_vertex_index);
	long to_triangle_count = to_vertex->associated_triangle_designators.count;

	match_assert(THIS_FILE, 3931, !is_vertex_discarded(from_vertex_index));
	match_assert(THIS_FILE, 3932, !is_vertex_discarded(to_vertex_index));
	match_assert(THIS_FILE, 3935, from_vertex->point_index==to_vertex->point_index);

	to_vertex->associated_triangle_designators.resize_fill(to_triangle_count + from_vertex->associated_triangle_designators.count, NONE);
	for (long i = 0; i < from_vertex->associated_triangle_designators.count; i++)
	{
		unsigned long triangle_designator = from_vertex->associated_triangle_designators.element(i);
		long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
		long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);
		connected_triangle *triangle = triangles.get_element(triangle_index);

		match_assert(THIS_FILE, 3948, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);
		match_assert(THIS_FILE, 3949, triangle->vertex_indices[triangle_vertex]==from_vertex_index);
		match_assert(THIS_FILE, 3950, !check_index_reference_exists(&to_vertex->associated_triangle_designators, triangle_designator));

		triangle->vertex_indices[triangle_vertex] = to_vertex_index;
		to_vertex->associated_triangle_designators.element(to_triangle_count + i) = triangle_designator;
	}

	delete_point_vertex_index(from_vertex->point_index, from_vertex_index);
	mark_vertex_as_discarded(from_vertex_index);
	update_vertex_associated_indices(to_vertex_index);
}

bool connected_geometry::compare_node_weighting(long const *const node_indices_a, real const *const node_weights_a, long const *const node_indices_b, real const *const node_weights_b, real epsilon) const
{
	long sorted_node_map_table_a[MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT];
	long sorted_node_map_table_b[MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT];
	long sorted_index_a = 0;
	long sorted_index_b = 0;

	match_assert(THIS_FILE, 3981, node_indices_a);
	match_assert(THIS_FILE, 3982, node_indices_b);
	match_assert(THIS_FILE, 3983, node_weights_a);
	match_assert(THIS_FILE, 3984, node_weights_b);

	/* sort both by node index, highest first */
	long previous_node_index_a = nodes.count;
	long previous_node_index_b = nodes.count;

	for (long sorted_index = 0; sorted_index < MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT; sorted_index++)
	{
		long node_num;
		long highest_node_index_a = NONE;
		long highest_node_index_b = NONE;

		sorted_node_map_table_a[sorted_index] = NONE;
		sorted_node_map_table_b[sorted_index] = NONE;

		for (node_num = 0; node_num < MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT; node_num++)
		{
			long node_index_a = node_indices_a[node_num];
			long node_index_b = node_indices_b[node_num];

			if (node_index_a > highest_node_index_a && node_index_a < previous_node_index_a)
			{
				sorted_node_map_table_a[sorted_index] = node_num;
				highest_node_index_a = node_index_a;
			}

			if (node_index_b > highest_node_index_b && node_index_b < previous_node_index_b)
			{
				sorted_node_map_table_b[sorted_index] = node_num;
				highest_node_index_b = node_index_b;
			}
		}

		if (sorted_node_map_table_a[sorted_index] != NONE)
		{
			previous_node_index_a = node_indices_a[sorted_node_map_table_a[sorted_index]];
		}

		if (sorted_node_map_table_b[sorted_index] != NONE)
		{
			previous_node_index_b = node_indices_b[sorted_node_map_table_b[sorted_index]];
		}
	}

	while (true)
	{
		long node_index_a = NONE;
		long node_index_b = NONE;
		real node_weight_a = 0.0f;
		real node_weight_b = 0.0f;

		if (sorted_index_a < MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT)
		{
			long sorted_node_num = sorted_node_map_table_a[sorted_index_a];

			if (sorted_node_num != NONE)
			{
				match_assert(THIS_FILE, 4047, sorted_node_num>=0 && sorted_node_num<MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT);
				node_index_a = node_indices_a[sorted_node_num];
				node_weight_a = node_weights_a[sorted_node_num];
			}
		}

		if (sorted_index_b < MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT)
		{
			long sorted_node_num = sorted_node_map_table_b[sorted_index_b];

			if (sorted_node_num != NONE)
			{
				match_assert(THIS_FILE, 4061, sorted_node_num>=0 && sorted_node_num<MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT);
				node_index_b = node_indices_b[sorted_node_num];
				node_weight_b = node_weights_b[sorted_node_num];
			}
		}

		if (node_index_a == NONE && node_index_b == NONE)
		{
			break;
		}
		else if (node_index_a != NONE && (node_index_a < node_index_b || node_index_b == NONE))
		{
			match_assert(THIS_FILE, 4075, node_index_a!=NONE);

			if (fabs(node_weight_a) > epsilon)
			{
				return false;
			}

			sorted_index_a++;
		}
		else if (node_index_b != NONE && (node_index_b < node_index_a || node_index_a == NONE))
		{
			match_assert(THIS_FILE, 4087, node_index_b!=NONE);

			if (fabs(node_weight_b) > epsilon)
			{
				return false;
			}

			sorted_index_b++;
		}
		else
		{
			match_assert(THIS_FILE, 4099, node_index_a!=NONE);
			match_assert(THIS_FILE, 4100, node_index_b!=NONE);

			if (fabs(node_weight_a - node_weight_b) > epsilon)
			{
				return false;
			}

			sorted_index_a++;
			sorted_index_b++;
		}
	}

	return true;
}

long connected_geometry::weld_point(long from_point_index, long to_point_index)
{
	long result;
	bool finished;

	match_assert(THIS_FILE, 4189, TEST_BIT(status_flags, _connected_geometry_status_vertices_separated_by_section_bit));
	match_assert(THIS_FILE, 4190, TEST_BIT(status_flags, _connected_geometry_status_triangles_separated_by_section_bit));
	match_assert(THIS_FILE, 4191, from_point_index!=to_point_index);

	if (is_point_discarded(from_point_index) && is_point_discarded(to_point_index))
	{
		result = NONE;
		finished = true;
	}
	else if (is_point_discarded(to_point_index))
	{
		result = from_point_index;
		finished = true;
	}
	else if (is_point_discarded(from_point_index))
	{
		result = to_point_index;
		finished = true;
	}
	else
	{
		result = to_point_index;
		finished = false;
	}

	if (!finished)
	{
		connected_point *from_point = points.get_element(from_point_index);
		connected_point *to_point = points.get_element(to_point_index);
		array_template<long> discarded_triangle_designators;
		long j;

		/* a triangle that uses both points degenerates */
		for (long i = 0; i < from_point->associated_vertex_indices.count; i++)
		{
			long vertex_index = from_point->associated_vertex_indices.element(i);
			connected_vertex const *vertex = vertices.get_element(vertex_index);

			for (j = 0; j < vertex->associated_triangle_designators.count; j++)
			{
				unsigned long triangle_designator = vertex->associated_triangle_designators.element(j);
				unsigned long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
				long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);
				connected_triangle *triangle = triangles.get_element(triangle_index);
				connected_vertex *next_vertex = vertices.get_element(triangle->vertex_indices[(triangle_vertex + 1) % k_vertices_per_triangle_count]);
				connected_vertex *previous_vertex = vertices.get_element(triangle->vertex_indices[(triangle_vertex + 2) % k_vertices_per_triangle_count]);

				match_assert(THIS_FILE, 4242, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);

				if (next_vertex->point_index == to_point_index)
				{
					discarded_triangle_designators.new_element() = VERTEX_TRIANGLE_DESIGNATOR(triangle_index, (triangle_vertex + 2) % k_vertices_per_triangle_count);
				}
				else if (previous_vertex->point_index == to_point_index)
				{
					discarded_triangle_designators.new_element() = VERTEX_TRIANGLE_DESIGNATOR(triangle_index, (triangle_vertex + 1) % k_vertices_per_triangle_count);
				}
			}
		}

		match_assert(THIS_FILE, 4261, check_designators_are_valid(&discarded_triangle_designators, triangles.count, VERTEX_TRIANGLE_DESIGNATOR_SECONDARY_INDEX_BITS, VERTEX_TRIANGLE_DESIGNATOR_SECONDARY_INDEX_RANGE, VERTEX_TRIANGLE_DESIGNATOR_HAS_FLAG));

		for (j = 0; j < discarded_triangle_designators.count; j++)
		{
			unsigned long triangle_designator = *discarded_triangle_designators.get_element(j);
			unsigned long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
			long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);

			match_assert(THIS_FILE, 4269, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);
			remove_triangle(triangle_index, triangle_vertex, true, false);
		}

		merge_point(from_point_index, to_point_index);

		if (to_point->associated_vertex_indices.count == 0)
		{
			if (to_point->adjacent_edge_designators.count > 0)
			{
				match_vassert(THIS_FILE, 4284, false, "unsupported use of weld_point after edges have been built");
			}

			mark_point_as_discarded(to_point_index);
		}
		else
		{
			update_point_associated_section_indices(to_point_index);
		}
	}

	return result;
}

/* joins the edges between the same two points; nobody calls it, the name is a guess */
void connected_geometry::weld_point_edges(long point_index)
{
	connected_point *point = points.get_element(point_index);

	match_vassert(THIS_FILE, 4307, false, "### possibly unsupported code - tell bernie");

	for (long edge_number = 0; edge_number < point->adjacent_edge_designators.count; edge_number++)
	{
		long edge_designator = point->adjacent_edge_designators.element(edge_number);
		long edge_index = POINT_EDGE_DESIGNATOR_INDEX(edge_designator);

		if (!is_edge_discarded(edge_index))
		{
			long edge_endpoint = POINT_EDGE_DESIGNATOR_ENDPOINT(edge_designator);
			connected_edge *edge = edges.get_element(edge_index);

			match_assert(THIS_FILE, 4320, edge_endpoint>=0 && edge_endpoint<k_vertices_per_line_count);
			match_assert(THIS_FILE, 4321, edge->point_indices[edge_endpoint]==point_index);

			for (long edge_number2 = edge_number + 1; edge_number2 < point->adjacent_edge_designators.count; edge_number2++)
			{
				long edge_designator2 = point->adjacent_edge_designators.element(edge_number2);
				long edge_index2 = POINT_EDGE_DESIGNATOR_INDEX(edge_designator2);

				if (!is_edge_discarded(edge_index2))
				{
					long edge_endpoint2 = POINT_EDGE_DESIGNATOR_ENDPOINT(edge_designator2);
					connected_edge const *edge2 = edges.get_element(edge_index2);

					if (edge->point_indices[1 - edge_endpoint] == edge2->point_indices[1 - edge_endpoint2])
					{
						long triangle_number;
						bool deleted;

						for (triangle_number = 0; triangle_number < edge2->adjacent_triangle_designators.count; triangle_number++)
						{
							long triangle_designator = edge2->adjacent_triangle_designators.element(triangle_number);
							long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
							long triangle_edge = EDGE_TRIANGLE_DESIGNATOR_EDGE(triangle_designator);
							bool triangle_reversed = EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator);
							connected_triangle *triangle = triangles.get_element(triangle_index);

							match_assert(THIS_FILE, 4346, triangle_edge>=0 && triangle_edge<k_edges_per_triangle_count);
							match_assert(THIS_FILE, 4347, triangle->edge_designators[triangle_edge]==TRIANGLE_EDGE_DESIGNATOR(edge_index2, triangle_reversed));

							if (edge_endpoint != edge_endpoint2)
							{
								triangle_reversed = !triangle_reversed;
							}

							triangle->edge_designators[triangle_edge] = TRIANGLE_EDGE_DESIGNATOR(edge_index, triangle_reversed);
							edge->adjacent_triangle_designators.new_element() = EDGE_TRIANGLE_DESIGNATOR(triangle_index, triangle_edge, triangle_reversed);
						}

						deleted = delete_point_edge_designator(point_index, edge_designator2);
						match_assert(THIS_FILE, 4360, deleted);
						mark_edge_as_discarded(edge_index2);
					}
				}
			}
		}
	}
}

void connected_geometry::remove_triangle(long triangle_index, long triangle_vertex, bool remove_unused_vertices, bool update_section_indices)
{
	connected_triangle *triangle = triangles.get_element(triangle_index);
	long triangle_point_indices[k_vertices_per_triangle_count];

	match_assert(THIS_FILE, 4382, triangle_vertex==NONE || (triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count));

	triangle_point_indices[0] = vertices.get_element(triangle->vertex_indices[0])->point_index;
	triangle_point_indices[1] = vertices.get_element(triangle->vertex_indices[1])->point_index;
	triangle_point_indices[2] = vertices.get_element(triangle->vertex_indices[2])->point_index;

	if (TEST_FLAG(status_flags, _connected_geometry_status_built_edges_bit))
	{
		for (long triangle_edge = 0; triangle_edge < k_edges_per_triangle_count; triangle_edge++)
		{
			long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[triangle_edge]);
			bool edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(triangle->edge_designators[triangle_edge]);
			connected_edge *edge = edges.get_element(edge_index);
			bool deleted = delete_edge_triangle_designator(edge_index, EDGE_TRIANGLE_DESIGNATOR(triangle_index, triangle_edge, edge_reversed));

			match_assert(THIS_FILE, 4404, deleted);

			if (edge->adjacent_triangle_designators.count == 0)
			{
				deleted = delete_point_edge_designator(edge->point_indices[0], POINT_EDGE_DESIGNATOR(edge_index, 0));
				match_assert(THIS_FILE, 4409, deleted);
				deleted = delete_point_edge_designator(edge->point_indices[1], POINT_EDGE_DESIGNATOR(edge_index, 1));
				match_assert(THIS_FILE, 4411, deleted);
				mark_edge_as_discarded(edge_index);
			}
		}
	}

	if (remove_unused_vertices)
	{
		for (long triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
		{
			long vertex_index = triangle->vertex_indices[triangle_vertex_index];
			connected_vertex *vertex = vertices.get_element(vertex_index);
			bool deleted = delete_vertex_triangle_designator(vertex_index, VERTEX_TRIANGLE_DESIGNATOR(triangle_index, triangle_vertex_index));

			match_assert(THIS_FILE, 4429, deleted);

			if (vertex->associated_triangle_designators.count == 0)
			{
				connected_point *point = points.get_element(vertex->point_index);

				match_assert(THIS_FILE, 4435, !is_point_discarded(vertex->point_index));
				deleted = delete_point_vertex_index(vertex->point_index, vertex_index);
				match_assert(THIS_FILE, 4438, deleted);

				if (point->associated_vertex_indices.count == 0)
				{
					if (triangle_vertex == NONE || triangle_vertex_index == triangle_vertex)
					{
						mark_point_as_discarded(vertex->point_index);
					}
				}
				else if (TEST_FLAG(status_flags, _connected_geometry_status_built_edges_bit))
				{
					match_assert(THIS_FILE, 4452, point->adjacent_edge_designators.count>0);
				}

				mark_vertex_as_discarded(vertex_index);
			}
		}
	}

	mark_triangle_as_discarded(triangle_index);

	if (update_section_indices)
	{
		for (long point_number = 0; point_number < k_vertices_per_triangle_count; point_number++)
		{
			long point_index = triangle_point_indices[point_number];

			if (!is_point_discarded(point_index))
			{
				update_point_associated_section_indices(point_index);
			}
		}
	}
}

bool connected_geometry::delete_point_edge_designator(long point_index, long edge_designator)
{
	connected_point *point = points.get_element(point_index);
	bool deleted = false;
	long edge_designator_index;

	for (edge_designator_index = 0; edge_designator_index < point->adjacent_edge_designators.count; edge_designator_index++)
	{
		if (point->adjacent_edge_designators.element(edge_designator_index) == edge_designator)
		{
			point->adjacent_edge_designators.delete_element(edge_designator_index);
			deleted = true;
			break;
		}
	}

	return deleted;
}

bool connected_geometry::delete_point_vertex_index(long point_index, long vertex_index)
{
	connected_point *point = points.get_element(point_index);
	bool deleted = false;
	long vertex_index_index;

	for (vertex_index_index = 0; vertex_index_index < point->associated_vertex_indices.count; vertex_index_index++)
	{
		if (point->associated_vertex_indices.element(vertex_index_index) == vertex_index)
		{
			point->associated_vertex_indices.delete_element(vertex_index_index);
			deleted = true;
			break;
		}
	}

	return deleted;
}

bool connected_geometry::delete_edge_triangle_designator(long edge_index, long triangle_designator)
{
	connected_edge *edge = edges.get_element(edge_index);
	bool deleted = false;
	long triangle_designator_index;

	for (triangle_designator_index = 0; triangle_designator_index < edge->adjacent_triangle_designators.count; triangle_designator_index++)
	{
		if (edge->adjacent_triangle_designators.element(triangle_designator_index) == triangle_designator)
		{
			edge->adjacent_triangle_designators.delete_element(triangle_designator_index);
			deleted = true;
			break;
		}
	}

	return deleted;
}

bool connected_geometry::delete_vertex_triangle_designator(long vertex_index, long triangle_designator)
{
	connected_vertex *vertex = vertices.get_element(vertex_index);
	bool deleted = false;
	long triangle_designator_index;

	for (triangle_designator_index = 0; triangle_designator_index < vertex->associated_triangle_designators.count; triangle_designator_index++)
	{
		if (vertex->associated_triangle_designators.element(triangle_designator_index) == triangle_designator)
		{
			vertex->associated_triangle_designators.delete_element(triangle_designator_index);
			deleted = true;
			break;
		}
	}

	return deleted;
}

void connected_geometry::mark_point_as_discarded(long point_index)
{
	connected_point *point = points.get_element(point_index);

	match_assert(THIS_FILE, 4578, !is_point_discarded(point_index));

	point->adjacent_edge_designators.clear();
	point->associated_vertex_indices.clear();
	point->section_index = NONE;

	if (discarded_point_flags.count == 0)
	{
		discarded_point_flags.resize(BIT_VECTOR_SIZE_IN_LONGS(points.count));
	}
	else
	{
		match_assert(THIS_FILE, 4590, discarded_point_flags.count==BIT_VECTOR_SIZE_IN_LONGS(points.count));
	}

	discarded_point_flags.bit_vector_set_flag(point_index, true);
}

void connected_geometry::mark_vertex_as_discarded(long vertex_index)
{
	connected_vertex *vertex = vertices.get_element(vertex_index);

	match_assert(THIS_FILE, 4603, !is_vertex_discarded(vertex_index));

	vertex->associated_triangle_designators.clear();
	vertex->section_index = NONE;
	vertex->material_index = NONE;
	vertex->point_index = NONE;

	if (discarded_vertex_flags.count == 0)
	{
		discarded_vertex_flags.resize(BIT_VECTOR_SIZE_IN_LONGS(vertices.count));
	}
	else
	{
		match_assert(THIS_FILE, 4616, discarded_vertex_flags.count==BIT_VECTOR_SIZE_IN_LONGS(vertices.count));
	}

	discarded_vertex_flags.bit_vector_set_flag(vertex_index, true);
}

void connected_geometry::mark_edge_as_discarded(long edge_index)
{
	connected_edge *edge = edges.get_element(edge_index);

	match_assert(THIS_FILE, 4629, !is_edge_discarded(edge_index));

	edge->adjacent_triangle_designators.clear();
	edge->section_index = NONE;
	edge->point_indices[0] = NONE;
	edge->point_indices[1] = NONE;

	if (discarded_edge_flags.count == 0)
	{
		discarded_edge_flags.resize(BIT_VECTOR_SIZE_IN_LONGS(edges.count));
	}
	else
	{
		match_assert(THIS_FILE, 4642, discarded_edge_flags.count==BIT_VECTOR_SIZE_IN_LONGS(edges.count));
	}

	discarded_edge_flags.bit_vector_set_flag(edge_index, true);
}

void connected_geometry::mark_triangle_as_discarded(long triangle_index)
{
	connected_triangle *triangle = triangles.get_element(triangle_index);

	match_assert(THIS_FILE, 4655, !is_triangle_discarded(triangle_index));

	triangle->section_index = NONE;
	triangle->subsection_index = NONE;
	triangle->material_index = NONE;
	triangle->plane_designator = NONE;
	triangle->vertex_indices[0] = NONE;
	triangle->vertex_indices[1] = NONE;
	triangle->vertex_indices[2] = NONE;
	triangle->edge_designators[0] = NONE;
	triangle->edge_designators[1] = NONE;
	triangle->edge_designators[2] = NONE;

	if (discarded_triangle_flags.count == 0)
	{
		discarded_triangle_flags.resize(BIT_VECTOR_SIZE_IN_LONGS(triangles.count));
	}
	else
	{
		match_assert(THIS_FILE, 4674, discarded_triangle_flags.count==BIT_VECTOR_SIZE_IN_LONGS(triangles.count));
	}

	discarded_triangle_flags.bit_vector_set_flag(triangle_index, true);
}

bool connected_geometry::is_point_discarded(long point_index) const
{
	bool discarded = false;

	match_assert(THIS_FILE, 4687, points.is_valid_index(point_index));

	if (discarded_point_flags.count > 0)
	{
		match_assert(THIS_FILE, 4691, discarded_point_flags.elements);
		match_assert(THIS_FILE, 4692, discarded_point_flags.element_size==sizeof(dword));
		match_assert(THIS_FILE, 4693, discarded_point_flags.count==BIT_VECTOR_SIZE_IN_LONGS(points.count));
		discarded = discarded_point_flags.bit_vector_test_flag(point_index);
	}

	return discarded;
}

bool connected_geometry::is_vertex_discarded(long vertex_index) const
{
	bool discarded = false;

	match_assert(THIS_FILE, 4705, vertices.is_valid_index(vertex_index));

	if (discarded_vertex_flags.count > 0)
	{
		match_assert(THIS_FILE, 4709, discarded_vertex_flags.elements);
		match_assert(THIS_FILE, 4710, discarded_vertex_flags.element_size==sizeof(dword));
		match_assert(THIS_FILE, 4711, discarded_vertex_flags.count==BIT_VECTOR_SIZE_IN_LONGS(vertices.count));
		discarded = discarded_vertex_flags.bit_vector_test_flag(vertex_index);
	}

	return discarded;
}

bool connected_geometry::is_edge_discarded(long edge_index) const
{
	bool discarded = false;

	match_assert(THIS_FILE, 4723, edges.is_valid_index(edge_index));

	if (discarded_edge_flags.count > 0)
	{
		match_assert(THIS_FILE, 4727, discarded_edge_flags.elements);
		match_assert(THIS_FILE, 4728, discarded_edge_flags.element_size==sizeof(dword));
		match_assert(THIS_FILE, 4729, discarded_edge_flags.count==BIT_VECTOR_SIZE_IN_LONGS(edges.count));
		discarded = discarded_edge_flags.bit_vector_test_flag(edge_index);
	}

	return discarded;
}

bool connected_geometry::is_triangle_discarded(long triangle_index) const
{
	bool discarded = false;

	match_assert(THIS_FILE, 4741, triangles.is_valid_index(triangle_index));

	if (discarded_triangle_flags.count > 0)
	{
		match_assert(THIS_FILE, 4745, discarded_triangle_flags.elements);
		match_assert(THIS_FILE, 4746, discarded_triangle_flags.element_size==sizeof(dword));
		match_assert(THIS_FILE, 4747, discarded_triangle_flags.count==BIT_VECTOR_SIZE_IN_LONGS(triangles.count));
		discarded = discarded_triangle_flags.bit_vector_test_flag(triangle_index);
	}

	return discarded;
}

void connected_geometry::flush_discarded_geometry()
{
	array_template<long> point_remap_indices;
	array_template<long> vertex_remap_indices;
	array_template<long> edge_remap_indices;
	array_template<long> triangle_remap_indices;

	match_assert(THIS_FILE, 4763, !TEST_BIT(status_flags, _connected_geometry_status_points_sorted_by_section_bit));
	match_assert(THIS_FILE, 4764, !TEST_BIT(status_flags, _connected_geometry_status_vertices_sorted_by_section_bit));
	match_assert(THIS_FILE, 4765, !TEST_BIT(status_flags, _connected_geometry_status_edges_sorted_by_section_bit));
	match_assert(THIS_FILE, 4766, !TEST_BIT(status_flags, _connected_geometry_status_triangles_sorted_by_section_bit));

	flush_discarded_points(&point_remap_indices);
	flush_discarded_vertices(&vertex_remap_indices);
	flush_discarded_edges(&edge_remap_indices);
	flush_discarded_triangles(&triangle_remap_indices);

	remap_discarded_points(&point_remap_indices);
	remap_discarded_vertices(&vertex_remap_indices);
	remap_discarded_edges(&edge_remap_indices);
	remap_discarded_triangles(&triangle_remap_indices);
}

void connected_geometry::flush_discarded_points(array_template<long> *point_remap_indices)
{
	if (discarded_point_flags.count > 0)
	{
		long new_point_count = 0;

		point_remap_indices->resize(points.count);
		for (long point_index = 0; point_index < points.count; point_index++)
		{
			connected_point *point = points.get_element(point_index);
			connected_point *new_point = points.get_element(new_point_count);

			if (is_point_discarded(point_index))
			{
				match_assert(THIS_FILE, 4800, point->associated_vertex_indices.count==0);
				match_assert(THIS_FILE, 4801, point->adjacent_edge_designators.count==0);
				match_assert(THIS_FILE, 4802, point->section_index==NONE);
				new_point = NULL;
			}

			if (new_point)
			{
				if (new_point != point)
				{
					move_point(new_point, point);
				}

				point_remap_indices->element(point_index) = new_point_count++;
			}
			else
			{
				point_remap_indices->element(point_index) = NONE;
			}
		}

		discarded_point_flags.clear();
		points.resize(new_point_count);
	}
}

void connected_geometry::flush_discarded_vertices(array_template<long> *vertex_remap_indices)
{
	if (discarded_vertex_flags.count > 0)
	{
		long new_vertex_count = 0;

		vertex_remap_indices->resize(vertices.count);
		for (long vertex_index = 0; vertex_index < vertices.count; vertex_index++)
		{
			connected_vertex *vertex = vertices.get_element(vertex_index);
			connected_vertex *new_vertex = vertices.get_element(new_vertex_count);

			if (is_vertex_discarded(vertex_index))
			{
				match_assert(THIS_FILE, 4845, vertex->associated_triangle_designators.count==0);
				match_assert(THIS_FILE, 4846, vertex->section_index==NONE);
				match_assert(THIS_FILE, 4847, vertex->material_index==NONE);
				match_assert(THIS_FILE, 4848, vertex->point_index==NONE);
				new_vertex = NULL;
			}

			if (new_vertex)
			{
				if (new_vertex != vertex)
				{
					move_vertex(new_vertex, vertex);
				}

				vertex_remap_indices->element(vertex_index) = new_vertex_count++;
			}
			else
			{
				vertex_remap_indices->element(vertex_index) = NONE;
			}
		}

		discarded_vertex_flags.clear();
		vertices.resize(new_vertex_count);
	}
}

void connected_geometry::flush_discarded_edges(array_template<long> *edge_remap_indices)
{
	if (discarded_edge_flags.count > 0)
	{
		long new_edge_count = 0;

		edge_remap_indices->resize(edges.count);
		for (long edge_index = 0; edge_index < edges.count; edge_index++)
		{
			connected_edge *edge = edges.get_element(edge_index);
			connected_edge *new_edge = edges.get_element(new_edge_count);

			if (is_edge_discarded(edge_index))
			{
				match_assert(THIS_FILE, 4891, edge->adjacent_triangle_designators.count==0);
				match_assert(THIS_FILE, 4892, edge->section_index==NONE);
				match_assert(THIS_FILE, 4893, edge->point_indices[0]==NONE);
				match_assert(THIS_FILE, 4894, edge->point_indices[1]==NONE);
				new_edge = NULL;
			}

			if (new_edge)
			{
				if (new_edge != edge)
				{
					move_edge(new_edge, edge);
				}

				edge_remap_indices->element(edge_index) = new_edge_count++;
			}
			else
			{
				edge_remap_indices->element(edge_index) = NONE;
			}
		}

		discarded_edge_flags.clear();
		edges.resize(new_edge_count);
	}
}

void connected_geometry::flush_discarded_triangles(array_template<long> *triangle_remap_indices)
{
	if (discarded_triangle_flags.count > 0)
	{
		long new_triangle_count = 0;

		triangle_remap_indices->resize(triangles.count);
		for (long triangle_index = 0; triangle_index < triangles.count; triangle_index++)
		{
			connected_triangle *triangle = triangles.get_element(triangle_index);
			connected_triangle *new_triangle = triangles.get_element(new_triangle_count);

			if (is_triangle_discarded(triangle_index))
			{
				match_assert(THIS_FILE, 4937, triangle->section_index==NONE);
				match_assert(THIS_FILE, 4938, triangle->subsection_index==NONE);
				match_assert(THIS_FILE, 4939, triangle->material_index==NONE);
				match_assert(THIS_FILE, 4940, triangle->plane_designator==NONE);
				match_assert(THIS_FILE, 4941, triangle->vertex_indices[0]==NONE);
				match_assert(THIS_FILE, 4942, triangle->vertex_indices[1]==NONE);
				match_assert(THIS_FILE, 4943, triangle->vertex_indices[2]==NONE);
				match_assert(THIS_FILE, 4944, triangle->edge_designators[0]==NONE);
				match_assert(THIS_FILE, 4945, triangle->edge_designators[1]==NONE);
				match_assert(THIS_FILE, 4946, triangle->edge_designators[2]==NONE);
				new_triangle = NULL;
			}

			if (new_triangle)
			{
				if (new_triangle != triangle)
				{
					move_triangle(new_triangle, triangle);
				}

				triangle_remap_indices->element(triangle_index) = new_triangle_count++;
			}
			else
			{
				triangle_remap_indices->element(triangle_index) = NONE;
			}
		}

		discarded_triangle_flags.clear();
		triangles.resize(new_triangle_count);
	}
}

void connected_geometry::remap_discarded_points(array_template<long> const *point_remap_indices)
{
	match_assert(THIS_FILE, 4975, point_remap_indices);

	if (point_remap_indices->count > 0)
	{
		long index;

		match_assert(THIS_FILE, 4981, point_remap_indices->count>points.count);

		for (index = 0; index < vertices.count; index++)
		{
			connected_vertex *vertex = vertices.get_element(index);

			vertex->point_index = point_remap_indices->element(vertex->point_index);
			match_assert(THIS_FILE, 4990, points.is_valid_index(vertex->point_index));
		}

		for (index = 0; index < edges.count; index++)
		{
			connected_edge *edge = edges.get_element(index);

			edge->point_indices[0] = point_remap_indices->element(edge->point_indices[0]);
			edge->point_indices[1] = point_remap_indices->element(edge->point_indices[1]);
			match_assert(THIS_FILE, 5001, points.is_valid_index(edge->point_indices[0]));
			match_assert(THIS_FILE, 5002, points.is_valid_index(edge->point_indices[1]));
		}
	}
}

void connected_geometry::remap_discarded_vertices(array_template<long> const *vertex_remap_indices)
{
	match_assert(THIS_FILE, 5012, vertex_remap_indices);

	if (vertex_remap_indices->count > 0)
	{
		long index;

		match_assert(THIS_FILE, 5018, vertex_remap_indices->count>vertices.count);

		for (index = 0; index < points.count; index++)
		{
			connected_point *point = points.get_element(index);

			remap_index_array(&point->associated_vertex_indices, vertex_remap_indices);
			match_assert(THIS_FILE, 5027, check_indices_are_valid(&point->associated_vertex_indices, vertices.count, true));
		}

		for (index = 0; index < triangles.count; index++)
		{
			connected_triangle *triangle = triangles.get_element(index);

			triangle->vertex_indices[0] = vertex_remap_indices->element(triangle->vertex_indices[0]);
			triangle->vertex_indices[1] = vertex_remap_indices->element(triangle->vertex_indices[1]);
			triangle->vertex_indices[2] = vertex_remap_indices->element(triangle->vertex_indices[2]);
			match_assert(THIS_FILE, 5039, vertices.is_valid_index(triangle->vertex_indices[0]));
			match_assert(THIS_FILE, 5040, vertices.is_valid_index(triangle->vertex_indices[1]));
			match_assert(THIS_FILE, 5041, vertices.is_valid_index(triangle->vertex_indices[2]));
		}
	}
}

void connected_geometry::remap_discarded_edges(array_template<long> const *edge_remap_indices)
{
	match_assert(THIS_FILE, 5051, edge_remap_indices);

	if (edge_remap_indices->count > 0)
	{
		long index;

		match_assert(THIS_FILE, 5057, edge_remap_indices->count>edges.count);

		for (index = 0; index < points.count; index++)
		{
			connected_point *point = points.get_element(index);

			remap_designator_array(&point->adjacent_edge_designators, POINT_EDGE_DESIGNATOR_INDEX_MASK, edge_remap_indices);
			match_assert(THIS_FILE, 5070, check_designators_are_valid(&point->adjacent_edge_designators, edges.count, POINT_EDGE_DESIGNATOR_SECONDARY_INDEX_BITS, POINT_EDGE_DESIGNATOR_SECONDARY_INDEX_RANGE, POINT_EDGE_DESIGNATOR_HAS_FLAG));
		}

		for (index = 0; index < triangles.count; index++)
		{
			connected_triangle *triangle = triangles.get_element(index);

			triangle->edge_designators[0] = remap_designator(triangle->edge_designators[0], TRIANGLE_EDGE_DESIGNATOR_INDEX_MASK, edge_remap_indices);
			triangle->edge_designators[1] = remap_designator(triangle->edge_designators[1], TRIANGLE_EDGE_DESIGNATOR_INDEX_MASK, edge_remap_indices);
			triangle->edge_designators[2] = remap_designator(triangle->edge_designators[2], TRIANGLE_EDGE_DESIGNATOR_INDEX_MASK, edge_remap_indices);
			match_assert(THIS_FILE, 5082, edges.is_valid_index(TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[0])));
			match_assert(THIS_FILE, 5083, edges.is_valid_index(TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[1])));
			match_assert(THIS_FILE, 5084, edges.is_valid_index(TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[2])));
		}
	}
}

void connected_geometry::remap_discarded_triangles(array_template<long> const *triangle_remap_indices)
{
	match_assert(THIS_FILE, 5094, triangle_remap_indices);

	if (triangle_remap_indices->count > 0)
	{
		long index;

		match_assert(THIS_FILE, 5100, triangle_remap_indices->count>triangles.count);

		for (index = 0; index < vertices.count; index++)
		{
			connected_vertex *vertex = vertices.get_element(index);

			remap_designator_array(&vertex->associated_triangle_designators, VERTEX_TRIANGLE_DESIGNATOR_INDEX_MASK, triangle_remap_indices);
			match_assert(THIS_FILE, 5113, check_designators_are_valid(&vertex->associated_triangle_designators, triangles.count, VERTEX_TRIANGLE_DESIGNATOR_SECONDARY_INDEX_BITS, VERTEX_TRIANGLE_DESIGNATOR_SECONDARY_INDEX_RANGE, VERTEX_TRIANGLE_DESIGNATOR_HAS_FLAG));
		}

		for (index = 0; index < edges.count; index++)
		{
			connected_edge *edge = edges.get_element(index);

			remap_designator_array(&edge->adjacent_triangle_designators, EDGE_TRIANGLE_DESIGNATOR_INDEX_MASK, triangle_remap_indices);
			match_assert(THIS_FILE, 5127, check_designators_are_valid(&edge->adjacent_triangle_designators, triangles.count, EDGE_TRIANGLE_DESIGNATOR_SECONDARY_INDEX_BITS, EDGE_TRIANGLE_DESIGNATOR_SECONDARY_INDEX_RANGE, EDGE_TRIANGLE_DESIGNATOR_HAS_FLAG));
		}
	}
}

void connected_geometry::assert_meta_info_is_valid(void) const
{
}

/* Empty in the original, like the two whose names assertions and callers give. What each of the others was for is a guess. */
void connected_geometry::assert_regions_are_valid(void) const
{
}

void connected_geometry::assert_materials_are_valid(void) const
{
}

void connected_geometry::assert_nodes_are_valid(void) const
{
}

void connected_geometry::assert_markers_are_valid(void) const
{
}

void connected_geometry::assert_sections_are_valid(void) const
{
}

void connected_geometry::assert_geometry_is_valid(void) const
{
}

void connected_geometry::assert_points_are_valid(void) const
{
}

void connected_geometry::assert_vertices_are_valid(void) const
{
}

void connected_geometry::assert_edges_are_valid(void) const
{
}

void connected_geometry::assert_triangles_are_valid(void) const
{
}

void connected_geometry::assert_planes_are_valid(void) const
{
}

void connected_geometry::assert_section_status_relation_is_valid(void) const
{
}

void connected_geometry::assert_point_is_valid(long point_index) const
{
}

bool connected_geometry::error_add_point(long report_index, error_report_state *error_state, long point_index, real radius, real_argb_color const *color) const
{
	connected_point const *point = points.get_element(point_index);

	return error_state->add_skinned_vertex(report_index, &point->position, point->node_indices, point->node_weights, MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT, radius, color);
}

bool connected_geometry::error_add_vertex(long report_index, error_report_state *error_state, long vertex_index, real radius, real_argb_color const *color) const
{
	connected_vertex const *vertex = vertices.get_element(vertex_index);

	return error_add_point(report_index, error_state, vertex->point_index, radius, color);
}

bool connected_geometry::error_add_edge(long report_index, error_report_state *error_state, long edge_index, real_argb_color const *color) const
{
	connected_edge const *edge = edges.get_element(edge_index);
	connected_point const *point0 = points.get_element(edge->point_indices[0]);
	connected_point const *point1 = points.get_element(edge->point_indices[1]);
	long node_indices[2][MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT];
	real node_weights[2][MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT];

	csmemcpy(node_indices[0], point0->node_indices, sizeof(node_indices[0]));
	csmemcpy(node_indices[1], point1->node_indices, sizeof(node_indices[1]));
	csmemcpy(node_weights[0], point0->node_weights, sizeof(node_weights[0]));
	csmemcpy(node_weights[1], point1->node_weights, sizeof(node_weights[1]));

	return error_state->add_skinned_line(report_index, &point0->position, &point1->position, node_indices[0], node_weights[0], MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT, color);
}

bool connected_geometry::error_add_triangle(long report_index, error_report_state *error_state, long triangle_index, real_argb_color const *color, bool outline) const
{
	connected_triangle const *triangle = triangles.get_element(triangle_index);
	connected_vertex const *vertex0 = vertices.get_element(triangle->vertex_indices[0]);
	connected_vertex const *vertex1 = vertices.get_element(triangle->vertex_indices[1]);
	connected_vertex const *vertex2 = vertices.get_element(triangle->vertex_indices[2]);
	connected_point const *point0 = points.get_element(vertex0->point_index);
	connected_point const *point1 = points.get_element(vertex1->point_index);
	connected_point const *point2 = points.get_element(vertex2->point_index);
	long node_indices[k_vertices_per_triangle_count][MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT];
	real node_weights[k_vertices_per_triangle_count][MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT];
	bool success;

	csmemcpy(node_indices[0], point0->node_indices, sizeof(node_indices[0]));
	csmemcpy(node_indices[1], point1->node_indices, sizeof(node_indices[1]));
	csmemcpy(node_indices[2], point2->node_indices, sizeof(node_indices[2]));
	csmemcpy(node_weights[0], point0->node_weights, sizeof(node_weights[0]));
	csmemcpy(node_weights[1], point1->node_weights, sizeof(node_weights[1]));
	csmemcpy(node_weights[2], point2->node_weights, sizeof(node_weights[2]));

	if (outline)
	{
		success = error_state->add_skinned_triangle_outline(report_index, &point0->position, &point1->position, &point2->position, node_indices[0], node_weights[0], MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT, color);
	}
	else
	{
		success = error_state->add_skinned_triangle(report_index, &point0->position, &point1->position, &point2->position, node_indices[0], node_weights[0], MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT, color);
	}

	return success;
}

bool connected_geometry::error_add_plane_triangles(long report_index, error_report_state *error_state, long plane_index, real_argb_color const *color, bool outline) const
{
	bool success = true;
	long triangle_index;

	match_assert(THIS_FILE, 6622, planes.is_valid_index(plane_index));

	for (triangle_index = 0; triangle_index < triangles.count; triangle_index++)
	{
		connected_triangle const *triangle = triangles.get_element(triangle_index);

		if (TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator) == plane_index)
		{
			success = success && error_add_triangle(report_index, error_state, triangle_index, color, outline);
		}
	}

	return success;
}

void connected_geometry::report_summary(connected_geometry_summary *summary) const
{
	long region_index;

	match_assert(THIS_FILE, 6640, summary);

	csmemset(summary, 0, sizeof(*summary));
	summary->material_count = materials.count;
	summary->node_count = nodes.count;
	summary->marker_count = markers.count;
	summary->vertex_count = vertices.count;
	summary->point_count = points.count;
	summary->triangle_count = triangles.count;

	for (region_index = 0; region_index < regions.count; region_index++)
	{
		connected_region const *region = regions.get_element(region_index);
		long permutation_index;

		summary->region_count++;

		for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			connected_permutation const *permutation = region->permutations.get_element(permutation_index);

			summary->permutation_count++;
		}
	}

	{
		bool found_section_at_LOD[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
		long section_index;

		csmemset(found_section_at_LOD, false, sizeof(found_section_at_LOD));

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			connected_section const *section = sections.get_element(section_index);

			if (section->highest_LOD_index >= 0 && section->highest_LOD_index < NUMBER_OF_GEOMETRY_DETAIL_LEVELS && !found_section_at_LOD[section->highest_LOD_index])
			{
				summary->LOD_count++;
				found_section_at_LOD[section->highest_LOD_index] = true;
			}
		}
	}
}
