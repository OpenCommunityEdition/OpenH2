#ifndef __AI_CREATURES_H__
#define __AI_CREATURES_H__
#pragma once

/* ---------- constants */

enum
{
	_ai_creature_state_swarm = 0,
	_ai_creature_state_flock,
	k_ai_creature_state_type_count
};

/* ---------- forward declarations */

enum string_id;
union real_vector3d;

/* ---------- prototypes */

void ai_handle_creature_death(long creature_index, long damage_owner_object_index, short damage_category);
bool ai_creature_aim_jump(long creature_index, real_vector3d *jump_velocity);
void ai_creature_handle_action_finished(long creature_index, string_id mode_name, string_id state_name);
void ai_handle_creature_delete(long creature_index);

#endif // __AI_CREATURES_H__
