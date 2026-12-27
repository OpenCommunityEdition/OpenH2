#include "mcc/vista.h"

/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/character_definitions.h"
#include "ai/path.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "ai/sector_geometry.h"
#include "ai/zone.h"
#include "game/game_globals.h"
#include "items/projectiles.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_models.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_animation.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_hint_definitions.cpp"

enum
{
	_user_hint_well_point_jump = 0,
	_user_hint_well_point_climb,
	_user_hint_well_point_hoist,
	k_user_hint_well_point_type_count
};

enum
{
	k_max_object_hint_markers = 32
};

/* ---------- prototypes */

bool ai_hint_get_hoist_height(short height_index, real *min, real *max);
bool ai_hint_get_vault_height(short height_index, real *min, real *max);
bool ai_hint_find_closest_point(object_marker *marker, real_point3d const *point, real radius, real_point3d *result);
static bool ai_hint_find_root_entry_matrix(long unit_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_matrix4x3 *world_root_matrix);
static void render_hoist_hints(long object_index, dword flags, bool active_only);
static void render_vault_hints(long object_index, dword flags, bool active_only);
void render_mount_hints(long object_index, dword flags, bool active_only);

/* ---------- tag definitions */

/* ---------- globals */

char const *g_jump_height_names[k_jump_height_count] =
{
	"down",
	"step",
	"crouch",
	"stand",
	"storey",
	"tower"
};

char const *g_hoist_height_names[k_jump_height_count] =
{
	"step",
	"crouch",
	"stand",
	NULL,
	NULL,
	NULL
};

/* ---------- code */

bool ai_hint_test_jump(real_point3d *point0, real_point3d *point1, real_point3d *point2, real_point3d *point3, short jump_height);

real ai_hint_get_jump_velocity(short height_index);

real ai_hint_get_max_jump_down_height(short height_index);

bool ai_hint_get_hoist_height(short height_index, real *min, real *max);

bool ai_hint_hoist_range_valid(real_point3d const *source, real_point3d const *target, special_movement const *movement);

bool ai_hint_get_vault_height(short height_index, real *min, real *max);

bool ai_hint_vault_range_valid(real_point3d const *source, real_point3d const *target, special_movement const *movement);

bool user_hint_get_maneuver_point(long actor_index, path_state *state, pathfinding_data const *pf_data, long hint_index, ai_point3d const *origin, long sector_index, ai_point3d *entry_point_reference, long *entry_sector_reference, ai_point3d *exit_point_reference, long *exit_sector_reference);

bool ai_hint_marker_valid(object_marker *marker)
{
	bool result = false;
	if (dot_product3d(&marker->matrix.forward, global_up3d) > 0.95f)
	{
		result = true;
	}
	return result;
}

short ai_hint_get_vault_markers(long object_index, object_marker *markers, short max_vault_hints, short movement_flags)
{
	short current_index = 0;
	if (TEST_BIT(movement_flags, _movement_hint_vault_step_bit))
	{
		current_index = object_get_markers_by_string_id(object_index, _string_id_hint_vault_step, &markers[current_index], max_vault_hints - current_index);
	}
	if (current_index < max_vault_hints && TEST_BIT(movement_flags, _movement_hint_vault_crouch_bit))
	{
		current_index += object_get_markers_by_string_id(object_index, _string_id_hint_vault_crouch, &markers[current_index], max_vault_hints - current_index);
	}
	return current_index;
}

bool ai_hint_find_vault_marker(long actor_index, long object_index, real radius, object_marker *marker_ref, real_point3d *point_ref);

short ai_hint_get_mount_markers(long object_index, object_marker *markers, short max_mount_hints, short movement_flags)
{
	short current_index = 0;
	if (TEST_BIT(movement_flags, _movement_hint_mount_step_bit))
	{
		current_index = object_get_markers_by_string_id(object_index, _string_id_hint_mount_step, &markers[current_index], max_mount_hints - current_index);
	}
	if (current_index < max_mount_hints)
	{
		if (TEST_BIT(movement_flags, _movement_hint_mount_crouch_bit))
		{
			current_index += object_get_markers_by_string_id(object_index, _string_id_hint_mount_crouch, &markers[current_index], max_mount_hints - current_index);
		}
		if (current_index < max_mount_hints && TEST_BIT(movement_flags, _movement_hint_mount_stand_bit))
		{
			current_index += object_get_markers_by_string_id(object_index, _string_id_hint_mount_stand, &markers[current_index], max_mount_hints - current_index);
		}
	}
	return current_index;
}

bool ai_hint_find_mount_marker(long actor_index, long object_index, real radius, object_marker *marker_ref, real_point3d *point_ref)
{
	bool result = false;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	match_assert(THIS_FILE, 2742, marker_ref);
	if (movement_properties)
	{
		short num_markers = 0;
		real best_distance_sq = k_real_max;
		short best_marker_index = NONE;
		object_marker markers[k_max_object_hint_markers];
		num_markers = ai_hint_get_mount_markers(object_index, markers, NUMBEROF(markers), movement_properties->movement_hint_flags);
		for (short marker_index = 0; marker_index < num_markers; marker_index++)
		{
			if (ai_hint_marker_valid(&markers[marker_index]))
			{
				real temp_distance_sq = distance_squared3d(&markers[marker_index].matrix.position, &actor->input.position.body_position);
				if (temp_distance_sq < best_distance_sq)
				{
					best_distance_sq = temp_distance_sq;
					best_marker_index = marker_index;
				}
			}
		}
		if (best_marker_index != NONE)
		{
			*marker_ref = markers[best_marker_index];
			if (point_ref)
			{
				if (!ai_hint_find_closest_point(marker_ref, &actor->input.position.body_position, radius, point_ref))
				{
					*point_ref = marker_ref->matrix.position;
				}
			}
			result = true;
		}
	}
	return result;
}

