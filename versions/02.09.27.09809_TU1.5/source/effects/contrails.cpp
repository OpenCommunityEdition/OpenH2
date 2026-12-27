/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "effects/contrail_definitions.h"
#include "effects/contrails.h"
#include "math/random_math.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/point_physics.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\effects\\contrails.cpp"

/* ---------- prototypes */

static void contrail_next_frame(contrail_datum *contrail);
static short contrail_compute_new_point_count(long contrail_index, real dt);
static void contrail_add_points(long contrail_index, short contrail_point_count, bool force);
static void contrail_update_points(long contrail_index, real dt);
#ifdef DEBUG
static void contrail_verify(long contrail_index);
#else
#define contrail_verify(contrail_index) ((void)0)
#endif
static void contrail_delete_points(long contrail_index);

/* ---------- globals */

s_data_array *contrail_point_data = NULL;
s_data_array *contrail_data = NULL;

/* ---------- public code */

void contrails_initialize(void)
{
	contrail_data = data_new("contrail", MAXIMUM_CONTRAILS_PER_MAP, sizeof(contrail_datum), 0, THIS_FILE, 39, g_gamestate_allocation);
	contrail_point_data = data_new("contrail point", MAXIMUM_CONTRAIL_POINTS_PER_MAP, sizeof(contrail_point_datum), 0, THIS_FILE, 40, g_gamestate_allocation);

	if (contrail_data && contrail_point_data)
	{
	}
	else
	{
		contrails_dispose();
		match_vassert(THIS_FILE, 50, false, "couldn't allocate contrail globals");
	}
}

void contrails_dispose(void)
{
	if (contrail_point_data)
	{
		contrail_point_data = NULL;
	}

	if (contrail_data)
	{
		contrail_data = NULL;
	}
}

void contrails_initialize_for_new_map(void)
{
	data_make_valid(contrail_data);
	data_make_valid(contrail_point_data);
}

void contrails_dispose_from_old_map(void)
{
	data_make_invalid(contrail_point_data);
	data_make_invalid(contrail_data);
}

void contrails_reset(void)
{
	c_data_iterator<contrail_datum> contrail_iterator;

	contrail_iterator.begin(contrail_data);

	while (contrail_iterator.next())
	{
		if (contrail_iterator.get_datum()->object_index != NONE)
		{
			contrail_delete_points(contrail_iterator.get_index());
		}
		else
		{
			contrail_delete(contrail_iterator.get_index());
		}
	}
}

