/* ---------- headers */

#ifdef TAG_BUILD
#include "architect/architect_directories.h"
#endif
#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cseries/debug_memory.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/havok_dump.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

#include <float.h>
#include <stdio.h>

#include <hkbase/hkBase.h>
#include <hkcollide2/shape/bv/hkBvShape.h>
#include <hkcollide2/shape/capsule/hkCapsuleShape.h>
#include <hkcollide2/shape/list/hkListShape.h>
#include <hkcollide2/shape/mopp/hkMoppBvTreeShape.h>
#include <hkdynamics2/entity/hkRigidBody.h>
#include <hkdynamics2/entity/hkRigidBodyCinfo.h>
#include <hkutilities2/simulation/hkConvexSweepShape.h>

/* ---------- constants */

#define THIS_FILE "..\\physics\\havok_dump.cpp"

#ifdef TAG_BUILD
#define HAVOK_DUMP_DIRECTORY architect_personal_directory()
#else
#define HAVOK_DUMP_DIRECTORY ""
#endif

enum
{
	k_vertices_per_triangle_count = 3
};

/* ---------- types */

struct s_havok_dump_globals
{
	s_havok_dump_globals()
	{
		state_file = NULL;
		movie_file = NULL;
	}

	FILE *state_file;
	FILE *movie_file;
	short indent;
};

struct s_havok_dump_surface_shape
{
	long m_point_count;
	hkVector4 m_points[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
};

/* ---------- prototypes */

static void havok_dump_open_tag(char const *tag_name);
static void havok_dump_indent();
static void havok_dump_close_tag(char const *tag_name);
static void havok_dump_camera();
static void havok_dump_polygons(collision_bsp *bsp);
static void havok_dump_shape(hkShape const *shape);
static void havok_dump_construction_info(hkRigidBody *rigid_body);
static void havok_dump_hex_string(long string_length, char const *string);

/* ---------- globals */

static s_havok_dump_globals g_havok_dump_globals;

/* ---------- public code */

void havok_dump_world(char const *file_name, bool record_movie)
{
	match_assert(THIS_FILE, 67, file_name != NULL);

	_control87(_CW_DEFAULT, _MCW_EM);
	fopen_s(&g_havok_dump_globals.state_file, csnzprintf(temporary, sizeof(temporary), "%s%s.txt", HAVOK_DUMP_DIRECTORY, file_name), "w");
	g_havok_dump_globals.indent = 0;
	if (g_havok_dump_globals.state_file)
	{
		havok_dump_camera();
		havok_dump_open_tag("environment");
		havok_dump_open_tag("polygons");
		havok_dump_polygons(global_collision_bsp_get());
		havok_dump_close_tag("polygons");
		havok_dump_close_tag("environment");

		c_data_iterator<c_havok_component> iterator;
		iterator.begin(g_havok_component_data);
		while (iterator.next())
		{
			c_havok_component *havok_component = iterator.get_datum();
			if (havok_component->is_connected_to_world())
			{
				for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
				{
					hkRigidBody *rigid_body = havok_component->DEBUG_get_rigid_body(rigid_body_index);
					long havok_component_index = iterator.get_index();

					havok_dump_open_tag("rigid_body");
					havok_dump_open_tag("construction_info");
					havok_dump_construction_info(rigid_body);
					havok_dump_close_tag("construction_info");
					havok_dump_open_tag("shape");
					havok_dump_shape(rigid_body->getCollidable()->getShape());
					havok_dump_close_tag("shape");
					havok_dump_open_tag("index");
					havok_dump_hex_string(sizeof(havok_component_index), (char const *)&havok_component_index);
					havok_dump_hex_string(sizeof(rigid_body_index), (char const *)&rigid_body_index);
					havok_dump_close_tag("index");
					havok_dump_open_tag("velocity");
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->getLinearVelocity());
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->getAngularVelocity());
					havok_dump_close_tag("velocity");
					havok_dump_close_tag("rigid_body");
				}
			}
		}

