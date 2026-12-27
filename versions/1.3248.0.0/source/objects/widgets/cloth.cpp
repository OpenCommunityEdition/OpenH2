#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/cloth.h"
#include "objects/widgets/widgets.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "render/render_primitive.h"
#include "render/render_submit.h"
#include "saved_games/game_state_allocation.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\widgets\\cloth.cpp"

/* A cloth is updated every tick, whatever time has passed. */
#define CLOTH_UPDATES_EVERY_TICK true

enum
{
	k_cloth_new_iterations = 5,
	k_cloth_maximum_iterations = 15
};

/* ---------- types */

struct cloth_vertex
{
	real_point3d position;
	real_point3d last_position;
	real_vector3d normal;
};

struct cloth_vertex_attachment
{
	short vertex_index;
	short marker_index;
	short unknown4;
};

struct cloth_datum
{
	s_datum_header header;
	long definition_index;
	long object_index;
	real time_accumulator;
	real_point3d last_attached_object_position;
	real object_velocity;
	cloth_vertex dynamic_vertices[k_maximum_vertices_per_cloth];
	unsigned long attached_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_vertices_per_cloth)];
	cloth_vertex_attachment attachments[k_maximum_attachments_per_cloth];
	short attachment_count;
};

/* what cloth_render_opaque builds for the device; the names of this type and of its members are ours */
struct cloth_render_vertex
{
	real_point3d position;
	real_vector3d normal;
	real_vector3d tangent;
	real_vector3d binormal;
	real_point2d uvs;
};

/* ---------- prototypes */

void rasterizer_submit_geometry_decompression(unsigned long compression_flags, struct geometry_compression_info const *compression_info);

bool cloth_new_attachment(long cloth_datum_index, long object_index);
bool cloth_setup_attachments(long cloth_datum_index);
void cloth_constrain_positions_relaxation(long cloth_datum_index);
void cloth_enforce_attachments(long cloth_datum_index);

/* ---------- globals */

s_data_array *cloth_data;
bool render_debug_cloth;

/* both names are ours */
static bool cloth_dump_to_file = true;
static real cloth_vertex_shader_constant[4] = { 2.0f, 2.0f, -0.5f, -0.225f };

static profile_section cloth_section = { "cloth", NONE, true };

/* ---------- public code */

long cloth_new(long cloth_definition_index, long object_index)
{
	long cloth_index = NONE;

	if (cloth_definition_index != NONE && object_index != NONE)
	{
		cloth_index = datum_new(cloth_data);

		if (cloth_index != NONE)
		{
			cloth_datum *cloth = DATUM_GET(cloth_data, cloth_index, cloth_datum);

			cloth->definition_index = cloth_definition_index;
			cloth->object_index = object_index;
			cloth->time_accumulator = 0.0f;

			if (!cloth_new_attachment(cloth_index, object_index))
			{
				datum_delete(cloth_data, cloth_index);
				cloth_index = NONE;
			}
		}
	}

	return cloth_index;
}

void cloth_render(long object_index, long cloth_datum_index)
{
	cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);

	match_assert(THIS_FILE, 395, cloth->object_index==object_index);

	if (render_debug_cloth)
	{
		cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
		cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
		match_assert(THIS_FILE, 404, cloth_definition);

		for (long link_index = 0; link_index < cloth_definition->links.count; link_index++)
		{
			cloth_link_definition const *link = TAG_BLOCK_GET_ELEMENT(&cloth_definition->links, link_index, cloth_link_definition);

			render_debug_line(true, &cloth->dynamic_vertices[link->indices[0]].position, &cloth->dynamic_vertices[link->indices[1]].position, global_real_argb_red);
		}

		for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
		{
			real_vector3d normal = cloth->dynamic_vertices[vertex_index].normal;

			point_from_line3d(&cloth->dynamic_vertices[vertex_index].position, &cloth->dynamic_vertices[vertex_index].normal, 0.1f, (real_point3d *)&normal);
			render_debug_line(true, &cloth->dynamic_vertices[vertex_index].position, (real_point3d *)&normal, global_real_argb_yellow);
		}
	}
}

/* ---------- private code */

