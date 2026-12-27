/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cache/cache_files.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/flag_definitions.h"
#include "objects/widgets/flags.h"
#include "physics/point_physics.h"
#include "rasterizer/rasterizer_profile.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\objects\\widgets\\flags.cpp"

enum
{
	MAXIMUM_FLAG_VERTEX_AREA = 225,
	MAXIMUM_FLAG_CELL_AREA = 196,
	MAXIMUM_FLAG_HEIGHT = 40,
	FLAG_MATERIAL_COUNT = 1,
};

enum
{
	_tesselate_both = 0,
	_tesselate_none,
	_tesselate_top_left,
	_tesselate_bottom_left,
	_tesselate_top_right,
	_tesselate_bottom_right,
};

enum
{
	MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS = 3,
	MAXIMUM_FLAGS_PER_MAP = 2,
};

#define FLAG_RENDER_CATCH_UP_UPDATE_THRESHOLD 5
#define FLAG_RENDER_CATCH_UP_DT 5.0f
#define FLAG_VERTEX_RADIUS 0.02f

/* ---------- macros */

#define flag_get(index) ((flag_datum *)datum_get(flag_data, (index)))
#define flag_try_and_get(index) ((flag_datum *)datum_try_and_get(flag_data, (index)))

/* ---------- types */

struct flag_vertex_datum
{
	real_point3d p;
	real_vector3d v;
};

struct flag_cell_datum
{
	short tesselation;
};

struct flag_datum
{
	short identifier;
	bool error;
	bool initialized;
	bool update_state;
	short updates_since_last_render;
	long object_index;
	long definition_index;
	real_point3d first_attachment;
	flag_vertex_datum vertices[MAXIMUM_FLAG_VERTEX_AREA];
	flag_cell_datum cells[MAXIMUM_FLAG_CELL_AREA];
};

/* ---------- globals */

s_data_array *flag_data;

/* ---------- public code */

flag_vertex_datum *flag_datum_get_vertex(flag_datum *flag, flag_definition *definition, short x, short y)
{
	match_assert(THIS_FILE, 98, flag && definition);
	match_assert(THIS_FILE, 99, x>=0 && x<definition->width);
	match_assert(THIS_FILE, 100, y>=0 && y<definition->height);

	return &flag->vertices[x * definition->height + y];
}

flag_cell_datum *flag_datum_get_cell(flag_datum *flag, flag_definition *definition, short x, short y)
{
	match_assert(THIS_FILE, 111, flag && definition);
	match_assert(THIS_FILE, 112, x>=0 && x<definition->width-1);
	match_assert(THIS_FILE, 113, y>=0 && y<definition->height-1);

	return &flag->cells[x * (definition->height - 1) + y];
}

void flags_initialize(void)
{
	flag_data = game_state_data_new("flag", MAXIMUM_FLAGS_PER_MAP, sizeof(flag_datum));

	if (!flag_data)
	{
		error(_error_immediate, "couldn't allocate flag globals");
	}
}

void flags_initialize_for_new_map(void)
{
	data_make_valid(flag_data);
}

void flags_dispose_from_old_map(void)
{
	data_make_invalid(flag_data);
}

void flags_dispose(void)
{
	if (flag_data)
	{
		flag_data = NULL;
	}
}

