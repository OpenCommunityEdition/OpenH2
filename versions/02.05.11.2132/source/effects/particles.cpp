/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "effects/old_particle_definitions.h"
#include "effects/particles.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "physics/point_physics.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\particles.cpp"

enum
{
	_effect_marker_velocity = 0,
	_effect_marker_gravity,
	NUMBER_OF_PARTICLE_EFFECT_MARKERS
};

enum
{
	MAXIMUM_PARTICLE_UNRENDERED_FRAMES = 15
};

#define PARTICLE_MINIMUM_LIFE_SPAN 0.7f
#define PARTICLE_AT_REST_VELOCITY_SQUARED 0.0625f
#define PARTICLE_SETTLE_NORMAL_K 0.8f

/* ---------- prototypes */

static bool new_particle_is_visible(old_particle_definition const *definition, location const *location, real_point3d const *position, real radius);
static bool particle_next_sequence(long particle_index);
static bool particle_update_frame_time(long particle_index, real dt);
static bool particle_next_frame(long particle_index);
static bool particle_update_physics(long particle_index, real dt);
static void particle_die(long particle_index);
static void particle_effect_new(old_particle_datum *particle, unsigned long group_tag, long effect_index, real scale);

/* ---------- globals */

static string_id particle_effect_marker_names[NUMBER_OF_PARTICLE_EFFECT_MARKERS] =
{
	_string_id_velocity,
	_string_id_gravity
};

s_data_array *old_particle_data;

/* ---------- code */

void particles_initialize(void)
{
	old_particle_data = game_state_data_new("particle", MAXIMUM_PARTICLES_PER_MAP, sizeof(old_particle_datum));

	if (old_particle_data)
	{
	}
	else
	{
		error(_error_immediate, "couldn't allocate particle globals");
	}
}

void particles_dispose(void)
{
	if (old_particle_data)
	{
		old_particle_data = NULL;
	}
}

void particles_initialize_for_new_map(void)
{
	data_make_valid(old_particle_data);
}

void particles_dispose_from_old_map(void)
{
	data_make_invalid(old_particle_data);
}

void particles_initialize_for_new_structure_bsp(void)
{
	long particle_index;

	for (particle_index = data_next_index(old_particle_data, NONE); particle_index != NONE; particle_index = data_next_index(old_particle_data, particle_index))
	{
		old_particle_datum *particle = old_particle_get(particle_index);
		real_point3d const *position = NULL;

		if (particle->object_index == NONE)
		{
			position = &particle->position;
		}
		else if (TEST_FLAG(particle->flags, _particle_attached_to_local_player_bit))
		{
			position = &first_person_weapon_get_node_matrix(particle->user_index, particle->node_index)->position;
		}
		else if (object_try_and_get(particle->object_index))
		{
			position = &object_get_node_matrix(particle->object_index, particle->node_index)->position;
		}

		if (!position)
		{
			particle_delete(particle_index);
		}
		else
		{
			scenario_location_from_point(&particle->location, position);

			if (particle->location.cluster_index == NONE)
			{
				particle_delete(particle_index);
			}
		}
	}
}

void particles_dispose_from_old_structure_bsp(void)
{
}

