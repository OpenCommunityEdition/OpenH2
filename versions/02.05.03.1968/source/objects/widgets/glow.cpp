/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/glow.h"
#include "objects/widgets/glow_definitions.h"
#include "rasterizer/rasterizer_widgets.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\objects\\widgets\\glow.cpp"

enum
{
	MAXIMUM_GLOWS_PER_MAP = 8,
	MAXIMUM_MARKERS_PER_GLOW_EFFECT = 5,
	MAXIMUM_PARTICLES_PER_GLOW_EFFECT = 64,
	MAXIMUM_GLOW_PARTICLES_PER_MAP = 512
};

#define MINIMUM_TRAILING_PARTICLE_GENERATION_FREQUENCY 0.01f
#define NUMBER_OF_TRAVERSAL_POINTS 4

enum
{
	_glow_particle_traversal_direction_negative_bit = 0,
	_glow_particle_is_trailing_particle_bit,
	NUMBER_OF_GLOW_PARTICLE_FLAGS,
};

/* ---------- macros */

#define glow_get(index) ((glow_datum *)datum_get(glow_globals.glow_data, (index)))
#define glow_try_and_get(index) ((glow_datum *)datum_try_and_get(glow_globals.glow_data, (index)))
#define glow_particle_get(index) ((glow_particle *)datum_get(glow_globals.glow_particle_data, (index)))
#define glow_particle_try_and_get(index) ((glow_particle *)datum_try_and_get(glow_globals.glow_particle_data, (index)))

/* ---------- types */

struct glow_particle
{
	short identifier;
	short parent_marker_index;
	long index;
	real initial_angle;
	real_argb_color color;
	real distance_to_object;
	real initial_size;
	real present_size;
	real t;
	real_point3d position;
	real_vector3d initial_velocity;
	real_vector3d present_velocity;
	short ticks_in_existence;
	short lifetime;
	unsigned long flags;
	real fade;
	glow_particle *next;
	glow_particle *previous;
};

struct glow_datum
{
	short identifier;
	bool initialized;
	short number_of_markers;
	object_marker markers[MAXIMUM_MARKERS_PER_GLOW_EFFECT];
	long definition_index;
	short bitmap_dimension;
	short marker_order[MAXIMUM_MARKERS_PER_GLOW_EFFECT];
	real total_time;
	real marker_time_index[MAXIMUM_MARKERS_PER_GLOW_EFFECT];
	short number_of_particles;
	glow_particle *head_particle;
	glow_particle *tail_particle;
	short accumulated_trailing_particle_generation_ticks;
};

/* ---------- prototypes */

static void glow_update(glow_datum *glow, long object_index);
static void glow_trailing_particle_update_color(glow_datum *glow, glow_particle *particle);
static void glow_trailing_particle_update_size(glow_datum *glow, glow_particle *particle);
static void glow_trailing_particle_update_velocity(glow_datum *glow, glow_particle *particle);
static void glow_trailing_particle_update_position(glow_datum *glow, glow_particle *particle, real elapsed_time);
static void glow_trailing_particle_age(glow_datum *glow, glow_particle *particle);
static void glow_normal_particle_update_color(long object_index, glow_datum *glow, glow_particle *particle);
static void glow_normal_particle_update_size(long object_index, glow_datum *glow, glow_particle *particle);
static void glow_normal_particle_update_position(long object_index, glow_datum *glow, glow_particle *particle, real elapsed_time, real rotation_per_unit_t);
static void glow_particles_initialize(glow_datum *glow);
static glow_particle *glow_normal_particle_new(glow_datum *glow, short index, short total);
static glow_particle *glow_trailing_particle_new(glow_datum *glow);
static glow_particle *glow_particle_new(glow_datum *glow);
static void get_particle_world_position(glow_datum const *glow, glow_particle *particle, real rotation_per_unit_t);
static void update_parent_marker_index_for_time(glow_datum const *glow, glow_particle *particle);

/* ---------- globals */

struct
{
	s_data_array *glow_data;
	s_data_array *glow_particle_data;
} glow_globals;