long flag_new(long flag_definition_index)
{
	long flag_index = NONE;

	if (flag_definition_index != NONE)
	{
		flag_definition *definition = flag_definition_get(flag_definition_index);

		flag_index = datum_new(flag_data);

		if (flag_index != NONE)
		{
			flag_datum *flag = flag_get(flag_index);
			short x;
			short y;

			if (definition->width * definition->height < MAXIMUM_FLAG_VERTEX_AREA &&
				definition->width < MAXIMUM_FLAG_HEIGHT &&
				definition->shader_blue.index != NONE)
			{
				flag->error = false;
				flag->initialized = false;
				flag->object_index = NONE;
				flag->definition_index = flag_definition_index;
				flag->first_attachment.z = 0.0f;
				flag->first_attachment.y = 0.0f;
				flag->first_attachment.x = 0.0f;

				for (x = 0; x < definition->width; x++)
				{
					for (y = 0; y < definition->height; y++)
					{
						flag_vertex_datum *vertex = flag_datum_get_vertex(flag, definition, x, y);

						vertex->p = *global_origin3d;
						vertex->v = *global_zero_vector3d;

						if (x < definition->width - 1 && y < definition->height - 1)
						{
							flag_cell_datum *cell = flag_datum_get_cell(flag, definition, x, y);

							cell->tesselation = _tesselate_both;
						}
					}
				}

				flag_set_attachment_shape(definition, flag);
				flag_set_trailing_shape(definition, flag);
			}
			else
			{
				flag->error = true;
			}
		}
	}

	return flag_index;
}

void flag_set_attachment_shape(flag_definition *flag_definition, flag_datum *flag)
{
	if (flag_definition->attached_edge_shape)
	{
		short attachment_point_index;
		short y;

		for (attachment_point_index = 0, y = 0;
			attachment_point_index < flag_definition->attachment_points.count && y < flag_definition->height;
			attachment_point_index++)
		{
			flag_attachment_point *attachment_point = TAG_BLOCK_GET_ELEMENT(
				&flag_definition->attachment_points,
				attachment_point_index,
				flag_attachment_point);
			short height = PIN(attachment_point->height_to_next_attachment, 0, flag_definition->height - y) & 0xfffe;
			short half_height = height >> 1;

			flag_tesselate_region(
				flag_definition,
				flag,
				0,
				y,
				half_height,
				_tesselate_top_right);
			flag_tesselate_region(
				flag_definition,
				flag,
				0,
				y + half_height,
				half_height,
				_tesselate_bottom_right);
			y += height;
		}
	}
}

void flag_set_trailing_shape(flag_definition *flag_definition, flag_datum *flag)
{
	if (flag_definition->trailing_edge_shape)
	{
		short size = flag_definition->trailing_edge_shape == _trailing_edge_shape_trapezoid_short_top ||
			flag_definition->trailing_edge_shape == _trailing_edge_shape_trapezoid_short_bottom ?
			flag_definition->height - 1 :
			flag_definition->height >> 1;
		short x = FLOOR(flag_definition->width - size + flag_definition->trailing_edge_offset - 1, 0);

		if (flag_definition->trailing_edge_shape == _trailing_edge_shape_trapezoid_short_top)
		{
			flag_tesselate_region(flag_definition, flag, x, 0, size, _tesselate_bottom_left);
		}
		else if (flag_definition->trailing_edge_shape == _trailing_edge_shape_trapezoid_short_bottom)
		{
			flag_tesselate_region(flag_definition, flag, x, 0, size, _tesselate_top_left);
		}
		else if (flag_definition->trailing_edge_shape == _trailing_edge_shape_concave_triangular)
		{
			flag_tesselate_region(flag_definition, flag, x, 0, size, _tesselate_top_left);
			flag_tesselate_region(flag_definition, flag, x, size, size, _tesselate_bottom_left);
		}
		else if (flag_definition->trailing_edge_shape == _trailing_edge_shape_convex_triangular)
		{
			flag_tesselate_region(flag_definition, flag, x, 0, size, _tesselate_bottom_left);
			flag_tesselate_region(flag_definition, flag, x, size, size, _tesselate_top_left);
		}
	}
}