void particle_new(new_old_particle_data const *data)
{
	long particle_index = NONE;

	match_assert_valid_real_vector3d(THIS_FILE, 162, &data->velocity);
	match_assert_valid_real_point3d(THIS_FILE, 163, &data->position);
	match_assert_valid_real_argb_color(THIS_FILE, 164, &data->color);

	if (data->definition_index != NONE)
	{
		real_point3d world_position;
		location location;
		old_particle_definition const *definition = old_particle_definition_get(data->definition_index);

		if (data->object_index != NONE)
		{
			if (data->attached_to_local_player)
			{
				matrix4x3_transform_point(
					first_person_weapon_get_node_matrix(data->user_index, data->node_index),
					&data->position,
					&world_position);
			}
			else
			{
				matrix4x3_transform_point(
					object_get_node_matrix(data->object_index, data->node_index),
					&data->position,
					&world_position);
			}
		}
		else
		{
			world_position = data->position;
		}

		scenario_location_from_point(&location, &world_position);

		if (location.leaf_index != NONE && new_particle_is_visible(definition, &location, &world_position, MAX(definition->initial_radius_modifier, definition->final_radius_modifier) * data->radius))
		{
			particle_index = datum_new(old_particle_data);

			if (particle_index != NONE)
			{
				old_particle_datum *particle = old_particle_get(particle_index);
				real mass;

				particle->flags = 0;

				if (TEST_FLAG(definition->flags, _particle_can_animate_backwards_bit))
				{
					particle->flags |= _random(get_global_local_random_seed_address(), THIS_FILE, 207) & FLAG(_particle_animates_backwards_bit);
				}

				if (TEST_FLAG(definition->flags, _particle_random_u_mirror_bit))
				{
					particle->flags |= _random(get_global_local_random_seed_address(), THIS_FILE, 208) & FLAG(_particle_u_mirror_bit);
				}

				if (TEST_FLAG(definition->flags, _particle_random_v_mirror_bit))
				{
					particle->flags |= _random(get_global_local_random_seed_address(), THIS_FILE, 209) & FLAG(_particle_v_mirror_bit);
				}

				SET_FLAG(particle->flags, _particle_dont_draw_first_person_bit, data->dont_draw_first_person);
				SET_FLAG(particle->flags, _particle_dont_draw_third_person_bit, data->dont_draw_third_person);
				SET_FLAG(particle->flags, _particle_attached_to_local_player_bit, data->attached_to_local_player);
				particle->definition_index = data->definition_index;
				particle->user_index = data->user_index;
				particle->object_index = data->object_index;
				particle->node_index = data->node_index;
				particle->state = _particle_state_next_sequence_initial;
				particle->last_rendered_frame_index = render_globals.frame_index;
				particle->life_span = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 222, definition->life_span_lower_bound, definition->life_span_upper_bound);

				if (particle->life_span > PARTICLE_MINIMUM_LIFE_SPAN)
				{
					particle->life_span = (particle->life_span - PARTICLE_MINIMUM_LIFE_SPAN) / MAX(players_user_active_count(), 1) + PARTICLE_MINIMUM_LIFE_SPAN;
				}

				particle->frame_span = definition->frames_per_second_upper_bound != 0.0f ?
					1.0f / _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 229, definition->frames_per_second_lower_bound, definition->frames_per_second_upper_bound) :
					REAL_MAX;
				particle->frame_time = -1.0f;
				particle->location = location;
				particle->position = data->position;
				particle->direction = data->direction;
				particle->rotation = data->rotation;
				particle->radius = data->radius;
				particle->color = data->color;
				particle->translational_velocity = data->velocity;

				if (particle->object_index == NONE)
				{
					mass = point_physics_definition_get_mass(
						point_physics_definition_get(definition->physics.index),
						particle_get_radius(particle_index));

					particle->translational_velocity.i = data->initial_impulse.i * mass + particle->translational_velocity.i;
					particle->translational_velocity.j = data->initial_impulse.j * mass + particle->translational_velocity.j;
					particle->translational_velocity.k = data->initial_impulse.k * mass + particle->translational_velocity.k;
				}

				particle->angular_velocity = data->angular_velocity;

				if (!TEST_FLAG(definition->flags, _particle_self_illuminated_bit) || TEST_FLAG(definition->flags, _particle_tint_with_diffuse_texture_bit))
				{
					real_rgb_color light;
					real_rgb_color diffuse;

					light_particle(&world_position, &light, &diffuse, false);
					match_assert_valid_real_rgb_color(THIS_FILE, 260, &light);
					match_assert_valid_real_rgb_color(THIS_FILE, 261, &diffuse);

					if (!TEST_FLAG(definition->flags, _particle_self_illuminated_bit))
					{
						particle->color.red *= light.red;
						particle->color.green *= light.green;
						particle->color.blue *= light.blue;
					}

					if (TEST_FLAG(definition->flags, _particle_tint_with_diffuse_texture_bit))
					{
						particle->color.red *= diffuse.red;
						particle->color.green *= diffuse.green;
						particle->color.blue *= diffuse.blue;
					}
				}

				if (particle_next_sequence(particle_index))
				{
					bitmap_group const *bitmap = bitmap_group_get(definition->bitmap.index);
					bitmap_group_sequence const *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap->sequences, particle->sequence_index, bitmap_group_sequence);

					if (TEST_FLAG(definition->flags, _particle_animation_starts_on_random_frame_bit))
					{
						particle->frame_index = _random_range(get_global_local_random_seed_address(), THIS_FILE, 287, 0, (short)sequence->sprites.count) + (TEST_FLAG(particle->flags, _particle_animates_backwards_bit) ? 1 : -1);
					}
					else if (TEST_FLAG(particle->flags, _particle_animates_backwards_bit))
					{
						particle->frame_index = (short)sequence->sprites.count;
					}
					else
					{
						particle->frame_index = NONE;
					}
				}
			}
		}
	}
}