/* ---------- public code */

void glow_initialize(void)
{
	bool success = false;

	if (!glow_globals.glow_data)
	{
		glow_globals.glow_data = game_state_data_new(
			"glow",
			MAXIMUM_GLOWS_PER_MAP,
			sizeof(glow_datum));

		if (glow_globals.glow_data)
		{
			if (!glow_globals.glow_particle_data)
			{
				glow_globals.glow_particle_data = game_state_data_new(
					"glow particles",
					MAXIMUM_GLOW_PARTICLES_PER_MAP,
					sizeof(glow_particle));

				if (glow_globals.glow_particle_data)
				{
					success = true;
				}
				else
				{
					error(_error_silent, "could not allocate glow particle data array");
				}
			}
		}
		else
		{
			error(_error_silent, "could not allocate glow data array");
		}
	}

	if (!success)
	{
		glow_dispose();
	}
}

void glow_dispose(void)
{
	return;
}

void glow_initialize_for_new_map(void)
{
	if (glow_globals.glow_data)
	{
		data_make_valid(glow_globals.glow_data);
	}

	if (glow_globals.glow_particle_data)
	{
		data_make_valid(glow_globals.glow_particle_data);
	}
}

void glow_dispose_from_old_map(void)
{
	if (glow_globals.glow_data)
	{
		data_make_invalid(glow_globals.glow_data);
	}

	if (glow_globals.glow_particle_data)
	{
		data_make_invalid(glow_globals.glow_particle_data);
	}
}

long glow_new(long glow_definition_index)
{
	long glow_index = NONE;

	if (glow_definition_index != NONE)
	{
		glow_index = datum_new(glow_globals.glow_data);

		if (glow_index != NONE)
		{
			glow_datum *glow = glow_get(glow_index);
			glow_definition *definition = glow_definition_get(glow_definition_index);
			bitmap_group *bitmap_group = bitmap_group_get(definition->texture.index);

			if (bitmap_group->type == _bitmap_group_type_sprites)
			{
				bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(
					&TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, 0, bitmap_group_sequence)->sprites,
					0,
					bitmap_group_sprite);
				bitmap_data *bitmap = bitmap_group_get_bitmap_from_sequence(
					definition->texture.index,
					0,
					sprite->bitmap_index);

				glow->definition_index = glow_definition_index;
				glow->number_of_particles = definition->number_of_particles;
				glow->bitmap_dimension = (short)((sprite->bounds.x1 - sprite->bounds.x0) * bitmap->width);
			}
		}
	}

	return glow_index;
}

void glow_delete(long glow_index)
{
	glow_datum *glow = glow_get(glow_index);
	glow_particle *particle = glow->head_particle;

	while (particle)
	{
		glow_particle *next = particle->next;

		datum_delete(glow_globals.glow_particle_data, particle->index);
		particle = next;
	}

	datum_delete(glow_globals.glow_data, glow_index);
}

void glow_submit(long object_index, long widget_index, render_lighting const *lighting, render_animation const *animation)
{
	if (object_index != NONE && widget_index != NONE)
	{
		glow_update(glow_get(widget_index), object_index);
		glow_render(object_index, widget_index);
	}
}

