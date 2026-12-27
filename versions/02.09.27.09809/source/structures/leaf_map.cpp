/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "render/render_debug.h"
#include "structures/leaf_map.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\structures\\leaf_map.cpp"

enum
{
	MAXIMUM_CONNECTIONS_PER_LEAF_MAP = 0x80000,
	MAXIMUM_FACES_PER_MAP_LEAF = 512,
	MAXIMUM_CONNECTIONS_PER_MAP_LEAF = 512,
	MAXIMUM_VERTICES_PER_LEAF_CONNECTION = 64,
	MAXIMUM_RENDER_DEBUG_LEAF_STORAGE = 2048,
	MAXIMUM_RENDER_DEBUG_LEAF_PATH_LENGTH = 256
};

#define MINIMUM_CONNECTION_AREA (1.0f / 65536.0f)
#define MINIMUM_CONNECTION_PERIMETER (1.0f / 65536.0f)
#define MAXIMUM_CONNECTION_PERIMETER_TO_AREA_RATIO 1024.0f

/* ---------- types */

struct build_leaf_map_face
{
	long plane_designator;
	long vertex_count;
	real_point3d vertices[MAXIMUM_VERTICES_PER_LEAF_CONNECTION];
};

struct build_leaf_map_face_set
{
	long face_count;
	build_leaf_map_face faces[MAXIMUM_BSP3D_DEPTH];
};

/* For every plane above the current node, there is a set of the faces that enclose the node. */
struct build_leaf_map_data
{
	leaf_map *map;
	leaf_map_input_data const *input;
	real epsilon;
	long progress_node_index;
	long progress_node_count;
	short plane_count;
	long plane_designators[MAXIMUM_BSP3D_DEPTH];
	build_leaf_map_face_set face_sets[MAXIMUM_BSP3D_DEPTH];
};

struct bsp3d_clip_connection_data
{
	leaf_map *map;
	leaf_map_input_data const *input;
	real epsilon;
	long plane_index;
	long build_connections_to_leaf_index;
	long front_child_index;
	bool (*leaf_proc)(bsp3d_clip_connection_data const *data, long leaf_index, long vertex_count, real_point3d const *vertices);
};

/* ---------- prototypes */

static large_bsp3d_node const *get_bsp_node(leaf_map_input_data const *input, long node_index);
static real_plane3d const *get_bsp_plane(leaf_map_input_data const *input, long plane_index);
static bool build_leaf_map(leaf_map *map, leaf_map_input_data const *input, real epsilon);
static bool build_leaf_map_recursive(build_leaf_map_data *data, long node_index);
static long leaf_map_clip_polygon(leaf_map_input_data const *input, real epsilon, bool scale_epsilon, long plane_index, long point_count, real_point3d const *points, long clip_plane_designator, real_point3d *clipped_points);
static void build_leaf_map_clip_face(build_leaf_map_data const *data, long plane_index, bool connection, long *face_vertex_count, real_point3d *face_vertices, long clip_plane_designator);
static void build_leaf_map_node_face(build_leaf_map_data const *data, long plane_index, bool connection, long *face_vertex_count, real_point3d *face_vertices);
static long build_infinite_polygon_on_plane(real_plane3d const *plane, real_rectangle3d const *bounds, real_point3d *vertices);
static bool bsp3d_build_back_and_front_connections(build_leaf_map_data const *data, long node_index, long vertex_count, real_point3d const *vertices);
static bool bsp3d_build_front_connections(bsp3d_clip_connection_data const *data, long leaf_index, long vertex_count, real_point3d const *vertices);
static bool bsp3d_build_single_connection(bsp3d_clip_connection_data const *data, long leaf_index, long vertex_count, real_point3d const *vertices);
static bool bsp3d_clip_connection_recursive(bsp3d_clip_connection_data const *data, long node_index, short vertex_count, real_point3d const *vertices);
static bool build_leaf_map_leaf_faces(build_leaf_map_data *data, long leaf_index);
static bool remove_sliver_connections(leaf_map *map, leaf_map_input_data const *input);
static bool build_leaf_connection_designators(leaf_map *map);
static void leaf_map_family_mark(leaf_map const *map, unsigned long *marked_leaves, long leaf_index);

/* ---------- globals */

static profile_section leaf_map_new_section = { "leaf_map_new", NONE, true };