short ai_hint_get_hoist_markers(long object_index, object_marker *markers, short max_hoist_hints, short movement_flags)
{
	short current_index = 0;
	if (TEST_BIT(movement_flags, _movement_hint_hoist_crouch_bit))
	{
		current_index += object_get_markers_by_string_id(object_index, _string_id_hint_hoist_crouch, &markers[current_index], max_hoist_hints - current_index);
	}
	if (current_index < max_hoist_hints && TEST_BIT(movement_flags, _movement_hint_hoist_stand_bit))
	{
		current_index += object_get_markers_by_string_id(object_index, _string_id_hint_hoist_stand, &markers[current_index], max_hoist_hints - current_index);
	}
	return current_index;
}

bool ai_hint_find_hoist_marker(long actor_index, long object_index, real radius, object_marker *marker_ref, real_point3d *point_ref);

bool ai_hint_find_closest_point(object_marker *marker, real_point3d const *point, real radius, real_point3d *result)
{
	if (marker->radius > 0.0f)
	{
		real_vector3d v;
		vector_from_points3d(&marker->matrix.position, point, &v);
		real t = dot_product3d(&v, &marker->matrix.up);
		t = CLAMP(t, 0.0f, marker->radius);
		if (marker->radius > 2.0f * radius)
		{
			t = CLAMP(t, radius, marker->radius - radius);
		}
		else
		{
			t = CLAMP(t, 0.0f, marker->radius);
		}
		point_from_line3d(&marker->matrix.position, &marker->matrix.up, t, result);
	}
	else
	{
		*result = marker->matrix.position;
	}
	return true;
}

static bool ai_hint_find_root_entry_matrix(long unit_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_matrix4x3 *world_root_matrix)
{
	bool result = false;
	real_matrix4x3 root_animation_matrix;
	if (unit_animation_build_root_matrix_by_seat_and_state(unit_index, mode_name, state_name, false, 3, &root_animation_matrix))
	{
		real_matrix4x3 anchor_matrix;
		matrix4x3_from_point_and_vectors(&anchor_matrix, anchor_point, anchor_alignment, global_up3d);
		matrix4x3_multiply(&anchor_matrix, &root_animation_matrix, world_root_matrix);
		result = true;
	}
	return result;
}

bool ai_hint_find_pill_entry_point(long actor_index, string_id mode_name, string_id state_name, string_id exiting_mode_name, string_id exiting_state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_point3d *point_ref, ai_point3d *ai_point_ref, real_vector3d *alignment_ref, long *sector_ref)
{
	bool result = false;
	real_matrix4x3 world_root_matrix;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	if (ai_hint_find_root_entry_matrix(actor->meta.unit_index, mode_name, state_name, anchor_point, anchor_alignment, &world_root_matrix))
	{
		real_matrix4x3 pose_matrix;
		if (unit_animation_build_root_matrix_by_seat_and_state(actor->meta.unit_index, exiting_mode_name, exiting_state_name, false, 3, &pose_matrix))
		{
			real_matrix4x3 inverse_pose_matrix;
			real_matrix4x3 result_matrix;
			matrix4x3_inverse(&pose_matrix, &inverse_pose_matrix);
			matrix4x3_multiply(&world_root_matrix, &inverse_pose_matrix, &result_matrix);
			if (point_ref)
			{
				*point_ref = result_matrix.position;
			}
			if (alignment_ref)
			{
				*alignment_ref = result_matrix.forward;
			}
			if (ai_point_ref || sector_ref)
			{
				long sector = sector_index_from_point(global_pathfinding_data_get(), &result_matrix.position, ai_point_ref);
				if (sector_ref)
				{
					*sector_ref = sector;
				}
			}
			result = true;
		}
	}
	return result;
}

bool ai_hint_find_root_entry_point(long actor_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_point3d *point_ref, ai_point3d *ai_point_ref, real_vector3d *alignment_ref, long *sector_ref)
{
	bool result = false;
	if (actor_index != NONE)
	{
		real_matrix4x3 world_matrix;
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		if (ai_hint_find_root_entry_matrix(actor->meta.unit_index, mode_name, state_name, anchor_point, anchor_alignment, &world_matrix))
		{
			if (point_ref)
			{
				*point_ref = world_matrix.position;
			}
			if (alignment_ref)
			{
				*alignment_ref = world_matrix.forward;
			}
			if (ai_point_ref || sector_ref)
			{
				long sector = sector_index_from_point(global_pathfinding_data_get(), &world_matrix.position, ai_point_ref);
				if (sector_ref)
				{
					*sector_ref = sector;
				}
			}
			result = true;
		}
	}
	else
	{
		if (point_ref)
		{
			*point_ref = *anchor_point;
		}
		if (alignment_ref)
		{
			*alignment_ref = *anchor_alignment;
		}
		if (sector_ref || ai_point_ref)
		{
			long sector = sector_index_from_point(global_pathfinding_data_get(), anchor_point, ai_point_ref);
			if (sector_ref)
			{
				*sector_ref = sector;
			}
		}
		result = true;
	}
	return result;
}

