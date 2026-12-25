/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "game/materials.h"
#include "math/function_definitions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/widgets/liquid.h"
#include "objects/widgets/liquid_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_light_volumes.h"
#include "rasterizer/rasterizer_liquid.h"
#include "render/render.h"
#include "sound/game_sound.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\rasterizer_liquid.cpp"

enum
{
	k_maximum_sprites_per_liquid_arc = 257,
	k_maximum_instances_per_liquid_arc = 8
};

/* ---------- prototypes */

static long rasterizer_liquid_arc_build_sprites(bool low_detail, long random_seed, s_liquid_arc const *arc, s_liquid_state const *state, real_matrix4x3 const *markers, long marker_count, real range_scale, s_light_volume_sprite *sprites);

/* ---------- globals */

static s_liquid_state default_liquid_state;
static bool default_liquid_state_initialized;

/* ---------- public code */

void rasterizer_liquid_state_initialize(s_liquid_state *state)
{
	long octave;

	match_assert(THIS_FILE, 67, state);

	csmemset(state, 0, sizeof(*state));
	for (octave = 0; octave < k_maximum_octaves_per_liquid_arc; octave++)
	{
		state->octave_seeds[octave] = _random(get_local_random_seed_address(), NULL, THIS_FILE, 72);
	}

	state->instance_rotation = _real_random(get_local_random_seed_address(), NULL, THIS_FILE, 75);
	state->time = _real_random(get_local_random_seed_address(), NULL, THIS_FILE, 76);
}

void rasterizer_liquid_state_update(s_liquid_state *state, s_liquid_arc const *arc, real dt)
{
	long sprite_count = (4 << arc->sprite_count) + 1;
	long octave_count = arc->sprite_count + 2;

	match_assert(THIS_FILE, 89, IN_RANGE(sprite_count, 2, k_maximum_sprites_per_liquid_arc));
	match_assert(THIS_FILE, 90, IN_RANGE(octave_count, 0, k_maximum_octaves_per_liquid_arc));

	if (!state)
	{
		state = &default_liquid_state;
		/* an original bug: this should be !default_liquid_state_initialized; the default state never gets its random seeds */
		if (default_liquid_state_initialized)
		{
			rasterizer_liquid_state_initialize(state);
			default_liquid_state_initialized = true;
		}
	}

	if (dt > 0.0f)
	{
		for (long octave = 0; octave < octave_count; octave++)
		{
			match_assert(THIS_FILE, 109, (1<<octave)<=(sprite_count - 1));

			if (arc->octave_frequencies[octave] > 0.0f)
			{
				state->octave_phases[octave] += dt * arc->octave_frequencies[octave];
				if (state->octave_phases[octave] >= 1.0f)
				{
					state->octave_phases[octave] -= floorf(state->octave_phases[octave]);
					state->octave_seeds[octave]++;
				}
			}
		}

		if (arc->instance_rotation_period != 0.0f)
		{
			state->instance_rotation += dt / arc->instance_rotation_period;
		}
		state->time += dt;
	}
}

