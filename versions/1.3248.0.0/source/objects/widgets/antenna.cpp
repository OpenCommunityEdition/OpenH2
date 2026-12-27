#include "mcc/vista.h"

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
#include "visibility/visibility_collection.h"
/* The original sees a type aligned to 16 here, so that cl passes no parameter in ebx; which of its headers brings it is not known. */
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\widgets\\antenna.cpp"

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

void antenna_update(antenna_datum *antenna, antenna_definition *antenna_definition, real dt);

/* ---------- globals */

s_data_array *antenna_data;

/* ---------- public code */

long antenna_new(long antenna_definition_index, long object_index)
{
	long antenna_index = NONE;

	if (antenna_definition_index != NONE && object_index != NONE)
	{
		antenna_definition *antenna_definition = antenna_definition_get(antenna_definition_index);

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
						bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 167, bitmap_group)->sequences, vertex_definition->sequence_index, bitmap_group_sequence);

						if (sequence->sprites.count)
						{
							bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 171, sequence)->sprites, 0, bitmap_group_sprite);
							bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(antenna_definition->texture.index, sprite->bitmap_index);

							if (bitmap)
							{
								vertex->sprite_scale = vertex_definition->length_to_next / (bitmap->width * (sprite->bounds.x1 - sprite->bounds.x0) - 2.0f * bitmap_group->sprite_spacing - 1.0f);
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

void antenna_render(long object_index, long antenna_index)
{
	antenna_datum *antenna = antenna_get(antenna_index);
	antenna_definition *definition = antenna_definition_get(antenna->definition_index);

	if (!antenna->error)
	{
		match_assert(THIS_FILE, 214, antenna->object_index==object_index);

		if (antenna->updates_since_last_render > ANTENNA_RENDER_CATCH_UP_UPDATE_THRESHOLD)
		{
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
		}

		antenna->updates_since_last_render = 0;
	}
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
