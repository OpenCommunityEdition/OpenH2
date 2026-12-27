/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actors.h"
#include "ai/ai_reference_frame.h"
#include "ai/firing_positions.h"
#include "ai/pathfinding_utilities.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cache/cache_files.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collisions.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\actor_dynamic_firing_position.cpp"

enum
{
	k_maximum_dynamic_firing_sets = 15
};

/* ---------- types */

struct dynamic_firing_set_iterator
{
	c_data_iterator<dynamic_firing_set_datum> iterator;
	long index;
};

/* ---------- prototypes */

void dynamic_firing_set_iterator_new(dynamic_firing_set_iterator *iterator);
dynamic_firing_set_datum *dynamic_firing_set_iterator_next(dynamic_firing_set_iterator *iterator);

static long dynamic_firing_set_new_internal(long support_object_index, short type);
static long dynamic_firing_set_new_automatic(long support_object_index);
bool firing_set_update(long firing_set_index);
static long actor_find_support_object(long actor_index);

/* ---------- globals */

s_data_array *dynamic_firing_set_data;

static real const k_forward_cornering_firing_position_offset = 0.15f;
static real const k_sideways_cornering_firing_position_offset = 0.25f;

/* ---------- code */

void dynamic_firing_sets_initialize(void)
{
	dynamic_firing_set_data = data_new(
		"dynamic firing points",
		k_maximum_dynamic_firing_sets,
		sizeof(dynamic_firing_set_datum),
		0,
		THIS_FILE,
		50,
		g_gamestate_allocation);
	match_assert(THIS_FILE, 51, dynamic_firing_set_data);
}

void dynamic_firing_sets_initialize_for_new_map(void)
{
	data_make_valid(dynamic_firing_set_data);
}

void dynamic_firing_sets_dispose_from_old_map(void)
{
	data_make_invalid(dynamic_firing_set_data);
}

long dynamic_firing_set_new_cover_markers(long support_object_index)
{
	object_datum const *object = object_get(support_object_index);
	match_assert(THIS_FILE, 121, object);
	struct object_definition const *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 123, object_definition);
	long firing_set_index = NONE;

	if (object_definition->object.ai_properties.count > 0)
	{
		object_ai_properties const *ai_properties = TAG_BLOCK_GET_ELEMENT(&object_definition->object.ai_properties, 0, object_ai_properties);

		if (TEST_BIT(match_assert_return(THIS_FILE, 131, ai_properties)->flags, _object_ai_properties_dynamic_cover_bit))
		{
			firing_set_index = dynamic_firing_set_new_internal(support_object_index, _dynamic_set_cover_markers);

			if (firing_set_index != NONE)
			{
				dynamic_firing_set_datum *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum);

				firing_set->position_count = k_maximum_dynamic_firing_positions;
			}
		}
	}

	return firing_set_index;
}

static long dynamic_firing_set_new_internal(long support_object_index, short type)
{
	long firing_set_index = NONE;
	long sector_index = NONE;
	ai_point3d position;

	object_get_pathfinding_location(support_object_index, &sector_index, &position);

	if (sector_index != NONE)
	{
		firing_set_index = datum_new(dynamic_firing_set_data);

		if (firing_set_index != NONE)
		{
			dynamic_firing_set_datum *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum);
			real_vector3d forward;
			real_vector3d up;

			firing_set->type = type;
			firing_set->support_object_index = support_object_index;
			firing_set->position_count = 0;
			firing_set->num_members = 0;
			firing_set->initialized.clear();

			object_get_orientation(support_object_index, &forward, &up);

			firing_set->position = position;
			firing_set->sector_index = sector_index;
			firing_set->up = up;
			firing_set->forward = forward;
			firing_set->state_valid = true;
			firing_set->last_update_time = game_time_get();
		}
	}

	return firing_set_index;
}

