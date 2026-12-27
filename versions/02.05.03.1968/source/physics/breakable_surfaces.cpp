/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cache/cache_files.h"
#include "effects/particles.h"
#include "game/materials.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\breakable_surfaces.cpp"

enum
{
	MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO = 16
};

enum
{
	MAXIMUM_BREAKABLE_SURFACE_QUEUE_SIZE = 1024
};

/* ---------- types */

struct breakable_surface_globals
{
	bool enabled;
	byte breakable_surface_flags[MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO][32];
	breakable_surface_datum breakable_surfaces[MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO][MAXIMUM_BREAKABLE_SURFACES_PER_MAP];
};

/* ---------- prototypes */

static void breakable_surface_effect(short breakable_surface_index, damage_data const *damage_data, long seed_surface_index);

/* ---------- globals */

static breakable_surface_globals *globals;

bool breakable_surface_effect_enabled = true;

/* ---------- public code */

breakable_surface_datum *breakable_surface_get(short breakable_surface_index)
{
	match_assert(THIS_FILE, 70, globals);
	match_assert(THIS_FILE, 71, global_structure_bsp_index>=0 && global_structure_bsp_index<MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO);
	match_assert(THIS_FILE, 72, breakable_surface_index>=0 && breakable_surface_index<MAXIMUM_BREAKABLE_SURFACES_PER_MAP);

	return &globals->breakable_surfaces[global_structure_bsp_index][breakable_surface_index];
}

void breakable_surfaces_initialize(void)
{
	match_assert(THIS_FILE, 82, !globals);

	globals = (breakable_surface_globals *)game_state_malloc("breakable surface globals", 0, sizeof(breakable_surface_globals));
}

void breakable_surfaces_dispose(void)
{
}

void breakable_surfaces_initialize_for_new_map(void)
{
	short bsp_index;

	match_assert(THIS_FILE, 99, globals);

	globals->enabled = true;

	for (bsp_index = 0; bsp_index < MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO; bsp_index++)
	{
		short surface_index;

		csmemset(globals->breakable_surface_flags[bsp_index], NONE, sizeof(globals->breakable_surface_flags[bsp_index]));

		for (surface_index = 0; surface_index < MAXIMUM_BREAKABLE_SURFACES_PER_MAP; surface_index++)
		{
			breakable_surface_datum *surface = &globals->breakable_surfaces[bsp_index][surface_index];

			surface->vitality = 1.0f;
		}
	}
}

void breakable_surfaces_dispose_from_old_map(void)
{
}

void breakable_surfaces_enable(bool state)
{
	match_assert(THIS_FILE, 129, globals);

	globals->enabled = state;
}

void breakable_surfaces_reset(void)
{
	breakable_surfaces_initialize_for_new_map();
}

byte const *breakable_surface_flags_get(void)
{
	return breakable_surface_flags_get(global_structure_bsp_index);
}

byte const *breakable_surface_flags_get(short structure_bsp_index)
{
	match_assert(THIS_FILE, 153, globals);
	match_assert(THIS_FILE, 154, structure_bsp_index>=0 && structure_bsp_index<MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO);

	return globals->breakable_surface_flags[structure_bsp_index];
}

bool breakable_surface_extant(short breakable_surface_index)
{
	match_assert(THIS_FILE, 163, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<MAXIMUM_BREAKABLE_SURFACES_PER_MAP));

	if (breakable_surface_index != NONE && !BIT_VECTOR_TEST_FLAG((unsigned long *)breakable_surface_flags_get(), breakable_surface_index))
	{
		return false;
	}

	return true;
}

