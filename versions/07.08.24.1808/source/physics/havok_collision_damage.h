#ifndef __HAVOK_COLLISION_DAMAGE_H__
#define __HAVOK_COLLISION_DAMAGE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- types */

/* What havok_collision_damage_render_debug shows. */
class c_debug_collision_damage_cache_entry
{
public:
	c_debug_collision_damage_cache_entry();

	void set(bool game_damage, long object_index_a, long object_index_b, real game_damage_scale, real damage_scale, real total_acceleration, real environment_accleration, real best_rigid_body_acceleration, real_vector3d const *object_velocity_vector_a, real_vector3d const *object_velocity_vector_b);
	long get_game_time();
	bool is_alive();
	real_point3d const *get_position();
	void clear();
	long get_object_index_a() const;
	long get_object_index_b() const;
	void render(bool has_focus);

	static c_debug_collision_damage_cache_entry *get_next_free_entry();
	static bool havok_component_applied_damage_in_cache_entry(long havok_component_index);
	static bool havok_component_recieved_damage_in_cache_entry(long havok_component_index);

private:
	long m_game_time;
	bool m_game_damage;
	long m_object_index_a;
	long m_object_index_b;
	real m_game_damage_scale;
	real m_damage_scale;
	real m_total_acceleration;
	real m_environment_accleration;
	real m_best_rigid_body_acceleration;
	real_vector3d m_object_velocity_vector_a;
	real_vector3d m_object_velocity_vector_b;
	real_point3d m_position;
};

/* ---------- prototypes */

void havok_collision_damage_initialize_for_new_map();
void havok_collision_damage_dispose_from_old_map();
void havok_collision_damage_render_debug();
void havok_collision_damage_update_havok_component_collision_damage(long havok_component_index);

#endif // __HAVOK_COLLISION_DAMAGE_H__