		fclose(g_havok_dump_globals.state_file);
		g_havok_dump_globals.state_file = NULL;
	}
	_clearfp();
	real_math_reset_precision();

	if (record_movie)
	{
		if (g_havok_dump_globals.movie_file)
		{
			havok_dump_world_close_movie();
		}
		match_assert(THIS_FILE, 140, g_havok_dump_globals.movie_file == NULL);
		fopen_s(&g_havok_dump_globals.movie_file, csnzprintf(temporary, sizeof(temporary), "%s%s%s.txt", HAVOK_DUMP_DIRECTORY, file_name, "_movie"), "w");
	}
}

void havok_dump_specific_havok_components(char const *file_name, long *havok_component_indexes, long havok_component_indexes_count)
{
	match_assert(THIS_FILE, 151, file_name != NULL);

	_control87(_CW_DEFAULT, _MCW_EM);
	fopen_s(&g_havok_dump_globals.state_file, csnzprintf(temporary, sizeof(temporary), "%s%s.txt", HAVOK_DUMP_DIRECTORY, file_name), "w");
	g_havok_dump_globals.indent = 0;
	if (g_havok_dump_globals.state_file)
	{
		havok_dump_camera();
		for (long havok_component_index_array_index = 0; havok_component_index_array_index < havok_component_indexes_count; havok_component_index_array_index++)
		{
			long havok_component_index = havok_component_indexes[havok_component_index_array_index];
			c_havok_component *havok_component = havok_component_get(havok_component_index);
			if (havok_component->is_connected_to_world())
			{
				for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
				{
					hkRigidBody *rigid_body = havok_component->DEBUG_get_rigid_body(rigid_body_index);

					havok_dump_open_tag("rigid_body");
					havok_dump_open_tag("construction_info");
					havok_dump_construction_info(rigid_body);
					havok_dump_close_tag("construction_info");
					havok_dump_open_tag("shape");
					havok_dump_shape(rigid_body->getCollidable()->getShape());
					havok_dump_close_tag("shape");
					havok_dump_open_tag("index");
					havok_dump_hex_string(sizeof(havok_component_index), (char const *)&havok_component_index);
					havok_dump_hex_string(sizeof(rigid_body_index), (char const *)&rigid_body_index);
					havok_dump_close_tag("index");
					havok_dump_open_tag("velocity");
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->getLinearVelocity());
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->getAngularVelocity());
					havok_dump_close_tag("velocity");
					havok_dump_close_tag("rigid_body");
				}
			}
		}

		fclose(g_havok_dump_globals.state_file);
		g_havok_dump_globals.state_file = NULL;
	}
	_clearfp();
	real_math_reset_precision();
}

void havok_dump_world_close_movie()
{
	if (g_havok_dump_globals.movie_file)
	{
		fclose(g_havok_dump_globals.movie_file);
	}
}

#ifdef DEBUG
void havok_dump_world_record_frame()
{
	if (g_havok_dump_globals.movie_file)
	{
		c_data_iterator<c_havok_component> iterator;
		iterator.begin(g_havok_component_data);

		g_havok_dump_globals.indent = 0;
		match_assert(THIS_FILE, 226, g_havok_dump_globals.state_file == NULL);
		g_havok_dump_globals.state_file = g_havok_dump_globals.movie_file;

		havok_dump_open_tag("frame");
		havok_dump_camera();
		while (iterator.next())
		{
			c_havok_component *havok_component = iterator.get_datum();
			if (havok_component->is_connected_to_world())
			{
				for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
				{
					hkRigidBody *rigid_body = havok_component->DEBUG_get_rigid_body(rigid_body_index);
					long havok_component_index = iterator.get_index();

					havok_dump_open_tag("update_rigid_body");
					havok_dump_open_tag("index");
					havok_dump_hex_string(sizeof(havok_component_index), (char const *)&havok_component_index);
					havok_dump_hex_string(sizeof(rigid_body_index), (char const *)&rigid_body_index);
					havok_dump_close_tag("index");
					havok_dump_open_tag("velocity");
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->getLinearVelocity());
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->getAngularVelocity());
					havok_dump_close_tag("velocity");
					havok_dump_close_tag("update_rigid_body");
				}
			}
		}
		havok_dump_close_tag("frame");

		g_havok_dump_globals.state_file = NULL;
	}
}
#endif