bool dynamic_firing_point_initialize(
	long firing_set_index,
	short position_index,
	short type,
	ai_point3d *position,
	long sector_index,
	real_vector3d *forward)
{
	dynamic_firing_set_datum *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum);
	bool result = false;

	if (position_index >= 0 && position_index < k_maximum_dynamic_firing_positions)
	{
		if (!firing_set->initialized.test(position_index))
		{
			firing_position_definition *firing_position = &firing_set->firing_positions[position_index];
			real_point3d world_point;

			ai_point_get_position(position, &world_point);
			point_from_line3d(&world_point, global_up3d, 0.05f, &world_point);

			long leaf_index = bsp3d_test_point((bsp3d const *)global_collision_bsp_get(), 0, &world_point);

			if (leaf_index != NONE)
			{
				firing_position->cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 284, global_structure_bsp_get())->leaves, leaf_index, structure_leaf const)->cluster_index;

				if (firing_position->cluster_index != NONE)
				{
					firing_set->initialized.set(position_index, true);
					firing_position->sector_index = sector_index;
					firing_position->position = *position;
					firing_position->flags = 0;
					firing_position->area_index = NONE;

					if (forward != NULL)
					{
						euler_angles2d_from_vector3d(&firing_position->normal, forward);
					}
					else
					{
						firing_position->normal.yaw = 0.0f;
						firing_position->normal.pitch = 0.0f;
					}

					SET_FLAG(firing_position->flags, _firing_position_ground_bit, true);

					switch (type)
					{
					case _action_corner_left:
					case _action_corner_right:
					case _action_bunker:
						SET_FLAG(firing_position->flags, _firing_position_wall_lean_bit, true);
						SET_FLAG(firing_position->flags, _firing_position_dynamic_cover_bit, true);
						break;
					}

					firing_set->firing_position_types[position_index] = type;
					result = true;
				}
			}
		}
		else
		{
			result = true;
		}
	}

	return result;
}

long dynamic_firing_set_find(long object_index, short type)
{
	long result = NONE;
	dynamic_firing_set_iterator iterator;
	dynamic_firing_set_datum const *firing_set;

	dynamic_firing_set_iterator_new(&iterator);

	while ((firing_set = dynamic_firing_set_iterator_next(&iterator)) != NULL)
	{
		if (firing_set->support_object_index == object_index && firing_set->type == type)
		{
			result = iterator.index;
			break;
		}
	}

	return result;
}

void dynamic_firing_set_attach(long actor_index, long firing_set_index)
{
	dynamic_firing_set_datum *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum);
	actor_datum *actor = actor_get(actor_index);

	if (actor->firing_positions.dynamic_firing_set_index != firing_set_index)
	{
		actor->firing_positions.dynamic_firing_set_index = firing_set_index;
		firing_set->num_members++;
	}
}

void dynamic_firing_set_handle_detach(long firing_set_index)
{
	dynamic_firing_set_datum *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum);

	firing_set->num_members--;

	if (firing_set->num_members == 0)
	{
		datum_delete(dynamic_firing_set_data, firing_set_index);
	}
}

void dynamic_firing_set_discard(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long firing_set_index = actor->firing_positions.dynamic_firing_set_index;

	actor_flush_position_indices(actor_index, true);
	actor->firing_positions.dynamic_firing_set_index = NONE;
	dynamic_firing_set_handle_detach(firing_set_index);
}

