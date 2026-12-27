#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/sort.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/hashtable.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry_old.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

enum
{
	RASTERIZER_MAXIMUM_TRANSPARENT_NODES = 1024
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_transparent_geometry.cpp"

/* ---------- types */

void profile_render_enter(wchar_t const *name);
void profile_render_exit(void);

class c_transparent_geometry_profile_scope
{
public:
	explicit c_transparent_geometry_profile_scope(wchar_t const *name)
	{
		profile_render_enter(name);
	}

	~c_transparent_geometry_profile_scope()
	{
		profile_render_exit();
	}
};

template<>
void c_hash_table<real_plane3d, s_transparent_plane>::dispose(char const *file, long line)
{
	hash_table_dispose(m_hash_table, file, line);
	m_hash_table = NULL;
}

struct s_rasterizer_transparent_globals
{
	long node_count;
	long marker_node_count;
	s_rasterizer_transparent_node *nodes;
	word *sorted_node_indices;
	bool scene_in_progress;
	bool report_overflow;
};

/* ---------- prototypes */

void rasterizer_transparent_geometry_draw_unsorted(bool skip);

static bool compare_transparent_nodes(short node_index_a, short node_index_b, void const *data);
unsigned long transparent_plane_hash_table_hash_function(void const *key);
bool transparent_plane_hash_table_compare_function(void const *key_a, void const *key_b);

/* ---------- globals */

static s_rasterizer_transparent_globals rasterizer_transparent_globals;
static c_hash_table<real_plane3d, s_transparent_plane> transparent_plane_hash_table;

/* ---------- code */

bool rasterizer_transparent_geometry_initialize(void)
{
	bool success = true;

	rasterizer_transparent_globals.nodes = (s_rasterizer_transparent_node *)match_malloc(THIS_FILE, 53, RASTERIZER_MAXIMUM_TRANSPARENT_NODES*sizeof(s_rasterizer_transparent_node));
	rasterizer_transparent_globals.sorted_node_indices = (word *)match_malloc(THIS_FILE, 54, RASTERIZER_MAXIMUM_TRANSPARENT_NODES*sizeof(word));
	rasterizer_transparent_globals.report_overflow = true;

	if (!rasterizer_transparent_globals.nodes || !rasterizer_transparent_globals.sorted_node_indices)
	{
		match_free(THIS_FILE, 59, rasterizer_transparent_globals.nodes);
		match_free(THIS_FILE, 60, rasterizer_transparent_globals.sorted_node_indices);
		error(_error_silent, "### ERROR failed to allocate transparent nodes");
		success = false;
	}

	rasterizer_transparent_geometry_reset();

	transparent_plane_hash_table.create("transparent planes", 4096, 2048, transparent_plane_hash_table_hash_function, transparent_plane_hash_table_compare_function,
		THIS_FILE, 74, g_normal_allocation);
	match_vassert(THIS_FILE, 75, transparent_plane_hash_table.created(), "failed to create transparent plane hashtable");

	return success;
}

void rasterizer_transparent_geometry_initialize_for_new_structure_bsp(void)
{
	structure_bsp const *structure = global_structure_bsp_get();

	if (transparent_plane_hash_table.created())
	{
		for (long plane_index = 0; plane_index < structure->transparent_planes.count; plane_index++)
		{
			s_transparent_plane const *transparent_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 89, structure)->transparent_planes, plane_index, s_transparent_plane);

			transparent_plane_hash_table.add(transparent_plane, &transparent_plane->plane);
		}
	}
}

void rasterizer_transparent_geometry_dispose_from_old_structure_bsp(void)
{
	if (transparent_plane_hash_table.created())
	{
		transparent_plane_hash_table.reset();
	}
}