void particle_delete(long particle_index)
{
	datum_delete(old_particle_data, particle_index);
}

void particles_update(real dt)
{
	static profile_section profile_section_particles_update = { "particles_update", NONE, true };

	long particle_index;

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_old_particles);
	profile_enter(profile_section_particles_update);

	for (particle_index = data_next_index(old_particle_data, NONE); particle_index != NONE; particle_index = data_next_index(old_particle_data, particle_index))
	{
		old_particle_datum *particle = old_particle_get(particle_index);
		old_particle_definition const *definition = old_particle_definition_get(particle->definition_index);
		bool first_frame = particle->life_time == 0.0f;

		if (render_globals.frame_index - particle->last_rendered_frame_index > MAXIMUM_PARTICLE_UNRENDERED_FRAMES)
		{
			particle_delete(particle_index);
			continue;
		}

		particle->life_time += dt;

		if (particle->life_time >= particle->life_span && !first_frame && !definition->final_sequence_count)
		{
			particle_die(particle_index);
			continue;
		}

		if (!particle_update_frame_time(particle_index, dt))
		{
			continue;
		}

		if (!particle_update_physics(particle_index, dt))
		{
			continue;
		}
	}

	profile_exit(profile_section_particles_update);
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_old_particles);
}

void particles_stop_on_first_person_weapon(long user_index)
{
	long particle_index;

	for (particle_index = data_next_index(old_particle_data, NONE); particle_index != NONE; particle_index = data_next_index(old_particle_data, particle_index))
	{
		old_particle_datum const *particle = old_particle_get(particle_index);

		if (particle->user_index == user_index &&
			TEST_FLAG(particle->flags, _particle_attached_to_local_player_bit) &&
			particle->object_index != NONE)
		{
			particle_delete(particle_index);
		}
	}
}

static bool new_particle_is_visible(old_particle_definition const *definition, location const *location, real_point3d const *position, real radius)
{
	if (scenario_location_potentially_visible_local(location))
	{
		return true;
	}
	else
	{
		return false;
	}
}

static bool particle_next_sequence(long particle_index)
{
	old_particle_datum *particle = old_particle_get(particle_index);
	old_particle_definition const *definition = old_particle_definition_get(particle->definition_index);
	bitmap_group const *bitmap = bitmap_group_get(definition->bitmap.index);

	particle->sequence_index = NONE;

	if (particle->state == _particle_state_next_sequence_initial)
	{
		if (definition->initial_sequence_count > 0)
		{
			particle->sequence_index = definition->first_sequence_index + _random_range(get_global_local_random_seed_address(), THIS_FILE, 422, 0, definition->initial_sequence_count);
		}

		particle->state++;
	}

	if (particle->sequence_index == NONE && particle->state == _particle_state_next_sequence_looping || particle->state == _particle_state_still_looping)
	{
		if (particle->state == _particle_state_next_sequence_looping)
		{
			particle->state++;
		}

		if (particle->life_time < particle->life_span && definition->looping_sequence_count > 0)
		{
			particle->sequence_index = definition->first_sequence_index + definition->initial_sequence_count + _random_range(get_global_local_random_seed_address(), THIS_FILE, 441, 0, definition->looping_sequence_count);
		}
		else
		{
			particle->state++;
		}
	}

	if (particle->sequence_index == NONE && particle->state == _particle_state_next_sequence_final)
	{
		if (definition->final_sequence_count > 0)
		{
			particle->sequence_index = definition->first_sequence_index + definition->initial_sequence_count + definition->looping_sequence_count + _random_range(get_global_local_random_seed_address(), THIS_FILE, 457, 0, definition->final_sequence_count);
		}

		particle->state++;
	}

	if (particle->sequence_index == NONE || !bitmap->sequences.count)
	{
		particle_die(particle_index);
		return false;
	}
	else
	{
		particle->sequence_index = PIN(particle->sequence_index, 0, bitmap->sequences.count - 1);
		return true;
	}
}