bool firing_set_update(long firing_set_index)
{
	dynamic_firing_set_datum *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum);
	bool result = true;

	if (game_time_get() > firing_set->last_update_time)
	{
		firing_set->state_valid = false;

		if (firing_set->support_object_index != NONE)
		{
			real_vector3d forward;
			real_vector3d up;

			object_get_orientation(firing_set->support_object_index, &forward, &up);

			if (firing_set->type == _dynamic_set_cover_markers)
			{
				real dot_up_threshold = 0.9f;
				real dot_forward_threshold = 0.99f;

				if (dot_product3d(&up, &firing_set->up) < dot_up_threshold)
				{
					result = false;
				}
				else if (dot_product3d(&forward, &firing_set->forward) < dot_forward_threshold)
				{
					result = false;
				}
			}

			if (result)
			{
				real distance_threshold_sq = firing_set->type == _dynamic_set_cover_markers ? 0.05f * 0.05f : 0.2f * 0.2f;
				long sector_index;
				ai_point3d position;

				object_get_pathfinding_location(firing_set->support_object_index, &sector_index, &position);

				if (sector_index != NONE)
				{
					if (ai_distance_squared3d(&position, &firing_set->position) <= distance_threshold_sq)
					{
						firing_set->state_valid = true;
						result = true;
					}
					else
					{
						result = false;
					}
				}
				else
				{
					result = false;
				}
			}
		}
		else
		{
			result = false;
		}

		firing_set->last_update_time = game_time_get();
	}
	else
	{
		result = firing_set->state_valid;
	}

	return result;
}

void actor_dynamic_firing_positions_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->firing_positions.dynamic_firing_set_support_object_index != NONE)
	{
		if (actor->input.root_vehicle_index != NONE)
		{
			actor_dynamic_firing_set_support_object(actor_index, NONE);
		}
		else
		{
			bool currently_attached = actor->firing_positions.dynamic_firing_set_index != NONE;
			bool object_accessible = support_object_accessible(
				actor_index,
				actor->firing_positions.dynamic_firing_set_support_object_index,
				currently_attached,
				false);

			if (object_accessible)
			{
				actor->firing_positions.dynamic_firing_set_support_object_inaccessible_ticks = 0;

				if (actor->firing_positions.dynamic_firing_set_index == NONE)
				{
					long set_index = dynamic_firing_set_find(
						actor->firing_positions.dynamic_firing_set_support_object_index,
						_dynamic_set_automatic);

					if (set_index != NONE)
					{
						dynamic_firing_set_attach(actor_index, set_index);
					}
					else
					{
						set_index = dynamic_firing_set_new_automatic(actor->firing_positions.dynamic_firing_set_support_object_index);

						if (set_index != NONE)
						{
							dynamic_firing_set_attach(actor_index, set_index);
						}
					}

					if (set_index != NONE)
					{
						actor->meta.squad_adoption_timeout += game_seconds_integer_to_ticks(8);
					}
					else
					{
						object_accessible = false;
					}
				}
				else
				{
					object_accessible = firing_set_update(actor->firing_positions.dynamic_firing_set_index);
				}
			}

			if (!object_accessible)
			{
				if (actor->firing_positions.dynamic_firing_set_index != NONE)
				{
					dynamic_firing_set_discard(actor_index);
				}

				match_assert(THIS_FILE, 541, actor->firing_positions.dynamic_firing_set_index == NONE);

				actor->firing_positions.dynamic_firing_set_support_object_inaccessible_ticks++;

				if (game_ticks_to_seconds((real)actor->firing_positions.dynamic_firing_set_support_object_inaccessible_ticks) > 5.0f)
				{
					long new_support_object_index = actor_find_support_object(actor_index);

					actor_dynamic_firing_set_support_object(actor_index, new_support_object_index);

					if (new_support_object_index == NONE)
					{
						actor->meta.squad_adoption_timeout = 0;
					}
				}
			}
		}
	}
}