void flag_tesselate_region(flag_definition *flag_definition, flag_datum *flag, short x, short y, short size, short tesselation)
{
	short flag_x;

	for (flag_x = x; flag_x < x + size; flag_x++)
	{
		short flag_y;

		for (flag_y = y; flag_y < y + size; flag_y++)
		{
			if (flag_x >= 0 && flag_y >= 0 && flag_x < flag_definition->width - 1 && flag_y < flag_definition->height - 1)
			{
				short px = (tesselation == _tesselate_top_right || tesselation == _tesselate_bottom_right) ? flag_x - x : size - (flag_x - x) - 1;
				short py = (tesselation == _tesselate_top_right || tesselation == _tesselate_top_left) ? flag_y - y : size - (flag_y - y) - 1;
				flag_cell_datum *cell = flag_datum_get_cell(flag, flag_definition, flag_x, flag_y);

				if (px == py)
				{
					cell->tesselation = tesselation;
				}
				else if (px > py)
				{
					cell->tesselation = _tesselate_both;
				}
				else
				{
					cell->tesselation = _tesselate_none;
				}
			}
		}
	}
}

void flag_delete(long flag_index)
{
	datum_delete(flag_data, flag_index);
}

void flag_render(long object_index, long flag_index, render_lighting const *lighting, render_animation const *animation)
{
	flag_datum *flag = flag_get(flag_index);
	flag_definition *definition = flag_definition_get(flag->definition_index);

	flag->object_index = object_index;

	if (flag->updates_since_last_render > FLAG_RENDER_CATCH_UP_UPDATE_THRESHOLD || !flag->initialized)
	{
		flag_update(flag, definition, FLAG_RENDER_CATCH_UP_DT);
		flag->initialized = true;
	}

	flag->updates_since_last_render = 0;

	if (!flag->error)
	{
		flag_render_proper(flag, definition, lighting, animation);
	}
}

void flags_update(real dt)
{
	long flag_index;

	for (flag_index = data_next_index(flag_data, NONE);
		flag_index != NONE;
		flag_index = data_next_index(flag_data, flag_index))
	{
		flag_datum *flag = flag_get(flag_index);
		flag_definition *definition = flag_definition_get(flag->definition_index);

		flag->updates_since_last_render++;

		if (flag->object_index != NONE &&
			flag->updates_since_last_render < FLAG_RENDER_CATCH_UP_UPDATE_THRESHOLD &&
			dt != 0.0f)
		{
			flag_update(flag, definition, dt);
		}
	}
}

