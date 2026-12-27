/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "objects/scenery_definitions.h"
#include "physics/bsp3d.h"
#include "structures/leaf_map.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/utilities/connected_geometry_segment_finder.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"
#include "tool/geometry/structure_geometry/structure_scene.h"
#include "tool/tool.h"

#include <float.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\structure_builder.cpp"

enum
{
	MAXIMUM_SKIES_PER_SCENARIO = 32
};

/* ---------- code */

structure_builder::structure_builder()
{
	csstrnzcpy(name, L"", NUMBEROF(name));
	connected = NULL;
	collision = NULL;
	error_state = NULL;
	status_flags = 0;
	parameter_flags = 0;
	not_in_world_section_index = NONE;
	leaf_map_initialize(&leaf_map);
}

structure_builder::~structure_builder()
{
	leaf_map_delete(&leaf_map);
}

void structure_builder::setup(connected_geometry *connected, collision_geometry *collision, error_report_state *error_state, unsigned long parameter_flags)
{
	match_assert(THIS_FILE, 63, connected);
	match_assert(THIS_FILE, 64, collision);
	match_assert(THIS_FILE, 65, error_state);
	match_assert(THIS_FILE, 66, VALID_BITS(parameter_flags, NUMBER_OF_STRUCTURE_BUILDER_PARAMETER_FLAGS));
	match_assert(THIS_FILE, 69, !this->connected);

	this->connected = connected;
	this->collision = collision;
	this->error_state = error_state;
	this->parameter_flags = parameter_flags;
	csstrnzcpy(name, connected->name, NUMBEROF(name));
}

bool structure_builder::build_portals_and_clusters()
{
	bool success = true;

	success = success && build_portal_planes();
	success = success && cut_leaves_by_portal_planes();
	success = success && build_leaf_map();
	success = success && build_portal_fragments();
	success = success && classify_leaf_connections();
	success = success && build_leaves();
	success = success && build_clusters();
	success = success && color_portal_fragments();
	success = success && collect_portal_fragments();
	success = success && join_portals();
	success = success && fix_degenerate_clusters();
	success = success && collect_valid_portals();
	success = success && build_cluster_bounds();

	if (TEST_BIT(parameter_flags, _structure_builder_parameter_verbose_bit))
	{
		print_cluster_diagnostics("new pipeline");
	}

	success = success && finalize_portals_and_clusters();

	if (TEST_BIT(parameter_flags, _structure_builder_parameter_verbose_bit))
	{
		wprintf(c_string_resource(3757).c_str(), clusters.count, portals.count);
	}

	if (success)
	{
		assert_clusters_valid();
		assert_portals_valid();
	}

	return success;
}

bool structure_builder::finalize_portals_and_clusters()
{
	bool success = true;

	match_assert(THIS_FILE, 145, !TEST_BIT(status_flags, _structure_builder_status_final_portals_and_clusters_bit));

	clusters.resize(valid_cluster_count);
	portals.resize(valid_portal_count);
	SET_FLAG(status_flags, _structure_builder_status_final_portals_and_clusters_bit, true);

	assert_clusters_valid();
	assert_portals_valid();

	return success;
}

bool structure_builder::divide_geometry_by_clusters()
{
	bool success = true;
	long region_count = clusters.count + 2;

	connected->divide_section_into_clusters(0, region_count, clusters.count);
	match_assert(THIS_FILE, 171, connected->regions.count == region_count);
	match_assert(THIS_FILE, 172, connected->sections.count == region_count);

	sky_section_index = clusters.count;
	not_in_world_section_index = clusters.count + 1;

	return success;
}

bool structure_builder::build_structure_markers()
{
	bool success = true;
	long marker_index;

	markers.resize(connected->markers.count);

	progress_new(c_string_resource(0x1351).c_str());
	for (marker_index = 0; marker_index < markers.count; marker_index++)
	{
		structure_marker *marker = markers.get_element(marker_index);
		connected_marker const *source_marker = connected->markers.get_element(marker_index);

		progress_update(marker_index, markers.count);
		if (!WideCharToMultiByte(CP_UTF8, 0, source_marker->name, NONE, marker->name, sizeof(marker->name), NULL, NULL))
		{
			match_assert(THIS_FILE, 202, false);
		}
		marker->rotation = source_marker->orientation.rotation;
		marker->position = source_marker->orientation.translation;
	}
	progress_done();

	return success;
}