void breakable_surface_damage(short breakable_surface_index, damage_data const *damage_data, long seed_surface_index)
{
	match_assert(THIS_FILE, 179, globals);

	if (globals->enabled &&
		breakable_surface_index != NONE &&
		damage_data->definition_index != NONE &&
		global_get_material(damage_data->global_material_index))
	{
		breakable_surface_datum *surface = breakable_surface_get(breakable_surface_index);

		if (surface->vitality > 0.0f)
		{
			s_global_material_definition *material = global_get_material(damage_data->global_material_index);
			s_breakable_surface_definition *breakable_surface_definition = NULL;

			if (material && material->breakable_surface.index != NONE)
			{
			}

			if (material && breakable_surface_definition && breakable_surface_definition->maximum_vitality > 0.0f)
			{
				damage_definition *damage_definition = &damage_effect_definition_get(damage_data->definition_index)->damage;
				real damage_fraction = (_real_random_range(get_global_random_seed_address(), THIS_FILE, 204, damage_definition->damage_lower_bound, damage_definition->damage_upper_bound) - damage_definition->damage_minimum) * damage_data->scale + damage_definition->damage_minimum;
				real armor_modifier = damage_armor_table_lookup(damage_definition->general_damage, damage_definition->specific_damage, material->general_armor, material->specific_armor);

				damage_fraction *= armor_modifier;
				damage_fraction /= breakable_surface_definition->maximum_vitality;
				surface->vitality -= damage_fraction;

				if (surface->vitality <= 0.0f)
				{
					BIT_VECTOR_SET_FLAG((unsigned long *)breakable_surface_flags_get(), breakable_surface_index, false);
					breakable_surface_effect(breakable_surface_index, damage_data, seed_surface_index);
				}
			}
		}
	}
}

void breakable_surface_damage_area_of_effect(damage_data const *damage_data)
{
	structure_bsp *structure = global_structure_bsp_get();
	damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);

	if (globals->enabled &&
		(damage_effect_definition->damage.damage_lower_bound!= 0.0f || damage_effect_definition->damage.damage_upper_bound!=0.0f))
	{
		short breakable_surface_index;

		real radius = damage_effect_definition->cutoff_radius;

		if (radius > 4.0f)
		{
			error(_error_silent, "WARNING: area of effect breakable surface damage with radius %d", radius);
		}

		for (breakable_surface_index = 0; breakable_surface_index < structure->breakable_surfaces.count; breakable_surface_index++)
		{
			if (breakable_surface_extant(breakable_surface_index))
			{
				structure_breakable_surface *breakable_surface = TAG_BLOCK_GET_ELEMENT(&structure->breakable_surfaces, breakable_surface_index, structure_breakable_surface);

				if (point_in_sphere(&breakable_surface->centroid, &damage_data->epicenter, (breakable_surface->bounding_radius) + radius))
				{
					breakable_surface_datum *surface = breakable_surface_get(breakable_surface_index);

					surface->vitality = 0.0f;
					BIT_VECTOR_SET_FLAG((unsigned long *)breakable_surface_flags_get(), breakable_surface_index, false);
					breakable_surface_effect(breakable_surface_index, damage_data, breakable_surface->collision_surface_index);
				}
			}
		}
	}
}

/* ---------- private code */