static void glow_update(glow_datum *glow, long object_index)
{
	glow_definition *definition = glow_definition_get(glow->definition_index);

	if (definition)
	{
		glow->number_of_markers = object_get_markers_by_name(
			object_index,
			definition->attachment_marker,
			glow->markers,
			MAXIMUM_MARKERS_PER_GLOW_EFFECT);

		if (!glow->initialized && glow->number_of_markers > 1)
		{
			short present_marker_index;
			short other_marker_index;
			short next_marker[MAXIMUM_MARKERS_PER_GLOW_EFFECT];

			for (present_marker_index = 0; present_marker_index < glow->number_of_markers; present_marker_index++)
			{
				short best_next_marker_index = NONE;
				real best_dot_product = 0.0f;

				for (other_marker_index = 0; other_marker_index < glow->number_of_markers; other_marker_index++)
				{
					if (present_marker_index != other_marker_index)
					{
						object_marker *present_marker = &glow->markers[present_marker_index];
						object_marker *other_marker = &glow->markers[other_marker_index];
						real_vector3d forward;
						real dot_product;

						vector_from_points3d(&present_marker->matrix.position, &other_marker->matrix.position, &forward);
						normalize3d(&forward);
						dot_product = dot_product3d(&present_marker->matrix.forward, &forward);

						if (dot_product > best_dot_product)
						{
							best_next_marker_index = other_marker_index;
							best_dot_product = dot_product;
						}
					}
				}

				next_marker[present_marker_index] = best_next_marker_index;
			}

			{
				short order_index = glow->number_of_markers;

				other_marker_index = NONE;

				while (--order_index >= 0)
				{
					present_marker_index = glow->number_of_markers;

					while (--present_marker_index >= 0)
					{
						if (next_marker[present_marker_index] == other_marker_index)
						{
							glow->marker_order[order_index] = present_marker_index;
							break;
						}
					}

					other_marker_index = present_marker_index;
				}
			}

			glow->total_time = 0.0f;
			glow->marker_time_index[0] = 0.0f;

			{
				short segment_index;

				for (segment_index = 0; segment_index < glow->number_of_markers - 1; segment_index++)
				{
					short present_marker_index = glow->marker_order[segment_index];
					short next_marker_index = glow->marker_order[segment_index + 1];
					object_marker *present_marker = &glow->markers[present_marker_index];
					object_marker *marker = &glow->markers[next_marker_index];
					real_point3d p0 = present_marker->matrix.position;
					real_point3d p1 = marker->matrix.position;
					real_vector3d segment;
					real segment_length;

					vector_from_points3d(&p0, &p1, &segment);
					segment_length = magnitude3d(&segment);
					glow->total_time += segment_length;
					glow->marker_time_index[segment_index + 1] = glow->total_time;
				}
			}

			glow_particles_initialize(glow);
			glow->accumulated_trailing_particle_generation_ticks = 0;
			glow->initialized = true;
		}
		else
		{
			real effect_translational_velocity;
			real rotation_per_unit_t;

			if (glow->number_of_markers > 1)
			{
				real effect_rotational_velocity = definition->glow_effect_rotational_velocity;

				if (definition->effect_rotational_velocity_attachment_index != NONE)
				{
					real magnitude;
					real scale;

					if (object_get_function_value(object_index, definition->effect_rotational_velocity_attachment_index, &magnitude))
					{
					}
					else
					{
						magnitude = 0.0f;
					}

					scale = (definition->glow_effect_rotational_velocity_scale_upper_bound - definition->glow_effect_rotational_velocity_scale_lower_bound) * magnitude +
						definition->glow_effect_rotational_velocity_scale_lower_bound;
					effect_rotational_velocity *= scale;
				}

				effect_translational_velocity = definition->glow_effect_translational_velocity;

				if (definition->effect_translational_velocity_attachment_index != NONE)
				{
					real magnitude;
					real scale;

					if (object_get_function_value(object_index, definition->effect_translational_velocity_attachment_index, &magnitude))
					{
					}
					else
					{
						magnitude = 0.0f;
					}

					scale = (definition->glow_effect_translational_velocity_scale_upper_bound - definition->glow_effect_translational_velocity_scale_lower_bound) * magnitude +
						definition->glow_effect_translational_velocity_scale_lower_bound;
					effect_translational_velocity *= scale;
				}

				rotation_per_unit_t = effect_rotational_velocity / effect_translational_velocity;
			}

			glow->accumulated_trailing_particle_generation_ticks += game_time_get();

			{
				glow_particle *particle;

				if (glow->number_of_markers > 1)
				{
					for (particle = glow->head_particle; particle; particle = particle->next)
					{
						if (!TEST_FLAG(particle->flags, _glow_particle_is_trailing_particle_bit))
						{
							glow_normal_particle_update_position(
								object_index,
								glow,
								particle,
								render_globals.time_delta_since_tick_sec * effect_translational_velocity,
								rotation_per_unit_t);
							glow_normal_particle_update_color(object_index, glow, particle);
							glow_normal_particle_update_size(object_index, glow, particle);
						}
					}
				}

				for (particle = glow->head_particle; particle; particle = particle->next)
				{
					if (TEST_FLAG(particle->flags, _glow_particle_is_trailing_particle_bit))
					{
						particle->ticks_in_existence += game_time_get();
						glow_trailing_particle_update_color(glow, particle);
						glow_trailing_particle_update_size(glow, particle);
						glow_trailing_particle_update_velocity(glow, particle);
						glow_trailing_particle_update_position(glow, particle, render_globals.time_delta_since_tick_sec);
						glow_trailing_particle_age(glow, particle);
					}
				}
			}

			if (definition->trailing_particle_generation_frequency > MINIMUM_TRAILING_PARTICLE_GENERATION_FREQUENCY)
			{
				real ticks_before_generating_trailing_particle = TICKS_PER_SECOND / definition->trailing_particle_generation_frequency;

				if (ticks_before_generating_trailing_particle < 1.0f)
				{
					ticks_before_generating_trailing_particle = 1.0f;
				}

				while (glow->accumulated_trailing_particle_generation_ticks > ticks_before_generating_trailing_particle)
				{
					glow_particle *particle = glow_trailing_particle_new(glow);

					if (particle)
					{
						glow->number_of_particles++;

						if (glow->tail_particle)
						{
							glow->tail_particle->next = particle;
							particle->previous = glow->tail_particle;
							glow->tail_particle = particle;
						}
						else
						{
							glow->tail_particle = particle;
							glow->head_particle = particle;
						}

						glow->accumulated_trailing_particle_generation_ticks -= (short)ticks_before_generating_trailing_particle;
					}
					else
					{
						match_vassert(THIS_FILE, 550, false, "the map limit for the number of active glow particles has been reached");
						break;
					}
				}
			}
		}
	}
}