bool structure_builder::build_environment_objects()
{
	bool success = true;
	bool unused = false;
	long environment_object_index;

	environment_objects.resize(connected->environment_objects.count);

	progress_new(c_string_resource(0x1352).c_str());
	for (environment_object_index = 0; environment_object_index < environment_objects.count; environment_object_index++)
	{
		structure_environment_object *object = environment_objects.get_element(environment_object_index);
		connected_environment_object const *source_object = connected->environment_objects.get_element(environment_object_index);

		progress_update(environment_object_index, environment_objects.count);
		if (!WideCharToMultiByte(CP_UTF8, 0, source_object->name, NONE, object->name, sizeof(object->name), NULL, NULL))
		{
			match_assert(THIS_FILE, 234, false);
		}
		object->rotation = source_object->orientation.rotation;
		object->position = source_object->orientation.translation;
		object->palette_index = (short)source_object->xref_path_index;
		object->unique_id = source_object->unique_identifier;
		object->exported_object_type = source_object->object_definition_tag;
		if (!WideCharToMultiByte(CP_UTF8, 0, source_object->object_name, NONE, object->scenario_object_name, sizeof(object->scenario_object_name), NULL, NULL))
		{
			match_assert(THIS_FILE, 244, false);
		}
	}
	progress_done();

	long palette_index;

	environment_object_palette.resize(connected->environment_object_palette.count);

	progress_new(c_string_resource(0x1353).c_str());
	for (palette_index = 0; palette_index < environment_object_palette.count; palette_index++)
	{
		bool unused_entry = false;
		temporary_environment_object_palette_entry *entry = environment_object_palette.get_element(palette_index);
		connected_environment_object_palette_entry const *source_entry = connected->environment_object_palette.get_element(palette_index);

		progress_update(palette_index, environment_object_palette.count);
		csstrnzcpy(entry->name, source_entry->name, NUMBEROF(entry->name));
	}
	progress_done();

	return success;
}

void structure_builder::report_summary(structure_builder_summary *summary) const
{
	long cluster_index;

	match_assert(THIS_FILE, 277, summary);

	csmemset(summary, 0, sizeof(*summary));
	summary->portal_count = portals.count;
	summary->cluster_count = clusters.count;
	summary->subcluster_count = 0;
	summary->environment_object_palette_count = environment_object_palette.count;
	summary->environment_object_count = environment_objects.count;

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster const *cluster = clusters.get_element(cluster_index);

		summary->subcluster_count += cluster->subclusters.count;
	}
}

bool structure_builder::build_weather_polyhedra()
{
	connected_segment_finder segment_finder;

	segment_finder.setup(connected);
	segment_finder.find_connected_segments(FLAG(_connected_segment_finder_separate_materials_bit), NONE, NONE, _connected_material_type_weatherpoly, 0, "weather polyhedron", NULL, NULL);

	if (segment_finder.segment_count > 0)
	{
		long polyhedron_index;

		weather_polyhedra.resize(segment_finder.segment_count);
		for (polyhedron_index = 0; polyhedron_index < segment_finder.segment_count; polyhedron_index++)
		{
			structure_builder_weather_polyhedron *polyhedron = weather_polyhedra.get_element(polyhedron_index);
			long triangle_index;

			for (triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
			{
				if (segment_finder.triangle_segment_indices.element(triangle_index) == polyhedron_index)
				{
					long const *vertex_indices = connected->triangles.element(triangle_index).vertex_indices;
					long i;

					for (i = 0; i < k_vertices_per_triangle_count; i++)
					{
						connected_vertex const &vertex = connected->vertices.element(vertex_indices[i]);
						connected_point const &point = connected->points.element(vertex.point_index);

						polyhedron->points.add_element(&point.position);
					}

					long plane_designator = connected->triangles.element(triangle_index).plane_designator;
					bool found_plane = false;
					long plane_index;

					for (plane_index = 0; plane_index < polyhedron->connected_plane_designators.count; plane_index++)
					{
						if (polyhedron->connected_plane_designators.element(plane_index) == plane_designator)
						{
							found_plane = true;
						}
					}

					if (!found_plane)
					{
						polyhedron->connected_plane_designators.add_element(&plane_designator);

						long connected_plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(plane_designator);
						connected_plane const &plane = connected->planes.element(connected_plane_index);

						if (!TRIANGLE_PLANE_DESIGNATOR_REVERSED(plane_designator))
						{
							polyhedron->planes.add_element(&plane.plane);
						}
						else
						{
							real_plane3d temp;

							plane3d_negate(&plane.plane, &temp);
							polyhedron->planes.add_element(&temp);
						}
					}
				}
			}

			real_point3d center;
			long point_index;

			center.x = center.y = center.z = 0.0f;
			for (point_index = 0; point_index < polyhedron->points.count; point_index++)
			{
				center.x += polyhedron->points.element(point_index).x;
				center.y += polyhedron->points.element(point_index).y;
				center.z += polyhedron->points.element(point_index).z;
			}
			if (polyhedron->points.count > 0)
			{
				center.x /= (real)polyhedron->points.count;
				center.y /= (real)polyhedron->points.count;
				center.z /= (real)polyhedron->points.count;
			}

			real radius = 0.0f;
			long radius_point_index;

			for (radius_point_index = 0; radius_point_index < polyhedron->points.count; radius_point_index++)
			{
				real distance = distance3d(&polyhedron->points.element(radius_point_index), &center);

				if (distance > radius)
				{
					radius = distance;
				}
			}

			polyhedron->center = center;
			polyhedron->radius = radius;
		}
	}

	return true;
}

void structure_builder::print_cluster_diagnostics(char const *description) const
{
	long leaf_index;
	long portal_index;
	long cluster_index;
	long adjacent_leaf_count = 0;
	long discarded_portal_count = 0;
	long minimum_vertex_count = LONG_MAX;
	long maximum_vertex_count = LONG_MIN;
	long degenerate_cluster_count = 0;
	long minimum_portal_count = LONG_MAX;
	long maximum_portal_count = LONG_MIN;

	for (leaf_index = 0; leaf_index < leaf_map.leaves.count; leaf_index++)
	{
		map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, leaf_index & MASK(31), map_leaf);
		long connection_index;

		for (connection_index = 0; connection_index < leaf->connection_designators.count; connection_index++)
		{
			long connection_designator = *TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, connection_index, long);

			if (connection_designator & k_leaf_connection_designator_closed_flag)
			{
				adjacent_leaf_count++;
				break;
			}
		}
	}

	for (portal_index = 0; portal_index < portals.count; portal_index++)
	{
		structure_builder_portal const *portal = portals.get_element(portal_index);

		if (portal->discarded)
		{
			discarded_portal_count++;
		}
		else
		{
			minimum_vertex_count = MIN(minimum_vertex_count, portal->vertices.count);
			maximum_vertex_count = MAX(maximum_vertex_count, portal->vertices.count);
		}
	}
	if (portals.count == 0)
	{
		minimum_vertex_count = maximum_vertex_count = 0;
	}

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster const *cluster = clusters.get_element(cluster_index);

		if (cluster->degenerate)
		{
			degenerate_cluster_count++;
		}
		else
		{
			minimum_portal_count = MIN(minimum_portal_count, cluster->portal_designators.count);
			maximum_portal_count = MAX(maximum_portal_count, cluster->portal_designators.count);
		}
	}
	if (clusters.count == 0)
	{
		minimum_portal_count = maximum_portal_count = 0;
	}

	wprintf(c_string_resource(3758).c_str(), c_string_converter(description).get_wide());
	wprintf(c_string_resource(3759).c_str(), leaves.count, adjacent_leaf_count);
	wprintf(c_string_resource(3760).c_str(), valid_portal_count, discarded_portal_count, minimum_vertex_count, maximum_vertex_count);
	wprintf(c_string_resource(3761).c_str(), valid_cluster_count, degenerate_cluster_count, minimum_portal_count, maximum_portal_count);
}