TAG_BLOCK(map_leaf_face_vertex_block, MAXIMUM_VERTICES_PER_LEAF_CONNECTION, sizeof(real_point3d), NULL, NULL, NULL)
{
	{ _field_real_point3d, "vertex*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(map_leaf_face_block, MAXIMUM_FACES_PER_MAP_LEAF, sizeof(struct map_leaf_face), NULL, NULL, NULL)
{
	{ _field_long_integer, "node index*" },
	{ _field_block, "vertices*", &map_leaf_face_vertex_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(map_leaf_connection_index_block, MAXIMUM_CONNECTIONS_PER_MAP_LEAF, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "connection index*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_map_leaf_block, MAXIMUM_LEAVES_PER_BSP3D, sizeof(struct map_leaf), NULL, NULL, NULL)
{
	{ _field_block, "faces*", &map_leaf_face_block },
	{ _field_block, "connection indices*", &map_leaf_connection_index_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(leaf_connection_vertex_block, MAXIMUM_VERTICES_PER_LEAF_CONNECTION, sizeof(real_point3d), NULL, NULL, NULL)
{
	{ _field_real_point3d, "vertex*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_leaf_connection_block, MAXIMUM_CONNECTIONS_PER_LEAF_MAP, sizeof(struct leaf_connection), NULL, NULL, NULL)
{
	{ _field_long_integer, "plane index*" },
	{ _field_long_integer, "back leaf index*" },
	{ _field_long_integer, "front leaf index*" },
	{ _field_block, "vertices*", &leaf_connection_vertex_block },
	{ _field_real, "area*" },
	FIELD_TERMINATOR
};

/* ---------- code */

void leaf_map_initialize(leaf_map *map)
{
	match_assert(THIS_FILE, 127, map);

	csmemset(map, 0, sizeof(*map));
	tag_block_initialize(&map->leaves, &global_map_leaf_block);
	tag_block_initialize(&map->connections, &global_leaf_connection_block);
}

bool leaf_map_new(leaf_map *map, leaf_map_input_data const *input, real epsilon)
{
	bool success = true;

	match_assert(THIS_FILE, 143, map);
	match_assert(THIS_FILE, 144, input);

	profile_enter(leaf_map_new_section);

	tag_block_resize(&map->connections, 0);
	tag_block_resize(&map->leaves, 0);

	if (tag_block_resize(&map->leaves, input->leaf_count))
	{
		if (input->bsp3d_node_count > 0)
		{
			success = build_leaf_map(map, input, epsilon) && remove_sliver_connections(map, input) && build_leaf_connection_designators(map);
		}
	}
	else
	{
		success = false;
	}

	profile_exit(leaf_map_new_section);

	return success;
}

void leaf_map_update_indices(leaf_map *map, long node_count, long const *sorted_node_indices, long plane_count, long const *sorted_plane_indices, long leaf_count, long const *sorted_leaf_indices)
{
	long leaf_index;
	long connection_index;

	match_assert(THIS_FILE, 184, sorted_node_indices);
	match_assert(THIS_FILE, 185, sorted_plane_indices);
	match_assert(THIS_FILE, 186, sorted_leaf_indices);
	match_assert(THIS_FILE, 187, leaf_count == map->leaves.count);

	for (leaf_index = 0; leaf_index < map->leaves.count; leaf_index++)
	{
		map_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_index), map_leaf);
		long face_index;

		for (face_index = 0; face_index < leaf->faces.count; face_index++)
		{
			map_leaf_face *face = TAG_BLOCK_GET_ELEMENT(&leaf->faces, face_index, map_leaf_face);
			long plane_index = LARGE_BSP3D_DESIGNATOR_INDEX(face->plane_designator);
			bool plane_flag = LARGE_BSP3D_DESIGNATOR_FLAG(face->plane_designator);

			match_assert(THIS_FILE, 200, (plane_index >= 0) && (plane_index < plane_count));

			face->plane_designator = LARGE_BSP3D_DESIGNATOR(sorted_plane_indices[plane_index], plane_flag);
		}
	}

	for (connection_index = 0; connection_index < map->connections.count; connection_index++)
	{
		leaf_connection *connection = TAG_BLOCK_GET_ELEMENT(&map->connections, connection_index, leaf_connection);

		match_assert(THIS_FILE, 209, (connection->plane_index >= 0) && (connection->plane_index < plane_count));
		connection->plane_index = sorted_plane_indices[connection->plane_index];

		match_assert(THIS_FILE, 212, (connection->leaf_indices[0] >= 0) && (connection->leaf_indices[0] < leaf_count));
		match_assert(THIS_FILE, 213, (connection->leaf_indices[1] >= 0) && (connection->leaf_indices[1] < leaf_count));
		connection->leaf_indices[0] = sorted_leaf_indices[connection->leaf_indices[0]];
		connection->leaf_indices[1] = sorted_leaf_indices[connection->leaf_indices[1]];
	}
}

static large_bsp3d_node const *get_bsp_node(leaf_map_input_data const *input, long node_index)
{
	match_assert(THIS_FILE, 227, input);
	match_assert(THIS_FILE, 228, input->bsp3d_nodes);
	match_assert(THIS_FILE, 229, input->bsp3d_node_count>=0);
	match_vassert(THIS_FILE, 231, VALID_INDEX(node_index, input->bsp3d_node_count), csnzprintf(temporary, sizeof(temporary), "leaf map: #%d is not a valid bsp node index in [#0,#%d)", node_index, input->bsp3d_node_count));

	return &input->bsp3d_nodes[node_index];
}

static real_plane3d const *get_bsp_plane(leaf_map_input_data const *input, long plane_index)
{
	match_assert(THIS_FILE, 240, input);
	match_assert(THIS_FILE, 241, input->bsp3d_planes);
	match_assert(THIS_FILE, 242, input->bsp3d_plane_count>=0);
	match_vassert(THIS_FILE, 244, VALID_INDEX(plane_index, input->bsp3d_plane_count), csnzprintf(temporary, sizeof(temporary), "leaf map: #%d is not a valid bsp plane index in [#0,#%d)", plane_index, input->bsp3d_plane_count));

	return &input->bsp3d_planes[plane_index];
}

static bool build_leaf_map(leaf_map *map, leaf_map_input_data const *input, real epsilon)
{
	build_leaf_map_data *data = (build_leaf_map_data *)match_malloc(THIS_FILE, 266, sizeof(build_leaf_map_data));
	if (data)
	{
		bool success;

		data->map = map;
		data->input = input;
		data->epsilon = epsilon;
		data->progress_node_index = 0;
		data->progress_node_count = input->bsp3d_node_count;
		data->plane_count = 0;
		data->face_sets[0].face_count = 0;

		progress_new("building leaf map");
		success = build_leaf_map_recursive(data, 0);
		progress_done();

		match_free(THIS_FILE, 287, data);

		return success;
	}

	error(_error_silent, "### OUT OF MEMORY couldn't allocate leaf map building structure");

	return false;
}

static bool build_leaf_map_recursive(build_leaf_map_data *data, long node_index)
{
	large_bsp3d_node const *node = get_bsp_node(data->input, node_index);
	bool success = true;
	build_leaf_map_face_set *parent_face_set;
	build_leaf_map_face_set *face_set;
	build_leaf_map_face *node_face;
	short child_number;

	progress_update(data->progress_node_index, data->progress_node_count);
	data->progress_node_index++;

	{
		long point_count;
		real_point3d points[MAXIMUM_VERTICES_PER_LEAF_CONNECTION];

		build_leaf_map_node_face(data, node->plane_index, true, &point_count, points);

		if (!bsp3d_build_back_and_front_connections(data, node_index, point_count, points))
		{
			success = false;
		}
	}

	parent_face_set = &data->face_sets[data->plane_count];
	face_set = &data->face_sets[data->plane_count + 1];

	match_assert(THIS_FILE, 330, data->plane_count < MAXIMUM_BSP3D_DEPTH);
	match_assert(THIS_FILE, 331, parent_face_set->face_count == data->plane_count);

	face_set->face_count = parent_face_set->face_count + 1;
	node_face = &face_set->faces[face_set->face_count - 1];
	build_leaf_map_node_face(data, node->plane_index, false, &node_face->vertex_count, node_face->vertices);

	for (child_number = 0; child_number < 2; child_number++)
	{
		long plane_designator = LARGE_BSP3D_DESIGNATOR(node->plane_index, child_number == 0);
		long face_index;
		long child_index;

		face_set->faces[face_set->face_count - 1].plane_designator = plane_designator;

		match_assert(THIS_FILE, 352, parent_face_set->face_count == data->plane_count);

		for (face_index = 0; face_index < parent_face_set->face_count; face_index++)
		{
			build_leaf_map_face *face = &face_set->faces[face_index];

			*face = parent_face_set->faces[face_index];
			build_leaf_map_clip_face(data, LARGE_BSP3D_DESIGNATOR_INDEX(face->plane_designator), false, &face->vertex_count, face->vertices, plane_designator);
		}

		match_assert(THIS_FILE, 364, data->plane_count>=0 && data->plane_count<MAXIMUM_BSP3D_DEPTH);
		data->plane_designators[data->plane_count++] = plane_designator;

		child_index = node->child_indices[child_number];

		if (!LARGE_BSP3D_CHILD_INDEX_IS_LEAF(child_index))
		{
			if (!build_leaf_map_recursive(data, child_index))
			{
				return false;
			}
		}
		else if (child_index != NONE)
		{
			if (!build_leaf_map_leaf_faces(data, LARGE_BSP3D_DESIGNATOR_INDEX(child_index)))
			{
				return false;
			}
		}

		data->plane_count--;
		match_assert(THIS_FILE, 388, data->plane_count>=0 && data->plane_count<MAXIMUM_BSP3D_DEPTH);
	}

	return success;
}

static long leaf_map_clip_polygon(leaf_map_input_data const *input, real epsilon, bool scale_epsilon, long plane_index, long point_count, real_point3d const *points, long clip_plane_designator, real_point3d *clipped_points)
{
	real_plane3d const *plane = get_bsp_plane(input, plane_index);
	real_plane3d const *clip_plane = get_bsp_plane(input, LARGE_BSP3D_DESIGNATOR_INDEX(clip_plane_designator));
	real clip_epsilon = scale_epsilon ? cross_product_magnitude3d(&plane->n, &clip_plane->n) * epsilon : epsilon;
	bool clip_above = !LARGE_BSP3D_DESIGNATOR_FLAG(clip_plane_designator);

	match_assert(THIS_FILE, 411, points);
	match_assert(THIS_FILE, 412, clipped_points);

	return plane3d_clip_polygon(clip_plane, clip_above, clip_epsilon, point_count, points, MAXIMUM_VERTICES_PER_LEAF_CONNECTION, clipped_points);
}

static void build_leaf_map_clip_face(build_leaf_map_data const *data, long plane_index, bool connection, long *face_vertex_count, real_point3d *face_vertices, long clip_plane_designator)
{
	real_point3d clipped_points[MAXIMUM_VERTICES_PER_LEAF_CONNECTION];

	match_assert(THIS_FILE, 429, face_vertex_count);
	match_assert(THIS_FILE, 430, face_vertices);

	*face_vertex_count = leaf_map_clip_polygon(data->input, connection ? data->epsilon : -data->epsilon, connection, plane_index, *face_vertex_count, face_vertices, clip_plane_designator, clipped_points);

	if (*face_vertex_count > 0)
	{
		csmemcpy(face_vertices, clipped_points, *face_vertex_count * sizeof(real_point3d));
	}
}

static void build_leaf_map_node_face(build_leaf_map_data const *data, long plane_index, bool connection, long *face_vertex_count, real_point3d *face_vertices)
{
	real_point3d points[MAXIMUM_VERTICES_PER_LEAF_CONNECTION];
	long point_count;
	short plane_number;

	match_assert(THIS_FILE, 451, data);
	match_assert(THIS_FILE, 452, face_vertex_count);
	match_assert(THIS_FILE, 453, face_vertices);

	point_count = build_infinite_polygon_on_plane(get_bsp_plane(data->input, plane_index), &data->input->world_bounds, points);

	for (plane_number = 0; plane_number < data->plane_count; plane_number++)
	{
		build_leaf_map_clip_face(data, plane_index, connection, &point_count, points, data->plane_designators[plane_number]);
	}

	*face_vertex_count = point_count;

	if (point_count > 0)
	{
		csmemcpy(face_vertices, points, point_count * sizeof(real_point3d));
	}
}

static long build_infinite_polygon_on_plane(real_plane3d const *plane, real_rectangle3d const *bounds, real_point3d *vertices)
{
	short projection = projection_from_vector3d(&plane->n);
	bool projection_sign = projection_sign_from_vector3d(&plane->n, projection);
	real x0 = bounds->m[global_projection3d_mappings[projection][projection_sign][0]][0];
	real x1 = bounds->m[global_projection3d_mappings[projection][projection_sign][0]][1];
	real y0 = bounds->m[global_projection3d_mappings[projection][projection_sign][1]][0];
	real y1 = bounds->m[global_projection3d_mappings[projection][projection_sign][1]][1];
	real_point2d points2d[4];

	set_real_point2d(&points2d[0], x0, y0);
	set_real_point2d(&points2d[1], x1, y0);
	set_real_point2d(&points2d[2], x1, y1);
	set_real_point2d(&points2d[3], x0, y1);
	project_polygon2d(NUMBEROF(points2d), points2d, plane, projection, projection_sign, vertices);

	return NUMBEROF(points2d);
}

static bool bsp3d_build_back_and_front_connections(build_leaf_map_data const *data, long node_index, long vertex_count, real_point3d const *vertices)
{
	large_bsp3d_node const *node = get_bsp_node(data->input, node_index);
	bsp3d_clip_connection_data clip_data;

	clip_data.map = data->map;
	clip_data.input = data->input;
	clip_data.epsilon = data->epsilon;
	clip_data.plane_index = node->plane_index;
	clip_data.build_connections_to_leaf_index = NONE;
	clip_data.front_child_index = node->child_indices[1];
	clip_data.leaf_proc = bsp3d_build_front_connections;

	return bsp3d_clip_connection_recursive(&clip_data, node->child_indices[0], (short)vertex_count, vertices);
}

static bool bsp3d_build_front_connections(bsp3d_clip_connection_data const *data, long leaf_index, long vertex_count, real_point3d const *vertices)
{
	bsp3d_clip_connection_data new_data = *data;

	new_data.build_connections_to_leaf_index = leaf_index;
	new_data.leaf_proc = bsp3d_build_single_connection;
	new_data.front_child_index = NONE;

	return bsp3d_clip_connection_recursive(&new_data, data->front_child_index, (short)vertex_count, vertices);
}

static bool bsp3d_build_single_connection(bsp3d_clip_connection_data const *data, long leaf_index, long vertex_count, real_point3d const *vertices)
{
	long connection_index = tag_block_add_element(&data->map->connections);
	leaf_connection *connection;

	if (connection_index == NONE)
	{
		return false;
	}

	connection = TAG_BLOCK_GET_ELEMENT(&data->map->connections, connection_index, leaf_connection);

	match_assert(THIS_FILE, 566, (data->build_connections_to_leaf_index >= 0) && (data->build_connections_to_leaf_index < data->input->leaf_count));
	match_assert(THIS_FILE, 567, (leaf_index >= 0) && (leaf_index < data->input->leaf_count));
	match_assert(THIS_FILE, 568, data->build_connections_to_leaf_index != leaf_index);

	connection->plane_index = data->plane_index;
	connection->leaf_indices[0] = data->build_connections_to_leaf_index;
	connection->leaf_indices[1] = leaf_index;
	connection->area = polygon3d_area(vertex_count, vertices, &get_bsp_plane(data->input, data->plane_index)->n);

	if (!tag_block_resize(&connection->vertices, vertex_count))
	{
		return false;
	}

	csmemcpy(connection->vertices.address, vertices, vertex_count * sizeof(real_point3d));

	return true;
}

static bool bsp3d_clip_connection_recursive(bsp3d_clip_connection_data const *data, long node_index, short vertex_count, real_point3d const *vertices)
{
	if (vertex_count > 0)
	{
		if (!LARGE_BSP3D_CHILD_INDEX_IS_LEAF(node_index))
		{
			large_bsp3d_node const *node = get_bsp_node(data->input, node_index);
			long child_number;

			for (child_number = 0; child_number < 2; child_number++)
			{
				real_point3d clipped_points[MAXIMUM_VERTICES_PER_LEAF_CONNECTION];
				short clipped_vertex_count = (short)leaf_map_clip_polygon(data->input, data->epsilon, true, node->plane_index, vertex_count, vertices, LARGE_BSP3D_DESIGNATOR(node->plane_index, child_number == 0), clipped_points);

				if (!bsp3d_clip_connection_recursive(data, node->child_indices[child_number], clipped_vertex_count, clipped_points))
				{
					return false;
				}
			}
		}
		else if (node_index != NONE)
		{
			return data->leaf_proc(data, LARGE_BSP3D_DESIGNATOR_INDEX(node_index), vertex_count, vertices);
		}
	}

	return true;
}

static bool build_leaf_map_leaf_faces(build_leaf_map_data *data, long leaf_index)
{
	map_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&data->map->leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_index), map_leaf);
	build_leaf_map_face_set const *face_set = &data->face_sets[data->plane_count];
	long face_count = 0;
	bool success = true;
	long used_face_count;
	long face_index;

	for (face_index = 0; face_index < face_set->face_count; face_index++)
	{
		if (face_set->faces[face_index].vertex_count > 0)
		{
			face_count++;
		}
	}

	if (face_count == 0)
	{
		error(_error_silent, "### WARNING leaf #%d in leaf map had no valid faces (%d total in face set)", leaf_index, face_set->face_count);
	}

	if (!tag_block_resize(&leaf->faces, face_count))
	{
		error(_error_silent, "### OUT OF MEMORY couldn't allocate %d leaf faces", face_count);
		return false;
	}

	used_face_count = 0;

	for (face_index = 0; face_index < face_set->face_count; face_index++)
	{
		build_leaf_map_face const *face = &face_set->faces[face_index];

		if (face->vertex_count > 0)
		{
			map_leaf_face *leaf_face = TAG_BLOCK_GET_ELEMENT(&leaf->faces, used_face_count++, map_leaf_face);

			leaf_face->plane_designator = face->plane_designator;

			if (!tag_block_resize(&leaf_face->vertices, face->vertex_count))
			{
				error(_error_silent, "### OUT OF MEMORY couldn't allocate %d leaf face vertices", face->vertex_count);
				success = false;
				break;
			}

			csmemcpy(leaf_face->vertices.address, face->vertices, face->vertex_count * sizeof(real_point3d));
		}
	}

	match_assert(THIS_FILE, 686, used_face_count == face_count);

	return success;
}

static bool remove_sliver_connections(leaf_map *map, leaf_map_input_data const *input)
{
	if (TEST_FLAG(input->flags, _leaf_map_input_remove_sliver_connections_bit))
	{
		long used_connection_count = 0;
		long connection_index;

		progress_new("removing sliver connections");

		for (connection_index = 0; connection_index < map->connections.count; connection_index++)
		{
			leaf_connection *connection = TAG_BLOCK_GET_ELEMENT(&map->connections, connection_index, leaf_connection);

			progress_update(connection_index, map->connections.count);

			if (leaf_map_detect_sliver_connection(map, connection->area, connection->vertices.count, (real_point3d const *)connection->vertices.address))
			{
				connection->plane_index = NONE;
				connection->leaf_indices[0] = NONE;
				connection->leaf_indices[1] = NONE;
				tag_block_resize(&connection->vertices, 0);
			}
			else
			{
				long used_connection_index = used_connection_count++;

				if (used_connection_index < connection_index)
				{
					*TAG_BLOCK_GET_ELEMENT(&map->connections, used_connection_index, leaf_connection) = *connection;
					connection->plane_index = NONE;
					connection->leaf_indices[0] = NONE;
					connection->leaf_indices[1] = NONE;
					connection->vertices.count = 0;
					connection->vertices.address = NULL;
				}
			}
		}

		tag_block_resize(&map->connections, used_connection_count);
		progress_done();
	}

	return true;
}

bool leaf_map_detect_sliver_connection(leaf_map const *map, real area, long vertex_count, real_point3d const *vertices)
{
	if (vertex_count >= 3 && area > MINIMUM_CONNECTION_AREA)
	{
		real perimeter = polygon3d_perimeter(vertex_count, vertices);

		if (perimeter > MINIMUM_CONNECTION_PERIMETER && perimeter <= area * MAXIMUM_CONNECTION_PERIMETER_TO_AREA_RATIO)
		{
			return false;
		}
	}

	return true;
}

static bool build_leaf_connection_designators(leaf_map *map)
{
	long connection_index;

	progress_new("building leaf connections");

	for (connection_index = 0; connection_index < map->connections.count; connection_index++)
	{
		leaf_connection *connection = TAG_BLOCK_GET_ELEMENT(&map->connections, connection_index, leaf_connection);
		long side;

		progress_update(connection_index, map->connections.count);

		for (side = 0; side < 2; side++)
		{
			map_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, LARGE_BSP3D_DESIGNATOR_INDEX(connection->leaf_indices[side]), map_leaf);
			long connection_designator_index = tag_block_add_element(&leaf->connection_designators);

			if (connection_designator_index == NONE)
			{
				return false;
			}

			*TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, connection_designator_index, long) = connection_index;
		}
	}

	progress_done();

	return true;
}

void leaf_map_delete(leaf_map *map)
{
	tag_block_resize(&map->leaves, 0);
	tag_block_resize(&map->connections, 0);
}

void leaf_map_get_leaf_bounds(leaf_map const *map, long leaf_index, real_point3d *bounding_sphere_center, real *bounding_sphere_radius)
{
	map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_index), map_leaf);

	if (leaf->faces.count > 0)
	{
		real_rectangle3d bounds = *global_null_rectangle3d;
		real_point3d maximum;
		short face_index;

		for (face_index = 0; face_index < leaf->faces.count; face_index++)
		{
			map_leaf_face const *face = TAG_BLOCK_GET_ELEMENT(&leaf->faces, face_index, map_leaf_face);
			long vertex_index;

			for (vertex_index = 0; vertex_index < face->vertices.count; vertex_index++)
			{
				real_point3d const *vertex = TAG_BLOCK_GET_ELEMENT(&face->vertices, vertex_index, real_point3d);

				if (vertex->x < bounds.x0)
				{
					bounds.x0 = vertex->x;
				}

				if (vertex->x > bounds.x1)
				{
					bounds.x1 = vertex->x;
				}

				if (vertex->y < bounds.y0)
				{
					bounds.y0 = vertex->y;
				}

				if (vertex->y > bounds.y1)
				{
					bounds.y1 = vertex->y;
				}

				if (vertex->z < bounds.z0)
				{
					bounds.z0 = vertex->z;
				}

				if (vertex->z > bounds.z1)
				{
					bounds.z1 = vertex->z;
				}
			}
		}

		bounding_sphere_center->x = (bounds.x0 + bounds.x1) * 0.5f;
		bounding_sphere_center->y = (bounds.y0 + bounds.y1) * 0.5f;
		bounding_sphere_center->z = (bounds.z0 + bounds.z1) * 0.5f;
		maximum.x = bounds.x1;
		maximum.y = bounds.y1;
		maximum.z = bounds.z1;
		*bounding_sphere_radius = distance3d(bounding_sphere_center, &maximum);
	}
	else
	{
		error(_error_silent, "### WARNING tried to get bounds for leaf #%d with no faces in leaf map", leaf_index);
		*bounding_sphere_center = *global_origin3d;
		*bounding_sphere_radius = 0.1f;
	}
}

void leaf_map_close_connection(leaf_map *map, long connection_index)
{
	leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&map->connections, connection_index, leaf_connection);
	long side;

	for (side = 0; side < 2; side++)
	{
		map_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, LARGE_BSP3D_DESIGNATOR_INDEX(connection->leaf_indices[side]), map_leaf);
		short connection_designator_index;

		for (connection_designator_index = 0; connection_designator_index < leaf->connection_designators.count; connection_designator_index++)
		{
			long *connection_designator = TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, connection_designator_index, long);

			if ((*connection_designator & k_leaf_connection_designator_index_mask) == connection_index)
			{
				*connection_designator |= k_leaf_connection_designator_closed_flag;
				break;
			}
		}

		match_assert(THIS_FILE, 1304, connection_designator_index!=leaf->connection_designators.count);
	}
}