static void glow_trailing_particle_update_color(glow_datum *glow, glow_particle *particle)
{
	glow_definition *definition = glow_definition_get(glow->definition_index);

	if (TEST_FLAG(definition->flags, _glow_trailing_particles_fade_over_time_bit))
	{
		particle->fade = 1.0f - (real)particle->ticks_in_existence / particle->lifetime;
		particle->fade = PIN(particle->fade, 0.0f, 1.0f);
	}
	else
	{
		particle->fade = 1.0f;
	}
}

static void glow_trailing_particle_update_size(glow_datum *glow, glow_particle *particle)
{
	glow_definition *definition = glow_definition_get(glow->definition_index);

	if (TEST_FLAG(definition->flags, _glow_trailing_particles_shrink_over_time_bit))
	{
		real scale = 1.0f - (real)particle->ticks_in_existence / particle->lifetime;

		scale = MAX(0.0f, scale);
		particle->present_size = scale * particle->initial_size;
	}
}

static void glow_trailing_particle_update_velocity(glow_datum *glow, glow_particle *particle)
{
	glow_definition *definition = glow_definition_get(glow->definition_index);

	if (TEST_FLAG(definition->flags, _glow_trailing_particles_slow_over_time_bit))
	{
		real scale = 1.0f - (real)particle->ticks_in_existence / particle->lifetime;

		scale = MAX(0.0f, scale);
		particle->present_velocity.i = scale * particle->initial_velocity.i;
		particle->present_velocity.j = scale * particle->initial_velocity.j;
		particle->present_velocity.k = scale * particle->initial_velocity.k;
	}
	else
	{
		particle->present_velocity = particle->initial_velocity;
	}
}

static void glow_trailing_particle_update_position(glow_datum *glow, glow_particle *particle, real elapsed_time)
{
	particle->position.x += elapsed_time * particle->present_velocity.i;
	particle->position.y += elapsed_time * particle->present_velocity.j;
	particle->position.z += elapsed_time * particle->present_velocity.k;
}