void render_arrow(real_point3d *point, real_vector3d *vector, real length, real_argb_color const *color)
{
	real_point3d center;
	for (short c = 1; c < 4; c++)
	{
		point_from_line3d(point, vector, length - (c * length) / 20.0f, &center);
		render_debug_sphere(true, &center, c * length / 40.0f, color);
	}
	render_debug_vector(true, point, vector, length, color);
}

void render_arrow(real_point3d *point0, real_point3d *point1, real_argb_color const *color)
{
	real_vector3d vector;
	vector_from_points3d(point0, point1, &vector);
	real length = normalize3d(&vector);
	render_arrow(point0, &vector, length, color);
}

void user_hint_render_point(user_hint_point *point)
{
	real_point3d world_point;
	ai_point_get_position(&point->point, &world_point);
	render_debug_sphere(true, &world_point, 0.06f, global_real_argb_blue);
	render_debug_string_at_point(&world_point, "point", global_real_argb_blue);
}

void user_hint_render_ray(user_hint_ray *ray)
{
	real_point3d world_point;
	ai_point_get_position(&ray->point, &world_point);
	render_debug_sphere(true, &world_point, 0.06f, global_real_argb_blue);
	render_arrow(&world_point, &ray->vector, 1.0f, global_real_argb_blue);
	render_debug_string_at_point(&world_point, "ray", global_real_argb_blue);
}

void user_hint_render_line_segment(user_hint_line_segment *line_segment)
{
	real_point3d world_point0;
	real_point3d world_point1;
	ai_point_get_position(&line_segment->point0, &world_point0);
	ai_point_get_position(&line_segment->point1, &world_point1);
	render_debug_sphere(true, &world_point0, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &world_point1, 0.06f, global_real_argb_blue);
	render_debug_line(true, &world_point0, &world_point1, global_real_argb_yellow);
	{
		real_point3d guide_point;
		if (world_point0.z < world_point1.z)
		{
			guide_point = world_point0;
			guide_point.z = world_point1.z;
			render_debug_line(true, &world_point0, &guide_point, global_real_argb_white);
		}
		else
		{
			guide_point = world_point1;
			guide_point.z = world_point0.z;
			render_debug_line(true, &world_point1, &guide_point, global_real_argb_white);
		}
	}
}

void user_hint_render_parallelogram(user_hint_parallelogram *parallelogram)
{
	real_point3d wp0;
	real_point3d wp1;
	real_point3d wp2;
	real_point3d wp3;
	real_point3d mean;
	ai_point_get_position(&parallelogram->point0, &wp0);
	ai_point_get_position(&parallelogram->point1, &wp1);
	ai_point_get_position(&parallelogram->point2, &wp2);
	ai_point_get_position(&parallelogram->point3, &wp3);
	render_debug_sphere(true, &wp0, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &wp1, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &wp2, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &wp3, 0.06f, global_real_argb_blue);
	render_debug_line(true, &wp0, &wp1, global_real_argb_blue);
	render_debug_line(true, &wp2, &wp3, global_real_argb_blue);
	render_arrow(&wp0, &wp2, global_real_argb_yellow);
	render_arrow(&wp1, &wp3, global_real_argb_yellow);
	add_vectors3d((real_vector3d const *)&wp0, (real_vector3d const *)&wp1, (real_vector3d *)&mean);
	add_vectors3d((real_vector3d const *)&mean, (real_vector3d const *)&wp2, (real_vector3d *)&mean);
	add_vectors3d((real_vector3d const *)&mean, (real_vector3d const *)&wp3, (real_vector3d *)&mean);
	scale_vector3d((real_vector3d const *)&mean, 0.25f, (real_vector3d *)&mean);
	render_debug_string_at_point(&mean, "parallelogram", global_real_argb_blue);
}

void user_hint_render_polygon(user_hint_polygon *polygon);

void render_well_hint(user_hint_well *well);

void render_well_hints(pathfinding_data *pf_data);

void render_flight_hint(user_flight_hint *flight_hint)
{
	for (short point_index = 0; point_index < flight_hint->points.count; point_index++)
	{
		real_point3d *flight_point0 = &TAG_BLOCK_GET_ELEMENT(&flight_hint->points, point_index, user_hint_flight_point)->point;
		if (point_index < flight_hint->points.count - 1)
		{
			real_point3d *flight_point1 = &TAG_BLOCK_GET_ELEMENT(&flight_hint->points, point_index + 1, user_hint_flight_point)->point;
			render_debug_line(true, flight_point0, flight_point1, global_real_argb_yellow);
		}
		render_debug_point(true, flight_point0, 0.1f, global_real_argb_yellow);
	}
}

void render_flight_hints(void);

void ai_render_user_hints(void);

void render_jump_hint(pathfinding_data *pf_data, long hint_index);

void render_climb_hint(pathfinding_data *pf_data, long hint_index);

void render_hoist_hint(pathfinding_data *pf_data, long hint_index);

void ai_render_hints(void);