void rasterizer_liquid_draw(byte *render_data)
{
	s_liquid_render_data const *data = (s_liquid_render_data const *)render_data;

	if (data->definition_index != NONE)
	{
		liquid_definition const *definition = (liquid_definition const *)tag_get(LIQUID_DEFINITION_TAG, data->definition_index);

		if (definition->arcs.count > 0)
		{
			real_vector3d camera_vector;
			real distance = 0.0f;
			real fade = 1.0f;

			vector_from_points3d(&data->origin, &render.camera.position, &camera_vector);
			distance = normalize3d(&camera_vector);
			if (definition->cutoff_distance > definition->falloff_distance)
			{
				fade = PIN((definition->cutoff_distance - distance) / (definition->cutoff_distance - definition->falloff_distance), 0.0f, 1.0f);
			}

			if (fade > 0.0f)
			{
				long arc_index;

				rasterizer_light_volume_start();
				for (arc_index = 0; arc_index < definition->arcs.count; arc_index++)
				{
					s_liquid_arc const *arc = TAG_BLOCK_GET_ELEMENT(&definition->arcs, arc_index, s_liquid_arc const);

					if (arc->cores.count > 0 && arc->instance_count > 0)
					{
						long instance_index;
						real_matrix4x3 markers[2];
						long instance_count;
						s_liquid_state const *state;

						state = data->liquid_index != NONE ? liquid_get_arc_state_const(data->liquid_index, arc_index) : &default_liquid_state;
						instance_count = MIN(arc->instance_count, k_maximum_instances_per_liquid_arc);

						if (data->liquid_index == NONE)
						{
							rasterizer_liquid_state_update(NULL, arc, 1.0f / 30.0f);
						}

						markers[0].position = data->origin;
						markers[0].scale = 1.0f;
						if (TEST_FLAG(arc->flags, _liquid_arc_basis_marker_relative_bit))
						{
							markers[0].basis[2] = data->direction;
							markers[0].basis[1] = data->up;
							cross_product3d(&markers[0].basis[2], &markers[0].basis[1], &markers[0].basis[0]);
						}
						else
						{
							markers[0].basis[2] = data->direction;
							markers[0].basis[1] = *global_up3d;
							cross_product3d(&markers[0].basis[2], &markers[0].basis[1], &markers[0].basis[0]);
							if (normalize3d(&markers[0].basis[0]) < 0.0001f)
							{
								markers[0].basis[0] = *global_zero_vector3d;
								markers[0].basis[1] = *global_zero_vector3d;
							}
						}
						markers[1] = markers[0];
						point_from_line3d(&markers[0].position, &data->direction, (arc->natural_length), &markers[1].position);

						for (instance_index = 0; instance_index < instance_count; instance_index++)
						{
							real range_scale = 1.0f;
							real intensity_scale = 1.0f;
							real collision_fraction = 1.0f;
							long sprite_count = 0;
							s_light_volume_sprite sprites[k_maximum_sprites_per_liquid_arc];

							if (arc->instance_spread_angle != 0.0f)
							{
								real angle = instance_index * k_2pi / instance_count;
								real radius = 0.0f;

								if (arc->instance_rotation_period != 0.0f)
								{
									angle += k_2pi * state->instance_rotation;
								}
								radius = tangent(arc->instance_spread_angle) * arc->natural_length;
								point_from_line3d(&markers[0].position, &data->direction, (arc->natural_length), &markers[1].position);
								point_from_line3d(&markers[1].position, &markers[0].basis[0], cosine(angle) * radius, &markers[1].position);
								point_from_line3d(&markers[1].position, &markers[0].basis[1], -sine(angle) * radius, &markers[1].position);
							}

							if (definition->type == _liquid_type_weapon_to_projectile)
							{
								markers[1].position = data->destination;
								if (arc->natural_length > 0.0f)
								{
									real_vector3d vector;

									vector_from_points3d(&markers[0].position, &markers[1].position, &vector);
									collision_fraction = magnitude3d(&vector) / arc->natural_length;
								}
							}
							else if (TEST_FLAG(arc->flags, _liquid_arc_collide_with_stuff_bit))
							{
								collision_result collision;
								unsigned long const collision_flags =
									FLAG(_collision_test_structure_bit) |
									FLAG(_collision_test_instanced_geometry_bit) |
									FLAG(_collision_test_objects_bit) |
									FLAG(_collision_test_front_facing_surfaces_bit) |
									FLAG(_collision_test_ignore_two_sided_surfaces_bit) |
									FLAG(_collision_test_ignore_invisible_surfaces_bit);
								real_vector3d test_vector;

								vector_from_points3d(&markers[0].position, &markers[1].position, &test_vector);
								collision_log_begin_user(THIS_FILE, 293, _collision_user_effects);
								if (collision_test_vector(collision_flags, &markers[0].position, &test_vector, liquid_get_object_index(data->liquid_index), NONE, &collision))
								{
									collision_fraction = collision.t;
									markers[1].position = collision.point;
									if (arc->material_effects.index != NONE && normalize3d(&test_vector) > 0.0001f)
									{
										long sound_indices[3];
										long effect_indices[3];
										long i;

										material_effect_find_effects(false, &collision.point, arc->material_effects.index, k_global_material_type_invalid, collision.global_material_type, _material_effect_impact, _small_sweetener,
											&sound_indices[0], &effect_indices[0], &sound_indices[1], &effect_indices[1], &sound_indices[2], &effect_indices[2]);
										for (i = 0; i < 3; i++)
										{
											if (effect_indices[i] != NONE)
											{
												effect_new_from_point_vector(effect_indices[i], &collision.point, &test_vector, &collision.plane.n, _match_normal_markers, _effect_not_deterministic);
											}
											if (sound_indices[i] != NONE)
											{
												s_sound_location location;

												csmemset(&location, 0, sizeof(location));
												location.position = collision.point;
												location.quantized_forward = game_sound_quantize_normal3d(&test_vector);
												location.translational_velocity = *global_zero_vector3d;
												location.game_location = collision.location;
												unattached_impulse_sound_new(sound_indices[i], &location, 1.0f);
											}
										}
									}
								}
								collision_log_end_user(THIS_FILE, 361);
							}

							collision_fraction = PIN(collision_fraction, 0.0f, 1.0f);
							range_scale = arc->range_collision_scale.evaluate_and_map_to_output_range(collision_fraction, 0.0f);
							intensity_scale = arc->brightness_collision_scale.evaluate_and_map_to_output_range(collision_fraction, 0.0f);
							sprite_count = rasterizer_liquid_arc_build_sprites(data->low_detail, instance_index << 8, arc, state, markers, NUMBEROF(markers), range_scale, sprites);

							if (sprite_count > 1)
							{
								real one_over_sprite_count = 1.0f / (sprite_count - 1);
								long core_index;

								for (core_index = 0; core_index < arc->cores.count; core_index++)
								{
									s_liquid_core const *core = TAG_BLOCK_GET_ELEMENT(&arc->cores, core_index, s_liquid_core const);
									real brightness = fade;
									long sprite_index;

									brightness *= data->alpha * intensity_scale / 255.0f;
									brightness *= core->brightness_time.evaluate_and_map_to_output_range(core_index + state->time, 0.0f);
									brightness *= core->brightness_facing.evaluate_and_map_to_output_range(fabsf(dot_product3d(&render.camera.forward, &data->direction)), 0.0f);
									for (sprite_index = 0; sprite_index < sprite_count; sprite_index++)
									{
										real t = sprite_index * one_over_sprite_count;
										real_argb_color color;

										core->color.evaluate_color(core->color.evaluate(t, 0.0f), &color.rgb);
										color.alpha = brightness;
										sprites[sprite_index].color = real_argb_color_to_pixel32(&color);
										sprites[sprite_index].scale.i = core->along_axis_scale.evaluate_and_map_to_output_range(t, 0.0f);
										sprites[sprite_index].scale.j = core->thickness.evaluate_and_map_to_output_range(t, 0.0f);
									}
									rasterizer_light_volume_draw_sprites(sprites, sprite_count, arc->bitmap.index, core->bitmap_index, 1.0f, 0.0f, true, !TEST_FLAG(arc->flags, _liquid_arc_no_perspective_midpoints_bit), false);
								}
							}
						}
					}
				}
				rasterizer_light_volume_stop();
			}
		}
	}
}

