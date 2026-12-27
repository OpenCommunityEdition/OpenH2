/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actors.h"
#include "ai/behavior_misc.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "game/game_allegiance.h"
#include "math/real_math.h"
#include "objects/objects.h"

/* ---------- code */

bool behavior_plan_grenade_throw(long actor_index, real_point3d const *grenade_target, long grenade_target_prop_index)
{
	bool result = false;
	long grenade_ignore_object_index = NONE;
	short grenade_enemy_count;
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
	if (grenade_properties == NULL)
	{
		// This actor has no grenades.
		goto done;
	}

	if (actor_combat_find_grenade_target(actor_index, grenade_target, grenade_target_prop_index, &grenade_ignore_object_index))
	{
		if (!behavior_check_collateral_damage(actor_index, grenade_properties->enemy_radius, grenade_properties->collateral_damage_radius, grenade_target, &grenade_enemy_count))
		{
			if (actor_combat_plan_grenade_trajectory(actor_index, grenade_properties->trajectory_type, grenade_target, grenade_target_prop_index, grenade_ignore_object_index))
			{
				result = true;
			}
		}
	}
done:
	return result;
}

bool behavior_check_collateral_damage(long actor_index, real enemy_radius, real collateral_damage_radius, real_point3d const *target_point, short *enemy_count_ref)
{
	clump_datum *clump;
	real_point3d origin;
	real max_radius = MAX(enemy_radius, collateral_damage_radius);
	actor_datum *actor = actor_get(actor_index);
	clump_iterator iterator;
	clump_actor_iterator clump_actor_iter;
	actor_datum *other;
	bool enemy;

	clump_iterator_new(&iterator);
	short num_enemies = 0;
	bool friendly_hit = false;
	while ((clump = clump_iterator_next(&iterator)) != NULL)
	{
		enemy = game_team_is_enemy(actor->meta.team_index, clump->team_index);
		if (distance3d(&clump->position, target_point) < max_radius + 6.0)
		{
			clump_actor_iterator_new(&clump_actor_iter, clump);
			while ((other = clump_actor_iterator_next(&clump_actor_iter)) != NULL)
			{
				object_get_origin(other->meta.unit_index, &origin);
				real distance = distance3d(target_point, &origin);
				if (enemy)
				{
					if (distance < enemy_radius)
					{
						num_enemies++;
					}
				}
				else if (distance < max_radius)
				{
					friendly_hit = true;
					break;
				}
			}
		}
	}

	if (enemy_count_ref != NULL)
	{
		*enemy_count_ref = num_enemies;
	}

	return friendly_hit;
}