static void render_hoist_hints(long object_index, dword flags, bool active_only)
{
	object_marker markers[k_max_object_hint_markers];
	short num_hoists = ai_hint_get_hoist_markers(object_index, markers, NUMBEROF(markers), (short)flags);
	for (short hoist_index = 0; hoist_index < num_hoists; hoist_index++)
	{
		object_marker *current = &markers[hoist_index];
		if (!active_only || ai_hint_marker_valid(current))
		{
			real_point3d point;
			point_from_line3d(&current->matrix.position, &current->matrix.forward, 0.01f, &point);
			render_debug_vector(true, &point, &current->matrix.forward, 0.2f, global_real_argb_red);
			render_debug_vector(true, &point, &current->matrix.up, current->radius, global_real_argb_blue);
			point_from_line3d(&point, &current->matrix.up, (current->radius / 2.0f), &point);
			render_debug_string_at_point(&point, "H", global_real_argb_blue);
		}
	}
}

static void render_vault_hints(long object_index, dword flags, bool active_only)
{
	object_marker markers[k_max_object_hint_markers];
	short num_vaults = ai_hint_get_vault_markers(object_index, markers, NUMBEROF(markers), (short)flags);
	for (short vault_index = 0; vault_index < num_vaults; vault_index++)
	{
		object_marker *current = &markers[vault_index];
		if (!active_only || ai_hint_marker_valid(current))
		{
			real_point3d point;
			point_from_line3d(&current->matrix.position, &current->matrix.forward, 0.01f, &point);
			render_debug_vector(true, &point, &current->matrix.forward, 0.2f, global_real_argb_red);
			render_debug_vector(true, &point, &current->matrix.up, current->radius, global_real_argb_green);
			point_from_line3d(&point, &current->matrix.up, (current->radius / 2.0f), &point);
			render_debug_string_at_point(&point, "V", global_real_argb_green);
		}
	}
}

void render_mount_hints(long object_index, dword flags, bool active_only)
{
	object_marker markers[k_max_object_hint_markers];
	short num_mounts = ai_hint_get_mount_markers(object_index, markers, NUMBEROF(markers), (short)flags);
	for (short mount_index = 0; mount_index < num_mounts; mount_index++)
	{
		object_marker *current = &markers[mount_index];
		if (!active_only || ai_hint_marker_valid(current))
		{
			real_point3d point;
			point_from_line3d(&current->matrix.position, &current->matrix.forward, 0.01f, &point);
			render_debug_vector(true, &point, &current->matrix.forward, 0.2f, global_real_argb_red);
			render_debug_vector(true, &point, &current->matrix.up, current->radius, global_real_argb_orange);
			point_from_line3d(&point, &current->matrix.up, (current->radius / 2.0f), &point);
			render_debug_string_at_point(&point, "M", global_real_argb_orange);
		}
	}
}

void ai_render_object_hints(bool active_only)
{
	s_object_iterator iterator;
	dword flags = UNSIGNED_SHORT_MAX;
	object_iterator_begin(&iterator, _object_mask_unit | _object_mask_crate, 0);
	while (object_datum *object = object_iterator_next(&iterator))
	{
		render_hoist_hints(iterator.index, flags, active_only);
		render_vault_hints(iterator.index, flags, active_only);
		render_mount_hints(iterator.index, flags, active_only);
	}
}

void ai_render_object_properties(void);

void debug_hints_movement(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
	if (actor_debug->dynamic_hint_valid)
	{
		if (actor_debug->smash)
		{
			object_datum *object = (object_datum *)object_try_and_get_and_verify_type(actor_debug->dynamic_hint_object_index, _object_mask_all);
			if (object)
			{
				render_debug_sphere(true, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius, global_real_argb_red);
				render_debug_string_at_point(&actor_debug->dynamic_hint_marker_point, "smash", global_real_argb_red);
			}
		}
		else
		{
			real_point3d disc_point = actor_debug->dynamic_hint_marker_point;
			disc_point.z = actor->input.position.body_position.z + 0.1f;
			real_point3d offset;
			point_from_line3d(&actor_debug->dynamic_hint_marker_point, global_up3d, 0.05f, &offset);
			render_debug_sphere(true, &actor_debug->dynamic_hint_marker_point, 0.15f, global_real_argb_red);
			render_debug_vector(true, &offset, &actor_debug->dynamic_hint_marker_alignment, 0.3f, global_real_argb_red);
			render_debug_circle(true, &disc_point, global_up3d, actor_debug->dynamic_hint_radius, global_real_argb_red);
			switch (actor_debug->dynamic_hint_type)
			{
			case _hint_type_vault:
				render_debug_string_at_point(&actor_debug->dynamic_hint_marker_point, "vault", global_real_argb_red);
				break;
			case _hint_type_hoist:
				render_debug_string_at_point(&actor_debug->dynamic_hint_marker_point, "hoist", global_real_argb_red);
				break;
			default:
				break;
			}
		}
	}
}




bool ai_hint_test_jump(real_point3d *point0, real_point3d *point1, real_point3d *point2, real_point3d *point3, short jump_height)
{
	bool result = true;
	real_vector3d aim_vector;
	real jump_velocity = ai_hint_get_jump_velocity(jump_height);
	if (point0->z > point2->z || (point1 && point3 && point1->z > point3->z))
	{
		real max_jump_down_height = ai_hint_get_max_jump_down_height(jump_height);
		real height = point0->z - point2->z;
		if (point1 && point3)
		{
			height = MAX(height, point1->z - point3->z);
		}
		result = max_jump_down_height == 0.0f || height < max_jump_down_height;
	}
	if (result)
	{
		result = projectile_aim_ballistic(jump_velocity, 1.0f, point0, point2, NULL, NULL, NULL, true, &aim_vector, NULL, NULL, NULL, NULL, NULL);
		if (result && point1 && point3)
		{
			result = projectile_aim_ballistic(jump_velocity, 1.0f, point1, point3, NULL, NULL, NULL, true, &aim_vector, NULL, NULL, NULL, NULL, NULL);
		}
	}
	return result;
}

