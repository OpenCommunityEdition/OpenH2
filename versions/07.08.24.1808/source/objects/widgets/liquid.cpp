/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "interface/first_person_weapons.h"
#include "items/items.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/liquid.h"
#include "objects/widgets/liquid_definitions.h"
#include "rasterizer/rasterizer_liquid.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "render/render_submit.h"
#include "saved_games/game_state_allocation.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "..\\objects\\widgets\\liquid.cpp"

enum
{
	MAXIMUM_LIQUIDS_PER_MAP = 64
};

enum
{
	_liquid_active_bit = 0,
	_liquid_unused_bit
};

/* How long a liquid between a weapon and its projectile stays after the last projectile was fired. */
static real const k_liquid_fade_time = 1.0f / 3.0f;

/* ---------- macros */

#define liquid_get(index) (DATUM_GET(g_liquid_data, index, liquid_datum))

/* ---------- types */

struct liquid_datum
{
	short identifier;
	byte flags;
	byte pad;
	real last_attached_time;
	long definition_index;
	long object_index;
	real scale;
	real_point3d target;
	s_liquid_state arc_states[k_maximum_arcs_per_liquid];
};

/* ---------- prototypes */

static long liquid_find_weapon_object_index(long object_index, long weapon_object_index);

/* ---------- globals */

s_data_array *g_liquid_data;

/* ---------- public code */

void liquid_initialize(void)
{
	g_liquid_data = data_new("liquid", MAXIMUM_LIQUIDS_PER_MAP, sizeof(liquid_datum), 0, THIS_FILE, 78, g_gamestate_allocation);
	if (!g_liquid_data)
	{
		match_vassert(THIS_FILE, 82, false, "couldn't allocate liquid globals");
	}
}

void liquid_initialize_for_new_map(void)
{
	data_make_valid(g_liquid_data);
}

void liquid_dispose_from_old_map(void)
{
	data_make_invalid(g_liquid_data);
}

void liquid_dispose(void)
{
	if (g_liquid_data)
	{
		g_liquid_data = NULL;
	}
}

long liquid_new(long liquid_definition_index, long object_index)
{
	long liquid_index = NONE;

	if (g_liquid_data && g_liquid_data->valid && liquid_definition_index != NONE && object_index != NONE)
	{
		real time = game_time_get_safe_in_seconds();
		s_liquid_definition *definition = liquid_definition_get(liquid_definition_index);
		match_assert(THIS_FILE, 130, definition);

		if (definition->type == _liquid_type_projectile_from_weapon)
		{
			if (object_get_type(object_index) == _object_type_projectile)
			{
				object_datum *projectile = object_get(object_index);
				long owner_object_index = projectile->object.owner_object_index;
				long ultimate_parent_object_index = object_get_ultimate_parent(owner_object_index);
				object_datum *owner = object_try_and_get(owner_object_index);

				if (owner)
				{
					long attached_count = 0;
					long weapon_liquid_index;

					for (weapon_liquid_index = data_next_index(g_liquid_data, NONE); weapon_liquid_index != NONE; weapon_liquid_index = data_next_index(g_liquid_data, weapon_liquid_index))
					{
						liquid_datum *weapon_liquid = liquid_get(weapon_liquid_index);
						s_liquid_definition *weapon_definition = liquid_definition_get(weapon_liquid->definition_index);

						if (weapon_definition->type == _liquid_type_weapon_to_projectile
							&& liquid_find_weapon_object_index(ultimate_parent_object_index, weapon_liquid->object_index) != NONE)
						{
							static bool warned_about_multiple_weapons = false;
							static bool warned_about_multiple_projectiles = false;

							object_get_origin(object_index, &weapon_liquid->target);

#ifdef DEBUG
							render_debug_line(false, &weapon_liquid->target, &object_get(weapon_liquid->object_index)->object.bounding_sphere_center, global_real_argb_white);
#endif

							if (false)
							{
								real_point3d projectile_owner_origin;
								real_vector3d v;
								real distance;

								object_get_origin(owner_object_index, &projectile_owner_origin);
								vector_from_points3d(&projectile_owner_origin, &weapon_liquid->target, &v);
								distance = normalize3d(&v);
								distance += 1000.0f;
							}

							if (time <= weapon_liquid->last_attached_time && !warned_about_multiple_projectiles)
							{
								match_vwarn(THIS_FILE, 183, false, "liquid attached to multiple projectiles!");
								warned_about_multiple_projectiles = true;
							}

							if (attached_count > 0 && !warned_about_multiple_weapons)
							{
								match_vwarn(THIS_FILE, 195, false, "liquid attached from multiple weapons!");
								warned_about_multiple_weapons = true;
							}

							weapon_liquid->last_attached_time = time;
							attached_count++;
						}
					}
				}
			}
		}
		else if (definition->attachment_marker_name)
		{
			liquid_index = datum_new(g_liquid_data);
			if (liquid_index != NONE)
			{
				liquid_datum *liquid = liquid_get(liquid_index);
				long i;

				SET_FLAG(liquid->flags, _liquid_active_bit, true);
				SET_FLAG(liquid->flags, _liquid_unused_bit, false);
				liquid->last_attached_time = definition->type == _liquid_type_standard ? -1.0f : 0.0f;
				liquid->pad = 0;
				liquid->scale = definition->type == _liquid_type_standard ? 0.0f : 1.0f;
				liquid->definition_index = liquid_definition_index;
				liquid->object_index = object_index;

				for (i = 0; i < definition->arcs.count; i++)
				{
					s_liquid_state *state = &liquid->arc_states[i];

					rasterizer_liquid_state_initialize(state);
				}
			}
		}
	}

	return liquid_index;
}