bool leaf_map_closure(leaf_map const *map, unsigned long const *marked_leaves, unsigned long *result)
{
	long leaf_index;

	if (marked_leaves != result)
	{
		csmemcpy(result, marked_leaves, BIT_VECTOR_SIZE_IN_LONGS(map->leaves.count) * sizeof(unsigned long));
	}

	for (leaf_index = 0; leaf_index < map->leaves.count; leaf_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(result, leaf_index))
		{
			leaf_map_family_mark(map, result, leaf_index);
		}
	}

	return true;
}

static void leaf_map_family_mark(leaf_map const *map, unsigned long *marked_leaves, long leaf_index)
{
	map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf_index & k_leaf_connection_designator_index_mask, map_leaf);
	short designator_index;

	for (designator_index = 0; designator_index < leaf->connection_designators.count; designator_index++)
	{
		leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&map->connections, *TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, designator_index, long) & k_leaf_connection_designator_index_mask, leaf_connection);
		long other_leaf_index = connection->leaf_indices[0] == leaf_index ? connection->leaf_indices[1] : connection->leaf_indices[0];

		if (!BIT_VECTOR_TEST_FLAG(marked_leaves, other_leaf_index))
		{
			BIT_VECTOR_SET_FLAG(marked_leaves, other_leaf_index, true);
			leaf_map_family_mark(map, marked_leaves, other_leaf_index);
		}
	}
}