real ai_hint_get_jump_velocity(short height_index)
{
	real result = 0.0f;
	s_game_globals *game_globals = scenario_get_game_globals();
	if (height_index >= 0 && height_index < k_jump_height_count && game_globals && game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		result = sglobals->jump_speeds[height_index];
	}
	return result;
}

real ai_hint_get_max_jump_down_height(short height_index)
{
	real result = 0.0f;
	s_game_globals *game_globals = scenario_get_game_globals();
	if (height_index >= 0 && height_index < k_jump_height_count && game_globals && game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		result = sglobals->jump_down_heights[height_index];
	}
	return result;
}

bool ai_hint_get_hoist_height(short height_index, real *min, real *max)
{
	bool result = false;
	s_game_globals *game_globals = scenario_get_game_globals();
	match_assert(THIS_FILE, 2318, min);
	match_assert(THIS_FILE, 2319, max);
	if (height_index >= 0 && height_index < k_climb_hint_hoist_count && game_globals && game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		*min = sglobals->climb_ranges[height_index][0];
		*max = sglobals->climb_ranges[height_index][1];
		result = true;
	}
	return result;
}

bool ai_hint_hoist_range_valid(real_point3d const *source, real_point3d const *target, special_movement const *movement)
{
	real max;
	bool result = false;
	real min;
	long hoist_flags = (movement->hint_type_flags & (FLAG(_movement_hint_hoist_crouch_bit) | FLAG(_movement_hint_hoist_stand_bit))) >> _movement_hint_hoist_step_bit;
	for (short height_index = 0; height_index < k_climb_hint_hoist_count; height_index++)
	{
		if (TEST_BIT(hoist_flags, height_index) && ai_hint_get_hoist_height(height_index, &min, &max))
		{
			real deltaz = target->z - source->z;
			result = deltaz >= min && deltaz <= max;
			if (result)
			{
				break;
			}
		}
	}
	return result;
}

bool ai_hint_get_vault_height(short height_index, real *min, real *max)
{
	bool result = false;
	s_game_globals *game_globals = scenario_get_game_globals();
	match_assert(THIS_FILE, 2367, min);
	match_assert(THIS_FILE, 2368, max);
	if (height_index >= 0 && height_index < k_vault_height_count && game_globals && game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		*min = sglobals->vault_ranges[height_index][0];
		*max = sglobals->vault_ranges[height_index][1];
		result = true;
	}
	return result;
}

bool ai_hint_vault_range_valid(real_point3d const *source, real_point3d const *target, special_movement const *movement)
{
	bool result = false;
	long vault_flags = movement->hint_type_flags & (FLAG(_movement_hint_vault_step_bit) | FLAG(_movement_hint_vault_crouch_bit));
	for (short height_index = 0; height_index < k_vault_height_count; height_index++)
	{
		real min;
		real max;
		if (TEST_BIT(vault_flags, height_index) && ai_hint_get_vault_height(height_index, &min, &max))
		{
			real deltaz = target->z - source->z;
			result = deltaz >= min && deltaz <= max;
			if (result)
			{
				break;
			}
		}
	}
	return result;
}

