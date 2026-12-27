/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/sort.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry_old.h"
#include "render/render.h"

/* ---------- constants */

enum
{
	RASTERIZER_MAXIMUM_TRANSPARENT_NODES = 384
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_transparent_geometry.cpp"

/* ---------- types */

struct s_rasterizer_transparent_globals
{
	long node_count;
	s_rasterizer_transparent_node *nodes;
	word *sorted_node_indices;
	bool scene_in_progress;
	bool report_overflow;
};

/* ---------- prototypes */

static bool compare_transparent_nodes(short node_index_a, short node_index_b, void const *data);

/* ---------- globals */

static s_rasterizer_transparent_globals rasterizer_transparent_globals;

/* ---------- code */

bool rasterizer_transparent_geometry_initialize(void)
{
	bool success = true;

	rasterizer_transparent_globals.node_count = 0;
	rasterizer_transparent_globals.nodes = (s_rasterizer_transparent_node *)match_malloc(THIS_FILE, 40, RASTERIZER_MAXIMUM_TRANSPARENT_NODES*sizeof(s_rasterizer_transparent_node));
	rasterizer_transparent_globals.sorted_node_indices = (word *)match_malloc(THIS_FILE, 41, RASTERIZER_MAXIMUM_TRANSPARENT_NODES*sizeof(word));
	rasterizer_transparent_globals.scene_in_progress = false;
	rasterizer_transparent_globals.report_overflow = true;

	if (!rasterizer_transparent_globals.nodes)
	{
		error(_error_silent, "### ERROR failed to allocate transparent nodes");
		success = false;
	}

	return success;
}

void rasterizer_transparent_geometry_begin(void)
{
	match_assert(THIS_FILE, 68, !rasterizer_transparent_globals.scene_in_progress);

	rasterizer_transparent_globals.node_count = 0;
	rasterizer_transparent_globals.scene_in_progress = true;
	rasterizer_transparent_globals.report_overflow = true;
}

s_rasterizer_transparent_node *rasterizer_transparent_geometry_new_node(void)
{
	s_rasterizer_transparent_node *node = NULL;

	match_assert(THIS_FILE, 77, rasterizer_transparent_globals.scene_in_progress);

	if (rasterizer_transparent_globals.node_count < RASTERIZER_MAXIMUM_TRANSPARENT_NODES)
	{
		node = &rasterizer_transparent_globals.nodes[rasterizer_transparent_globals.node_count];
		rasterizer_transparent_globals.node_count++;
		/* The size of the pointer: only the first member is cleared. */
		csmemset(node, 0, sizeof(node));
	}
	else if (rasterizer_transparent_globals.report_overflow)
	{
#ifdef DEBUG
		error(_error_silent, "### ERROR blew RASTERIZER_MAXIMUM_TRANSPARENT_NODES");
#endif
		rasterizer_transparent_globals.report_overflow = false;
	}

	return node;
}

void rasterizer_transparent_geometry_end(void)
{
	match_assert(THIS_FILE, 102, rasterizer_transparent_globals.scene_in_progress);

	rasterizer_transparent_globals.scene_in_progress = false;
}

void rasterizer_transparent_geometry_dispose(void)
{
	match_assert(THIS_FILE, 108, !rasterizer_transparent_globals.scene_in_progress);

	if (rasterizer_transparent_globals.nodes)
	{
		match_free(THIS_FILE, 96, rasterizer_transparent_globals.nodes);
		match_free(THIS_FILE, 97, rasterizer_transparent_globals.sorted_node_indices);
	}
}

void rasterizer_transparent_geometry_draw(bool skip)
{
	if (!skip)
	{
		long node_index;

		rasterizer_profile_insert_section_begin("transparent nodes", NULL);
		rasterizer_shader_submit_initialize();
		rasterizer_transparent_geometry_nodes_begin();

		for (node_index = 0; node_index < rasterizer_transparent_globals.node_count; node_index++)
		{
			rasterizer_transparent_globals.sorted_node_indices[node_index] = (word)node_index;
		}
		qsort_2byte(rasterizer_transparent_globals.sorted_node_indices, rasterizer_transparent_globals.node_count, compare_transparent_nodes, rasterizer_transparent_globals.nodes);

		rasterizer_profile_begin(_rasterizer_profile_transparent);
		for (node_index = 0; node_index < rasterizer_transparent_globals.node_count; node_index++)
		{
			long sorted_node_index = rasterizer_transparent_globals.sorted_node_indices[node_index];
			s_rasterizer_transparent_node *node = &rasterizer_transparent_globals.nodes[sorted_node_index];

			if (rasterizer_debug_options.karma_events_detailed)
			{
				rasterizer_profile_insert_section_begin(node->name, NULL);
			}

			if (node->render_func)
			{
				node->render_func(node->render_func_data);
			}

			if (rasterizer_debug_options.karma_events_detailed)
			{
				rasterizer_profile_insert_section_end();
			}
		}
		rasterizer_profile_end(_rasterizer_profile_transparent);

		rasterizer_transparent_geometry_nodes_end();
		rasterizer_profile_insert_section_end();
	}
}

void rasterizer_transparent_geometry_draw_unsorted(bool skip)
{
	if (!skip)
	{
		rasterizer_shader_submit_initialize();
		rasterizer_transparent_geometry_nodes_begin();
		rasterizer_profile_begin(_rasterizer_profile_transparent);

		for (long node_index = 0; node_index < rasterizer_transparent_globals.node_count; node_index++)
		{
			s_rasterizer_transparent_node *node = &rasterizer_transparent_globals.nodes[node_index];

			if (node->render_func)
			{
				node->render_func(node->render_func_data);
			}
		}

		rasterizer_profile_end(_rasterizer_profile_transparent);
		rasterizer_transparent_geometry_nodes_end();
	}
}

void rasterizer_transparent_geometry_stop(void)
{
}

bool rasterizer_submit_transparent_geometry(rasterizer_transparent_render_func render_func, void *render_func_data, long render_func_data_size, real_point3d const *centroid, char const *name)
{
	bool success = false;
	s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

	match_assert(THIS_FILE, 187, render_func);
	match_assert(THIS_FILE, 188, centroid);

	if (node)
	{
		real_vector3d forward;

		vector_from_points3d(&global_window_parameters.camera.position, centroid, &forward);

		match_assert(THIS_FILE, 196, render_func_data_size<=k_rasterizer_transparent_node_data_size);
		if (render_func_data_size)
		{
			match_assert(THIS_FILE, 199, render_func_data);
			csmemcpy(node->render_func_data, render_func_data, render_func_data_size);
		}

		node->sort_layer = 0;
		node->sort_order = 0;
		node->render_func = render_func;
		node->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &forward);
		if (name)
		{
			csstrnzcpy(node->name, name, sizeof(node->name));
		}

		success = true;
	}

	return success;
}

/* ---------- private code */

static bool compare_transparent_nodes(short node_index_a, short node_index_b, void const *data)
{
	s_rasterizer_transparent_node const *nodes = (s_rasterizer_transparent_node const *)data;
	s_rasterizer_transparent_node const *node_a = &nodes[node_index_a];
	s_rasterizer_transparent_node const *node_b = &nodes[node_index_b];
	long result = node_a->sort_layer - node_b->sort_layer;

	if (result == 0)
	{
		result = node_a->z_sort > node_b->z_sort ? 1 : node_a->z_sort < node_b->z_sort ? -1 : 0;
		if (result == 0)
		{
			result = node_a->sort_order - node_b->sort_order;
		}
	}

	return result > 0;
}
