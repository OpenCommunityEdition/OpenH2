/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_group_access.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/structure_geometry/analyze_structure.h"
#include "tool/tool.h"
#include <stdio.h>
#include <windows.h>
#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\analyze_structure.cpp"

/* ---------- prototypes/COLLISION_BSP_DEFINITIONS.CPP */

long collision_bsp_count_bad_surfaces(collision_bsp const *bsp);

/* ---------- prototypes */

static void analyze_structure(long structure_bsp_index);
static void print_structure_sizes(long structure_bsp_index, FILE *f);
static void analyze_collision_bsp(collision_bsp const *bsp);
static void print_collision_bsp_sizes(collision_bsp const *bsp, long *old_size, long *new_size, FILE *f);
static void print_structure_bsp_sizes(structure_bsp const *bsp, long collision_bsp_size, long *old_size, long *new_size, FILE *f);
static bool modify_structure(structure_bsp *structure);

/* ---------- globals */

extern tag_group scenario_structure_bsp_group;

static bool print_sizes_header = true;
static FILE *structure_analysis_file = NULL;

/* ---------- public code */

void analyze_structure_argv(wchar_t **argv)
{
	if (!wcscmp(argv[0], L"*"))
	{
		void const *index = tag_file_index_build(NULL, NULL, NULL, false);

		if (index)
		{
			tag_file_index_iterator iterator;
			tag_file_index_file file;

			tag_file_index_iterator_new(&iterator, index, STRUCTURE_BSP_TAG, NULL, false);
			while (tag_file_index_iterator_next(&iterator, &file))
			{
				long structure_bsp_index = tag_load(STRUCTURE_BSP_TAG, file.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

				if (structure_bsp_index != NONE)
				{
					analyze_structure(structure_bsp_index);
					tag_unload(structure_bsp_index);
				}
				else
				{
					error(_error_silent, c_string_resource(3732).c_str(), c_string_converter(file.name).get_wide());
				}
			}

			tag_file_index_free(index);
		}
		else
		{
			error(_error_silent, c_string_resource(3733).c_str());
		}
	}
	else
	{
		wchar_t tag_path[256];

		if (tool_build_paths(argv[0], NULL, NULL, tag_path, NULL))
		{
			char tag_path_char[260];

			if (!WideCharToMultiByte(CP_UTF8, 0, tag_path, NONE, tag_path_char, sizeof(tag_path_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 102, false);
			}

			long structure_bsp_index = tag_load(STRUCTURE_BSP_TAG, tag_path_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

			if (structure_bsp_index != NONE)
			{
				analyze_structure(structure_bsp_index);
				tag_unload(structure_bsp_index);
			}
			else
			{
				error(_error_silent, c_string_resource(3734).c_str(), c_string_converter(tag_path).get_wide());
			}
		}
	}

	wprintf(c_string_resource(3735).c_str());
}

/* ---------- private code */

/* The switches and the names of the functions below them are guesses: only the last switch is on. */
static void analyze_structure(long structure_bsp_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&_assert_return(structure, "structure", THIS_FILE, 132)->collision_bsp, 0, collision_bsp);
	bool analyze_bsp = false;
	bool print_sizes = false;
	bool modify = false;
	bool count_bad_surfaces = true;

	if (analyze_bsp)
	{
		analyze_collision_bsp(bsp);
	}

	if (print_sizes)
	{
		if (!structure_analysis_file)
		{
			fopen_s(&structure_analysis_file, "structure_analysis.txt", "w");
		}

		if (structure_analysis_file)
		{
			print_structure_sizes(structure_bsp_index, structure_analysis_file);
		}

		print_structure_sizes(structure_bsp_index, NULL);
	}

	if (modify)
	{
		if (modify_structure(structure))
		{
			tag_save(structure_bsp_index);
		}
	}

	if (structure_analysis_file)
	{
		fclose(structure_analysis_file);
	}

	if (count_bad_surfaces)
	{
		long structure_bad_surface_count = collision_bsp_count_bad_surfaces(bsp);
		long instance_bad_surface_count = 0;

		for (long definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; ++definition_index)
		{
			structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);

			instance_bad_surface_count += collision_bsp_count_bad_surfaces(&definition->bsp);
		}

		if (structure_bad_surface_count < 0)
		{
			error(_error_silent, c_string_resource(5206).c_str(), c_string_converter(tag_get_name(structure_bsp_index)).get_wide());
		}
		else if (structure_bad_surface_count + instance_bad_surface_count > 0)
		{
			error(_error_silent, c_string_resource(3736).c_str(), c_string_converter(tag_get_name(structure_bsp_index)).get_wide(), structure_bad_surface_count, instance_bad_surface_count);
		}
		else
		{
			error(_error_silent, c_string_resource(3737).c_str(), c_string_converter(tag_get_name(structure_bsp_index)).get_wide());
		}
	}
}

static void print_structure_sizes(long structure_bsp_index, FILE *f)
{
	structure_bsp const *structure = (structure_bsp const *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	long old_size = 0;
	long new_size = 0;
	bool print_collision_bsp = true;
	bool print_structure_bsp = false;

	if (!f)
	{
		f = stdout;
	}

	fprintf(f, "\n### %s\n", tag_get_name(structure_bsp_index));
	print_sizes_header = true;

	if (print_collision_bsp)
	{
		print_collision_bsp_sizes(TAG_BLOCK_GET_ELEMENT(&_assert_return(structure, "structure", THIS_FILE, 289)->collision_bsp, 0, collision_bsp), &old_size, &new_size, f);
	}

	if (print_structure_bsp)
	{
		print_structure_bsp_sizes(structure, old_size, &old_size, &new_size, f);
	}

	fprintf(f, "\n\n%16s%24d%12d%12d bytes\n", "total", old_size, new_size, old_size - new_size);
}

static void analyze_collision_bsp(collision_bsp const *bsp)
{
}

/* The new sizes are those of the elements today, the old ones those of a former format. */
static void print_collision_bsp_sizes(collision_bsp const *bsp, long *old_size, long *new_size, FILE *f)
{
	long old_bsp3d_node_size = bsp->bsp3d.nodes.count * 12;
	long old_plane_size = bsp->bsp3d.planes.count * 16;
	long old_leaf_size = bsp->leaves.count * 8;
	long old_bsp2d_reference_size = bsp->bsp2d_references.count * 8;
	long old_bsp2d_node_size = bsp->bsp2d.nodes.count * 20;
	long old_surface_size = bsp->surfaces.count * 12;
	long old_edge_size = bsp->edges.count * 24;
	long old_vertex_size = bsp->vertices.count * 16;
	long old_total_size = sizeof(collision_bsp) + old_bsp3d_node_size + old_plane_size + old_leaf_size + old_bsp2d_reference_size + old_bsp2d_node_size + old_surface_size + old_edge_size + old_vertex_size;
	long new_bsp3d_node_size = bsp->bsp3d.nodes.count * 8;
	long new_plane_size = bsp->bsp3d.planes.count * 16;
	long new_leaf_size = bsp->leaves.count * 4;
	long new_bsp2d_reference_size = bsp->bsp2d_references.count * 4;
	long new_bsp2d_node_size = bsp->bsp2d.nodes.count * 16;
	long new_surface_size = bsp->surfaces.count * 8;
	long new_edge_size = bsp->edges.count * 12;
	long new_vertex_size = bsp->vertices.count * 16;
	long new_total_size = sizeof(collision_bsp) + new_bsp3d_node_size + new_plane_size + new_leaf_size + new_bsp2d_reference_size + new_bsp2d_node_size + new_surface_size + new_edge_size + new_vertex_size;
	bool bsp3d_node_count_fits = bsp->bsp3d.nodes.count < SHRT_MAX;
	bool plane_count_fits = bsp->bsp3d.planes.count < SHRT_MAX;
	bool leaf_count_fits = bsp->leaves.count < SHRT_MAX;
	bool bsp2d_reference_count_fits = bsp->bsp2d_references.count < USHRT_MAX;
	bool bsp2d_node_count_fits = bsp->bsp2d.nodes.count < SHRT_MAX;
	bool surface_count_fits = bsp->surfaces.count < SHRT_MAX;
	bool edge_count_fits = bsp->edges.count < USHRT_MAX;
	bool vertex_count_fits = bsp->vertices.count < USHRT_MAX;
	bool fits = bsp3d_node_count_fits && plane_count_fits && leaf_count_fits && bsp2d_reference_count_fits && bsp2d_node_count_fits && surface_count_fits && edge_count_fits && vertex_count_fits;

	*old_size += old_total_size;
	*new_size += new_total_size;

	match_assert(THIS_FILE, 356, f);

	if (print_sizes_header)
	{
		fprintf(f, "%16s%12s%12s%12s%12s\n", "part", "count", "size", "new size", "difference");
		print_sizes_header = false;
	}
	else
	{
		fprintf(f, "----------------------------------------------------------------\n");
	}

	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "3d nodes", bsp->bsp3d.nodes.count, old_bsp3d_node_size, new_bsp3d_node_size, old_bsp3d_node_size - new_bsp3d_node_size, bsp3d_node_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "3d planes", bsp->bsp3d.planes.count, old_plane_size, new_plane_size, old_plane_size - new_plane_size, plane_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "3d leaves", bsp->leaves.count, old_leaf_size, new_leaf_size, old_leaf_size - new_leaf_size, leaf_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "2d references", bsp->bsp2d_references.count, old_bsp2d_reference_size, new_bsp2d_reference_size, old_bsp2d_reference_size - new_bsp2d_reference_size, bsp2d_reference_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "2d nodes", bsp->bsp2d.nodes.count, old_bsp2d_node_size, new_bsp2d_node_size, old_bsp2d_node_size - new_bsp2d_node_size, bsp2d_node_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "surfaces", bsp->surfaces.count, old_surface_size, new_surface_size, old_surface_size - new_surface_size, surface_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "edges", bsp->edges.count, old_edge_size, new_edge_size, old_edge_size - new_edge_size, edge_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "vertices", bsp->vertices.count, old_vertex_size, new_vertex_size, old_vertex_size - new_vertex_size, vertex_count_fits ? "" : " *");
}

static void print_structure_bsp_sizes(structure_bsp const *bsp, long collision_bsp_size, long *old_size, long *new_size, FILE *f)
{
	tag_block dummy_structure_block;
	long error_report_count = bsp->errors.count;
	long error_report_size = tag_block_size(&bsp->errors);
	long collision_material_count = bsp->collision_materials.count;
	long collision_material_size = tag_block_size(&bsp->collision_materials);
	long leaf_count = bsp->leaves.count;
	long leaf_size = tag_block_size(&bsp->leaves);
	long cluster_count = bsp->clusters.count;
	long cluster_size = cluster_count * sizeof(structure_cluster);
	long cluster_pvs_data_size = bsp->cluster_pvs_data.size;
	long cluster_portal_count = bsp->cluster_portals.count;
	long cluster_portal_size = tag_block_size(&bsp->cluster_portals);
	long breakable_surface_count = bsp->breakable_surfaces.count;
	long breakable_surface_size = tag_block_size(&bsp->breakable_surfaces);
	long fog_plane_count = bsp->fog_planes.count;
	long fog_plane_size = tag_block_size(&bsp->fog_planes);
	long weather_palette_count = bsp->weather_palette.count;
	long weather_palette_size = tag_block_size(&bsp->weather_palette);
	long weather_polyhedra_count = bsp->weather_polyhedra.count;
	long weather_polyhedra_size = tag_block_size(&bsp->weather_polyhedra);
	long pathfinding_edge_count = bsp->pathfinding_edges.count;
	long pathfinding_edge_size = tag_block_size(&bsp->pathfinding_edges);
	long background_sound_palette_count = bsp->background_sound_palette.count;
	long background_sound_palette_size = tag_block_size(&bsp->background_sound_palette);
	long sound_environment_palette_count = bsp->sound_environment_palette.count;
	long sound_environment_palette_size = tag_block_size(&bsp->sound_environment_palette);
	long sound_cluster_data_size = bsp->sound_cluster_data.size;
	long marker_count = bsp->markers.count;
	long marker_size = tag_block_size(&bsp->markers);
	long detail_object_count = bsp->detail_object_data.count;
	long detail_object_size = tag_block_size(&bsp->detail_object_data);
	long runtime_decal_count = bsp->runtime_decals.count;
	long runtime_decal_size = tag_block_size(&bsp->runtime_decals);
	long lightmap_leaf_count = bsp->leaf_map.leaves.count;
	long lightmap_leaf_size = tag_block_size(&bsp->leaf_map.leaves);
	long lightmap_connection_count = bsp->leaf_map.connections.count;
	long lightmap_connection_size = tag_block_size(&bsp->leaf_map.connections);
	long subcluster_count = 0;
	long subcluster_size = 0;
	long predicted_resource_count = 0;
	long predicted_resource_size = 0;
	long portal_index_count = 0;
	long portal_index_size = 0;
	long structure_size = 0;
	long clusters_size = 0;
	long unused_clusters_size = 0;
	long cluster_block_size = 0;
	long game_size = 0;
	long tag_size = 0;
	long dummy_size = 0;

	for (long cluster_index = 0; cluster_index < bsp->clusters.count; ++cluster_index)
	{
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&_assert_return(bsp, "bsp", THIS_FILE, 450)->clusters, cluster_index, structure_cluster const);

		predicted_resource_count += cluster->predicted_resources.count;
		predicted_resource_size += tag_block_size(&cluster->predicted_resources);
		portal_index_count += cluster->portal_indices.count;
		portal_index_size += tag_block_size(&cluster->portal_indices);
	}

	if (!collision_bsp_size)
	{
		collision_bsp_size = tag_block_size(&bsp->collision_bsp);
		*old_size += collision_bsp_size;
		*new_size += collision_bsp_size;
	}

	clusters_size = cluster_size + subcluster_size + predicted_resource_size + portal_index_size;
	unused_clusters_size = clusters_size;
	cluster_block_size = tag_block_size(&bsp->clusters);
	structure_size = sizeof(structure_bsp) + collision_material_size + leaf_size + clusters_size + cluster_pvs_data_size + cluster_portal_size + breakable_surface_size + fog_plane_size
		+ weather_palette_size + weather_polyhedra_size + pathfinding_edge_size + background_sound_palette_size + sound_environment_palette_size + sound_cluster_data_size
		+ marker_size + detail_object_size + runtime_decal_size;
	game_size = structure_size + collision_bsp_size;
	tag_size = structure_size + collision_bsp_size + error_report_size + lightmap_leaf_size + lightmap_connection_size;

	dummy_structure_block.count = 1;
	dummy_structure_block.offset_from_base_address = tag_address_to_offset(bsp);
	dummy_structure_block.definition = scenario_structure_bsp_group.header_block_definition;
	dummy_size = tag_block_size(&dummy_structure_block);

	*old_size += structure_size;
	*new_size += structure_size;

	match_assert(THIS_FILE, 527, f);

	if (print_sizes_header)
	{
		fprintf(f, "%16s%12s%12s%12s%12s\n", "part", "count", "size", "new size", "difference");
		print_sizes_header = false;
	}
	else
	{
		fprintf(f, "----------------------------------------------------------------\n");
	}

	fprintf(f, "%16s    %20d                         bytes\n", "collision bsp", collision_bsp_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "collis materials", collision_material_count, collision_material_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "clusters", cluster_count, cluster_size);
	fprintf(f, "%16s%12s%12d                         bytes\n", "cluster pvs data", "-", cluster_pvs_data_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "cluster portals", cluster_portal_count, cluster_portal_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "cluster port ids", portal_index_count, portal_index_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "leaves", leaf_count, leaf_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "subclusters", subcluster_count, subcluster_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "cluster pred res", predicted_resource_count, predicted_resource_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "breakable surfs", breakable_surface_count, breakable_surface_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "fog planes", fog_plane_count, fog_plane_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "weather palette", weather_palette_count, weather_palette_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "weather polys", weather_polyhedra_count, weather_polyhedra_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "pathfind edges", pathfinding_edge_count, pathfinding_edge_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "bkg snd palette", background_sound_palette_count, background_sound_palette_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "env snd palette", sound_environment_palette_count, sound_environment_palette_size);
	fprintf(f, "%16s%12s%12d                         bytes\n", "snd-cluster data", "-", sound_cluster_data_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "markers", marker_count, marker_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "detail objects", detail_object_count, detail_object_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "runtime decals", runtime_decal_count, runtime_decal_size);
	fprintf(f, "%16s    %20d                         bytes\n", "gamesize", game_size);
	fprintf(f, "\n");
	fprintf(f, "%16s%12d%12d                         bytes\n", "error reports", error_report_count, error_report_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "lmap leaves", lightmap_leaf_count, lightmap_leaf_size);
	fprintf(f, "%16s%12d%12d                         bytes\n", "lmap connections", lightmap_connection_count, lightmap_connection_size);
	fprintf(f, "%16s    %20d                         bytes\n", "tag_size", dummy_size);
}

static bool modify_structure(structure_bsp *structure)
{
	bool success = true;

	return success;
}