bool user_hint_get_maneuver_point(long actor_index, path_state *state, pathfinding_data const *pf_data, long hint_index, ai_point3d const *origin, long sector_index, ai_point3d *entry_point_reference, long *entry_sector_reference, ai_point3d *exit_point_reference, long *exit_sector_reference)
{
	bool result = false;
	pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2423, pf_data)->hints, hint_index, pathfinding_hint_data);
	match_assert(THIS_FILE, 2430, entry_sector_reference && entry_point_reference);
	match_assert(THIS_FILE, 2432, hint);
	switch (hint->type)
	{
	case _hint_type_jump:
	case _hint_type_wall_jump:
		{
			bool success = false;
			if (origin && hint->jump.point_index0 != static_cast<unsigned short>(NONE) && hint->jump.point_index1 != static_cast<unsigned short>(NONE) && hint->jump.point_index2 != static_cast<unsigned short>(NONE) && hint->jump.point_index3 != static_cast<unsigned short>(NONE))
			{
				real_vector3d rail0;
				real_point3d *point0 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2451, pf_data)->sector_vertices, hint->jump.point_index0, sector_vertex)->point;
				real_point3d *point1 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2452, pf_data)->sector_vertices, hint->jump.point_index1, sector_vertex)->point;
				real_point3d *point2 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2453, pf_data)->sector_vertices, hint->jump.point_index2, sector_vertex)->point;
				real_point3d *point3 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2454, pf_data)->sector_vertices, hint->jump.point_index3, sector_vertex)->point;
				real_vector3d rail1;
				real rail_length0;
				real rail_length1;
				vector_from_points3d(point0, point1, &rail0);
				rail_length0 = normalize3d(&rail0);
				if (rail_length0 > 0.0f)
				{
					vector_from_points3d(point2, point3, &rail1);
					rail_length1 = normalize3d(&rail1);
					if (rail_length1 > 0.0f)
					{
						real d0 = dot_product3d(&rail0, (real_vector3d const *)point0);
						real t = (dot_product3d((real_vector3d const *)&origin->point, &rail0) - d0) / rail_length0;
						if (rail_length0 > 2.0f * state->input.pathfinding_radius)
						{
							real ratio = state->input.pathfinding_radius / rail_length0;
							t = PIN(t, ratio, 1.0f - ratio);
						}
						else
						{
							t = 0.5f;
						}
						point_from_line3d(point0, &rail0, t * rail_length0, &entry_point_reference->point);
						point_from_line3d(point2, &rail1, t * rail_length1, &exit_point_reference->point);
						entry_point_reference->reference_frame = origin->reference_frame;
						exit_point_reference->reference_frame = hint->jump.reference_frame1;
						*entry_sector_reference = sector_index;
						*exit_sector_reference = hint->jump.destination_sector_index;
						success = true;
					}
				}
				if (!success)
				{
					entry_point_reference->point = *point0;
					entry_point_reference->reference_frame = origin->reference_frame;
					*entry_sector_reference = sector_index;
					exit_point_reference->point = *point2;
					exit_point_reference->reference_frame = hint->jump.reference_frame1;
					*exit_sector_reference = hint->jump.destination_sector_index;
				}
				result = true;
			}
		}
		break;
	case _hint_type_hoist:
		{
			bool success = false;
			real_point3d *anchor = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2510, pf_data)->sector_vertices, hint->hoist.point_index1, sector_vertex)->point;
			real_vector3d alignment = *(real_vector3d *)&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2511, pf_data)->sector_vertices, hint->hoist.normal_index, sector_vertex)->point;
			scale_vector3d(&alignment, -1.0f, &alignment);
			if (actor_index != NONE && ai_hint_find_root_entry_point(actor_index, _string_id_hoist, _string_id_enter, anchor, &alignment, NULL, entry_point_reference, NULL, entry_sector_reference))
			{
				exit_point_reference->point = *anchor;
				exit_point_reference->reference_frame = origin->reference_frame;
				*exit_sector_reference = hint->hoist.sector_index;
				success = true;
			}
			if (!success)
			{
				*entry_point_reference = *origin;
				*entry_sector_reference = sector_index;
				exit_point_reference->point = *anchor;
				exit_point_reference->reference_frame = origin->reference_frame;
				*exit_sector_reference = hint->hoist.sector_index;
			}
			result = true;
		}
		break;
	case _hint_type_climb:
		{
			match_assert(THIS_FILE, 2556, hint->climb.mode == _climb_hint_mode_in);
			real_vector3d *normal = (real_vector3d *)&TAG_BLOCK_GET_ELEMENT(&_assert_return(state->pathfinding_data, "state->pathfinding_data", THIS_FILE, 2558)->sector_vertices, hint->climb.normal_index, sector_vertex)->point;
			real_point3d *point = &TAG_BLOCK_GET_ELEMENT(&_assert_return(state->pathfinding_data, "state->pathfinding_data", THIS_FILE, 2559)->sector_vertices, hint->climb.point_index, sector_vertex)->point;
			match_assert(THIS_FILE, 2561, point);
			path_collision_result collision_result;
			exit_point_reference->point = *point;
			exit_point_reference->reference_frame = origin->reference_frame;
			*exit_sector_reference = sector_index;
			if (ai_hint_find_root_entry_point(actor_index, _string_id_climb, _string_id_attach, point, normal, NULL, entry_point_reference, NULL, entry_sector_reference))
			{
			}
			else
			{
				pathfinding_test_ray2d(state->pathfinding_data, point, sector_index, NONE, normal, 0.2f, &collision_result);
				entry_point_reference->point = collision_result.point;
				entry_point_reference->reference_frame = origin->reference_frame;
				*entry_sector_reference = collision_result.sector_index;
			}
			result = true;
		}
		break;
	default:
		break;
	}
	return result;
}

bool ai_hint_find_hoist_marker(long actor_index, long object_index, real radius, object_marker *marker_ref, real_point3d *point_ref)
{
	bool result = false;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	match_assert(THIS_FILE, 2827, marker_ref);
	if (movement_properties)
	{
		short num_markers = 0;
		real best_distance_sq = k_real_max;
		short best_marker_index = NONE;
		object_marker markers[k_max_object_hint_markers];
		num_markers = ai_hint_get_hoist_markers(object_index, markers, NUMBEROF(markers), movement_properties->movement_hint_flags);
		for (short marker_index = 0; marker_index < num_markers; marker_index++)
		{
			if (ai_hint_marker_valid(&markers[marker_index]))
			{
				real_vector3d height_vector;
				scale_vector3d(&markers[marker_index].matrix.up, markers[marker_index].radius, &height_vector);
				real temp_distance_sq = point_to_line_distance_squared3d(&actor->input.position.body_position, &markers[marker_index].matrix.position, &height_vector);
				if (temp_distance_sq < best_distance_sq)
				{
					best_distance_sq = temp_distance_sq;
					best_marker_index = marker_index;
				}
			}
		}
		if (best_marker_index != NONE)
		{
			*marker_ref = markers[best_marker_index];
			if (point_ref)
			{
				if (!ai_hint_find_closest_point(marker_ref, &actor->input.position.body_position, radius, point_ref))
				{
					*point_ref = marker_ref->matrix.position;
				}
			}
			result = true;
		}
	}
	return result;
}