void flag_update(flag_datum *flag, flag_definition *flag_definition, real time)
{
	short x;
	short new_update_state = !flag->update_state;
	location attachment_location;
	real_point3d attachment_points[MAXIMUM_NUMBER_OF_ATTACHMENT_POINTS];
	real_point3d attachment_force_points[MAXIMUM_FLAG_HEIGHT];
	short attachment_y[MAXIMUM_NUMBER_OF_ATTACHMENT_POINTS];
	short y_attachments[MAXIMUM_FLAG_HEIGHT];
	bool under_water;
	short weather_palette_index;

	flag_update_attachment(
		flag,
		flag_definition,
		&attachment_location,
		attachment_points,
		attachment_force_points,
		attachment_y,
		y_attachments);
	under_water = scenario_location_underwater(
		&attachment_location,
		&attachment_points[flag_definition->attachment_points.count - 1],
		&weather_palette_index);

	if (!flag->error)
	{
		point2d const parent_deltas[MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS] = { { -1, 0 }, { 0, 1 }, { 0, -1 } };
		real parent_distances[MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS];

		{
			short i;

			for (i = 0; i < MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS; i++)
			{
				real_vector2d parent_vector;

				parent_vector.i = parent_deltas[i].x * flag_definition->cell_width_scale;
				parent_vector.j = parent_deltas[i].y * flag_definition->cell_height_scale;
				parent_distances[i] = magnitude2d(&parent_vector);
			}
		}

		for (x = 0; x < flag_definition->width; x++)
		{
			short y;
			short delta = new_update_state ? 1 : -1;

			for (y = new_update_state ? 0 : flag_definition->height - 1;
				new_update_state ? y < flag_definition->height : y > 0;
				y += delta)
			{
				short attachment_index = y_attachments[y];
				flag_vertex_datum *vertex = flag_datum_get_vertex(flag, flag_definition, x, y);
				real_vector3d turbulence;
				real turbulence_magnitude;
				real_point3d new_position;
				location new_location;
				short estimated_position_count = 0;
				real_point3d estimated_positions[MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS];
				unsigned long point_physics_flags = FLAG(_point_physics_ignore_position_bit);

				if (!under_water)
				{
					turbulence_magnitude = flag_definition->wind_noise *
						point_physics_definition_get(flag_definition->physics.index)->air_friction *
						0.02f *
						0.02f;
				}
				else
				{
					turbulence_magnitude = 0.4f *
						flag_definition->wind_noise *
						point_physics_definition_get(flag_definition->physics.index)->water_friction *
						0.02f *
						0.02f;
					SET_FLAG(point_physics_flags, _point_physics_ignore_position_under_water_bit, true);
				}

				_random_direction3d(get_global_local_random_seed_address(), THIS_FILE, 462, &turbulence);
				turbulence.i *= turbulence_magnitude;
				turbulence.j *= turbulence_magnitude;
				turbulence.k *= turbulence_magnitude;
				new_position = vertex->p;
				new_location = attachment_location;
				point_physics_update(
					point_physics_flags,
					point_physics_definition_get(flag_definition->physics.index),
					&new_location,
					weather_palette_index,
					&new_position,
					&vertex->v,
					&turbulence,
					NULL,
					NULL,
					FLAG_VERTEX_RADIUS,
					time);

				if (!x && attachment_index != NONE)
				{
					new_position = attachment_points[attachment_index];
				}
				else
				{
					short i;

					for (i = 0; i < MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS; i++)
					{
						short parent_x = x + parent_deltas[i].x;
						short parent_y = y + parent_deltas[i].y;

						if (parent_x >= 0 &&
							parent_x < flag_definition->width &&
							parent_y >= 0 &&
							parent_y < flag_definition->height)
						{
							flag_vertex_datum *parent_vertex = flag_datum_get_vertex(
								flag,
								flag_definition,
								parent_x,
								parent_y);
							real_vector3d parent;

							parent.i = new_position.x - parent_vertex->p.x;
							parent.j = new_position.y - parent_vertex->p.y;
							parent.k = new_position.z - parent_vertex->p.z;
							normalize3d(&parent);
							estimated_positions[estimated_position_count].x = parent_distances[i] * parent.i + parent_vertex->p.x;
							estimated_positions[estimated_position_count].y = parent_distances[i] * parent.j + parent_vertex->p.y;
							estimated_positions[estimated_position_count].z = parent_distances[i] * parent.k + parent_vertex->p.z;
							estimated_position_count += 1;
						}
					}

					{
						short estimated_position_index;
						real total_weight = 0.0f;

						new_position.z = 0.0f;
						new_position.y = new_position.z;
						new_position.x = new_position.y;

						for (estimated_position_index = 0;
							estimated_position_index < estimated_position_count;
							estimated_position_index++)
						{
							real weight = (x && !estimated_position_index) ? 4.0f : 1.0f;

							new_position.x += weight * estimated_positions[estimated_position_index].x;
							new_position.y += weight * estimated_positions[estimated_position_index].y;
							new_position.z += weight * estimated_positions[estimated_position_index].z;
							total_weight += weight;
						}

						if (!x)
						{
							real weight = 4.0f;

							new_position.x += weight * attachment_force_points[y].x;
							new_position.y += weight * attachment_force_points[y].y;
							new_position.z += weight * attachment_force_points[y].z;
							total_weight += weight;
						}

						total_weight = 1.0f / total_weight;
						new_position.x *= total_weight;
						new_position.y *= total_weight;
						new_position.z *= total_weight;
					}
				}

				vertex->v.i = (new_position.x - vertex->p.x) / time;
				vertex->v.j = (new_position.y - vertex->p.y) / time;
				vertex->v.k = (new_position.z - vertex->p.z) / time;
				vertex->p = new_position;
			}
		}
	}
}