static bool particle_update_frame_time(long particle_index, real dt)
{
	old_particle_datum *particle = old_particle_get(particle_index);
	old_particle_definition const *definition = old_particle_definition_get(particle->definition_index);
	bool result = true;

	if (!TEST_FLAG(definition->flags, _particle_animation_stops_at_rest_bit) || !TEST_FLAG(particle->flags, _particle_at_rest_bit))
	{
		if (TEST_FLAG(definition->flags, _particle_animates_at_frame_time_bit))
		{
			if (dt != 0.0f)
			{
				result = particle_next_frame(particle_index);
			}
		}
		else
		{
			if (particle->frame_time == -1.0f)
			{
				result = particle_next_frame(particle_index);
				if (result)
				{
					particle->frame_time = 0.0f;
				}
			}

			while (dt > 0.0f && result)
			{
				real time_left = particle->frame_span - particle->frame_time;

				if (time_left <= dt)
				{
					result = particle_next_frame(particle_index);
					dt -= time_left;
				}
				else
				{
					particle->frame_time += dt;
					break;
				}
			}
		}
	}

	return result;
}

static bool particle_next_frame(long particle_index)
{
	old_particle_datum *particle = old_particle_get(particle_index);
	old_particle_definition const *definition = old_particle_definition_get(particle->definition_index);
	bitmap_group const *bitmap = bitmap_group_get(definition->bitmap.index);
	bool result = true;

	particle->frame_time = 0.0f;

	if (TEST_FLAG(particle->flags, _particle_animates_backwards_bit))
	{
		if (particle->frame_index > 0)
		{
			particle->frame_index -= 1;
		}
		else
		{
			result = particle_next_sequence(particle_index);

			if (result)
			{
				particle->frame_index = TAG_BLOCK_GET_ELEMENT(&bitmap->sequences, particle->sequence_index, bitmap_group_sequence)->sprites.count - 1;
			}
		}
	}
	else
	{
		bitmap_group_sequence const *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap->sequences, particle->sequence_index, bitmap_group_sequence);

		if (particle->frame_index + 1 < sequence->sprites.count)
		{
			particle->frame_index += 1;
		}
		else
		{
			result = particle_next_sequence(particle_index);
			if (result)
			{
				particle->frame_index = 0;
			}
		}
	}

	return result;
}

static bool particle_update_physics(long particle_index, real dt)
{
	static real const maximum_particle_velocity = 1.5f;
	static real const minimum_particle_velocity = 0.5f;
	old_particle_datum *particle = old_particle_get(particle_index);
	old_particle_definition const *definition = old_particle_definition_get(particle->definition_index);

	if (!TEST_FLAG(particle->flags, _particle_at_rest_bit))
	{
		bool potentially_at_rest = false;
		point_physics_definition *physics = point_physics_definition_get(definition->physics.index);

		if (particle->object_index == NONE)
		{
			s_global_material_index collision_material_index;
			real_vector3d collision_normal;
			unsigned long physics_results = point_physics_update(
				0,
				physics,
				&particle->location,
				NONE,
				&particle->position,
				&particle->translational_velocity,
				NULL,
				&collision_normal,
				&collision_material_index,
				particle_get_radius(particle_index),
				dt);

			if (TEST_FLAG(physics_results, _point_physics_collided_with_structure_bit))
			{
				if (definition->collision_effect.index != NONE || definition->collision_material_effects.index)
				{
					real scale = (magnitude3d(&particle->translational_velocity) - minimum_particle_velocity) / (maximum_particle_velocity - minimum_particle_velocity);

					scale = PIN(scale, 0.0f, 1.0f);

					if (definition->collision_effect.index != NONE)
					{
						particle_effect_new(
							particle,
							definition->collision_effect.group_tag,
							definition->collision_effect.index,
							scale);
					}

					if (definition->collision_material_effects.index != NONE && material_effect_visible(&particle->position))
					{
						material_effect_new(
							definition->collision_material_effects.index,
							_material_effect_impact,
							global_material_index_get_old_material_type(collision_material_index),
							&particle->position,
							&collision_normal,
							&particle->location,
							scale);
					}
				}

				if (TEST_FLAG(definition->flags, _particle_dies_on_contact_with_structure_bit))
				{
					if (definition->collision_effect.index == NONE)
					{
						particle_die(particle_index);
					}
					else
					{
						particle_delete(particle_index);
					}

					return false;
				}
			}

			if (TEST_FLAG(physics_results, _point_physics_in_air_bit) && TEST_FLAG(definition->flags, _particle_dies_on_contact_with_air_bit))
			{
				particle_die(particle_index);
				return false;
			}

			if (TEST_FLAG(physics_results, _point_physics_in_water_bit) && TEST_FLAG(definition->flags, _particle_dies_on_contact_with_water_bit))
			{
				particle_die(particle_index);
				return false;
			}

			if (TEST_FLAG(physics_results, _point_physics_collided_with_structure_bit) || TEST_FLAG(physics_results, _point_physics_collided_with_water_bit))
			{
				if (collision_normal.k > PARTICLE_SETTLE_NORMAL_K)
				{
					potentially_at_rest = true;
				}

				particle->frame_span += definition->frames_per_second_contact_deterioration;
			}
		}
		else if (TEST_FLAG(particle->flags, _particle_attached_to_local_player_bit) || object_try_and_get(particle->object_index))
		{
			real scale;
			real radius = particle_get_radius(particle_index);
			real air_friction = radius * radius * physics->air_friction;
			real effective_mass = point_physics_definition_get_mass(physics, radius);

			if (effective_mass == 0.0f)
			{
				scale = air_friction == 0.0f ? 1.0f : 0.0f;
			}
			else
			{
				scale = 1.0f - air_friction * dt / effective_mass;
				scale = PIN(scale, 0.0f, 1.0f);
			}

			particle->translational_velocity.i *= scale;
			particle->translational_velocity.j *= scale;
			particle->translational_velocity.k *= scale;
			particle->position.x += particle->translational_velocity.i * dt;
			particle->position.y += particle->translational_velocity.j * dt;
			particle->position.z += particle->translational_velocity.k * dt;
			potentially_at_rest = true;
		}
		else
		{
			particle_delete(particle_index);
			return false;
		}

		if (magnitude_squared3d(&particle->translational_velocity) < PARTICLE_AT_REST_VELOCITY_SQUARED)
		{
			if (potentially_at_rest)
			{
				if (TEST_FLAG(definition->flags, _particle_dies_at_rest_bit))
				{
					particle_die(particle_index);
					return false;
				}

				SET_FLAG(particle->flags, _particle_at_rest_bit, true);
			}
		}
		else
		{
			particle->direction = particle->translational_velocity;
		}

		particle->rotation += dt * particle->angular_velocity;
	}
	else if (particle->object_index != NONE && !object_try_and_get(particle->object_index))
	{
		particle_delete(particle_index);
		return false;
	}

	return true;
}