void liquid_delete(long liquid_index)
{
	if (g_liquid_data && g_liquid_data->valid && liquid_index != NONE)
	{
		datum_delete(g_liquid_data, liquid_index);
	}
}

void liquid_render(long object_index, long liquid_index)
{
}

void liquid_render_submit(short collection_type, long liquid_index)
{
	if (g_liquid_data && g_liquid_data->valid && collection_type == _visibility_collection_type_camera && liquid_index != NONE)
	{
		real time = game_time_get_safe_in_seconds();
		liquid_datum *liquid = liquid_get(liquid_index);

		if ((liquid->flags & FLAG(_liquid_active_bit))
			&& liquid->object_index != NONE
			&& (liquid->last_attached_time == -1.0f || liquid->last_attached_time >= (real)(time - k_liquid_fade_time)))
		{
			s_liquid_definition *definition = liquid_definition_get(liquid->definition_index);
			match_assert(THIS_FILE, 287, definition);
			object_marker markers;
			long marker_count = 0;
			bool first_person = false;

#ifndef TAG_BUILD
			if (render_object_is_first_person(liquid->object_index))
			{
				marker_count = first_person_weapon_get_markers_by_string_id_render(liquid->object_index, definition->attachment_marker_name, &markers, 1);
				first_person = true;
			}
			else
#endif
			{
				marker_count = object_get_markers_by_string_id(liquid->object_index, definition->attachment_marker_name, &markers, 1);
			}

			if (marker_count > 0)
			{
				real scale = 1.0f;

				if (definition->type != _liquid_type_standard)
				{
					scale = PIN(-(time - liquid->last_attached_time - k_liquid_fade_time) / k_liquid_fade_time, 0.0f, 1.0f);
				}
				else
				{
					scale = liquid->scale;
				}

				if (scale > 0.0f)
				{
					render_submit_liquid(first_person, liquid->object_index, liquid->definition_index, liquid_index, &markers.matrix.position, &liquid->target, &markers.matrix.forward, &markers.matrix.up, scale);
				}
			}
		}
	}
}