void structure_builder::print_render_bsp_diagnostics() const
{
	wprintf(c_string_resource(3762).c_str());
	wprintf(c_string_resource(3763).c_str(), world_bounds.x0, world_bounds.y0, world_bounds.z0, world_bounds.x1, world_bounds.y1, world_bounds.z1);
	wprintf(c_string_resource(3764).c_str(), nodes.count, leaves.count);
}

void structure_builder::write_collision_materials(connected_geometry const *connected, array_template<long> *material_remap_table, structure_bsp *structure) const
{
	long connected_material_index;

	material_remap_table->resize_fill(connected->materials.count, NONE);

	for (connected_material_index = 0; connected_material_index < connected->materials.count; connected_material_index++)
	{
		connected_material const *connected_material = connected->materials.get_element(connected_material_index);

		if (connected_material->type == _connected_material_type_normal && TEST_BIT(connected_material->flags, _connected_material_collision_bit))
		{
			long material_index;

			for (material_index = 0; material_index < structure->collision_materials.count; material_index++)
			{
				structure_collision_material *material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 513, structure)->collision_materials, material_index, structure_collision_material);

				if (TEST_BIT(connected_material->flags, _connected_material_has_shader_bit))
				{
					char const *shader_name = connected_material->shader_group_tag == SHADER_DEFINITION_TAG ? material->shader.name : material->old_shader.name;

					wchar_t collision_material_name_wide[260];

					if (!MultiByteToWideChar(CP_UTF8, 0, shader_name, NONE, collision_material_name_wide, NUMBEROF(collision_material_name_wide)))
					{
						match_assert(THIS_FILE, 522, false);
					}

					if (wcscmp(collision_material_name_wide, connected_material->shader_tag_path) == 0)
					{
						if (TEST_BIT(connected_material->flags, _connected_material_collision_conveyor_bit))
						{
							if (material->conveyor_surface_index != NONE)
							{
								structure_conveyor_surface const *conveyor_surface = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 530, structure)->conveyor_surfaces, material->conveyor_surface_index, structure_conveyor_surface);

								if (realcmp(conveyor_surface->u.i, connected_material->conveyor_u.i) &&
									realcmp(conveyor_surface->u.j, connected_material->conveyor_u.j) &&
									realcmp(conveyor_surface->u.k, connected_material->conveyor_u.k) &&
									realcmp(conveyor_surface->v.i, connected_material->conveyor_v.i) &&
									realcmp(conveyor_surface->v.j, connected_material->conveyor_v.j) &&
									realcmp(conveyor_surface->v.k, connected_material->conveyor_v.k))
								{
									break;
								}
							}
						}
						else if (material->conveyor_surface_index == NONE)
						{
							break;
						}
					}
				}
				else if (material->shader.name[0] == '\0' && material->old_shader.name[0] == '\0')
				{
					break;
				}
			}

			if (material_index >= structure->collision_materials.count)
			{
				structure_collision_material *material;

				material_index = tool_tag_block_add_element(THIS_FILE, 561, &structure->collision_materials);
				material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 562, structure)->collision_materials, material_index, structure_collision_material);

				if (TEST_BIT(connected_material->flags, _connected_material_has_shader_bit))
				{
					char shader_tag_path_char[260];

					match_assert(THIS_FILE, 566, connected_material->shader_group_tag!=NONE);

					if (!WideCharToMultiByte(CP_UTF8, 0, connected_material->shader_tag_path, NONE, shader_tag_path_char, sizeof(shader_tag_path_char), NULL, NULL))
					{
						match_assert(THIS_FILE, 571, false);
					}

					if (connected_material->shader_group_tag == SHADER_DEFINITION_TAG)
					{
						tag_reference_set(&material->shader, connected_material->shader_group_tag, shader_tag_path_char);
					}
					else
					{
						tag_reference_set(&material->old_shader, connected_material->shader_group_tag, shader_tag_path_char);
					}
				}

				if (TEST_BIT(connected_material->flags, _connected_material_collision_conveyor_bit))
				{
					structure_conveyor_surface *conveyor_surface;

					material->conveyor_surface_index = (short)tag_block_add_element(&structure->conveyor_surfaces);
					conveyor_surface = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 586, structure)->conveyor_surfaces, material->conveyor_surface_index, structure_conveyor_surface);
					conveyor_surface->u = connected_material->conveyor_u;
					conveyor_surface->v = connected_material->conveyor_v;
				}
				else
				{
					material->conveyor_surface_index = NONE;
				}
			}

			material_remap_table->element(connected_material_index) = material_index;
		}
	}
}