void render_debug_leaf_connection(leaf_map const *map, long connection_index, bool draw_outline, bool draw_faces)
{
	/* open and closed */
	real_argb_color connection_polygon_colors[2] =
	{
		{ 0.1f, 0.0f, 1.0f, 0.0f },
		{ 0.1f, 1.0f, 0.0f, 0.0f }
	};
	leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&map->connections, connection_index & k_leaf_connection_designator_index_mask, leaf_connection);
	real_argb_color const *color = &connection_polygon_colors[(connection_index & k_leaf_connection_designator_closed_flag) != 0];
	long vertex_index;

	for (vertex_index = 0; vertex_index < connection->vertices.count; vertex_index++)
	{
		if (draw_outline)
		{
			long next_vertex_index = vertex_index + 1 < connection->vertices.count ? vertex_index + 1 : 0;

			render_debug_line(true, TAG_BLOCK_GET_ELEMENT(&connection->vertices, vertex_index, real_point3d), TAG_BLOCK_GET_ELEMENT(&connection->vertices, next_vertex_index, real_point3d), global_real_argb_red);
		}

		if (draw_faces && vertex_index >= 1 && vertex_index + 1 < connection->vertices.count)
		{
			render_debug_triangle(true, TAG_BLOCK_GET_ELEMENT(&connection->vertices, 0, real_point3d), TAG_BLOCK_GET_ELEMENT(&connection->vertices, vertex_index, real_point3d), TAG_BLOCK_GET_ELEMENT(&connection->vertices, vertex_index + 1, real_point3d), color);
		}
	}
}