/* ---------- private code */

static long rasterizer_liquid_arc_build_sprites(bool low_detail, long random_seed, s_liquid_arc const *arc, s_liquid_state const *state, real_matrix4x3 const *markers, long marker_count, real range_scale, s_light_volume_sprite *sprites)
{
	real_vector2d offsets[k_maximum_sprites_per_liquid_arc];
	real one_over_sprite_count = 1.0f;
	long subdivisions = low_detail ? FLOOR(arc->sprite_count - 2, 0) : arc->sprite_count;
	long sprite_count = 0;
	long octave_count;

	match_assert(THIS_FILE, 461, arc);
	match_assert(THIS_FILE, 462, markers);
	match_assert(THIS_FILE, 463, marker_count==2);
	match_assert(THIS_FILE, 464, sprites);

	sprite_count = (4 << subdivisions) + 1;
	octave_count = subdivisions + 2;
	match_assert(THIS_FILE, 468, IN_RANGE(sprite_count, 2, k_maximum_sprites_per_liquid_arc));
	match_assert(THIS_FILE, 469, IN_RANGE(octave_count, 0, k_maximum_octaves_per_liquid_arc));

	one_over_sprite_count = 1.0f / (sprite_count - 1);

	{
		real weights[k_maximum_sprites_per_liquid_arc];
		long octave;
		long i;

		csmemset(offsets, 0, sizeof(offsets));
		csmemset(weights, 0, sizeof(weights));

		for (octave = 0; octave < octave_count; octave++)
		{
			if (arc->octave_flags & FLAG(octave))
			{
				long step = (sprite_count - 1) >> octave;
				long offset_index;
				real_vector2d octave_offsets[k_maximum_sprites_per_liquid_arc];

				match_assert(THIS_FILE, 491, (1<<octave)<=(sprite_count - 1));
				match_assert(THIS_FILE, 492, step<sprite_count && step>0);

				{
					real_vector3d a_old = { 0.5f, -1.0f, 0.5f };
					real_vector3d a_mid = { 0.5f, 1.0f, -1.0f };
					real_vector3d a_new = { 0.0f, 0.0f, 0.5f };
					real_vector3d powers = { 1.0f, state->octave_phases[octave], state->octave_phases[octave] * state->octave_phases[octave] };
					unsigned long seed = 0;
					real_vector3d amplitudes;

					amplitudes.i = dot_product3d(&a_old, &powers);
					amplitudes.j = dot_product3d(&a_mid, &powers);
					amplitudes.k = dot_product3d(&a_new, &powers);

					seed = octave * 3 + random_seed + state->octave_seeds[octave];
					for (i = 0; i < sprite_count; i += step)
					{
						octave_offsets[i].i = (2.0f * _real_random(&seed, NULL, THIS_FILE, 512) + -1.0f) * amplitudes.i;
						octave_offsets[i].j = (2.0f * _real_random(&seed, NULL, THIS_FILE, 513) + -1.0f) * amplitudes.i;
					}

					seed = octave * 3 + random_seed + state->octave_seeds[octave] + 1;
					for (i = 0; i < sprite_count; i += step)
					{
						octave_offsets[i].i += (2.0f * _real_random(&seed, NULL, THIS_FILE, 520) + -1.0f) * amplitudes.j;
						octave_offsets[i].j += (2.0f * _real_random(&seed, NULL, THIS_FILE, 521) + -1.0f) * amplitudes.j;
					}

					seed = octave * 3 + random_seed + state->octave_seeds[octave] + 2;
					for (i = 0; i < sprite_count; i += step)
					{
						octave_offsets[i].i += (2.0f * _real_random(&seed, NULL, THIS_FILE, 528) + -1.0f) * amplitudes.k;
						octave_offsets[i].j += (2.0f * _real_random(&seed, NULL, THIS_FILE, 529) + -1.0f) * amplitudes.k;
					}
				}

				if (step > 1)
				{
					real one_over_step = 1.0f / step;

					for (i = step / 2; i < sprite_count; i += step)
					{
						match_assert(THIS_FILE, 539, IN_RANGE(i - step/2, 0, sprite_count - 1));
						match_assert(THIS_FILE, 540, IN_RANGE(i + step/2, 0, sprite_count - 1));
						octave_offsets[i].i = (octave_offsets[i - step / 2].i + octave_offsets[i + step / 2].i) * 0.5f;
						octave_offsets[i].j = (octave_offsets[i - step / 2].j + octave_offsets[i + step / 2].j) * 0.5f;
					}

					if (step > 2)
					{
						real_vector3d horizontal_controls;
						real_vector3d vertical_controls;

						horizontal_controls.i = octave_offsets[0].i;
						horizontal_controls.j = octave_offsets[0].i;
						horizontal_controls.k = octave_offsets[0].i;
						vertical_controls.i = octave_offsets[0].j;
						vertical_controls.j = octave_offsets[0].j;
						vertical_controls.k = octave_offsets[0].j;
						for (i = 0; i < sprite_count; i += step)
						{
							long inext = MIN(i + step / 2, sprite_count - 1);

							match_assert(THIS_FILE, 556, IN_RANGE(inext, 0, sprite_count - 1));
							horizontal_controls.i = horizontal_controls.k;
							horizontal_controls.j = octave_offsets[i].i;
							horizontal_controls.k = octave_offsets[inext].i;
							vertical_controls.i = vertical_controls.k;
							vertical_controls.j = octave_offsets[i].j;
							vertical_controls.k = octave_offsets[inext].j;
							for (offset_index = 0; offset_index < step; offset_index++)
							{
								long index = i + offset_index - step / 2;

								if (IN_RANGE(index, 0, sprite_count - 1))
								{
									real t = offset_index * one_over_step;
									real_vector3d basis;

									basis.i = (1.0f - t) * (1.0f - t);
									basis.j = 2.0f * t * (1.0f - t);
									basis.k = t * t;
									octave_offsets[index].i = dot_product3d(&horizontal_controls, &basis);
									octave_offsets[index].j = dot_product3d(&vertical_controls, &basis);
								}
							}
						}
					}
				}

				for (i = 0; i < sprite_count; i++)
				{
					real t = i * one_over_sprite_count;
					real roughness = arc->roughness.evaluate_and_map_to_output_range(t, 0.0f);
					real scale = power(2.0f, -(1.0f - roughness) * octave);

					offsets[i].i += scale * octave_offsets[i].i;
					offsets[i].j += scale * octave_offsets[i].j;
					weights[i] += scale;
				}
			}
		}

		for (i = 0; i < sprite_count; i++)
		{
			if (weights[i] > 0.0f)
			{
				real one_over_weight = (1.0f / weights[i]);

				offsets[i].i *= one_over_weight;
				offsets[i].j *= one_over_weight;
			}
			else
			{
				offsets[i].i = 0.0f;
				offsets[i].j = 0.0f;
			}
		}
	}

	{
		real_matrix4x3 const *marker0 = &markers[0];
		real_matrix4x3 const *marker1 = &markers[1];
		real_vector3d delta;
		long sprite_index;

		vector_from_points3d(&marker0->position, &marker1->position, &delta);
		for (sprite_index = 0; sprite_index < sprite_count; sprite_index++)
		{
			real t = sprite_index * one_over_sprite_count;
			real horizontal_offset = offsets[sprite_index].i;
			real vertical_offset = offsets[sprite_index].j;

			if (arc->vertical_negative_scale != 1.0f)
			{
				real a = (1.0f - arc->vertical_negative_scale) / 4.0f;
				real b = (1.0f + arc->vertical_negative_scale) / 2.0f;
				real c = (1.0f - arc->vertical_negative_scale) / 4.0f;

				vertical_offset = (vertical_offset * a + b) * vertical_offset + c;
			}

			point_from_line3d(&marker0->position, &delta, t, &sprites[sprite_index].position);
			point_from_line3d(&sprites[sprite_index].position, &markers->forward, horizontal_offset * range_scale * arc->horizontal_range.evaluate_and_map_to_output_range(t, 0.0f), &sprites[sprite_index].position);
			point_from_line3d(&sprites[sprite_index].position, &markers->left, vertical_offset * range_scale * arc->vertical_range.evaluate_and_map_to_output_range(t, 0.0f), &sprites[sprite_index].position);
			sprites[sprite_index].scale.i = 1.0f;
			sprites[sprite_index].scale.j = 1.0f;
			sprites[sprite_index].color = 0;
		}
	}

	return sprite_count;
}