void structure_builder::write_collision_bsp(collision_geometry const *collision, array_template<long> const *material_remap_table, structure_bsp *structure) const
{
	collision_bsp *bsp;

	tool_tag_block_resize(THIS_FILE, 612, &structure->collision_bsp, 1);
	bsp = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 613, structure)->collision_bsp, 0, collision_bsp);
	collision->write_to_tag(bsp, material_remap_table);
}

void structure_builder::write_portals_and_clusters(structure_bsp *structure) const
{
	assert_clusters_valid();
	assert_portals_valid();
	assert_render_bsp_valid(false);

	match_assert(THIS_FILE, 629, TEST_BIT(status_flags, _structure_builder_status_final_portals_and_clusters_bit));

	tool_tag_block_resize(THIS_FILE, 631, &structure->clusters, clusters.count);
	tool_tag_block_resize(THIS_FILE, 632, &structure->cluster_portals, portals.count);
	tool_tag_data_resize(THIS_FILE, 633, &structure->cluster_pvs_data, clusters.count*BIT_VECTOR_SIZE_IN_BYTES(clusters.count));
	tool_tag_data_resize(THIS_FILE, 634, &structure->sound_cluster_data, 0);
	tool_tag_block_resize(THIS_FILE, 635, &structure->leaf_map.leaves, 0);
	tool_tag_block_resize(THIS_FILE, 636, &structure->leaf_map.connections, 0);
	tool_tag_block_resize(THIS_FILE, 637, &structure->audibility, 0);

	long cluster_index;

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster const *cluster = clusters.get_element(cluster_index);
		structure_cluster *tag_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 646, structure)->clusters, cluster_index, structure_cluster);
		long cluster_portal_index;

		match_assert(THIS_FILE, 649, !cluster->degenerate);

		tag_cluster->scenario_sky_palette_index = (char)cluster->sky_index;
		tag_cluster->scenario_visible_sky_index = (char)cluster->sky_index;
		tag_cluster->media_index = (char)cluster->media_index;
		tag_cluster->scenario_atmospheric_fog_index = NONE;
		tag_cluster->planar_fog_designator = NONE;
		tag_cluster->visible_fog_plane_index = NONE;
		tag_cluster->background_sound_palette_index = NONE;
		tag_cluster->sound_environment_palette_index = NONE;
		tag_cluster->weather_palette_index = NONE;
		tag_cluster->ambience_sound_cluster_index = NONE;
		tag_cluster->reverb_sound_cluster_index = NONE;
		tag_cluster->first_runtime_decal_index = NONE;
		tag_cluster->runtime_decal_count = 0;

		tool_tag_block_resize(THIS_FILE, 729, &tag_cluster->portal_indices, cluster->portal_designators.count);
		for (cluster_portal_index = 0; cluster_portal_index < cluster->portal_designators.count; cluster_portal_index++)
		{
			long portal_designator = cluster->portal_designators.element(cluster_portal_index);
			long portal_index = PORTAL_DESIGNATOR_INDEX(portal_designator);

			match_assert(THIS_FILE, 736, portals.is_valid_index(portal_index));
			*TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 737, tag_cluster)->portal_indices, cluster_portal_index, short) = (short)portal_index;
		}
	}

	long portal_index;

	for (portal_index = 0; portal_index < valid_portal_count; portal_index++)
	{
		structure_builder_portal const *portal = portals.get_element(portal_index);
		cluster_portal *tag_portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 752, structure)->cluster_portals, portal_index, cluster_portal);
		bool reverse_vertices = false;
		long vertex_index;

		match_assert(THIS_FILE, 756, !portal->discarded);
		match_assert(THIS_FILE, 757, clusters.is_valid_index(portal->cluster_indices[0]));
		match_assert(THIS_FILE, 758, clusters.is_valid_index(portal->cluster_indices[1]));

		if (PORTAL_PLANE_DESIGNATOR_REVERSED(portal->bsp_plane_designator))
		{
			tag_portal->cluster_indices[0] = portal->cluster_indices[1];
			tag_portal->cluster_indices[1] = portal->cluster_indices[0];
			reverse_vertices = true;
		}
		else
		{
			tag_portal->cluster_indices[0] = portal->cluster_indices[0];
			tag_portal->cluster_indices[1] = portal->cluster_indices[1];
			reverse_vertices = false;
		}

		tag_portal->plane_index = PORTAL_PLANE_DESIGNATOR_INDEX(portal->bsp_plane_designator);
		tag_portal->centroid = portal->centroid;
		tag_portal->bounding_radius = portal->bounding_radius;
		tag_portal->flags = portal->flags;

		tool_tag_block_resize(THIS_FILE, 783, &tag_portal->vertices, portal->vertices.count);
		for (vertex_index = 0; vertex_index < portal->vertices.count; vertex_index++)
		{
			long tag_vertex_index = reverse_vertices ? portal->vertices.count - vertex_index - 1 : vertex_index;

			*TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 789, tag_portal)->vertices, tag_vertex_index, real_point3d) = portal->vertices.element(vertex_index);
		}
	}

	long pvs_cluster_index;

	for (pvs_cluster_index = 0; pvs_cluster_index < clusters.count; pvs_cluster_index++)
	{
		unsigned long *cluster_pvs = structure_bsp_get_cluster_pvs(structure, (short)pvs_cluster_index);

		csmemset(cluster_pvs, NONE, BIT_VECTOR_SIZE_IN_BYTES(clusters.count));
	}

	if (TEST_BIT(parameter_flags, _structure_builder_parameter_write_leaf_map_bit))
	{
		tool_duplicate_recursive_tag_block_elements(THIS_FILE, 810, &leaf_map.leaves, &structure->leaf_map.leaves);
		tool_duplicate_recursive_tag_block_elements(THIS_FILE, 811, &leaf_map.connections, &structure->leaf_map.connections);
	}
}