static void particle_die(long particle_index)
{
	old_particle_datum *particle = old_particle_get(particle_index);
	old_particle_definition const *definition = old_particle_definition_get(particle->definition_index);

	if (definition->death_effect.index != NONE)
	{
		particle_effect_new(particle, definition->death_effect.group_tag, definition->death_effect.index, 0.0f);
	}

	particle_delete(particle_index);
}

static void particle_effect_new(old_particle_datum *particle, unsigned long group_tag, long effect_index, real scale)
{
	real_vector3d velocity;

	scale_vector3d(&particle->translational_velocity, 1.0f / TICKS_PER_SECOND, &velocity);

	if (group_tag == EFFECT_DEFINITION_TAG)
	{
		real_point3d marker_points[NUMBER_OF_PARTICLE_EFFECT_MARKERS];
		real_vector3d marker_forwards[NUMBER_OF_PARTICLE_EFFECT_MARKERS];

		marker_points[_effect_marker_velocity] = marker_points[_effect_marker_gravity] = particle->position;
		marker_forwards[_effect_marker_velocity] = particle->direction;
		marker_forwards[_effect_marker_gravity] = *global_down3d;
		normalize3d(&marker_forwards[_effect_marker_velocity]);
		effect_new_unattached_from_markers(
			effect_index,
			NONE,
			&velocity,
			NUMBER_OF_PARTICLE_EFFECT_MARKERS,
			particle_effect_marker_names,
			marker_points,
			marker_forwards,
			scale,
			0.0f,
			NULL,
			NULL,
			false);
	}
	else if (group_tag == SOUND_DEFINITION_TAG)
	{
		sound_location location;

		location.position = particle->position;
		location.forward = *global_forward3d;
		location.translational_velocity = velocity;
		location.game_location = particle->location;
		unattached_impulse_sound_new(effect_index, &location, scale);
	}
	else
	{
		match_vassert(THIS_FILE, 812, false, NULL);
	}
}

real particle_get_radius(long particle_index)
{
	old_particle_datum const *particle = old_particle_get(particle_index);
	old_particle_definition const *definition = old_particle_definition_get(particle->definition_index);
	real time_fraction = particle->life_time / particle->life_span;
	real interpolated_radius;

	{
		real radius_modifier = (definition->final_radius_modifier - definition->initial_radius_modifier) * time_fraction + definition->initial_radius_modifier;

		interpolated_radius = radius_modifier * particle->radius;
	}

	return interpolated_radius;
}