void contrails_initialize_for_new_structure_bsp(void)
{
	long contrail_index;

	for (contrail_index = data_next_index(contrail_data, NONE); contrail_index != NONE; contrail_index = data_next_index(contrail_data, contrail_index))
	{
		contrail_datum *contrail = contrail_get(contrail_index);
		short instance_index;

		for (instance_index = 0; instance_index < MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
		{
			long contrail_point_index = contrail->first_contrail_point_indices[instance_index];

			while (contrail_point_index != NONE)
			{
				contrail_point_datum *point = contrail_point_get(contrail_point_index);

				if (point->location.cluster_index != NONE)
				{
					scenario_location_from_point(&point->location, &point->position);
				}

				contrail_point_index = point->next_contrail_point_index;
			}
		}
	}
}

void contrails_dispose_from_old_structure_bsp(void)
{
}

long contrail_new(long definition_index, long object_index, short attachment_index)
{
	long contrail_index = NONE;

	match_assert(THIS_FILE, 158, object_index!=NONE);
	match_assert(THIS_FILE, 159, definition_index!=NONE);

	if (definition_index != NONE)
	{
		contrail_definition const *contrail_definition = contrail_definition_get(definition_index);

		if (contrail_definition->bitmap.index != NONE)
		{
			contrail_index = datum_new(contrail_data);

			if (contrail_index != NONE)
			{
				contrail_datum *contrail = contrail_get(contrail_index);
				object_datum const *object = object_get(object_index);
				object_definition const *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
				object_attachment_definition const *attachment = TAG_BLOCK_GET_ELEMENT(&object_definition->object.attachments, attachment_index, object_attachment_definition);
				short instance_index;

				contrail->flags = 0;
				contrail->definition_index = definition_index;
				contrail->object_index = object_index;
				contrail->attachment_index = attachment_index;
				contrail->density_function_reference = attachment->primary_scale_function_reference;
				contrail->sequence_index = NONE;
				contrail_next_frame(contrail);
				contrail->texture_offset_u = 0.0f;
				contrail->texture_offset_v = 0.0f;

				for (instance_index = 0; instance_index < MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
				{
					contrail->contrail_point_counts[instance_index] = 0;
					contrail->first_contrail_point_indices[instance_index] = NONE;
				}

				if (object_get_function_value(contrail->object_index, contrail->density_function_reference, &contrail->density))
				{
					SET_FLAG(contrail->flags, _contrail_active_bit, true);
					contrail_add_points(contrail_index, 1, true);
				}
			}
		}
	}

	return contrail_index;
}

void contrail_owner_collision(long contrail_index, bool object_dying, real dt)
{
	contrail_datum *contrail = contrail_get(contrail_index);

	if (object_dying)
	{
		contrail->object_index = NONE;
		SET_FLAG(contrail->flags, _contrail_active_bit, false);
	}

	if (TEST_FLAG(contrail->flags, _contrail_active_bit))
	{
		short point_count = contrail_compute_new_point_count(contrail_index, dt);

		contrail_add_points(contrail_index, FLOOR(point_count, 1), false);
	}

	contrail->expired_dt += dt;
}

void contrail_delete(long contrail_index)
{
	contrail_delete_points(contrail_index);
	datum_delete(contrail_data, contrail_index);
}

void contrails_update(real dt)
{
	long contrail_index;

	for (contrail_index = data_next_index(contrail_data, NONE); contrail_index != NONE; contrail_index = data_next_index(contrail_data, contrail_index))
	{
		contrail_datum *contrail = contrail_get(contrail_index);
		contrail_definition const *contrail_definition = contrail_definition_get(contrail->definition_index);
		real contrail_dt = dt - contrail->expired_dt;

		contrail_verify(contrail_index);
		contrail->expired_dt = 0.0f;

		if (contrail->object_index != NONE)
		{
			bool active = object_get_function_value(contrail->object_index, contrail->density_function_reference, &contrail->density);

			if (active != TEST_FLAG(contrail->flags, _contrail_active_bit))
			{
				real density = contrail->density;

				contrail->density = 0.0f;
				contrail_add_points(contrail_index, 1, true);
				contrail->density = density;
			}

			SET_FLAG(contrail->flags, _contrail_active_bit, active);

			if (active)
			{
				contrail_add_points(contrail_index, contrail_compute_new_point_count(contrail_index, dt), true);
			}
		}

		if (contrail_dt > 0.0f && (contrail_definition->texture_animation_u > 0.0f || contrail_definition->texture_animation_v > 0.0f))
		{
			real remaining_dt = contrail_dt;
			real frame_period = 1.0f;

			if (contrail_definition->frames_per_second > 0.0f)
			{
				frame_period = 1.0f / contrail_scale_value(contrail->density, contrail_definition->frames_per_second, contrail_definition->scale_flags, _contrail_animation_rate_scales_bit);
			}
			else
			{
				contrail->frame_time += remaining_dt;
				remaining_dt = 0.0f;
			}

			while (remaining_dt > 0.0f)
			{
				real frame_span = frame_period - contrail->frame_time;

				if (remaining_dt >= frame_span)
				{
					contrail_next_frame(contrail);
					remaining_dt -= frame_span;
				}
				else
				{
					contrail->frame_time += remaining_dt;
					remaining_dt = 0.0f;
				}
			}

			contrail->texture_offset_u -= contrail_scale_value(contrail->density, contrail_definition->texture_animation_u, contrail_definition->scale_flags, _contrail_texture_animation_u_bit) * contrail_dt;
			contrail->texture_offset_v += contrail_scale_value(contrail->density, contrail_definition->texture_animation_v, contrail_definition->scale_flags, _contrail_texture_animation_v_bit) * contrail_dt;
		}

		contrail_update_points(contrail_index, dt);

		{
			short instance_index;

			for (instance_index = 0; instance_index < MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
			{
				match_assert(THIS_FILE, 327, ((contrail->contrail_point_counts[instance_index])>0) == (contrail->first_contrail_point_indices[instance_index]!=NONE));

				if (contrail->first_contrail_point_indices[instance_index] != NONE)
				{
					break;
				}
			}

			contrail_verify(contrail_index);

			if (instance_index == MAXIMUM_INSTANCES_PER_CONTRAIL && contrail->object_index == NONE)
			{
				contrail_delete(contrail_index);
			}
		}
	}
}

real contrail_scale_random_value(real density, real lower_bound, real upper_bound, unsigned long scale_flags, short first_bit_index)
{
	real scaled_lower_bound = contrail_scale_value(density, lower_bound, scale_flags, first_bit_index);
	real scaled_range = contrail_scale_value(density, upper_bound - lower_bound, scale_flags, first_bit_index + 1);

	return _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 360, 0.0f, scaled_range) + scaled_lower_bound;
}

/* ---------- private code */

static void contrail_next_frame(contrail_datum *contrail)
{
	contrail_definition const *contrail_definition = contrail_definition_get(contrail->definition_index);

	contrail->frame_time = 0.0f;

	if (contrail_definition->bitmap.index != NONE)
	{
		bitmap_group const *bitmap_group = bitmap_group_get(contrail_definition->bitmap.index);

		contrail->frame_index++;

		if (contrail->sequence_index < 0
			|| contrail->sequence_index >= bitmap_group->sequences.count
			|| contrail->frame_index < 0
			|| contrail->frame_index >= TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, contrail->sequence_index, bitmap_group_sequence)->bitmap_count)
		{
			contrail->sequence_index = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 381, contrail_definition->first_sequence_index, contrail_definition->first_sequence_index + contrail_definition->sequence_count);
			contrail->frame_index = 0;
		}
	}
	else
	{
		contrail->frame_index = 0;
		contrail->sequence_index = 0;
	}
}