void user_hint_render_polygon(user_hint_polygon *polygon)
{
	real_point3d center = *global_origin3d;
	real_point3d prev_point;
	if (polygon->points.count < 2)
	{
		return;
	}
	for (short i = 0; i < polygon->points.count; i++)
	{
		user_hint_point *hint_point = TAG_BLOCK_GET_ELEMENT(&polygon->points, i, user_hint_point);
		real_point3d world_point;
		user_hint_render_point(hint_point);
		ai_point_get_position(&hint_point->point, &world_point);
		if (i > 0)
		{
			render_debug_line(true, &world_point, &prev_point, global_real_argb_blue);
		}
		prev_point = world_point;
		add_vectors3d((real_vector3d const *)&center, (real_vector3d const *)&world_point, (real_vector3d *)&center);
	}
	{
		real_point3d first_point;
		ai_point_get_position(&TAG_BLOCK_GET_ELEMENT(&polygon->points, 0, user_hint_point)->point, &first_point);
		render_debug_line(true, &first_point, &prev_point, global_real_argb_blue);
	}
	scale_vector3d((real_vector3d const *)&center, 1.0f / (real)polygon->points.count, (real_vector3d *)&center);
	render_debug_string_at_point(&center, "polygon", global_real_argb_blue);
}

void render_well_hint(user_hint_well *well)
{
	match_assert(THIS_FILE, 3262, well);
	for (short point_index = 1; point_index < well->points.count; point_index++)
	{
		user_hint_well_point *point_data1 = TAG_BLOCK_GET_ELEMENT(&well->points, point_index, user_hint_well_point);
		user_hint_well_point *point_data0 = TAG_BLOCK_GET_ELEMENT(&well->points, point_index - 1, user_hint_well_point);
		real_point3d point0;
		real_point3d point1;
		ai_point_get_position(&point_data0->position, &point0);
		ai_point_get_position(&point_data1->position, &point1);
		render_arrow(&point0, &point1, global_real_argb_blue);
		if (point_data1->type == _user_hint_well_point_climb)
		{
			real_point3d guide_point = point0;
			guide_point.z = point1.z;
			render_debug_line(true, &point0, &guide_point, global_real_argb_blue);
		}
#ifdef TAG_BUILD
		if (point_data1->type >= 0 && point_data1->type < k_user_hint_well_point_type_count)
		{
			render_debug_string_at_point(&point1, user_hint_well_point_type_enum_strings[point_data1->type], global_real_argb_blue);
		}
#endif
	}
}

void render_well_hints(pathfinding_data *pf_data)
{
	if (pf_data->user_hints.count > 0)
	{
		user_hint_data *user = TAG_BLOCK_GET_ELEMENT(&pf_data->user_hints, 0, user_hint_data);
		for (short well_index = 0; well_index < user->well_hints.count; well_index++)
		{
			user_hint_well *well = TAG_BLOCK_GET_ELEMENT(&user->well_hints, well_index, user_hint_well);
			render_well_hint(well);
		}
	}
}

void render_flight_hints(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();
	if (pf_data && pf_data->user_hints.count > 0)
	{
		user_hint_data *user = TAG_BLOCK_GET_ELEMENT(&pf_data->user_hints, 0, user_hint_data);
		for (short flight_hint_index = 0; flight_hint_index < user->flight_hints.count; flight_hint_index++)
		{
			user_flight_hint *flight_hint = TAG_BLOCK_GET_ELEMENT(&user->flight_hints, flight_hint_index, user_flight_hint);
			render_flight_hint(flight_hint);
		}
	}
}

void render_jump_hint(pathfinding_data *pf_data, long hint_index)
{
	real_point3d destination_point0;
	pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3389, pf_data)->hints, hint_index, pathfinding_hint_data);
	match_assert(THIS_FILE, 3393, hint);
	if (hint->jump.point_index0 != static_cast<unsigned short>(NONE) && hint->jump.point_index1 != static_cast<unsigned short>(NONE) && hint->jump.point_index2 != static_cast<unsigned short>(NONE) && hint->jump.point_index3 != static_cast<unsigned short>(NONE))
	{
		real_point3d point0;
		real_point3d point1;
		real_point3d point2;
		real_point3d point3;
		ai_point3d ai_point0;
		ai_point3d ai_point1;
		ai_point3d ai_point2;
		ai_point3d ai_point3;
		ai_point0.point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3403, pf_data)->sector_vertices, hint->jump.point_index0, sector_vertex)->point;
		ai_point1.point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3404, pf_data)->sector_vertices, hint->jump.point_index1, sector_vertex)->point;
		ai_point2.point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3405, pf_data)->sector_vertices, hint->jump.point_index2, sector_vertex)->point;
		ai_point3.point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3406, pf_data)->sector_vertices, hint->jump.point_index3, sector_vertex)->point;
		ai_point0.reference_frame = hint->jump.reference_frame0;
		ai_point1.reference_frame = hint->jump.reference_frame0;
		ai_point2.reference_frame = hint->jump.reference_frame1;
		ai_point3.reference_frame = hint->jump.reference_frame1;
		ai_point_get_position(&ai_point0, &point0);
		ai_point_get_position(&ai_point1, &point1);
		ai_point_get_position(&ai_point2, &point2);
		ai_point_get_position(&ai_point3, &point3);
		render_debug_sphere(true, &point0, 0.06f, global_real_argb_blue);
		render_debug_sphere(true, &point1, 0.06f, global_real_argb_blue);
		render_debug_sphere(true, &point2, 0.06f, global_real_argb_blue);
		render_debug_sphere(true, &point3, 0.06f, global_real_argb_blue);
		render_debug_line(true, &point0, &point1, global_real_argb_blue);
		render_debug_line(true, &point2, &point3, global_real_argb_blue);
		render_arrow(&point0, &point2, global_real_argb_yellow);
		render_arrow(&point1, &point3, global_real_argb_yellow);
		add_vectors3d((real_vector3d const *)&point0, (real_vector3d const *)&point1, (real_vector3d *)&destination_point0);
		add_vectors3d((real_vector3d const *)&destination_point0, (real_vector3d const *)&point2, (real_vector3d *)&destination_point0);
		add_vectors3d((real_vector3d const *)&destination_point0, (real_vector3d const *)&point3, (real_vector3d *)&destination_point0);
		scale_vector3d((real_vector3d const *)&destination_point0, 0.25f, (real_vector3d *)&destination_point0);
		ai_debug_drawstack_setup(&destination_point0);
		for (short height_index = 0; height_index < k_jump_height_count; height_index++)
		{
			if (TEST_BIT(hint->jump.flags, height_index))
			{
				render_debug_string_at_point(ai_debug_drawstack(), g_jump_height_names[height_index], global_real_argb_blue);
				break;
			}
		}
		render_debug_string_at_point(ai_debug_drawstack(), "jump", global_real_argb_blue);
	}
}