void liquid_render_submit_all(void)
{
	if (g_liquid_data && g_liquid_data->valid)
	{
		for (long liquid_index = data_next_index(g_liquid_data, NONE); liquid_index != NONE; liquid_index = data_next_index(g_liquid_data, liquid_index))
		{
			liquid_datum *liquid = liquid_get(liquid_index);

			if ((liquid->flags & FLAG(_liquid_active_bit)) && liquid->object_index != NONE)
			{
				if (!object_is_hidden(liquid->object_index)
					|| ((FLAG(object_get_type(liquid->object_index)) & _object_mask_item) && item_in_hand(liquid->object_index)))
				{
					liquid_render_submit(_visibility_collection_type_camera, liquid_index);
				}
			}
		}
	}
}

void liquid_update(real dt)
{
	if (g_liquid_data && g_liquid_data->valid)
	{
		real time = game_time_get_safe_in_seconds();

		for (long liquid_index = data_next_index(g_liquid_data, NONE); liquid_index != NONE; liquid_index = data_next_index(g_liquid_data, liquid_index))
		{
			liquid_datum *liquid = liquid_get(liquid_index);

			if (liquid->last_attached_time > time)
			{
				liquid->last_attached_time = time;
			}

			if ((liquid->flags & FLAG(_liquid_active_bit)) && liquid->object_index != NONE)
			{
				s_liquid_definition *definition = liquid_definition_get(liquid->definition_index);
				match_assert(THIS_FILE, 397, definition);

				for (long arc_index = 0; arc_index < definition->arcs.count; arc_index++)
				{
					s_liquid_state *state = &liquid->arc_states[arc_index];
					s_liquid_arc *arc = TAG_BLOCK_GET_ELEMENT(&definition->arcs, arc_index, s_liquid_arc);

					rasterizer_liquid_state_update(state, arc, dt);
				}
			}
		}
	}
}

void liquid_update_scale_for_effect(long liquid_definition_index, long object_index, real scale)
{
	if (g_liquid_data && g_liquid_data->valid && liquid_definition_index != NONE && object_index != NONE)
	{
		s_liquid_definition *s_liquid_definition = liquid_definition_get(liquid_definition_index);
		long liquid_index;

		for (liquid_index = data_next_index(g_liquid_data, NONE); liquid_index != NONE; liquid_index = data_next_index(g_liquid_data, liquid_index))
		{
			liquid_datum *liquid = liquid_get(liquid_index);
			struct s_liquid_definition *liquid_definition = liquid_definition_get(liquid->definition_index);

			if (liquid->object_index == object_index
				&& liquid->definition_index == liquid_definition_index
				&& match_assert_return(THIS_FILE, 437, liquid_definition)->type == _liquid_type_standard
				&& s_liquid_definition->type == _liquid_type_standard)
			{
				liquid->scale = PIN(scale, 0.0f, 1.0f);
			}
		}
	}
}

s_liquid_state const *liquid_get_arc_state_const(long liquid_index, long arc_index)
{
	s_liquid_state const *result = NULL;

	if (g_liquid_data && g_liquid_data->valid && liquid_index != NONE)
	{
		liquid_datum *liquid = liquid_get(liquid_index);
		s_liquid_definition *definition = liquid_definition_get(liquid->definition_index);
		match_assert(THIS_FILE, 465, definition);

		match_assert(THIS_FILE, 466, IN_RANGE(arc_index, 0, definition->arcs.count - 1));
		result = &liquid->arc_states[arc_index];
	}

	return result;
}

long liquid_get_object_index(long liquid_index)
{
	long result = NONE;

	if (g_liquid_data && g_liquid_data->valid && liquid_index != NONE)
	{
		liquid_datum *liquid = liquid_get(liquid_index);

		result = liquid->object_index;
	}

	return result;
}

/* ---------- private code */

static long liquid_find_weapon_object_index(long object_index, long weapon_object_index)
{
	long result = NONE;

	if (object_index == weapon_object_index)
	{
		result = object_index;
	}
	else
	{
		object_datum *object = object_get(object_index);

		if (object->object.first_child_object_index != NONE)
		{
			result = liquid_find_weapon_object_index(object->object.first_child_object_index, weapon_object_index);
		}

		if (result == NONE && object->object.next_object_index != NONE)
		{
			result = liquid_find_weapon_object_index(object->object.next_object_index, weapon_object_index);
		}
	}

	return result;
}