/* ---------- private code */

static void havok_dump_open_tag(char const *tag_name)
{
	havok_dump_indent();
	fprintf(g_havok_dump_globals.state_file, "<%s>%s", tag_name, "\r\n");
	g_havok_dump_globals.indent++;
}

static void havok_dump_indent()
{
	for (short indent_index = 0; indent_index < g_havok_dump_globals.indent; indent_index++)
	{
		fprintf(g_havok_dump_globals.state_file, "\t");
	}
}

static void havok_dump_close_tag(char const *tag_name)
{
	g_havok_dump_globals.indent--;
	havok_dump_indent();
	fprintf(g_havok_dump_globals.state_file, "</%s>%s", tag_name, "\r\n");
}

static void havok_dump_camera()
{
	havok_dump_open_tag("camera");

	s_observer_result const *camera = observer_get_camera(players_first_active_user());
	hkVector4 camera_forward;
	hkVector4 camera_up;
	hkVector4 camera_position;

	hkVector4_from_real_point3d(&camera_position, &camera->position);
	hkVector4_from_real_vector3d(&camera_forward, &camera->forward);
	hkVector4_from_real_vector3d(&camera_up, &camera->up);
	havok_dump_hex_string(sizeof(camera_position), (char const *)&camera_position);
	havok_dump_hex_string(sizeof(camera_forward), (char const *)&camera_forward);
	havok_dump_hex_string(sizeof(camera_up), (char const *)&camera_up);

	havok_dump_close_tag("camera");
}

static void havok_dump_polygons(collision_bsp *bsp)
{
	match_assert(THIS_FILE, 319, bsp);

	long surface_count = bsp->surfaces.count;

	if (bsp->surfaces.count > 0)
	{
		collision_surface *last_surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, bsp->surfaces.count - 1, collision_surface);
		if (TEST_BIT(last_surface->flags, _collision_surface_invalid_bit))
		{
			surface_count--;
		}
	}

	s_havok_dump_surface_shape *surface_shapes = NULL;
	if (surface_count > 0)
	{
		long buffer_size = surface_count * sizeof(s_havok_dump_surface_shape) + sizeof(long);
		char *buffer = (char *)match_malloc(THIS_FILE, 338, buffer_size);

		surface_shapes = (s_havok_dump_surface_shape *)(buffer + sizeof(long));
		*(long *)buffer = surface_count;
		match_malloc_assert(THIS_FILE, 342, surface_shapes != NULL);

		for (long surface_index = 0; surface_index < surface_count; surface_index++)
		{
			collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
			s_havok_dump_surface_shape *surface_shape = &surface_shapes[surface_index];

			match_assert(THIS_FILE, 349, !TEST_BIT(surface->flags, _collision_surface_invalid_bit));

			long first_edge_index = surface->first_edge_index;
			long edge_index = first_edge_index;

			surface_shape->m_point_count = 0;
			do
			{
				collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);
				bool is_reversed = edge->surface_indices[1] == surface_index;
				collision_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[is_reversed], collision_vertex);

				match_assert(THIS_FILE, 362, surface_shape->m_point_count<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);

				hkVector4 *point = &surface_shape->m_points[surface_shape->m_point_count++];
				(*point)(0) = vertex->point.x;
				(*point)(1) = vertex->point.y;
				(*point)(2) = vertex->point.z;
				(*point)(3) = 0.0f;

				edge_index = edge->edge_indices[is_reversed];
			}
			while (edge_index != first_edge_index);

			match_assert(THIS_FILE, 375, surface_shape->m_point_count >= k_vertices_per_triangle_count);
		}

		havok_dump_hex_string(buffer_size, buffer);
		match_free(THIS_FILE, 380, buffer);
	}
}