real_plane3d const *rasterizer_transparent_geometry_lookup_sort_plane(short section_index, short part_index, bool instanced_geometry)
{
	s_transparent_plane key;
	s_transparent_plane const *transparent_plane;

	key.section_index = section_index;
	key.part_index = part_index;
	key.instanced_geometry = instanced_geometry;
	transparent_plane = transparent_plane_hash_table.find(&key, NULL);

	if (transparent_plane)
	{
		return &transparent_plane->plane;
	}

	return NULL;
}

void rasterizer_transparent_geometry_nodes_clear(void)
{
	rasterizer_transparent_globals.node_count = 0;
	rasterizer_transparent_globals.marker_node_count = 0;
}

void rasterizer_transparent_geometry_begin(void)
{
	match_assert(THIS_FILE, 135, !rasterizer_transparent_globals.scene_in_progress);

	rasterizer_transparent_globals.node_count = 0;
	rasterizer_transparent_globals.marker_node_count = 0;
	rasterizer_transparent_globals.scene_in_progress = true;
	rasterizer_transparent_globals.report_overflow = true;
	global_rasterizer_state.transparent_node_names_enabled = rasterizer_debug_options.karma_events_detailed;
}

s_rasterizer_transparent_node *rasterizer_transparent_geometry_new_node(void)
{
	s_rasterizer_transparent_node *node = NULL;

	match_assert(THIS_FILE, 155, rasterizer_transparent_globals.scene_in_progress);

	if (rasterizer_transparent_globals.node_count < RASTERIZER_MAXIMUM_TRANSPARENT_NODES)
	{
		node = &rasterizer_transparent_globals.nodes[rasterizer_transparent_globals.node_count];
		rasterizer_transparent_globals.node_count++;
		memset(node, 0, sizeof(*node));
		node->has_sort_plane = false;
	}
	else if (rasterizer_transparent_globals.report_overflow)
	{
		rasterizer_transparent_globals.report_overflow = false;
	}

	return node;
}

void rasterizer_transparent_geometry_end(void)
{
	match_assert(THIS_FILE, 185, rasterizer_transparent_globals.scene_in_progress);

	rasterizer_transparent_globals.scene_in_progress = false;
}

void rasterizer_transparent_geometry_reset(void)
{
	rasterizer_transparent_globals.node_count = 0;
	rasterizer_transparent_globals.marker_node_count = 0;
	rasterizer_transparent_globals.scene_in_progress = false;
}

void rasterizer_transparent_geometry_dispose(void)
{
	match_assert(THIS_FILE, 204, !rasterizer_transparent_globals.scene_in_progress);

	if (rasterizer_transparent_globals.nodes)
	{
		match_free(THIS_FILE, 207, rasterizer_transparent_globals.nodes);
		match_free(THIS_FILE, 208, rasterizer_transparent_globals.sorted_node_indices);
		rasterizer_transparent_globals.nodes = NULL;
		rasterizer_transparent_globals.sorted_node_indices = NULL;
	}

	transparent_plane_hash_table.dispose(THIS_FILE, 214);
}

void rasterizer_transparent_geometry_insert_marker(void)
{
	rasterizer_transparent_globals.marker_node_count = rasterizer_transparent_globals.node_count;
}

void rasterizer_transparent_geometry_clear_marker(void)
{
	rasterizer_transparent_globals.node_count = rasterizer_transparent_globals.marker_node_count;
}