static short contrail_compute_new_point_count(long contrail_index, real dt)
{
	contrail_datum *contrail = contrail_get(contrail_index);
	contrail_definition const *contrail_definition = contrail_definition_get(contrail->definition_index);
	short new_point_count = 0;
	real time_between_points = 1.0f / contrail_scale_value(contrail->density, contrail_definition->point_generation_rate, contrail_definition->scale_flags, _contrail_point_generation_rate_bit);

	while (dt != 0.0f)
	{
		if (dt >= contrail->time_until_point)
		{
			dt -= contrail->time_until_point;
			contrail->time_until_point = time_between_points;
			new_point_count++;
		}
		else
		{
			contrail->time_until_point -= dt;
			dt = 0.0f;
		}
	}

	return new_point_count;
}

static void contrail_add_points(long contrail_index, short contrail_point_count, bool force)
{
	contrail_datum *contrail = contrail_get(contrail_index);
	contrail_definition const *definition = contrail_definition_get(contrail->definition_index);

	if (contrail_point_count)
	{
		object_marker markers[MAXIMUM_INSTANCES_PER_CONTRAIL];
		object_datum const *object = object_get(contrail->object_index);
		short marker_count = object_get_markers_by_string_id(
			contrail->object_index,
			TAG_BLOCK_GET_ELEMENT(&((object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index))->object.attachments, contrail->attachment_index, object_attachment_definition)->marker_name,
			markers,
			MAXIMUM_INSTANCES_PER_CONTRAIL);

		if (marker_count > 0)
		{
			short instance_index;
			real velocity = contrail_scale_random_value(contrail->density, definition->point_velocity_lower_bound, definition->point_velocity_upper_bound, definition->scale_flags, _contrail_point_velocity_bit);
			real cone_angle = contrail_scale_value(contrail->density, definition->point_velocity_cone_angle, definition->scale_flags, _contrail_point_velocity_cone_angle_bit);
			real inherited_velocity_fraction = contrail_scale_value(contrail->density, definition->point_inherited_velocity_fraction, definition->scale_flags, _contrail_point_velocity_fraction_bit);

			for (instance_index = 0; instance_index < marker_count; instance_index++)
			{
				object_marker const *marker = &markers[instance_index];
				contrail_point_datum const *first_contrail_point;
				short instance_contrail_point_count;

				if (contrail->first_contrail_point_indices[instance_index] != NONE)
				{
					first_contrail_point = contrail_point_get(contrail->first_contrail_point_indices[instance_index]);
					instance_contrail_point_count = contrail_point_count;
				}
				else
				{
					first_contrail_point = NULL;
					instance_contrail_point_count = 1;
				}

				if (!first_contrail_point || csmemcmp(&marker->matrix.position, &first_contrail_point->position, sizeof(real_point3d)) || force)
				{
					short instance_contrail_point_index;

					for (instance_contrail_point_index = 1; instance_contrail_point_index <= instance_contrail_point_count; instance_contrail_point_index++)
					{
						long contrail_point_index = datum_new(contrail_point_data);

						if (contrail_point_index != NONE)
						{
							contrail_point_datum *point = contrail_point_get(contrail_point_index);

							point->flags = FLAG(_contrail_point_new_bit) | FLAG(_contrail_point_transitioning_bit);
							point->state_index = NONE;
							point->time = 0.0f;
							point->delta = 0.0f;
							point->density = contrail->density;
							{
								real_vector3d direction;
								real_vector3d object_velocity;

								_random_vector_in_cone3d(get_local_random_seed_address(), NULL, THIS_FILE, 491, &marker->matrix.forward, 0.0f, cone_angle, &direction);
								point->position = marker->matrix.position;
								scenario_location_from_point(&point->location, &point->position);
								object_get_velocities(contrail->object_index, &object_velocity, NULL);
								point->velocity.i = velocity * direction.i + inherited_velocity_fraction * object_velocity.i;
								point->velocity.j = velocity * direction.j + inherited_velocity_fraction * object_velocity.j;
								point->velocity.k = velocity * direction.k + inherited_velocity_fraction * object_velocity.k;

								if (instance_contrail_point_index < instance_contrail_point_count)
								{
									real t = (real)instance_contrail_point_index / (real)instance_contrail_point_count;
									real one_minus_t = 1.0f - t;
									real_point3d interpolated_position;

									match_assert_valid_real(THIS_FILE, 517, t);
									point->density = t * point->density + one_minus_t * first_contrail_point->density;
									interpolated_position.x = t * point->position.x + one_minus_t * first_contrail_point->position.x;
									interpolated_position.y = t * point->position.y + one_minus_t * first_contrail_point->position.y;
									interpolated_position.z = t * point->position.z + one_minus_t * first_contrail_point->position.z;
									scenario_location_from_line(&point->location, &point->location, &point->position, &interpolated_position);
									point->position = interpolated_position;
									point->velocity.i = t * point->velocity.i + one_minus_t * first_contrail_point->velocity.i;
									point->velocity.j = t * point->velocity.j + one_minus_t * first_contrail_point->velocity.j;
									point->velocity.k = t * point->velocity.k + one_minus_t * first_contrail_point->velocity.k;
								}

								point->next_contrail_point_index = contrail->first_contrail_point_indices[instance_index];
								contrail->contrail_point_counts[instance_index] += 1;
								contrail->first_contrail_point_indices[instance_index] = contrail_point_index;
							}
						}
					}
				}
			}
		}
	}
}