void structure_builder::write_render_bsp(structure_bsp *structure) const
{
	long leaf_index;

	match_assert(THIS_FILE, 821, structure);

	structure->world_bounds = connected->world_bounds;
	tool_tag_block_resize(THIS_FILE, 829, &structure->leaves, leaves.count);
	for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
	{
		structure_builder_leaf const *leaf = leaves.get_element(leaf_index);
		structure_leaf *tag_leaf = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 853, structure)->leaves, leaf_index, structure_leaf);

		tag_leaf->cluster_index = (short)leaf->cluster_index;
	}
}

/* the names and the meaning of this function and the next one are guesses: they count the sides of the surfaces of a leaf that have an entry in a table with two entries for each triangle */
long structure_builder::count_leaf_surface_references(long leaf_index, long *surface_reference_count, array_template<long> const *triangle_side_table, long unused) const
{
	structure_builder_leaf const *leaf = leaves.get_element(leaf_index);
	long leaf_reference_count = 0;
	long reference_index;

	for (reference_index = 0; reference_index < leaf->surface_references.count; reference_index++)
	{
		leaf_surface_reference const *reference = leaf->surface_references.get_element(reference_index);
		long connected_triangle_index = reference->connected_triangle_index;
		long entry;

		entry = triangle_side_table->element(2*reference->connected_triangle_index);
		if (entry != NONE)
		{
			(*surface_reference_count)++;
			leaf_reference_count++;
		}

		entry = triangle_side_table->element(2*reference->connected_triangle_index + 1);
		if (entry != NONE)
		{
			(*surface_reference_count)++;
			leaf_reference_count++;
		}
	}

	return leaf_reference_count;
}