void rasterizer_transparent_geometry_draw(void)
{
	c_transparent_geometry_profile_scope scope(L"transparent_geometry_draw");
	long node_index;

	match_assert(THIS_FILE, 236, rasterizer_transparent_globals.scene_in_progress);

	rasterizer_profile_insert_section_begin("transparent nodes", NULL);
	rasterizer_transparent_geometry_nodes_begin();

	for (node_index = rasterizer_transparent_globals.marker_node_count; node_index < rasterizer_transparent_globals.node_count; node_index++)
	{
		rasterizer_transparent_globals.sorted_node_indices[node_index - rasterizer_transparent_globals.marker_node_count] = (word)node_index;
	}
	qsort_2byte(rasterizer_transparent_globals.sorted_node_indices, rasterizer_transparent_globals.node_count - rasterizer_transparent_globals.marker_node_count,
		compare_transparent_nodes, rasterizer_transparent_globals.nodes);

	rasterizer_profile_begin(_rasterizer_profile_transparent);
	for (node_index = 0; node_index < rasterizer_transparent_globals.node_count - rasterizer_transparent_globals.marker_node_count; node_index++)
	{
		long sorted_node_index = rasterizer_transparent_globals.sorted_node_indices[node_index];
		s_rasterizer_transparent_node *node = &rasterizer_transparent_globals.nodes[sorted_node_index];

		if (rasterizer_debug_options.karma_events_detailed)
		{
			char buffer[276];

			csnzprintf(buffer, sizeof(buffer), "%s: %f", node->name, node->z_sort);
			rasterizer_profile_insert_section_begin(buffer, NULL);
		}

		if (rasterizer_debug_options.debug_transparents)
		{
			real_argb_color const *color = global_real_argb_white;
			char z_sort_str[64];

			if (node->has_sort_plane)
			{
				render_debug_vector(true, &node->centroid, &node->sort_plane.n, 0.2f, color);
			}
			else
			{
				color = global_real_argb_grey;
				render_debug_point(true, &node->centroid, 0.2f, color);
			}
			sprintf_s(z_sort_str, sizeof(z_sort_str), "%f", node->z_sort);
			render_debug_string_at_point(&node->centroid, z_sort_str, color);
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

void rasterizer_transparent_geometry_draw_unsorted(bool skip)
{
	match_assert(THIS_FILE, 312, rasterizer_transparent_globals.scene_in_progress);

	if (!skip)
	{
		rasterizer_transparent_geometry_nodes_begin();
		rasterizer_profile_begin(_rasterizer_profile_transparent);

		for (long node_index = rasterizer_transparent_globals.marker_node_count; node_index < rasterizer_transparent_globals.node_count; node_index++)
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

bool rasterizer_submit_transparent_geometry(rasterizer_transparent_render_func render_func, void *render_func_data, long render_func_data_size, real_point3d const *centroid, char const *name)
{
	bool success = false;
	s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

	match_assert(THIS_FILE, 354, render_func);
	match_assert(THIS_FILE, 355, centroid);

	if (node)
	{
		real_vector3d forward;

		vector_from_points3d(&global_window_parameters.camera.position, centroid, &forward);

		match_assert(THIS_FILE, 363, render_func_data_size<=k_rasterizer_transparent_node_data_size);
		if (render_func_data_size)
		{
			match_assert(THIS_FILE, 366, render_func_data);
			memcpy(node->render_func_data, render_func_data, render_func_data_size);
		}

		node->sort_layer = _transparent_sort_layer_default;
		node->sort_order = 0;
		node->render_func = render_func;
		node->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &forward);
		node->centroid = *centroid;

		if (name)
		{
			match_vassert(THIS_FILE, 379, global_rasterizer_state.transparent_node_names_enabled, "someone is building transparent node names when they don't have to");
			csstrnzcpy(node->name, name, sizeof(node->name));
		}

		success = true;
	}

	return success;
}

bool rasterizer_submit_transparent_dynamic_geometry(rasterizer_transparent_render_func begin_proc, rasterizer_transparent_build_vertices_proc build_vertices_proc,
	rasterizer_transparent_render_func end_proc, long primitive_type, long vertex_declaration_index, long vertex_size, long vertex_count,
	void *context, long context_size, real_point3d const *centroid, char const *name)
{
	bool success = false;
	s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

	match_assert(THIS_FILE, 407, build_vertices_proc);
	match_assert(THIS_FILE, 408, centroid);

	if (node)
	{
		real_vector3d forward;
		s_rasterizer_transparent_dynamic_node_func_data *context_data = (s_rasterizer_transparent_dynamic_node_func_data *)node->render_func_data;

		match_assert(THIS_FILE, 415, sizeof(s_rasterizer_transparent_dynamic_node_func_data)<=k_rasterizer_transparent_node_data_size);

		context_data->begin_proc = begin_proc;
		context_data->build_vertices_proc = build_vertices_proc;
		context_data->end_proc = end_proc;
		context_data->primitive_type = primitive_type;
		context_data->vertex_declaration_index = vertex_declaration_index;
		context_data->vertex_size = vertex_size;
		context_data->vertex_count = vertex_count;

		if (context_size > 0)
		{
			match_assert(THIS_FILE, 427, context_size<=sizeof(context_data->context_data));
			memcpy(context_data->context_data, context, context_size);
		}

		node->sort_layer = _transparent_sort_layer_default;
		node->sort_order = 0;
		node->render_func = rasterizer_transparent_dynamic_node_render_func;

		vector_from_points3d(&global_window_parameters.camera.position, centroid, &forward);
		node->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &forward);
		node->centroid = *centroid;

		if (name)
		{
			match_vassert(THIS_FILE, 443, global_rasterizer_state.transparent_node_names_enabled, "someone is building transparent node names when they don't have to");
			csstrnzcpy(node->name, name, sizeof(node->name));
		}

		success = true;
	}

	return success;
}

static bool compare_transparent_nodes(short node_index_a, short node_index_b, void const *data)
{
	s_rasterizer_transparent_node const *nodes = (s_rasterizer_transparent_node const *)data;
	s_rasterizer_transparent_node const *node_a = &nodes[node_index_a];
	s_rasterizer_transparent_node const *node_b = &nodes[node_index_b];
	long result = node_a->sort_layer - node_b->sort_layer;

	if (result == 0)
	{
		if (node_a->has_sort_plane)
		{
			real camera_distance_a = dot_product3d((real_vector3d const *)&render.camera.position, &node_a->sort_plane.n);
			real centroid_distance_a = dot_product3d((real_vector3d const *)&node_b->centroid, &node_a->sort_plane.n);

			result = (camera_distance_a < node_a->sort_plane.d) != (centroid_distance_a < node_a->sort_plane.d) ? 1 : -1;
		}
		else if (node_b->has_sort_plane)
		{
			real camera_distance_b = dot_product3d((real_vector3d const *)&render.camera.position, &node_b->sort_plane.n);
			real centroid_distance_b = dot_product3d((real_vector3d const *)&node_a->centroid, &node_b->sort_plane.n);

			result = (camera_distance_b < node_b->sort_plane.d) != (centroid_distance_b < node_b->sort_plane.d) ? -1 : 1;
		}
		else
		{
			result = node_a->z_sort > node_b->z_sort ? 1 : node_a->z_sort < node_b->z_sort ? -1 : 0;
			if (result == 0)
			{
				result = node_a->sort_order - node_b->sort_order;
			}
		}
	}

	return result > 0;
}

unsigned long transparent_plane_hash_table_hash_function(void const *key)
{
	static byte const primes[] = { 17, 43, 53, 59 };
	s_transparent_plane const *transparent_plane_key = (s_transparent_plane const *)key;
	char const *key_bytes = (char const *)transparent_plane_key;
	unsigned long hash = primes[0] * key_bytes[0];

	hash += primes[1] * key_bytes[1];
	hash += primes[2] * key_bytes[2];
	hash += primes[3] * key_bytes[3];

	return hash;
}

bool transparent_plane_hash_table_compare_function(void const *key_a, void const *key_b)
{
	s_transparent_plane const *transparent_plane_key_a = (s_transparent_plane const *)key_a;
	s_transparent_plane const *transparent_plane_key_b = (s_transparent_plane const *)key_b;

	return transparent_plane_key_a->instanced_geometry == transparent_plane_key_b->instanced_geometry && transparent_plane_key_a->section_index == transparent_plane_key_b->section_index && transparent_plane_key_a->part_index == transparent_plane_key_b->part_index;
}
