/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/antenna.h"
#include "objects/widgets/antenna_definitions.h"
#include "physics/point_physics.h"
#include "rasterizer/rasterizer_widgets.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: check vertex storage before initializing the widget. */
#include "cache/cache_file_tag_blocks.h"
#endif
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\objects\\widgets\\antenna.cpp"

#define ANTENNA_VERTEX_RADIUS 0.02f
#define ANTENNA_RENDER_CATCH_UP_DT 0.05f

enum
{
	MAXIMUM_ANTENNAS_PER_MAP = 12,
	ANTENNA_RENDER_CATCH_UP_UPDATE_THRESHOLD = 5
};

/* ---------- macros */

#define antenna_get(index) (DATUM_GET(antenna_data, index, antenna_datum))

/* ---------- types */

struct antenna_vertex_datum
{
	real_point3d p;
	real_vector3d v;
	real sprite_scale;
	short sprite_index;
	word pad;
};

struct antenna_datum
{
	short identifier;
	word pad;
	bool initialized;
	bool error;
	short updates_since_last_render;
	long definition_index;
	long object_index;
	real_point3d last_attachment_location;
	antenna_vertex_datum vertices[MAXIMUM_NUMBER_OF_ANTENNA_VERTICES + 1];
};

/* ---------- prototypes */

static void antenna_update(antenna_datum *antenna, antenna_definition *antenna_definition, real dt);
static void antenna_update_attachment(antenna_datum *antenna, antenna_definition *antenna_definition, location *attachment_location, real_point3d *attachment_point, real_vector3d *attachment_vector);

/* ---------- globals */

s_data_array *antenna_data;

/* ---------- public code */

void antennas_initialize(void)
{
	antenna_data = data_new("antenna", MAXIMUM_ANTENNAS_PER_MAP, sizeof(antenna_datum), 0, THIS_FILE, 84, g_gamestate_allocation);
	if (!antenna_data)
	{
		match_vassert(THIS_FILE, 88, false, "couldn't allocate antenna globals");
	}
}

void antennas_initialize_for_new_map(void)
{
	data_make_valid(antenna_data);
}

void antennas_dispose_from_old_map(void)
{
	data_make_invalid(antenna_data);
}

void antennas_dispose(void)
{
	if (antenna_data)
	{
		antenna_data = NULL;
	}
}

long antenna_new(long antenna_definition_index, long object_index)
{
	long antenna_index = NONE;

	if (antenna_definition_index != NONE && object_index != NONE)
	{
		antenna_definition *antenna_definition = antenna_definition_get(antenna_definition_index);

#ifdef OPENH2_NATIVE
		/* port: leave the final vertex for the free end of the antenna. */
		if (antenna_definition->vertices.count > MAXIMUM_NUMBER_OF_ANTENNA_VERTICES ||
			!cache_file_tag_block_valid<antenna_vertex>(antenna_definition->vertices))
			return NONE;
#endif
		antenna_index = datum_new(antenna_data);
		if (antenna_index != NONE)
		{
			antenna_datum *antenna = antenna_get(antenna_index);
			real_point3d last_point;
			short x;

			antenna->initialized = false;
			antenna->error = antenna_definition->vertices.count < 2;
			antenna->definition_index = antenna_definition_index;
			antenna->object_index = object_index;
			antenna->updates_since_last_render = 0;
			antenna->last_attachment_location.x = antenna->last_attachment_location.y = antenna->last_attachment_location.z = 0.0f;
			last_point = antenna->last_attachment_location;

			for (x = 0; x < antenna_definition->vertices.count; x++)
			{
				antenna_vertex_datum *vertex = &antenna->vertices[x];
				antenna_vertex *vertex_definition = TAG_BLOCK_GET_ELEMENT(&antenna_definition->vertices, x, antenna_vertex);

				vertex->p = last_point;
				vertex->v.i = vertex->v.j = vertex->v.k = 0.0f;
				vertex->sprite_index = 0;
				vertex->sprite_scale = 0.0f;

				if (antenna_definition->texture.index != NONE)
				{
					bitmap_group *bitmap_group = bitmap_group_get(antenna_definition->texture.index);

					if (vertex_definition->sequence_index >= 0 && vertex_definition->sequence_index < bitmap_group->sequences.count)
					{
						bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, vertex_definition->sequence_index, bitmap_group_sequence);

						if (sequence->sprites.count)
						{
							bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, 0, bitmap_group_sprite);
							bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(antenna_definition->texture.index, sprite->bitmap_index);

							if (bitmap)
							{
								vertex->sprite_scale = vertex_definition->length_to_next / (bitmap->width * (sprite->bounds.x1 - sprite->bounds.x0) - bitmap_group->sprite_spacing * 2.0f - 1.0f);
							}
						}
					}
				}

				last_point.x += vertex_definition->vector_to_next.i;
				last_point.y += vertex_definition->vector_to_next.j;
				last_point.z += vertex_definition->vector_to_next.k;
			}

			{
				antenna_vertex_datum *vertex = &antenna->vertices[x];

				vertex->p = last_point;
				vertex->v.i = vertex->v.j = vertex->v.k = 0.0f;
			}
		}
	}

	return antenna_index;
}