static long dynamic_firing_set_new_automatic(long support_object_index)
{
	long firing_set_index = dynamic_firing_set_new_internal(support_object_index, _dynamic_set_automatic);

	if (firing_set_index != NONE)
	{
		dynamic_firing_set_datum *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum);
		object_datum const *support_object = object_get(support_object_index);
		real radius = support_object->object.bounding_sphere_radius;
		long current_sector_index = firing_set->sector_index;
		real_vector3d dir;
		real angular_step = (2.0f * _pi) / 8.0f;

		for (short ring_index = 0; ring_index < 2; ring_index++)
		{
			for (short fp_index = 0; fp_index < 8; fp_index++)
			{
				real length = (real)(radius * 1.2 + ring_index * radius);
				real angle_offset = ring_index * angular_step / 2.0f;

				dir = *global_forward3d;

				rotate_vector_about_axis(
					&dir,
					global_up3d,
					sine(angular_step * fp_index + angle_offset),
					cosine(angular_step * fp_index + angle_offset));

				path_collision_result result;
				bool collided = pathfinding_test_ray2d(
					global_pathfinding_data_get(),
					&firing_set->position.point,
					current_sector_index,
					NONE,
					&dir,
					length,
					&result);

				if (!collided && !result.collision)
				{
					collision_result collision_result;
					real_point3d position;
					firing_position_definition *fp = &firing_set->firing_positions[firing_set->position_count];

					point_from_line3d(&firing_set->position.point, &dir, result.t, &position);
					point_from_line3d(&position, global_up3d, 0.5f, &position);

					real_point3d world_temp_position;

					if (!ai_reference_frame_transform_point(firing_set->position.reference_frame, &position, &world_temp_position))
					{
						world_temp_position = position;
					}

					fp->sector_index = sector_index_from_point(
						global_pathfinding_data_get(),
						&world_temp_position,
						global_up3d,
						&fp->position,
						collision_result);

					point_from_line3d(&collision_result.point, global_up3d, 0.1f, &position);

					long leaf_index = bsp3d_test_point((bsp3d const *)global_collision_bsp_get(), 0, &position);

					if (leaf_index != NONE)
					{
						fp->cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 224, global_structure_bsp_get())->leaves, leaf_index, structure_leaf const)->cluster_index;
					}

					if (fp->cluster_index != NONE)
					{
						fp->area_index = NONE;
						SET_FLAG(fp->flags, _firing_position_ground_bit, true);
						fp->normal.yaw = 0.0f;
						fp->normal.pitch = 0.5f * _pi;
						match_assert(THIS_FILE, 237, firing_set->position_count >= 0 && firing_set->position_count < _countof(firing_set->firing_position_types));
						firing_set->firing_position_types[firing_set->position_count] = _action_corner_none;
						firing_set->initialized.set(firing_set->position_count, true);
						firing_set->position_count++;

						if (firing_set->position_count == k_maximum_dynamic_firing_positions)
						{
							break;
						}
					}
				}
			}
		}
	}

	return firing_set_index;
}

static long actor_find_support_object(long actor_index)
{
	return NONE;
}

void actor_dynamic_firing_set_support_object(long actor_index, long object_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->firing_positions.dynamic_firing_set_support_object_index != object_index)
	{
		if (actor->firing_positions.dynamic_firing_set_index != NONE)
		{
			dynamic_firing_set_discard(actor_index);
		}

		actor->firing_positions.dynamic_firing_set_support_object_index = object_index;
		actor->firing_positions.dynamic_firing_set_support_object_inaccessible_ticks = 0;
	}
}

bool support_object_accessible(long actor_index, long object_index, bool currently_attached, bool check_pathfinding)
{
	bool result = false;
	actor_datum const *actor = actor_get(actor_index);

	if (object_index != NONE)
	{
		long support_object_index = object_get_ultimate_parent(object_index);
		object_datum const *support_object = object_get(support_object_index);
		real speed = magnitude3d(&support_object->object.translational_velocity);

		if (currently_attached || speed < 0.1f)
		{
			real_point3d origin = support_object->object.bounding_sphere_center;

			if (distance3d(&origin, &actor->input.position.body_position) < 15.0f)
			{
				result = true;
			}
		}
	}

	return result;
}

firing_position_definition *dynamic_firing_position_ref_get_definition(firing_position_ref ref)
{
	firing_position_definition *result = NULL;
	long position_index = ref.firing_position_index;

	match_assert(THIS_FILE, 677, FIRING_POSITION_REF_DYNAMIC(ref));

	dynamic_firing_set_datum *firing_set = DATUM_GET_ABSOLUTE(dynamic_firing_set_data, FIRING_POSITION_REF_SET_INDEX(ref), dynamic_firing_set_datum);

	if (position_index >= 0
		&& position_index < firing_set->position_count
		&& firing_set->initialized.test(position_index))
	{
		result = &firing_set->firing_positions[position_index];
	}

	return result;
}