long leaf_map_find_path(leaf_map const *map, long leaf0_index, long leaf1_index, long maximum_leaf_storage, visited_leaf_storage *leaf_storage, long maximum_path_length, long *path_leaf_indices, long *path_connection_indices, real_point3d *path_leaf_centroids, real_point3d *path_connection_centroids)
{
	unsigned long visited_leaves[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LEAVES_PER_BSP3D)];
	short read = 0;
	short write;
	bool found_path = false;
	long found_path_length = 0;

	match_assert(THIS_FILE, 1560, leaf0_index>=0 && leaf0_index<map->leaves.count);
	match_assert(THIS_FILE, 1561, leaf1_index>=0 && leaf1_index<map->leaves.count);
	match_assert(THIS_FILE, 1562, leaf0_index!=leaf1_index);
	match_assert(THIS_FILE, 1564, map->leaves.count<=MAXIMUM_LEAVES_PER_BSP3D);

	write = 0;
	csmemset(visited_leaves, 0, BIT_VECTOR_SIZE_IN_LONGS(map->leaves.count) * sizeof(unsigned long));
	write++;
	BIT_VECTOR_SET_FLAG(visited_leaves, leaf0_index, true);
	leaf_storage[0].leaf_index = leaf0_index;
	leaf_storage[0].previous_entry_index = NONE;
	leaf_storage[0].path_depth = 0;
	leaf_storage[0].connection_index = NONE;

	while (read < write && write < maximum_leaf_storage)
	{
		visited_leaf_storage const *read_entry = &leaf_storage[read];
		map_leaf const *leaf;
		long leaf_index;
		long connection_designator_index;

		if (read_entry->path_depth >= maximum_path_length - 1 || found_path)
		{
			break;
		}

		leaf_index = read_entry->leaf_index;
		leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_index), map_leaf);

		for (connection_designator_index = 0; connection_designator_index < leaf->connection_designators.count; connection_designator_index++)
		{
			long connection_designator = *TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, connection_designator_index, long);

			if (!TEST_MASK(connection_designator, k_leaf_connection_designator_closed_flag))
			{
				long connection_index = connection_designator & k_leaf_connection_designator_index_mask;
				leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&map->connections, connection_index, leaf_connection);
				long next_leaf_index = connection->leaf_indices[0] == leaf_index ? connection->leaf_indices[1] : connection->leaf_indices[0];

				if (!BIT_VECTOR_TEST_FLAG(visited_leaves, next_leaf_index))
				{
					visited_leaf_storage *write_entry = &leaf_storage[write++];

					match_assert(THIS_FILE, 1597, write<=maximum_leaf_storage);

					write_entry->leaf_index = next_leaf_index;
					write_entry->previous_entry_index = read;
					write_entry->path_depth = read_entry->path_depth + 1;
					write_entry->connection_index = connection_index;
					BIT_VECTOR_SET_FLAG(visited_leaves, next_leaf_index, true);
				}

				if (next_leaf_index == leaf1_index)
				{
					found_path = true;
					break;
				}

				if (write >= maximum_leaf_storage)
				{
					break;
				}
			}
		}

		read++;
	}

	match_assert(THIS_FILE, 1621, write>0 && write<=maximum_leaf_storage);

	if (found_path)
	{
		long entry_index = write - 1;
		long current_path_depth = leaf_storage[entry_index].path_depth;

		found_path_length = current_path_depth + 1;
		match_assert(THIS_FILE, 1629, found_path_length<=maximum_path_length);

		while (entry_index != NONE)
		{
			visited_leaf_storage const *leaf_entry = &leaf_storage[entry_index];

			match_assert(THIS_FILE, 1635, leaf_entry->path_depth==current_path_depth);

			path_leaf_indices[current_path_depth] = leaf_entry->leaf_index;
			path_connection_indices[current_path_depth] = leaf_entry->connection_index;

			{
				map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_entry->leaf_index), map_leaf);
				real_point3d leaf_center = *global_origin3d;
				long total_vertex_count = 0;
				long face_index;
				for (face_index = 0; face_index < leaf->faces.count; face_index++)
				{
					map_leaf_face const *face = TAG_BLOCK_GET_ELEMENT(&leaf->faces, face_index, map_leaf_face);
					long vertex_index;

					for (vertex_index = 0; vertex_index < face->vertices.count; vertex_index++)
					{
						real_point3d const *vertex = TAG_BLOCK_GET_ELEMENT(&face->vertices, vertex_index, real_point3d);

						leaf_center.x += vertex->x;
						leaf_center.y += vertex->y;
						leaf_center.z += vertex->z;
					}

					total_vertex_count += face->vertices.count;
				}

				{
					double scale = 1.0f / total_vertex_count;
					path_leaf_centroids[current_path_depth].x = leaf_center.x * scale;
					path_leaf_centroids[current_path_depth].y = leaf_center.y * scale;
					path_leaf_centroids[current_path_depth].z = leaf_center.z * scale;
				}
			}

			if (leaf_entry->connection_index != NONE)
			{
				leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&map->connections, leaf_entry->connection_index, leaf_connection);
				real_point3d connection_center = *global_origin3d;
				long vertex_index;

				for (vertex_index = 0; vertex_index < connection->vertices.count; vertex_index++)
				{
					real_point3d const *vertex = TAG_BLOCK_GET_ELEMENT(&connection->vertices, vertex_index, real_point3d);

					connection_center.x += vertex->x;
					connection_center.y += vertex->y;
					connection_center.z += vertex->z;
				}

				{
					double scale = 1.0f / connection->vertices.count;
					path_connection_centroids[current_path_depth].x = connection_center.x * scale;
					path_connection_centroids[current_path_depth].y = connection_center.y * scale;
					path_connection_centroids[current_path_depth].z = connection_center.z * scale;
				}
			}
			else
			{
				match_assert(THIS_FILE, 1680, current_path_depth==0);
				path_connection_centroids[0] = path_connection_centroids[1];
			}

			entry_index = leaf_entry->previous_entry_index;
			current_path_depth--;
		}

		match_assert(THIS_FILE, 1688, current_path_depth==-1);
	}

	return found_path_length;
}