long structure_builder::count_surface_references(array_template<long> const *triangle_side_table) const
{
	long surface_reference_count = 0;
	long leaf_index;

	for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
	{
		count_leaf_surface_references(leaf_index, &surface_reference_count, triangle_side_table, 0);
	}

	return surface_reference_count;
}

static long structure_cluster_index_from_point(structure_bsp *structure, real_point3d const *point)
{
	long leaf_index = bsp3d_test_point((bsp3d const *)TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 921, structure)->collision_bsp, 0, collision_bsp), 0, point);

	if (leaf_index == NONE)
	{
		return NONE;
	}
	else
	{
		structure_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 929, structure)->leaves, leaf_index, structure_leaf);

		return leaf->cluster_index;
	}
}

bool structure_builder::write_structure_sky_owner_clusters(structure_bsp *structure) const
{
	long sky_index;

	tag_block_resize(&structure->structure_sky_to_owner_cluster_lookup, MAXIMUM_SKIES_PER_SCENARIO);
	for (sky_index = 0; sky_index < MAXIMUM_SKIES_PER_SCENARIO; sky_index++)
	{
		short *owner_cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 942, structure)->structure_sky_to_owner_cluster_lookup, sky_index, short);

		*owner_cluster_index = NONE;
	}

	long marker_index;

	for (marker_index = 0; marker_index < markers.count; marker_index++)
	{
		structure_marker const *marker = markers.get_element(marker_index);

		if (csstricmp(marker->name, "+sky") == 0)
		{
			long cluster_index = structure_cluster_index_from_point(structure, &marker->position);

			if (cluster_index != NONE)
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 957, structure)->clusters, cluster_index, structure_cluster);

				SET_FLAG(cluster->flags, _structure_cluster_is_the_sky_bit, true);

				if (cluster->scenario_sky_palette_index != NONE)
				{
					short *owner_cluster_index;

					match_assert(THIS_FILE, 962, cluster->scenario_sky_palette_index>=0 && cluster->scenario_sky_palette_index<MAXIMUM_SKIES_PER_SCENARIO);
					owner_cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 963, structure)->structure_sky_to_owner_cluster_lookup, cluster->scenario_sky_palette_index, short);

					if (*owner_cluster_index == NONE)
					{
						*owner_cluster_index = (short)cluster_index;
					}
					else
					{
						error(_error_silent, c_string_resource(3765).c_str(), marker_index);
					}
				}
				else
				{
					error(_error_silent, c_string_resource(3766).c_str(), marker_index);
				}
			}
			else
			{
				error(_error_silent, c_string_resource(3767).c_str(), marker_index);
			}
		}
	}

	return true;
}

void structure_builder::write_structure_markers(structure_bsp *structure) const
{
	long marker_index;
	long marker_count = markers.count;

	tool_tag_block_resize(THIS_FILE, 996, &structure->markers, markers.count);
	for (marker_index = 0; marker_index < marker_count; marker_index++)
	{
		structure_marker *tag_marker = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1000, structure)->markers, marker_index, structure_marker);

		*tag_marker = markers.element(marker_index);
	}
}

void structure_builder::write_environment_objects(structure_bsp *structure) const
{
	long palette_index;
	long palette_count = environment_object_palette.count;

	tool_tag_block_resize(THIS_FILE, 1015, &structure->environment_object_palette, environment_object_palette.count);
	for (palette_index = 0; palette_index < palette_count; palette_index++)
	{
		structure_environment_object_palette_entry *tag_entry = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1019, structure)->environment_object_palette, palette_index, structure_environment_object_palette_entry);
		temporary_environment_object_palette_entry const *entry = environment_object_palette.get_element(palette_index);

		char path_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, entry->name, NONE, path_char, sizeof(path_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 1025, false);
		}

		tag_reference_set(&tag_entry->definition, SCENERY_DEFINITION_TAG, path_char);
		tag_reference_set(&tag_entry->model, RENDER_MODEL_DEFINITION_TAG, path_char);
	}

	long environment_object_index;
	long environment_object_count = environment_objects.count;

	tool_tag_block_resize(THIS_FILE, 1037, &structure->environment_objects, environment_objects.count);
	for (environment_object_index = 0; environment_object_index < environment_object_count; environment_object_index++)
	{
		structure_environment_object *tag_object = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1041, structure)->environment_objects, environment_object_index, structure_environment_object);

		*tag_object = environment_objects.element(environment_object_index);
	}
}