static void contrail_update_points(long contrail_index, real dt)
{
	contrail_datum *contrail = contrail_get(contrail_index);
	contrail_definition const *contrail_definition = contrail_definition_get(contrail->definition_index);
	short instance_index;

	for (instance_index = 0; instance_index < MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
	{
		long point_indices[MAXIMUM_CONTRAIL_POINTS_PER_MAP];
		contrail_point_datum *final_point = NULL;
		short point_count = 0;
		long contrail_point_index = contrail->first_contrail_point_indices[instance_index];

		while (contrail_point_index != NONE)
		{
			contrail_point_datum *point = contrail_point_get(contrail_point_index);

			if (!TEST_FLAG(point->flags, _contrail_point_living_dead_bit))
			{
				point->time += point->delta * dt;

				while (point->delta == 0.0f || point->time > 1.0f)
				{
					if (TEST_FLAG(point->flags, _contrail_point_transitioning_bit))
					{
						contrail_point_state const *state = TAG_BLOCK_GET_ELEMENT(&contrail_definition->states, point->state_index + 1, contrail_point_state);

						point->state_index += 1;
						point->time = 0.0f;
						point->delta = contrail_scale_random_value(point->density, state->duration_lower_bound, state->duration_upper_bound, state->scale_flags, _contrail_state_duration_bit);

						if (point->delta != 0.0f)
						{
							point->delta = 1.0f / point->delta;
						}

						SET_FLAG(point->flags, _contrail_point_transitioning_bit, false);
					}
					else if (point->state_index + 1 < contrail_definition->states.count)
					{
						contrail_point_state const *state = TAG_BLOCK_GET_ELEMENT(&contrail_definition->states, point->state_index, contrail_point_state);

						point->time = 0.0f;
						point->delta = contrail_scale_random_value(point->density, state->transition_duration_lower_bound, state->transition_duration_upper_bound, state->scale_flags, _contrail_state_transition_duration_bit);

						if (point->delta != 0.0f)
						{
							point->delta = 1.0f / point->delta;
						}

						SET_FLAG(point->flags, _contrail_point_transitioning_bit, true);
					}
					else
					{
						SET_FLAG(point->flags, _contrail_point_living_dead_bit, true);
						break;
					}
				}
			}

			if (TEST_FLAG(point->flags, _contrail_point_new_bit))
			{
				SET_FLAG(point->flags, _contrail_point_new_bit, false);
			}
			else if (!TEST_FLAG(point->flags, _contrail_point_living_dead_bit))
			{
				contrail_point_state const *state = TAG_BLOCK_GET_ELEMENT(&contrail_definition->states, point->state_index, contrail_point_state);

				if (state->physics.index != NONE)
				{
					point_physics_update(
						0,
						point_physics_definition_get(state->physics.index),
						&point->location,
						NONE,
						&point->position,
						&point->velocity,
						NULL,
						NULL,
						NULL,
						0.5f * state->width,
						dt);
				}
			}

			final_point = point;
			point_indices[point_count++] = contrail_point_index;
			contrail_point_index = point->next_contrail_point_index;
		}

		while (point_count-- > 1)
		{
			contrail_point_datum const *last_point = contrail_point_get(point_indices[point_count]);
			contrail_point_datum *previous_point = contrail_point_get(point_indices[point_count - 1]);

			if (TEST_FLAG(last_point->flags, _contrail_point_living_dead_bit)
				&& TEST_FLAG(previous_point->flags, _contrail_point_living_dead_bit)
				&& last_point->next_contrail_point_index == NONE)
			{
				previous_point->next_contrail_point_index = NONE;
				contrail->contrail_point_counts[instance_index] -= 1;
				datum_delete(contrail_point_data, point_indices[point_count]);
			}
			else
			{
				break;
			}
		}

		if (contrail->contrail_point_counts[instance_index] == 1)
		{
			contrail_point_datum const *point = contrail_point_get(contrail->first_contrail_point_indices[instance_index]);

			if (TEST_FLAG(point->flags, _contrail_point_living_dead_bit))
			{
				datum_delete(contrail_point_data, contrail->first_contrail_point_indices[instance_index]);
				contrail->first_contrail_point_indices[instance_index] = NONE;
				contrail->contrail_point_counts[instance_index] = 0;
			}
		}
	}
}

#ifdef DEBUG
static void contrail_verify(long contrail_index)
{
	contrail_datum const *contrail = contrail_get(contrail_index);

	if (contrail->object_index != NONE)
	{
		object_datum const *object = object_get(contrail->object_index);
		long attachment_count;
		s_object_attachment const *attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(contrail->object_index, object, &object->object.attachments, sizeof(s_object_attachment), &attachment_count);

		match_vassert(THIS_FILE, 709, contrail->attachment_index >= 0 && contrail->attachment_index < attachment_count,
			csnzprintf(temporary, sizeof(temporary), "contrail %s attachment index %d is outside the valid range [0, %d).", tag_get_name(contrail->definition_index), contrail->attachment_index, attachment_count));
		match_vassert(THIS_FILE, 710, attachments[contrail->attachment_index].attachment_index == contrail_index,
			csnzprintf(temporary, sizeof(temporary), "contrail %s (%ld) has an object that thinks it's attached to %ld", tag_get_name(contrail->definition_index), contrail_index, attachments[contrail->attachment_index].attachment_index));
	}

	for (long instance_index = 0; instance_index < MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
	{
		short point_count = 0;
		long contrail_point_index = contrail->first_contrail_point_indices[instance_index];

		while (contrail_point_index != NONE)
		{
			contrail_point_datum const *point = contrail_point_get(contrail_point_index);

			point_count += 1;
			contrail_point_index = point->next_contrail_point_index;
		}

		match_vassert(THIS_FILE, 730, point_count == contrail->contrail_point_counts[instance_index],
			csnzprintf(temporary, sizeof(temporary), "contrail %s thinks it has %d points but really it has %d", tag_get_name(contrail->definition_index), contrail->contrail_point_counts[instance_index], point_count));
	}
}
#endif

static void contrail_delete_points(long contrail_index)
{
	contrail_datum *contrail = contrail_get(contrail_index);
	short instance_index;

	for (instance_index = 0; instance_index < MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
	{
		long contrail_point_index = contrail->first_contrail_point_indices[instance_index];

		while (contrail_point_index != NONE)
		{
			long next_contrail_point_index = contrail_point_get(contrail_point_index)->next_contrail_point_index;

			datum_delete(contrail_point_data, contrail_point_index);
			contrail_point_index = next_contrail_point_index;
		}

		contrail->contrail_point_counts[instance_index] = 0;
		contrail->first_contrail_point_indices[instance_index] = NONE;
	}
}
