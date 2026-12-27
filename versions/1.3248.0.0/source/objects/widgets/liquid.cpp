#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\widgets\\liquid.cpp"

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

long liquid_find_weapon_object_index(long object_index, long weapon_object_index);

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

void liquid_delete(long liquid_index)
{
	if (g_liquid_data && g_liquid_data->valid && liquid_index != NONE)
	{
		datum_delete(g_liquid_data, liquid_index);
	}
}

void liquid_render_submit(short collection_type, long liquid_index);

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

long liquid_find_weapon_object_index(long object_index, long weapon_object_index)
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