static void glow_trailing_particle_age(glow_datum *glow, glow_particle *particle)
{
	if (particle->ticks_in_existence > particle->lifetime)
	{
		glow_particle *previous_particle = particle->previous;
		glow_particle *next_particle = particle->next;

		if (previous_particle)
		{
			previous_particle->next = next_particle;
		}
		else
		{
			glow->head_particle = next_particle;
		}

		if (next_particle)
		{
			next_particle->previous = previous_particle;
		}
		else
		{
			glow->tail_particle = previous_particle;
		}

		datum_delete(glow_globals.glow_particle_data, particle->index);
		glow->number_of_particles--;
	}
}

static void glow_normal_particle_update_color(long object_index, glow_datum *glow, glow_particle *particle)
{
	glow_definition *definition = glow_definition_get(glow->definition_index);

	if (definition->color_attachment_index != NONE)
	{
		real magnitude;

		if (object_get_function_value(object_index, definition->color_attachment_index, &magnitude))
		{
		}
		else
		{
			magnitude = 0.0f;
		}

		particle->color.red = (definition->color_bound_1.red - definition->color_bound_0.red) * magnitude + definition->color_bound_0.red;
		particle->color.green = (definition->color_bound_1.green - definition->color_bound_0.green) * magnitude + definition->color_bound_0.green;
		particle->color.blue = (definition->color_bound_1.blue - definition->color_bound_0.blue) * magnitude + definition->color_bound_0.blue;
		particle->color.alpha = 1.0f;
	}

	if (TEST_FLAG(definition->flags, _glow_interpolate_color_per_particle_bit))
	{
		particle->color.red = particle->t * definition->color_rate_of_change * (definition->color_bound_1.red - definition->color_bound_0.red) + definition->color_bound_0.red;
		particle->color.green = particle->t * definition->color_rate_of_change * (definition->color_bound_1.green - definition->color_bound_0.green) + definition->color_bound_0.green;
		particle->color.blue = particle->t * definition->color_rate_of_change * (definition->color_bound_1.blue - definition->color_bound_0.blue) + definition->color_bound_0.blue;
		particle->color.alpha = 1.0f;
	}

	{
		real normalized_t = particle->t / glow->total_time;
		real fade_distance = definition->percentage_edge_fade * 0.5f;

		if (normalized_t < fade_distance)
		{
			particle->fade = normalized_t / fade_distance;
		}
		else if (normalized_t > 1.0f - fade_distance)
		{
			particle->fade = (1.0f - normalized_t) / fade_distance;
		}
		else
		{
			particle->fade = 1.0f;
		}

		particle->fade = PIN(particle->fade, 0.0f, 1.0f);
	}
}

static void glow_normal_particle_update_size(long object_index, glow_datum *glow, glow_particle *particle)
{
	particle->present_size = particle->initial_size;
}