void structure_builder::write_poop_definition(structure_bsp *structure, array_template<structure_poop_definition> const *poop_definitions, long poop_definition_index, connected_geometry const *render_connected, render_geometry const *render, array_template<structure_builder_cluster> *render_clusters, connected_geometry const *collision_connected, collision_geometry const *collision, array_template<structure_builder_leaf> *render_leaves) const
{
	long poop_tag_block_index = tool_tag_block_add_element(THIS_FILE, 1060, &structure->instanced_geometry_definitions);
	structure_instanced_geometry_definition *poop_definition_block_element = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, poop_tag_block_index, structure_instanced_geometry_definition);
	structure_cluster_data *render_data;

	tool_tag_block_resize(THIS_FILE, 1064, &poop_definition_block_element->render_data, 1);
	render_data = TAG_BLOCK_GET_ELEMENT(&poop_definition_block_element->render_data, 0, structure_cluster_data);

	real_rectangle3d const *bounds = &render_connected->world_bounds;
	real_point3d corner;

	corner.x = bounds->x1;
	corner.y = bounds->y1;
	corner.z = bounds->z1;
	poop_definition_block_element->bounding_sphere_center.x = (bounds->x0 + bounds->x1) * 0.5f;
	poop_definition_block_element->bounding_sphere_center.y = (bounds->y0 + bounds->y1) * 0.5f;
	poop_definition_block_element->bounding_sphere_center.z = (bounds->z0 + bounds->z1) * 0.5f;
	poop_definition_block_element->bounding_sphere_radius = distance3d(&poop_definition_block_element->bounding_sphere_center, &corner);

	structure_poop_definition const *poop_definition = poop_definitions->get_element(poop_definition_index);

	match_assert(THIS_FILE, 1084, poop_definition_index==poop_tag_block_index);

	render->write_to_instanced_geometry_definition(&render_data->section, poop_definition_block_element, render_clusters);

	long checksum = 0;
	long raw_vertex_count = render_data->section.raw_vertices.count;

	for (long raw_vertex_index = 0; raw_vertex_index < raw_vertex_count; raw_vertex_index++)
	{
		geometry_vertex const *raw_vertex = TAG_BLOCK_GET_ELEMENT(&render_data->section.raw_vertices, raw_vertex_index, geometry_vertex);

		checksum ^= get_real_point3d_checksum(&raw_vertex->point.position) * raw_vertex_index;
	}

	word const *strip_indices = (word const *)tag_block_get_address(&render_data->section.indices);
	long strip_index_count = render_data->section.indices.count;

	for (long strip_index = 0; strip_index < strip_index_count; strip_index++)
	{
		long strip_vertex = strip_indices[strip_index] << (strip_index % 16);

		checksum ^= strip_vertex;
	}
	poop_definition_block_element->geometry_checksum = checksum;

	if (TEST_BIT(collision->status_flags, _collision_geometry_status_built_collision_geometry_bit))
	{
		{
			array_template<long> material_remap_table;

			write_collision_materials(collision_connected, &material_remap_table, structure);
			collision->write_to_tag(&poop_definition_block_element->bsp, &material_remap_table);
		}

		long surface_reference_count = 0;

		tag_block_resize(&poop_definition_block_element->render_leaves, render_leaves->count);
		for (long leaf_index = 0; leaf_index < render_leaves->count; leaf_index++)
		{
			long unused = 0;
			structure_builder_leaf *render_leaf = render_leaves->get_element(leaf_index);
			structure_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1137, poop_definition_block_element)->render_leaves, leaf_index, structure_leaf);
			long reference_index;

			match_assert(THIS_FILE, 1140, render_leaf->cluster_index==0);
			leaf->cluster_index = (short)render_leaf->cluster_index;
			leaf->first_surface_reference_index = surface_reference_count;

			for (reference_index = 0; reference_index < render_leaf->surface_references.count; reference_index++)
			{
				leaf_surface_reference const *leaf_reference = render_leaf->surface_references.get_element(reference_index);
				connected_triangle_render_mapping const *mapping = render->get_connected_triangle_mappings()->get_element(leaf_reference->connected_triangle_index);
				long side;

				for (side = 0; side < NUMBER_OF_RENDER_SIDES; side++)
				{
					if (mapping->triangle_indices[side] != NONE)
					{
						long triangle_index = mapping->triangle_indices[side];
						render_triangle const *triangle = render->get_section(0)->triangles.get_element(triangle_index);
						long surface_reference_index = tag_block_add_element(&poop_definition_block_element->surface_references);
						structure_surface_reference *surface_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1159, poop_definition_block_element)->surface_references, surface_reference_index, structure_surface_reference);

						surface_reference->bsp3d_node_index = leaf_reference->bsp3d_node_index;
						surface_reference->strip_index = (word)triangle->indices_start_index;
						surface_reference->lightmap_triangle_index = (word)triangle_index;
						surface_reference_count++;
					}
				}
			}

			leaf->surface_reference_count = (short)(surface_reference_count - leaf->first_surface_reference_index);
		}
	}
}