short object_get_dynamic_cover_points(long support_object_index, object_marker *markers, short *types, short max_points)
{
	short count = 0;

	count = object_get_markers_by_string_id(support_object_index, _string_id_hint_corner_left, markers, max_points);

	if (types != NULL)
	{
		for (short index = 0; index < count; index++)
		{
			types[index] = _action_corner_right;
		}
	}

	if (count < max_points)
	{
		short delta = object_get_markers_by_string_id(
			support_object_index,
			_string_id_hint_corner_right,
			&markers[count],
			max_points - count);

		if (types != NULL)
		{
			for (short index = count; index < count + delta; index++)
			{
				types[index] = _action_corner_left;
			}
		}

		count += delta;
	}

	if (count < max_points)
	{
		short delta = object_get_markers_by_string_id(
			support_object_index,
			_string_id_hint_bunker,
			&markers[count],
			max_points - count);

		if (types != NULL)
		{
			for (short index = count; index < count + delta; index++)
			{
				types[index] = _action_bunker;
			}
		}

		count += delta;
	}

	return count;
}

bool dynamic_firing_position_find_test_point(
	long actor_index,
	long firing_set_index,
	short position_index,
	short type,
	object_marker *marker,
	real_point3d *position_out,
	ai_point3d *ai_position_out,
	long *sector_out)
{
	bool result = false;
	dynamic_firing_set_datum const *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum const);

	if (firing_set->type == _dynamic_set_cover_markers)
	{
		real_vector3d left = marker->matrix.left;
		real_point3d position;

		left.k = 0.0f;

		if (normalize3d(&left) > 0.0f)
		{
			switch (type)
			{
			case _action_corner_left:
				point_from_line3d(&marker->matrix.position, &left, k_sideways_cornering_firing_position_offset, &position);
				break;

			case _action_corner_right:
				point_from_line3d(&marker->matrix.position, &left, -k_sideways_cornering_firing_position_offset, &position);
				break;

			case _action_bunker:
				position = marker->matrix.position;
				break;

			default:
				type = NONE;
				break;
			}

			if (type != NONE)
			{
				real_vector3d alignment = marker->matrix.up;

				alignment.k = 0.0f;
				point_from_line3d(&position, &alignment, k_forward_cornering_firing_position_offset, &position);

				if (ai_point_from_world_position(firing_set->position.reference_frame, &position, ai_position_out)
					&& sector_index_from_point_and_sector(&firing_set->position.point, firing_set->sector_index, &ai_position_out->point, sector_out))
				{
					if (position_out != NULL)
					{
						*position_out = position;
					}

					result = true;
				}
			}
		}
	}

	return result;
}

void dynamic_firing_set_handle_deleted_object(long deleted_object_index)
{
	dynamic_firing_set_iterator iterator;
	dynamic_firing_set_datum *firing_set;

	dynamic_firing_set_iterator_new(&iterator);

	while ((firing_set = dynamic_firing_set_iterator_next(&iterator)) != NULL)
	{
		if (firing_set->support_object_index == deleted_object_index)
		{
			firing_set->support_object_index = NONE;
		}
	}
}

void dynamic_firing_set_iterator_new(dynamic_firing_set_iterator *iterator)
{
	iterator->iterator.begin(dynamic_firing_set_data);
}

dynamic_firing_set_datum *dynamic_firing_set_iterator_next(dynamic_firing_set_iterator *iterator)
{
	dynamic_firing_set_datum *firing_set = NULL;

	if (iterator->iterator.next())
	{
		firing_set = iterator->iterator.get_datum();
	}

	iterator->index = iterator->iterator.get_index();

	return firing_set;
}