static void havok_dump_shape(hkShape const *shape)
{
	match_assert(THIS_FILE, 387, shape != NULL);

	switch (shape->getType())
	{
	case HK_SHAPE_BV_TREE:
	{
		havok_dump_open_tag("mopp_shape");
		hkMoppBvTreeShape const *mopp_shape = static_cast<hkMoppBvTreeShape const *>(shape);
		hkShapeCollection const *shape_collection = mopp_shape->getShapeCollection();
		havok_dump_shape(shape_collection);
		havok_dump_close_tag("mopp_shape");
	}
	break;
	case HK_SHAPE_LIST:
	{
		havok_dump_open_tag("list_shape");
		hkListShape const *list_shape = static_cast<hkListShape const *>(shape);
		for (hkShapeKey key = list_shape->getFirstKey(); key != HK_INVALID_SHAPE_KEY; key = list_shape->getNextKey(key))
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = list_shape->getChildShape(key, buffer);
			havok_dump_shape(child_shape);
		}
		havok_dump_close_tag("list_shape");
	}
	break;
	case HK_SHAPE_CONVEX_VERTICES:
	{
		havok_dump_open_tag("convex_vertices_shape");
		hkConvexVerticesShape const *convex_vertices_shape = static_cast<hkConvexVerticesShape const *>(shape);
		match_assert(THIS_FILE, 424, convex_vertices_shape->m_planeEquations.getSize() > 0);
		match_assert(THIS_FILE, 425, convex_vertices_shape->m_rotatedVertices.getSize() > 0);
		havok_dump_hex_string(sizeof(hkConvexVerticesShape), (char const *)convex_vertices_shape);
		havok_dump_hex_string(convex_vertices_shape->m_planeEquations.getSize() * sizeof(hkVector4), (char const *)&convex_vertices_shape->m_planeEquations[0]);
		havok_dump_hex_string(convex_vertices_shape->m_rotatedVertices.getSize() * sizeof(hkConvexVerticesShape::FourVectors), (char const *)&convex_vertices_shape->m_rotatedVertices[0]);
		havok_dump_close_tag("convex_vertices_shape");
	}
	break;
	case HK_SHAPE_CAPSULE:
	{
		havok_dump_open_tag("line_segment_shape");
		havok_dump_hex_string(sizeof(hkCapsuleShape), (char const *)shape);
		havok_dump_close_tag("line_segment_shape");
	}
	break;
	case HK_SHAPE_UTILITY_CONVEX_SWEEP:
	{
		hkConvexSweepShape const *convex_sweep_shape = static_cast<hkConvexSweepShape const *>(shape);
		havok_dump_shape(convex_sweep_shape->getChildShape());
	}
	break;
	case HK_SHAPE_BV:
	{
		havok_dump_open_tag("bv_shape");
		havok_dump_shape(static_cast<hkBvShape const *>(shape)->getBoundingVolumeShape());
		havok_dump_close_tag("bv_shape");
	}
	break;
	default:
	{
		match_unreachable(THIS_FILE, 464);
	}
	break;
	}
}

static void havok_dump_construction_info(hkRigidBody *rigid_body)
{
	match_assert(THIS_FILE, 472, rigid_body != NULL);

	hkRigidBodyCinfo rigid_body_construction_info;
	rigid_body->getCinfo(rigid_body_construction_info);
	havok_dump_hex_string(sizeof(rigid_body_construction_info), (char const *)&rigid_body_construction_info);
}

static void havok_dump_hex_string(long string_length, char const *string)
{
	long string_index = 0;
	while (string_index < string_length)
	{
		long const characters_per_line = 30;

		havok_dump_indent();
		for (long character_index = 0; character_index < characters_per_line && character_index + string_index < string_length; character_index++)
		{
			long character = string[character_index + string_index];
			char hex[3];

			hex[0] = character & 0xf;
			hex[1] = (character >> 4) & 0xf;
			hex[2] = 0;
			match_assert(THIS_FILE, 498, IN_RANGE(hex[0], 0, 15));
			match_assert(THIS_FILE, 499, IN_RANGE(hex[1], 0, 15));
			hex[0] += hex[0] >= 10 ? 'a' - 10 : '0';
			hex[1] += hex[1] >= 10 ? 'a' - 10 : '0';
			fprintf(g_havok_dump_globals.state_file, "%s", hex);
		}
		fprintf(g_havok_dump_globals.state_file, "%s", "\r\n");

		string_index += characters_per_line;
	}
}