void flag_update_attachment(flag_datum *flag, flag_definition *flag_definition, location *attachment_location, real_point3d *attachment_points, real_point3d *attachment_force_points, short *attachment_y, short *y_attachments)
{
	real const maximum_displacement = 1.0f;
	short attachment_point_index;
	short y;

	for (attachment_point_index = 0; attachment_point_index < flag_definition->attachment_points.count; attachment_point_index++)
	{
		flag_attachment_point *attachment_point = TAG_BLOCK_GET_ELEMENT(
			&flag_definition->attachment_points,
			attachment_point_index,
			flag_attachment_point);
		object_marker marker;

		object_get_markers_by_name(flag->object_index, attachment_point->marker_name, &marker, 1);
		attachment_points[attachment_point_index] = marker.matrix.position;
	}

	scenario_location_from_point(attachment_location, attachment_points);

	if (!flag->error)
	{
		for (y = 0; y < flag_definition->height; y++)
		{
			y_attachments[y] = NONE;
		}

		for (attachment_point_index = 0, y = 0;
			attachment_point_index < flag_definition->attachment_points.count && y < flag_definition->height;
			attachment_point_index++)
		{
			flag_attachment_point *attachment_point = TAG_BLOCK_GET_ELEMENT(
				&flag_definition->attachment_points,
				attachment_point_index,
				flag_attachment_point);
			short attachment_size = PIN(attachment_point->height_to_next_attachment, 0, flag_definition->height - y) & 0xfffe;
			short y0 = y;
			short y1 = y0 + attachment_size;

			attachment_y[attachment_point_index] = y;
			y_attachments[y] = attachment_point_index;

			for (; y <= y1; y++)
			{
				real fraction = ((real)y - (real)y0) / ((real)y1 - (real)y0);
				real one_minus_fraction = 1.0f - fraction;

				attachment_force_points[y].x = one_minus_fraction * attachment_points[attachment_point_index].x +
					fraction * attachment_points[attachment_point_index + 1].x;
				attachment_force_points[y].y = one_minus_fraction * attachment_points[attachment_point_index].y +
					fraction * attachment_points[attachment_point_index + 1].y;
				attachment_force_points[y].z = one_minus_fraction * attachment_points[attachment_point_index].z +
					fraction * attachment_points[attachment_point_index + 1].z;
			}

			y--;
		}

		{
			real_vector3d attachment_displacement;

			attachment_displacement.i = attachment_points[0].x - flag->first_attachment.x;
			attachment_displacement.j = attachment_points[0].y - flag->first_attachment.y;
			attachment_displacement.k = attachment_points[0].z - flag->first_attachment.z;

			if (abs(attachment_displacement.i) > maximum_displacement ||
				abs(attachment_displacement.j) > maximum_displacement ||
				abs(attachment_displacement.k) > maximum_displacement)
			{
				short x;
				short y;

				for (x = 0; x < flag_definition->width; x++)
				{
					for (y = 0; y < flag_definition->height; y++)
					{
						flag_vertex_datum *vertex = flag_datum_get_vertex(flag, flag_definition, x, y);

						vertex->p.x += attachment_displacement.i;
						vertex->p.y += attachment_displacement.j;
						vertex->p.z += attachment_displacement.k;
					}
				}
			}

			flag->first_attachment = attachment_points[0];
		}
	}
}

void flag_render_proper(flag_datum *flag, flag_definition *flag_definition, render_lighting const *lighting, render_animation const *animation)
{
	object_datum *object = object_get(flag->object_index);
	long owner_team_index = object->object.owner_team_index;
	long shader_index = owner_team_index ? flag_definition->shader_blue.index : flag_definition->shader_red.index;

	if (shader_index == NONE)
	{
		shader_index = flag_definition->shader_blue.index;
	}

	rasterizer_profile_lock_begin(_rasterizer_lock_flag);
	rasterizer_profile_lock_end();
}