static void breakable_surface_effect(short breakable_surface_index, damage_data const *damage_data, long seed_surface_index)
{
	bool do_effect = breakable_surface_effect_enabled;
	structure_bsp *structure_bsp = global_structure_bsp_get();
	collision_bsp *collision_bsp = global_collision_bsp_get();
	small_collision_surface const *collision_surface = NULL;
	structure_collision_material const *collision_material = NULL;
	s_global_material_definition const *breakable_material = NULL;
	s_breakable_surface_definition const *breakable_surface = NULL;

	if (do_effect)
	{
		collision_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, seed_surface_index, small_collision_surface);
		do_effect = collision_surface != NULL;
	}

	if (do_effect)
	{
		collision_material = TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_materials, collision_surface->material_index, structure_collision_material);
		do_effect = collision_material != NULL;
	}

	if (do_effect)
	{
		breakable_material = global_get_material(collision_material->runtime_global_material_type);
		do_effect = breakable_material != NULL;
	}

	if (do_effect)
	{
		breakable_surface = breakable_surface_get(breakable_material->breakable_surface.index);
		do_effect = breakable_surface != NULL;
	}

	match_assert(THIS_FILE, 308, damage_data);

	if (do_effect)
	{
		long surface_queue[MAXIMUM_BREAKABLE_SURFACE_QUEUE_SIZE];
		bool total_bounds_valid = false;
		short surface_queue_read_index = 0;
		short surface_queue_write_index = 0;
		real_rectangle3d total_bounds;

		match_assert(THIS_FILE, 319, collision_surface->breakable_surface_index==breakable_surface_index);

		surface_queue[surface_queue_write_index++] = seed_surface_index;

		while (surface_queue_read_index < surface_queue_write_index)
		{
			real_point2d surface_vertices2d[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
			real_point3d surface_vertices3d[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
			small_collision_surface const *surface;
			real_plane3d surface_plane;
			real_rectangle2d surface_bounds;
			long surface_index;
			real_plane3d s_plane;
			real_plane3d t_plane;
			real_point3d origin;
			short projection;
			bool projection_sign;
			short surface_vertex_index;
			long edge_index;

			surface_index = surface_queue[surface_queue_read_index++];
			surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, surface_index, small_collision_surface);

			edge_index = surface->first_edge_index;
			surface_vertex_index = 0;

			small_bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, surface->plane_designator, &surface_plane);
			projection = projection_from_vector3d(&surface_plane.n);
			projection_sign = projection_sign_from_vector3d(&surface_plane.n, projection);

			do
			{
				small_collision_edge const *surface_edge = TAG_BLOCK_GET_ELEMENT(&collision_bsp->edges, edge_index, small_collision_edge);
				bool surface_edge_reversed = surface_edge->surface_indices[1] == surface_index;
				real_point3d const *vertex_point = &TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, surface_edge->vertex_indices[!surface_edge_reversed], small_collision_vertex)->point;
				long neighbor_surface_index = surface_edge->surface_indices[!surface_edge_reversed];
				short surface_queue_index;

				if (surface_vertex_index==0)
				{
					small_collision_vertex const *next_surface_vertex = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, surface_edge->vertex_indices[surface_edge_reversed], small_collision_vertex);
					real_vector3d t_normal;
					real_vector3d s_normal;

					if (surface_index==seed_surface_index)
					{
						real_point2d temp_2d;
						project_point3d(&damage_data->epicenter, projection, projection_sign, &temp_2d);
						project_point2d(&temp_2d, &surface_plane, projection, projection_sign, &origin);
					}
					else
					{
						origin = *vertex_point;
					}

					vector_from_points3d(vertex_point, &next_surface_vertex->point, &s_normal);
					normalize3d(&s_normal);

					cross_product3d(&s_normal, &surface_plane.n, &t_normal);

					plane3d_from_point_and_normal(&s_plane, &origin, &s_normal);
					plane3d_from_point_and_normal(&t_plane, &origin, &t_normal);

					surface_bounds.x1 = plane3d_distance_to_point(&s_plane, vertex_point);
					surface_bounds.x0 = surface_bounds.x1;
					surface_bounds.y1 = plane3d_distance_to_point(&t_plane, vertex_point);
					surface_bounds.y0 = surface_bounds.y1;
				}
				else
				{
					real s = plane3d_distance_to_point(&s_plane, vertex_point);
					real t = plane3d_distance_to_point(&t_plane, vertex_point);

					surface_bounds.x0 = MIN(s, surface_bounds.x0);
					surface_bounds.y0 = MIN(t, surface_bounds.y0);
					surface_bounds.x1 = MAX(s, surface_bounds.x1);
					surface_bounds.y1 = MAX(t, surface_bounds.y1);
				}

				match_assert(THIS_FILE, 401, surface_vertex_index<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);

				surface_vertices3d[surface_vertex_index] = *vertex_point;
				project_point3d(vertex_point, projection, projection_sign, &surface_vertices2d[surface_vertex_index]);

				if (total_bounds_valid)
				{
					total_bounds.x0 = MIN(vertex_point->x, total_bounds.x0);
					total_bounds.y0 = MIN(vertex_point->y, total_bounds.y0);
					total_bounds.z0 = MIN(vertex_point->z, total_bounds.z0);
					total_bounds.x1 = MAX(vertex_point->x, total_bounds.x1);
					total_bounds.y1 = MAX(vertex_point->y, total_bounds.y1);
					total_bounds.z1 = MAX(vertex_point->z, total_bounds.z1);
				}
				else
				{
					total_bounds.x0 = total_bounds.x1 = vertex_point->x;
					total_bounds.y0 = total_bounds.y1 = vertex_point->y;
					total_bounds.z0 = total_bounds.z1 = vertex_point->z;
					total_bounds_valid = true;
				}

				for (surface_queue_index = 0; neighbor_surface_index!=NONE && surface_queue_index<surface_queue_write_index; surface_queue_index++)
				{
					if (surface_queue[surface_queue_index]==neighbor_surface_index)
					{
						neighbor_surface_index = NONE;
					}
				}

				if (neighbor_surface_index!=NONE)
				{
					small_collision_surface const *shared_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, neighbor_surface_index, small_collision_surface);

					if (shared_surface->breakable_surface_index==breakable_surface_index &&
						shared_surface->material_index==collision_surface->material_index)
					{
						match_assert(THIS_FILE, 441, surface_queue_write_index<MAXIMUM_BREAKABLE_SURFACE_QUEUE_SIZE);
						surface_queue[surface_queue_write_index++] = neighbor_surface_index;
					}
				}

				edge_index = surface_edge->edge_indices[surface_edge_reversed];
				++surface_vertex_index;
			}
			while (edge_index!=surface->first_edge_index);

			for (short particle_effect_index = 0; particle_effect_index < breakable_surface->particle_effects.count; ++particle_effect_index)
			{
				breakable_surface_particle_effect const *particle_effect = TAG_BLOCK_GET_ELEMENT(&breakable_surface->particle_effects, particle_effect_index, breakable_surface_particle_effect);

				if (particle_effect->particle.index!=NONE)
				{
					rectangle2d bounds;
					short t_index;
					long particle_count = 0;
					short s_index;

					if (particle_effect->density!=0.0f)
					{
						bounds.x0 = real_to_long_ceiling(PIN(surface_bounds.x0 / particle_effect->density, -1000.0f, 1000.0f));
						bounds.y0 = real_to_long_ceiling(PIN(surface_bounds.y0 / particle_effect->density, -1000.0f, 1000.0f));
						bounds.x1 = real_to_long_floor(PIN(surface_bounds.x1 / particle_effect->density, -1000.0f, 1000.0f));
						bounds.y1 = real_to_long_floor(PIN(surface_bounds.y1 / particle_effect->density, -1000.0f, 1000.0f));
					}
					else
					{
						if (surface_index==seed_surface_index)
						{
							bounds.x0 = bounds.y0 = bounds.x1 = bounds.y1 = 0;
						}
						else
						{
							bounds.x0 = bounds.y0 = 1;
							bounds.x1 = bounds.y1 = 0;
						}
					}

					for (t_index = bounds.y0; t_index<=bounds.y1; ++t_index)
					{
						for (s_index = bounds.x0; s_index<=bounds.x1; ++s_index)
						{
							real_point3d position = origin;
							real_point2d position_2d_test;

							{
								real const k_randomness = 0.75f;
								real_point2d jitter;

								jitter.x = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 500, -k_randomness, k_randomness);
								jitter.y = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 501, -k_randomness, k_randomness);

								point_from_line3d(&position, &s_plane.n, ((real)s_index + jitter.x) * particle_effect->density, &position);
								point_from_line3d(&position, &t_plane.n, ((real)t_index + jitter.y) * particle_effect->density, &position);
							}

							project_point3d(&position, projection, projection_sign, &position_2d_test);

							if (convex_hull2d_test_point(surface_vertex_index, surface_vertices2d, &position_2d_test, 0.0f))
							{
								damage_breaking_effect_definition const *breaking_effect;
								real_vector3d outward_vector;
								real damage_distance;
								new_old_particle_data particle;
								real_vector3d velocity;

								velocity = *global_zero_vector3d;
								breaking_effect = &damage_effect_definition_get(damage_data->definition_index)->breaking_effect;
								vector_from_points3d(&damage_data->epicenter, &position, &outward_vector);
								damage_distance = normalize3d(&outward_vector);

								if (breaking_effect->outward_radius>0.0f)
								{
									real outward_scale = PIN(1.0f - damage_distance / breaking_effect->outward_radius, 0.0f, 1.0f);

									if (breaking_effect->outward_exponent != 0.0f)
									{
										outward_scale = pow(outward_scale, breaking_effect->outward_exponent);
									}

									point_from_line3d((real_point3d *)&velocity, &outward_vector, outward_scale * breaking_effect->outward_velocity, (real_point3d *)&velocity);
								}

								if (breaking_effect->forward_radius > 0.0f)
								{
									real forward_scale = PIN(1.0f - damage_distance / breaking_effect->forward_radius, 0.0f, 1.0f);

									if (breaking_effect->forward_exponent != 0.0f)
									{
										forward_scale = pow(forward_scale, breaking_effect->forward_exponent);
									}

									point_from_line3d((real_point3d *)&velocity, &damage_data->direction, forward_scale * breaking_effect->forward_velocity, (real_point3d *)&velocity);
								}

								if (particle_effect->velocity_scale_upper_bound > 0.0f)
								{
									scale_vector3d(&velocity, _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 549, particle_effect->velocity_scale_lower_bound, particle_effect->velocity_scale_upper_bound), &velocity);
								}

								particle.definition_index = particle_effect->particle.index;
								particle.object_index = NONE;
								particle.node_index = NONE;
								particle.user_index = NONE;
								particle.attached_to_local_player = false;
								particle.dont_draw_first_person = false;
								particle.dont_draw_third_person = false;
								particle.position = position;
								particle.velocity = velocity;
								particle.direction = particle.velocity;
								particle.initial_impulse = *global_zero_vector3d;
								particle.rotation = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 563, 0.0f, 2.0f * _pi);
								particle.angular_velocity = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 564, particle_effect->angular_velocity_lower_bound, particle_effect->angular_velocity_upper_bound);
								particle.radius = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 565, particle_effect->radius_lower_bound, particle_effect->radius_upper_bound);

								{
									rgb_colors_interpolate(
										&particle.color.rgb,
										particle_effect->flags & (
											FLAG(_breakable_surface_particle_effect_color_interpolate_in_hsv_bit) |
											FLAG(_breakable_surface_particle_effect_color_interpolate_along_farthest_hue_path_bit)
										),
										&particle_effect->tint_lower_bound.rgb,
										&particle_effect->tint_upper_bound.rgb,
										_real_random(get_global_local_random_seed_address(), THIS_FILE, 571)
									);
								}

								particle.color.alpha = PIN(_real_random(get_global_local_random_seed_address(), THIS_FILE, 572) * (particle_effect->tint_upper_bound.alpha - particle_effect->tint_lower_bound.alpha) + particle_effect->tint_lower_bound.alpha, 0.0f, 1.0f);

								if (normalize3d(&particle.direction)==0.0f)
								{
									_random_direction3d(get_global_local_random_seed_address(), THIS_FILE, 576, &particle.direction);
								}

								particle_new(&particle);
								particle_count++;
							}
						}
					}
				}
			}
		}

		if (breakable_surface->sound.index != NONE && total_bounds_valid)
		{
			sound_location sound_location;

			set_real_point3d(&sound_location.position, (total_bounds.x1 + total_bounds.x0) * 0.5f, (total_bounds.y1 + total_bounds.y0) * 0.5f, (total_bounds.z1 + total_bounds.z0) * 0.5f);
			sound_location.forward = *global_forward3d;
			sound_location.translational_velocity = *global_zero_vector3d;
			sound_location.game_location = damage_data->location;
			unattached_impulse_sound_new(breakable_surface->sound.index, &sound_location, 1.0f);
		}
	}
}

s_breakable_surface_definition *breakable_surface_get(long breakable_surface_index)
{
	s_breakable_surface_definition *definition = (s_breakable_surface_definition *)tag_get(BREAKABLE_SURFACE_DEFINITION_TAG, breakable_surface_index);

	return definition;
}
