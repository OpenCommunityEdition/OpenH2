#ifndef __PRT_SIMULATION_H__
#define __PRT_SIMULATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "geometry/geometry_definitions_new.h"

/* ---------- constants */

enum
{
	MAXIMUM_SECTIONS_PER_PRT_LOD = 512,

	PRT_SH_ORDER = 3,
	PRT_CLUSTER_COUNT = 10,
	PRT_PCA_VECTORS_PER_CLUSTER = 4,
	PRT_RAY_COUNT = 1024,
	PRT_BOUNCE_COUNT = 1,

	/* the mean and the vectors of each cluster: the coefficients of three colors */
	PRT_CLUSTER_BASIS_COUNT = PRT_CLUSTER_COUNT * (PRT_PCA_VECTORS_PER_CLUSTER + 1) * 3 * PRT_SH_ORDER * PRT_SH_ORDER,
	PRT_CLUSTER_BASIS_SIZE = PRT_CLUSTER_BASIS_COUNT * sizeof(real),

	/* the cluster and the weights of the vectors */
	PRT_VERTEX_SIZE = (PRT_PCA_VECTORS_PER_CLUSTER + 1) * sizeof(real)
};

/* ---------- types */

struct render_model_definition;

struct prt_simulation_lod
{
	long vertex_count;
	long triangle_count;
	long section_count;
	long section_indices[MAXIMUM_SECTIONS_PER_PRT_LOD];
};

/* ---------- prototypes */

/* prt_simulator.cpp */
bool simulate_render_model_prt(wchar_t const *tag_name);

/* prt_simulation.cpp */
bool collect_prt_lods(render_model_definition const *render_model);
bool write_prt_mesh_file(char const *filename, render_model_definition const *render_model);
bool run_prt_simulator(char const *mesh_filename);
bool import_prt_file(char const *filename, unsigned long file_size, render_model_definition *render_model);

/* ---------- globals */

extern prt_simulation_lod prt_lods[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
extern long prt_lod_count;
extern long prt_total_triangle_count;
extern long prt_total_vertex_count;

#endif // __PRT_SIMULATION_H__