bool cloth_new_attachment(long cloth_datum_index, long object_index)
{
	real_point3d center;
	real radius;
	bool success;
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);

	match_assert(THIS_FILE, 560, cloth->object_index==object_index);
	match_assert(THIS_FILE, 561, object_index!=NONE);

	success = cloth_setup_attachments(cloth_datum_index);

	if (success)
	{
		object_get_bounding_sphere(object_index, &center, &radius);

		for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
		{
			cloth_vertex_definition const *vertex_definition = TAG_BLOCK_GET_ELEMENT(&cloth_definition->vertices, vertex_index, cloth_vertex_definition);

			point_from_line3d(&vertex_definition->initial_position, (real_vector3d *)&center, 1.0f, &cloth->dynamic_vertices[vertex_index].position);
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 576, cloth->attached_bit_vector), vertex_index, false);
		}

		for (long iteration = 0; iteration < k_cloth_new_iterations; iteration++)
		{
			cloth_constrain_positions_relaxation(cloth_datum_index);
		}
	}

	return success;
}

bool cloth_setup_attachments(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 481, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 483, cloth_definition);
	object_marker marker[k_maximum_attachments_per_cloth];
	long order[k_maximum_attachments_per_cloth] = { 0, 1, 2, 3 };
	long position_sort_index;

	cloth->attachment_count = object_get_markers_by_string_id(cloth->object_index, cloth_definition->marker_attach_name, marker, NUMBEROF(marker));
	position_sort_index = 2;

	if (TEST_BIT(cloth_definition->flags, _cloth_uses_grid_attach_top_bit))
	{
		position_sort_index = 0;
	}

	for (long marker_index = 0; marker_index < cloth->attachment_count; marker_index++)
	{
		for (long marker_other_index = marker_index + 1; marker_other_index < cloth->attachment_count; marker_other_index++)
		{
			if (marker[marker_index].matrix.position.n[position_sort_index] > marker[marker_other_index].matrix.position.n[position_sort_index])
			{
				object_marker temp = marker[marker_index];

				marker[marker_index] = marker[marker_other_index];
				marker[marker_other_index] = temp;

				long order_swap = order[marker_index];

				order[marker_index] = order[marker_other_index];
				order[marker_other_index] = order_swap;
			}
		}
	}

	if (cloth->attachment_count > 0)
	{
		real increment = (real)cloth_definition->grid[1] / (real)cloth->attachment_count;

		for (long marker_index = 0; marker_index < cloth->attachment_count; marker_index++)
		{
			long index;
			cloth_vertex_attachment *attachment = &cloth->attachments[marker_index];

			if (marker_index == 0)
			{
				index = 0;
			}
			else if (marker_index == cloth->attachment_count - 1)
			{
				index = (cloth_definition->grid[1] - 1) * cloth_definition->grid[0];
			}
			else
			{
				index = (long)(ceilf((real)marker_index * increment) * cloth_definition->grid[0]);
			}

			attachment->marker_index = (short)order[marker_index];
			attachment->vertex_index = (short)index;
		}
	}

	return cloth->attachment_count > 0;
}

void cloth_enforce_attachments(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 744, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);

	{
		real_point3d position;
		real radius;
		real const k_distance_to_teleport = 0.4f;
		real_vector3d velocity;

		object_get_bounding_sphere(cloth->object_index, &position, &radius);

		if (distance_squared3d(&position, &cloth->last_attached_object_position) > k_distance_to_teleport * k_distance_to_teleport)
		{
			real_vector3d offset;

			vector_from_points3d(&cloth->last_attached_object_position, &position, &offset);

			match_assert(THIS_FILE, 763, cloth_definition);

			for (long point_index = 0; point_index < cloth_definition->vertices.count; point_index++)
			{
				point_from_line3d(&cloth->dynamic_vertices[point_index].position, &offset, 1.0f, &cloth->dynamic_vertices[point_index].position);
				cloth->dynamic_vertices[point_index].last_position = cloth->dynamic_vertices[point_index].position;
			}
		}

		object_get_velocities(cloth->object_index, &velocity, NULL);
		cloth->object_velocity = magnitude3d(&velocity);
		cloth->last_attached_object_position = position;
	}

	for (long attachment_index = 0; attachment_index < cloth->attachment_count; attachment_index++)
	{
		object_marker marker[k_maximum_attachments_per_cloth];
		cloth_vertex_attachment const *attachment = &cloth->attachments[attachment_index];

		match_assert(THIS_FILE, 781, cloth_definition);

		if (object_get_markers_by_string_id(cloth->object_index, cloth_definition->marker_attach_name, marker, NUMBEROF(marker)) > 0)
		{
			if (render_debug_cloth)
			{
				render_debug_matrix(true, &marker[0].matrix, 0.5f);
			}

			cloth->dynamic_vertices[attachment->vertex_index].position = marker[attachment->marker_index].matrix.position;
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 791, cloth->attached_bit_vector), attachment->vertex_index, true);
		}
	}
}