void antenna_delete(long antenna_index)
{
	datum_delete(antenna_data, antenna_index);
}

void antenna_render(long object_index, long antenna_index)
{
	antenna_datum *antenna = antenna_get(antenna_index);
	antenna_definition *definition = antenna_definition_get(antenna->definition_index);

	if (!antenna->error)
	{
		match_assert(THIS_FILE, 218, antenna->object_index==object_index);

		if (antenna->updates_since_last_render > ANTENNA_RENDER_CATCH_UP_UPDATE_THRESHOLD)
		{
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
		}

		antenna->updates_since_last_render = 0;
	}
}

void antennas_render_transparent(long object_index, long antenna_index)
{
}

void antennas_submit_transparent(short collection_type, long antenna_index)
{
	if (collection_type == _visibility_collection_type_camera)
	{
		antenna_datum *antenna = antenna_get(antenna_index);

		rasterizer_widget_submit(antenna->object_index, antenna_index, &antenna->last_attachment_location, antennas_render_transparent, "antenna");
	}
}

void antennas_render_submit(short collection_type, long antenna_index)
{
	antennas_submit_transparent(collection_type, antenna_index);
}

void antennas_update(real dt)
{
	long antenna_index;

	for (antenna_index = data_next_index(antenna_data, NONE); antenna_index != NONE; antenna_index = data_next_index(antenna_data, antenna_index))
	{
		antenna_datum *antenna = antenna_get(antenna_index);
		struct antenna_definition *antenna_definition = antenna_definition_get(antenna->definition_index);

		if (!antenna->error)
		{
			antenna->updates_since_last_render++;

			if (antenna->object_index != NONE && antenna->updates_since_last_render < ANTENNA_RENDER_CATCH_UP_UPDATE_THRESHOLD)
			{
				real const maximum_update_dt = 2 * (1.0f / 30.0f);

				antenna_update(antenna, antenna_definition, MIN(dt, maximum_update_dt));
			}
		}
	}
}

/* ---------- private code */

