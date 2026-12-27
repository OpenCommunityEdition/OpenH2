/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/structure_geometry/analyze_structure.h"
#include "tool/tool.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "geometry\\structure_geometry\\analyze_structure.cpp"

/* ---------- prototypes */

static void measure_collision_bsp_size(collision_bsp const *bsp, long *total_size, long *total_new_size, FILE *f);
static void analyze_structure_bsp_size(long structure_bsp_index, FILE *f);
static void analyze_structure(long structure_bsp_index);

/* ---------- globals */

static bool print_header = true;
static FILE *structure_analysis_file = NULL;

/* ---------- public code */

void analyze_structure_argv(char **argv)
{
	if (!strcmp_debug(argv[0], "*"))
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
					error(_error_silent, "### ERROR couldn't load structure '%s'.", file.name);
				}
			}

			tag_file_index_free(index);
		}
		else
		{
			error(_error_silent, "### ERROR couldn't build index.");
		}
	}
	else
	{
		char name[256];

		if (tool_build_paths(argv[0], NULL, NULL, name, NULL))
		{
			long structure_bsp_index = tag_load(STRUCTURE_BSP_TAG, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

			if (structure_bsp_index != NONE)
			{
				analyze_structure(structure_bsp_index);
				tag_unload(structure_bsp_index);
			}
			else
			{
				error(_error_silent, "### ERROR couldn't find structure '%s'.", name);
			}
		}
	}

	printf("\nSpock was half vulcan.\n");
}

/* ---------- private code */

static void analyze_structure(long structure_bsp_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp);

	if (!structure_analysis_file)
	{
		structure_analysis_file = fopen("structure_analysis.txt", "w");
	}

	if (structure_analysis_file)
	{
		analyze_structure_bsp_size(structure_bsp_index, structure_analysis_file);
	}

	analyze_structure_bsp_size(structure_bsp_index, NULL);
}

static void analyze_structure_bsp_size(long structure_bsp_index, FILE *f)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	long total_size = 0;
	long total_new_size = 0;

	if (!f)
	{
		f = stdout;
	}

	fprintf(f, "\n### %s\n", tag_get_name(structure_bsp_index));

	print_header = true;
	measure_collision_bsp_size(TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp), &total_size, &total_new_size, f);

	fprintf(f, "\n\n%16s%24d%12d%12d bytes\n", "total", total_size, total_new_size, total_size - total_new_size);
}

static void measure_collision_bsp_size(collision_bsp const *bsp, long *total_size, long *total_new_size, FILE *f)
{
	long node3d_size = bsp->bsp3d.nodes.count * sizeof(large_bsp3d_node);
	long plane_size = bsp->bsp3d.planes.count * sizeof(real_plane3d);
	long leaf_size = bsp->leaves.count * sizeof(large_collision_leaf);
	long bsp2d_reference_size = bsp->bsp2d_references.count * sizeof(large_bsp2d_reference);
	long node2d_size = bsp->bsp2d.nodes.count * sizeof(large_bsp2d_node);
	long surface_size = bsp->surfaces.count * sizeof(large_collision_surface);
	long edge_size = bsp->edges.count * sizeof(large_collision_edge);
	long vertex_size = bsp->vertices.count * sizeof(large_collision_vertex);
	long size = sizeof(collision_bsp) + node3d_size + plane_size + leaf_size + bsp2d_reference_size + node2d_size + surface_size + edge_size + vertex_size;

	long new_node3d_size = bsp->bsp3d.nodes.count * sizeof(small_bsp3d_node);
	long new_plane_size = bsp->bsp3d.planes.count * sizeof(real_plane3d);
	long new_leaf_size = bsp->leaves.count * sizeof(small_collision_leaf);
	long new_bsp2d_reference_size = bsp->bsp2d_references.count * sizeof(small_bsp2d_reference);
	long new_node2d_size = bsp->bsp2d.nodes.count * sizeof(small_bsp2d_node);
	long new_surface_size = bsp->surfaces.count * sizeof(small_collision_surface);
	long new_edge_size = bsp->edges.count * sizeof(small_collision_edge);
	long new_vertex_size = bsp->vertices.count * sizeof(small_collision_vertex);
	long new_size = sizeof(collision_bsp) + new_node3d_size + new_plane_size + new_leaf_size + new_bsp2d_reference_size + new_node2d_size + new_surface_size + new_edge_size + new_vertex_size;

	bool node3d_count_fits;
	bool plane_count_fits;
	bool leaf_count_fits;
	bool bsp2d_reference_count_fits;
	bool node2d_count_fits;
	bool surface_count_fits;
	bool edge_count_fits;
	bool vertex_count_fits;

	if (bsp->bsp3d.nodes.count < SHORT_MAX)
	{
		node3d_count_fits = true;
	}
	else
	{
		node3d_count_fits = false;
	}

	if (bsp->bsp3d.planes.count < SHORT_MAX)
	{
		plane_count_fits = true;
	}
	else
	{
		plane_count_fits = false;
	}

	if (bsp->leaves.count < SHORT_MAX)
	{
		leaf_count_fits = true;
	}
	else
	{
		leaf_count_fits = false;
	}

	if (bsp->bsp2d_references.count < UNSIGNED_SHORT_MAX)
	{
		bsp2d_reference_count_fits = true;
	}
	else
	{
		bsp2d_reference_count_fits = false;
	}

	if (bsp->bsp2d.nodes.count < SHORT_MAX)
	{
		node2d_count_fits = true;
	}
	else
	{
		node2d_count_fits = false;
	}

	if (bsp->surfaces.count < SHORT_MAX)
	{
		surface_count_fits = true;
	}
	else
	{
		surface_count_fits = false;
	}

	if (bsp->edges.count < UNSIGNED_SHORT_MAX)
	{
		edge_count_fits = true;
	}
	else
	{
		edge_count_fits = false;
	}

	if (bsp->vertices.count < UNSIGNED_SHORT_MAX)
	{
		vertex_count_fits = true;
	}
	else
	{
		vertex_count_fits = false;
	}

	*total_size += size;
	*total_new_size += new_size;

	match_assert(THIS_FILE, 318, f);

	if (print_header)
	{
		fprintf(f, "%16s%12s%12s%12s%12s\n", "part", "count", "size", "new size", "difference");
		print_header = false;
	}
	else
	{
		fprintf(f, "----------------------------------------------------------------\n");
	}

	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "3d nodes", bsp->bsp3d.nodes.count, node3d_size, new_node3d_size, node3d_size - new_node3d_size, node3d_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "3d planes", bsp->bsp3d.planes.count, plane_size, new_plane_size, plane_size - new_plane_size, plane_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "3d leaves", bsp->leaves.count, leaf_size, new_leaf_size, leaf_size - new_leaf_size, leaf_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "2d references", bsp->bsp2d_references.count, bsp2d_reference_size, new_bsp2d_reference_size, bsp2d_reference_size - new_bsp2d_reference_size, bsp2d_reference_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "2d nodes", bsp->bsp2d.nodes.count, node2d_size, new_node2d_size, node2d_size - new_node2d_size, node2d_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "surfaces", bsp->surfaces.count, surface_size, new_surface_size, surface_size - new_surface_size, surface_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "edges", bsp->edges.count, edge_size, new_edge_size, edge_size - new_edge_size, edge_count_fits ? "" : " *");
	fprintf(f, "%16s%12d%12d%12d%12d bytes%s\n", "vertices", bsp->vertices.count, vertex_size, new_vertex_size, vertex_size - new_vertex_size, vertex_count_fits ? "" : " *");
}