void render_climb_hint(pathfinding_data *pf_data, long hint_index)
{
	pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3452, pf_data)->hints, hint_index, pathfinding_hint_data);
	hint_climb_data *climb = &hint->climb;
	if (climb->point_index != static_cast<unsigned short>(NONE))
	{
		real_point3d *point = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3457, pf_data)->sector_vertices, climb->point_index, sector_vertex)->point;
		render_debug_sphere(true, point, 0.06f, global_real_argb_blue);
		switch (climb->mode)
		{
		case _climb_hint_mode_in:
			render_debug_string_at_point(point, "climb (in)", global_real_argb_blue);
			break;
		case _climb_hint_mode_default:
			render_debug_string_at_point(point, "climb (defaul)", global_real_argb_blue);
			break;
		case _climb_hint_mode_out:
			render_debug_string_at_point(point, "climb (out)", global_real_argb_blue);
			break;
		case _climb_hint_mode_perch:
			render_debug_string_at_point(point, "climb (perch)", global_real_argb_blue);
			break;
		default:
			break;
		}
	}
}

void render_hoist_hint(pathfinding_data *pf_data, long hint_index)
{
	pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3482, pf_data)->hints, hint_index, pathfinding_hint_data);
	hint_hoist_data *hoist = &hint->hoist;
	if (hoist->point_index0 != static_cast<unsigned short>(NONE) && hoist->point_index1 != static_cast<unsigned short>(NONE))
	{
		real_point3d *point0 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3489, pf_data)->sector_vertices, hoist->point_index0, sector_vertex)->point;
		real_point3d *point1 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3490, pf_data)->sector_vertices, hoist->point_index1, sector_vertex)->point;
		real_point3d midpoint;
		add_vectors3d((real_vector3d const *)point0, (real_vector3d const *)point1, (real_vector3d *)&midpoint);
		scale_vector3d((real_vector3d const *)&midpoint, 0.5f, (real_vector3d *)&midpoint);
		render_arrow(point0, point1, global_real_argb_blue);
		ai_debug_drawstack_setup(&midpoint);
		for (short height_index = 0; height_index < k_climb_hint_hoist_count; height_index++)
		{
			if (TEST_BIT(hoist->flags, height_index))
			{
				render_debug_string_at_point(ai_debug_drawstack(), g_hoist_height_names[height_index], global_real_argb_blue);
			}
		}
		render_debug_string_at_point(ai_debug_drawstack(), "hoist", global_real_argb_blue);
	}
}

void ai_render_hints(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();
	if (pf_data)
	{
		for (long hint_index = 0; hint_index < pf_data->hints.count; hint_index++)
		{
			pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
			switch (hint->type)
			{
			case _hint_type_jump:
			case _hint_type_wall_jump:
				render_jump_hint(pf_data, hint_index);
				break;
			case _hint_type_climb:
				render_climb_hint(pf_data, hint_index);
				break;
			case _hint_type_hoist:
				render_hoist_hint(pf_data, hint_index);
				break;
			default:
				break;
			}
		}
		for (long link_index = 0; link_index < pf_data->sector_links.count; link_index++)
		{
			sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
			if (TEST_BIT(link->flags, _sector_link_leanable_wall))
			{
				real_point3d *p0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
				real_point3d *p1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
				render_debug_line(true, p0, p1, global_real_argb_green);
				real_vector3d link_vector;
				vector_from_points3d(p0, p1, &link_vector);
				real length = normalize3d(&link_vector);
				if (length > 0.0f)
				{
					real_point3d center;
					if (TEST_BIT(link->flags, _sector_link_leanable_start_corner))
					{
						point_from_line3d(p0, &link_vector, 0.05f, &center);
						render_debug_sphere(true, &center, 0.05f, global_real_argb_green);
					}
					if (TEST_BIT(link->flags, _sector_link_leanable_end_corner))
					{
						point_from_line3d(p0, &link_vector, length - 0.05f, &center);
						render_debug_sphere(true, &center, 0.05f, global_real_argb_green);
					}
				}
			}
		}
	}
}