void render_debug_leaf(leaf_map const *map, long leaf_index, bool draw_outline, bool draw_faces, bool draw_connection_outlines, bool draw_connection_faces)
{
	map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf_index & k_leaf_connection_designator_index_mask, map_leaf);

	if (draw_outline || draw_faces)
	{
		real_argb_color face_polygon_color = { 0.2f, 1.0f, 0.0f, 0.0f };
		long face_index;

		for (face_index = 0; face_index < leaf->faces.count; face_index++)
		{
			map_leaf_face const *face = TAG_BLOCK_GET_ELEMENT(&leaf->faces, face_index, map_leaf_face);
			long vertex_index;

			for (vertex_index = 0; vertex_index < face->vertices.count; vertex_index++)
			{
				if (draw_outline)
				{
					long next_vertex_index = vertex_index + 1 < face->vertices.count ? vertex_index + 1 : 0;

					render_debug_line(true, TAG_BLOCK_GET_ELEMENT(&face->vertices, vertex_index, real_point3d), TAG_BLOCK_GET_ELEMENT(&face->vertices, next_vertex_index, real_point3d), global_real_argb_white);
				}

				if (draw_faces && vertex_index >= 1 && vertex_index + 1 < face->vertices.count)
				{
					render_debug_triangle(true, TAG_BLOCK_GET_ELEMENT(&face->vertices, 0, real_point3d), TAG_BLOCK_GET_ELEMENT(&face->vertices, vertex_index, real_point3d), TAG_BLOCK_GET_ELEMENT(&face->vertices, vertex_index + 1, real_point3d), &face_polygon_color);
				}
			}
		}
	}

	if (draw_connection_outlines || draw_connection_faces)
	{
		long designator_index;

		for (designator_index = 0; designator_index < leaf->connection_designators.count; designator_index++)
		{
			render_debug_leaf_connection(map, *TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, designator_index, long), draw_connection_outlines, draw_connection_faces);
		}
	}
}