static void antenna_update(antenna_datum *antenna, antenna_definition *antenna_definition, real dt)
{
	real_point3d next_desired_point;
	real_vector3d last_vector;
	real_point3d last_point;
	real_vector3d attachment_vector;
	real_point3d attachment_point;
	location attachment_location;
	short x;

	antenna_update_attachment(antenna, antenna_definition, &attachment_location, &attachment_point, &attachment_vector);

	if (!antenna->error && dt > 0.0f)
	{
		for (x = 0; x < antenna_definition->vertices.count + 1; x++)
		{
			antenna_vertex_datum *vertex = &antenna->vertices[x];
			antenna_vertex *vertex_definition = TAG_BLOCK_GET_ELEMENT(&antenna_definition->vertices, x == antenna_definition->vertices.count ? antenna_definition->vertices.count - 1 : x, antenna_vertex);
			real spring_coefficient = antenna_definition->spring_coefficient * vertex_definition->spring_coefficient;
			real oo_dt = 1.0f / dt;
			real_point3d new_position;

			vertex->sprite_index++;

			if (x == 0)
			{
				new_position = attachment_point;
				last_vector = attachment_vector;
			}
			else
			{
				real_vector3d to_new;
				real_point3d p_parent;
				real parent_distance;
				real scale;

				new_position = vertex->p;
				if (antenna_definition->physics.index != NONE)
				{
					point_physics_update(0, point_physics_definition_get(antenna_definition->physics.index), &attachment_location, NONE, &new_position, &vertex->v, NULL, NULL, NULL, ANTENNA_VERTEX_RADIUS, dt);
				}

				to_new.i = new_position.x - last_point.x;
				to_new.j = new_position.y - last_point.y;
				to_new.k = new_position.z - last_point.z;
				parent_distance = magnitude3d(&to_new);
				scale = vertex_definition->length_to_next / parent_distance;
				p_parent.x = scale * to_new.i + last_point.x;
				p_parent.y = scale * to_new.j + last_point.y;
				p_parent.z = scale * to_new.k + last_point.z;
				new_position.x = (1.0f - spring_coefficient) * p_parent.x + spring_coefficient * next_desired_point.x;
				new_position.y = (1.0f - spring_coefficient) * p_parent.y + spring_coefficient * next_desired_point.y;
				new_position.z = (1.0f - spring_coefficient) * p_parent.z + spring_coefficient * next_desired_point.z;
				last_vector.i = new_position.x - last_point.x;
				last_vector.j = new_position.y - last_point.y;
				last_vector.k = new_position.z - last_point.z;
			}

			{
				real_vector3d up;
				real_vector3d rotation_axis;
				real_vector3d rotated_vector_to_next;
				real theta;

				up.i = 0.0f;
				up.j = 0.0f;
				up.k = 1.0f;
				cross_product3d(&up, &last_vector, &rotation_axis);
				if (normalize3d(&rotation_axis) == 0.0f)
				{
					rotation_axis = *global_left3d;
				}

				rotated_vector_to_next = vertex_definition->vector_to_next;
				theta = angle_between_vectors3d(&up, &last_vector);
				rotate_vector_about_axis(&rotated_vector_to_next, &rotation_axis, sine(theta), cosine(theta));
				next_desired_point.x = new_position.x + rotated_vector_to_next.i;
				next_desired_point.y = new_position.y + rotated_vector_to_next.j;
				next_desired_point.z = new_position.z + rotated_vector_to_next.k;
			}

			last_point = new_position;
			vertex->v.i = (new_position.x - vertex->p.x) * oo_dt;
			vertex->v.j = (new_position.y - vertex->p.y) * oo_dt;
			vertex->v.k = (new_position.z - vertex->p.z) * oo_dt;
			vertex->p = new_position;
		}
	}
}

static void antenna_update_attachment(antenna_datum *antenna, antenna_definition *antenna_definition, location *attachment_location, real_point3d *attachment_point, real_vector3d *attachment_vector)
{
	real const discontinuity_threshold = 1.0f;
	object_marker marker;

	object_get_markers_by_string_id(antenna->object_index, antenna_definition->attachment_marker_name, &marker, 1);
	*attachment_point = marker.matrix.position;
	*attachment_vector = marker.matrix.forward;
	scenario_location_from_point(attachment_location, &marker.matrix.position);

	{
		real_vector3d attachment_displacement;

		attachment_displacement.i = attachment_point->x - antenna->last_attachment_location.x;
		attachment_displacement.j = attachment_point->y - antenna->last_attachment_location.y;
		attachment_displacement.k = attachment_point->z - antenna->last_attachment_location.z;

		if (abs(attachment_displacement.i) > discontinuity_threshold
			|| abs(attachment_displacement.j) > discontinuity_threshold
			|| abs(attachment_displacement.k) > discontinuity_threshold)
		{
			for (short x = 0; x < antenna_definition->vertices.count + 1; x++)
			{
				antenna_vertex_datum *vertex = &antenna->vertices[x];

				vertex->p.x += attachment_displacement.i;
				vertex->p.y += attachment_displacement.j;
				vertex->p.z += attachment_displacement.k;
			}
		}
	}

	antenna->last_attachment_location = *attachment_point;
}