static void glow_normal_particle_update_position(long object_index, glow_datum *glow, glow_particle *particle, real elapsed_time, real rotation_per_unit_t)
{
	glow_definition *definition = glow_definition_get(glow->definition_index);
	real magnitude;
	real scale;

	if (definition->distance_to_object_attachment_index != NONE)
	{
		if (object_get_function_value(object_index, definition->distance_to_object_attachment_index, &magnitude))
		{
		}
		else
		{
			magnitude = 0.0f;
		}

		scale = (definition->distance_to_object_scale_upper_bound - definition->distance_to_object_scale_lower_bound) * magnitude +
			definition->distance_to_object_scale_lower_bound;
		particle->distance_to_object = (definition->maximum_distance_glow_particle_to_object - definition->minimum_distance_glow_particle_to_object) * scale +
			definition->minimum_distance_glow_particle_to_object;
	}

	if (TEST_FLAG(particle->flags, _glow_particle_traversal_direction_negative_bit))
	{
		particle->t -= elapsed_time;

		switch (definition->boundary_effect)
		{
		case _glow_effect_boundary_type_wrap:
			while (particle->t < 0.0f)
			{
				particle->t += glow->total_time;
			}
			break;
		case _glow_effect_boundary_type_bounce:
			if (particle->t < 0.0f)
			{
				while (particle->t < 0.0f)
				{
					particle->t += glow->total_time;
				}

				particle->t = glow->total_time - particle->t;
				SET_FLAG(particle->flags, _glow_particle_traversal_direction_negative_bit, false);
			}
			break;
		default:
			match_vassert(THIS_FILE, 825, false, "glow effect received illegal boundary effect");
		}
	}
	else
	{
		particle->t += elapsed_time;

		switch (definition->boundary_effect)
		{
		case _glow_effect_boundary_type_wrap:
			while (particle->t > glow->total_time)
			{
				particle->t -= glow->total_time;
			}
			break;
		case _glow_effect_boundary_type_bounce:
			if (particle->t > glow->total_time)
			{
				while (particle->t > glow->total_time)
				{
					particle->t -= glow->total_time;
				}

				particle->t = glow->total_time - particle->t;
				SET_FLAG(particle->flags, _glow_particle_traversal_direction_negative_bit, true);
			}
			break;
		default:
			match_vassert(THIS_FILE, 854, false, "glow effect received illegal boundary effect");
		}
	}

	get_particle_world_position(glow, particle, rotation_per_unit_t);
}

static void glow_particles_initialize(glow_datum *glow)
{
	glow_definition const *definition = glow_definition_get(glow->definition_index);
	short particle_index;
	bool positive_direction = true;
	glow_particle *particle;
	glow_particle *previous_particle = NULL;

	for (particle_index = 0; particle_index < glow->number_of_particles; particle_index++)
	{
		particle = glow_normal_particle_new(glow, particle_index, glow->number_of_particles);

		if (particle)
		{
			if (TEST_FLAG(definition->flags, _glow_particles_initial_direction_negative_bit))
			{
				SET_FLAG(particle->flags, _glow_particle_traversal_direction_negative_bit, true);
			}

			if (TEST_FLAG(definition->flags, _glow_particles_move_in_both_directions_bit))
			{
				SET_FLAG(particle->flags, _glow_particle_traversal_direction_negative_bit, !positive_direction);
				positive_direction = !positive_direction;
			}

			if (!glow->head_particle)
			{
				glow->head_particle = particle;
			}

			if (previous_particle)
			{
				previous_particle->next = particle;
			}

			particle->previous = previous_particle;
			glow->tail_particle = particle;
			previous_particle = particle;
		}
		else
		{
			break;
		}
	}
}

static glow_particle *glow_normal_particle_new(glow_datum *glow, short index, short total)
{
	glow_definition *definition = glow_definition_get(glow->definition_index);
	glow_particle *particle = NULL;

	particle = glow_particle_new(glow);

	if (particle)
	{
		if (definition->distance_to_object_attachment_index == NONE)
		{
			particle->distance_to_object = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 926, definition->minimum_distance_glow_particle_to_object, definition->maximum_distance_glow_particle_to_object);
		}

		if (definition->particle_size_attachment_index == NONE)
		{
			particle->initial_size = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 933, definition->particle_size_lower_bound, definition->particle_size_upper_bound);
			particle->initial_size = particle->initial_size / glow->bitmap_dimension;
		}

		if (definition->color_attachment_index == NONE && !TEST_FLAG(definition->flags, _glow_interpolate_color_per_particle_bit))
		{
			real color_random = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 942, 0.0f, 1.0f);

			particle->color.alpha = 1.0f;
			particle->color.red = (definition->color_bound_1.red - definition->color_bound_0.red) * color_random + definition->color_bound_0.red;
			particle->color.green = (definition->color_bound_1.green - definition->color_bound_0.green) * color_random + definition->color_bound_0.green;
			particle->color.blue = (definition->color_bound_1.blue - definition->color_bound_0.blue) * color_random + definition->color_bound_0.blue;
		}

		switch (definition->normal_particle_distribution)
		{
		case _glow_particle_distribution_type_random:
			particle->t = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 956, 0.0f, glow->total_time);
			particle->initial_angle = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 957, 0.0f, 2.0f * _pi);
			break;
		case _glow_particle_distribution_type_uniform:
		{
			real normalized_t = (real)index / total;

			particle->t = normalized_t * glow->total_time;
			particle->initial_angle = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 963, 0.0f, 2.0f * _pi);
			break;
		}
		default:
			match_vassert(THIS_FILE, 967, false, NULL);
		}
	}

	return particle;
}