void render_debug_leaf_path(leaf_map const *map, long leaf0_index, long leaf1_index)
{
	visited_leaf_storage storage[MAXIMUM_RENDER_DEBUG_LEAF_STORAGE];
	long leaf_indices[MAXIMUM_RENDER_DEBUG_LEAF_PATH_LENGTH];
	long connection_indices[MAXIMUM_RENDER_DEBUG_LEAF_PATH_LENGTH];
	real_point3d leaf_points[MAXIMUM_RENDER_DEBUG_LEAF_PATH_LENGTH];
	real_point3d connection_points[MAXIMUM_RENDER_DEBUG_LEAF_PATH_LENGTH];
	long path_length = leaf_map_find_path(map, leaf0_index, leaf1_index, MAXIMUM_RENDER_DEBUG_LEAF_STORAGE, storage, MAXIMUM_RENDER_DEBUG_LEAF_PATH_LENGTH, leaf_indices, connection_indices, leaf_points, connection_points);
	long path_index;

	if (path_length > 0)
	{
		for (path_index = 0; path_index < path_length; path_index++)
		{
			map_leaf const *leaf;
			long designator_index;

			render_debug_point(true, &leaf_points[path_index], 0.125f, global_real_argb_green);

			leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf_indices[path_index] & k_leaf_connection_designator_index_mask, map_leaf);

			for (designator_index = 0; designator_index < leaf->connection_designators.count; designator_index++)
			{
				render_debug_leaf_connection(map, *TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, designator_index, long), true, false);
			}

			if (path_index > 0)
			{
				render_debug_line(true, &connection_points[path_index], &leaf_points[path_index], global_real_argb_green);
			}

			if (path_index < path_length - 1)
			{
				render_debug_line(true, &connection_points[path_index + 1], &leaf_points[path_index], global_real_argb_green);
			}

			if (path_index > 0)
			{
				render_debug_point(true, &connection_points[path_index], 0.125f, global_real_argb_green);
				render_debug_leaf_connection(map, connection_indices[path_index], false, true);
			}
		}
	}
}