void structure_builder::write_poop_instance(structure_bsp *structure, structure_scene const *structure_scene, long poop_instance_index) const
{
	long instance_tag_block_index = tag_block_add_element(&structure->instanced_geometry_instances);
	structure_instanced_geometry_instance *tag_instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instance_tag_block_index, structure_instanced_geometry_instance);

	match_assert(THIS_FILE, 1189, instance_tag_block_index==poop_instance_index);

	structure_poop_instance const *instance = structure_scene->poop_instances.get_element(poop_instance_index);
	match_assert(THIS_FILE, 1193, instance->definition_index>=0 && instance->definition_index<structure_scene->poop_definitions.count);

	tag_instance->definition_block_index = (short)instance->definition_index;
	tag_instance->runtime_subcluster_render_first_bitvector_index = 0;
	tag_instance->runtime_magic_render_number = 0;
	matrix4x3_from_orientation(&tag_instance->world_transform, &instance->orientation);

	long checksum = 0;

	checksum ^= get_real_point3d_checksum(&tag_instance->world_transform.position);
	checksum ^= get_real_vector3d_checksum(&tag_instance->world_transform.forward);
	checksum ^= get_real_vector3d_checksum(&tag_instance->world_transform.up);
	tag_instance->transform_checksum = checksum;

	char name_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, instance->name, NONE, name_char, sizeof(name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 1216, false);
	}
	tag_instance->name = string_id_new(name_char);

	switch (instance->pathfinding_policy)
	{
	case _structure_poop_pathfinding_policy_cutout:
		tag_instance->pathfinding_policy = 0;
		break;
	case _structure_poop_pathfinding_policy_static:
		tag_instance->pathfinding_policy = 1;
		break;
	case _structure_poop_pathfinding_policy_none:
		tag_instance->pathfinding_policy = 2;
		break;
	default:
		match_halt(THIS_FILE, 1225);
		break;
	}

	if (instance->not_in_lightprobes)
	{
		SET_FLAG(tag_instance->flags, 0, true);
	}

	switch (instance->lightmapping_policy)
	{
	case _structure_poop_lightmapping_policy_by_size:
		{
			structure_instanced_geometry_definition const *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_index, structure_instanced_geometry_definition);
			real maximum_per_vertex_radius = 0.5f;

			if (definition->bounding_sphere_radius <= maximum_per_vertex_radius)
			{
				tag_instance->lightmapping_policy = _instanced_geometry_lightmapping_policy_per_vertex;
			}
			else
			{
				tag_instance->lightmapping_policy = _instanced_geometry_lightmapping_policy_per_pixel;
			}
		}
		break;
	case _structure_poop_lightmapping_policy_per_pixel:
		tag_instance->lightmapping_policy = _instanced_geometry_lightmapping_policy_per_pixel;
		break;
	case _structure_poop_lightmapping_policy_per_vertex:
		tag_instance->lightmapping_policy = _instanced_geometry_lightmapping_policy_per_vertex;
		break;
	}
}

void structure_builder::write_instance_clusters(structure_bsp *structure)
{
	long cluster_index;

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster *cluster = clusters.get_element(cluster_index);
		structure_cluster *tag_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1268, structure)->clusters, cluster_index, structure_cluster);

		if (tag_block_resize(&tag_cluster->instanced_geometry_indices, cluster->instanced_geometry_indices.count))
		{
			long index;

			for (index = 0; index < cluster->instanced_geometry_indices.count; index++)
			{
				*TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1275, tag_cluster)->instanced_geometry_indices, index, short) = (short)cluster->instanced_geometry_indices.element(index);
			}
		}
		else
		{
			match_vassert(THIS_FILE, 1280, false, "write_instance_clusters:tag block resize failed!");
		}
	}
}

void structure_builder::write_weather_polyhedra(structure_bsp *structure) const
{
	if (weather_polyhedra.count > 0)
	{
		long polyhedron_index;

		tag_block_resize(&structure->weather_polyhedra, weather_polyhedra.count);
		for (polyhedron_index = 0; polyhedron_index < weather_polyhedra.count; polyhedron_index++)
		{
			structure_weather_polyhedron *tag_polyhedron = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1294, structure)->weather_polyhedra, polyhedron_index, structure_weather_polyhedron);
			structure_builder_weather_polyhedron const *polyhedron = weather_polyhedra.get_element(polyhedron_index);

			tag_polyhedron->bounding_sphere_center = polyhedron->center;
			tag_polyhedron->bounding_sphere_radius = polyhedron->radius;
			if (polyhedron->planes.count > 0)
			{
				tag_block_resize(&tag_polyhedron->planes, polyhedron->planes.count);
				if (tag_polyhedron->planes.count > 0 && tag_polyhedron->planes.count == polyhedron->planes.count)
				{
					long plane_index;

					for (plane_index = 0; plane_index < polyhedron->planes.count; plane_index++)
					{
						real_plane3d *plane = TAG_BLOCK_GET_ELEMENT(&tag_polyhedron->planes, plane_index, real_plane3d);

						if (plane)
						{
							*plane = polyhedron->planes.element(plane_index);
						}
					}
				}
			}
		}
	}
}

void structure_builder::assert_portals_valid() const
{
}

void structure_builder::assert_clusters_valid() const
{
}

void structure_builder::assert_render_bsp_valid(bool finished) const
{
}