static glow_particle *glow_trailing_particle_new(glow_datum *glow)
{
	glow_particle *particle = NULL;
	glow_definition *definition = glow_definition_get(glow->definition_index);

	particle = glow_particle_new(glow);

	if (particle)
	{
		real scale;

		if (glow->number_of_markers > 1)
		{
			particle->t = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 988, definition->trailing_particle_minimum_normalized_t * glow->total_time, definition->trailing_particle_maximum_normalized_t * glow->total_time);
			get_particle_world_position(glow, particle, 0.0f);
		}
		else
		{
			particle->position = glow->markers[0].matrix.position;
		}

		switch (definition->trailing_particle_distribution)
		{
		case _glow_trailing_particle_emission_vertical:
			particle->initial_velocity.i = 0.0f;
			particle->initial_velocity.j = 0.0f;
			particle->initial_velocity.k = 1.0f;
			break;
		case _glow_trailing_particle_emission_normal:
			particle->initial_velocity = glow->markers[particle->parent_marker_index].matrix.up;
			break;
		case _glow_trailing_particle_emission_random:
			particle->initial_velocity.i = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 1010, -1.0f, 1.0f);
			particle->initial_velocity.j = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 1011, -1.0f, 1.0f);
			particle->initial_velocity.k = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 1012, -1.0f, 1.0f);
			normalize3d(&particle->initial_velocity);
			break;
		default:
			match_vassert(THIS_FILE, 1018, false, "unknown trailing particle distribution?");
		}

		scale = definition->trailing_particle_velocity / TICKS_PER_SECOND;
		particle->initial_velocity.i *= scale;
		particle->initial_velocity.j *= scale;
		particle->initial_velocity.k *= scale;
		particle->initial_size = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 1029, definition->particle_size_lower_bound, definition->particle_size_upper_bound);
		particle->initial_size = particle->initial_size / glow->bitmap_dimension;
		particle->lifetime = (short)(definition->trailing_particle_lifetime * TICKS_PER_SECOND);
		scale = (_real_random_range(get_global_local_random_seed_address(), THIS_FILE, 1034, 0.0f, 1.0f));
		particle->color.alpha = 1.0f;
		particle->color.red = (definition->color_bound_1.red - definition->color_bound_0.red) * scale + definition->color_bound_0.red;
		particle->color.green = (definition->color_bound_1.green - definition->color_bound_0.green) * scale + definition->color_bound_0.green;
		particle->color.blue = (definition->color_bound_1.blue - definition->color_bound_0.blue) * scale + definition->color_bound_0.blue;
		SET_FLAG(particle->flags, _glow_particle_is_trailing_particle_bit, true);
	}

	return particle;
}

static glow_particle *glow_particle_new(glow_datum *glow)
{
	glow_particle *particle = NULL;
	long particle_index = datum_new(glow_globals.glow_particle_data);

	if (particle_index != NONE)
	{
		particle = glow_particle_get(particle_index);
		particle->index = particle_index;
	}

	return particle;
}

static void get_particle_world_position(glow_datum const *glow, glow_particle *particle, real rotation_per_unit_t)
{
	real_point3d traversal_points[NUMBER_OF_TRAVERSAL_POINTS];
	real_vector3d traversal_up_vectors[NUMBER_OF_TRAVERSAL_POINTS];
	real_vector3d traversal_left_vectors[NUMBER_OF_TRAVERSAL_POINTS];
	real traversal_time_indices[NUMBER_OF_TRAVERSAL_POINTS];

	update_parent_marker_index_for_time(glow, particle);

	match_assert(THIS_FILE, 1116, glow->number_of_markers >= 4);

	{
		short marker_index;
		short traversal_marker_index;
		short start_marker_index = particle->parent_marker_index;
		short end_marker_index = particle->parent_marker_index + 1;

		while (end_marker_index - start_marker_index + 1 < NUMBER_OF_TRAVERSAL_POINTS)
		{
			if (start_marker_index > 0)
			{
				start_marker_index--;
			}

			if (end_marker_index < glow->number_of_markers - 1)
			{
				end_marker_index++;
			}
		}

		for (marker_index = 0; marker_index < NUMBER_OF_TRAVERSAL_POINTS; marker_index++)
		{
			traversal_marker_index = glow->marker_order[start_marker_index + marker_index];

			traversal_points[marker_index] = glow->markers[traversal_marker_index].matrix.position;
			traversal_up_vectors[marker_index] = glow->markers[traversal_marker_index].matrix.up;
			cross_product3d(
				&glow->markers[traversal_marker_index].matrix.up,
				&glow->markers[traversal_marker_index].matrix.forward,
				&traversal_left_vectors[marker_index]);
			traversal_time_indices[marker_index] = glow->marker_time_index[start_marker_index + marker_index];
		}
	}

	nonuniform_cubic_spline_vector3d(
		(real_vector3d *)&particle->position,
		(real_vector3d *)&traversal_points[0],
		(real_vector3d *)&traversal_points[1],
		(real_vector3d *)&traversal_points[2],
		(real_vector3d *)&traversal_points[3],
		traversal_time_indices[0],
		traversal_time_indices[1],
		traversal_time_indices[2],
		traversal_time_indices[3],
		particle->t);

	if (particle->distance_to_object > 0.0f)
	{
		real_vector3d u;
		real_vector3d v;

		nonuniform_cubic_spline_vector3d(
			&u,
			&traversal_up_vectors[0],
			&traversal_up_vectors[1],
			&traversal_up_vectors[2],
			&traversal_up_vectors[3],
			traversal_time_indices[0],
			traversal_time_indices[1],
			traversal_time_indices[2],
			traversal_time_indices[3],
			particle->t);
		nonuniform_cubic_spline_vector3d(
			&v,
			&traversal_left_vectors[0],
			&traversal_left_vectors[1],
			&traversal_left_vectors[2],
			&traversal_left_vectors[3],
			traversal_time_indices[0],
			traversal_time_indices[1],
			traversal_time_indices[2],
			traversal_time_indices[3],
			particle->t);

		{
			real distance_to_object = particle->distance_to_object;
			real theta = rotation_per_unit_t * particle->t + particle->initial_angle;
			real sine_theta = sine(theta);
			real cosine_theta = cosine(theta);

			particle->position.x += u.i * distance_to_object * sine_theta + v.i * distance_to_object * cosine_theta;
			particle->position.y += u.j * distance_to_object * sine_theta + v.j * distance_to_object * cosine_theta;
			particle->position.z += u.k * distance_to_object * sine_theta + v.k * distance_to_object * cosine_theta;
		}
	}
}

static void update_parent_marker_index_for_time(glow_datum const *glow, glow_particle *particle)
{
	short marker_index;

	match_assert(THIS_FILE, 1084, glow->number_of_markers > 1);

	for (marker_index = 0; marker_index < glow->number_of_markers - 1; marker_index++)
	{
		match_assert(THIS_FILE, 1088, glow->marker_time_index[marker_index]<=particle->t);

		if (glow->marker_time_index[marker_index + 1] > particle->t)
		{
			break;
		}
	}

	match_assert(THIS_FILE, 1096, marker_index<glow->number_of_markers-1);

	marker_index = PIN(marker_index, 0, glow->number_of_markers - 1);
	particle->parent_marker_index = marker_index;
}

void glow_render(long object_index, long widget_index)
{
}
