#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

union real_point3d;
__forceinline float distance3d(real_point3d const *a, real_point3d const *b);
__forceinline float distance_squared3d(real_point3d const *a, real_point3d const *b);

#include "cseries/profile.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_bsp.h"
#include "physics/collision_usage.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/game_sound_transmission.h"
#include "sound/sound_manager.h"
#include "structures/structure_audibility.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\game_sound_transmission.cpp"

static real const k_maximum_cluster_distance = 256.0f;
static real const k_minimum_sound_path_distance = 0.001f;

/* ---------- types */

struct s_global_sound_transmission
{
	c_static_array<real, MAXIMUM_CLUSTERS_PER_STRUCTURE> cluster_occlusions;
};

struct s_sound_environment_propagation
{
	real exclusion;
	real portal_occlusion;
};

/* ---------- prototypes */

void compute_structure_obstruction(s_global_sound_transmission const *global_transmission, s_sound_listener const *listener, s_game_sound_transmission_source *transmission_source);
static void compute_sound_portal_propagation(s_global_sound_transmission const *global_transmission, real_point3d const *listener_position, long listener_cluster_index, real_point3d const *source_position, long source_cluster_index, s_sound_environment_propagation *out_sound_propagation);

/* ---------- globals */

bool g_debug_dynamic_sound_transmission;

#undef memset
extern "C" void *memset(void *dest, int value, size_t size);

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);
struct c_sound_profile
{
	c_sound_profile(wchar_t const *name) { profile_enter(name); }
	~c_sound_profile() { profile_exit(); }
};

/* ---------- public code */

void game_sound_calculate_obstruction(long listener_index, s_game_sound_obstruction_parameters *obstruction_parameters)
{
	match_assert(THIS_FILE, 580, obstruction_parameters);

	c_sound_profile profile(L"sound_transmission_bulk");

	collision_log_begin_user(THIS_FILE, 582, _collision_user_sounds);

	s_sound_listener const *listener = sound_manager_get_listener(listener_index);

	if (listener != NULL && listener->cluster_index != NONE)
	{
		structure_bsp *structure = global_structure_bsp_get();
		s_global_sound_transmission global_sound_transmission;

		global_sound_transmission.cluster_occlusions.set_all(0.0f);

		if (structure->audibility.count > 0)
		{
			s_structure_audibility *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 597, structure)->audibility, 0, s_structure_audibility);
			c_static_flags<k_maximum_machine_door_portal_associations> potential_door_portal_flags;

			memset(&potential_door_portal_flags, 0, sizeof(potential_door_portal_flags));
			structure_get_cluster_potential_door_set(structure, listener->cluster_index, &potential_door_portal_flags);

			for (long door_index = 0; door_index < audibility->door_occluder_count; door_index++)
			{
				if (potential_door_portal_flags.test(door_index))
				{
					long machine_door_index = structure_get_machine_door_index(structure, door_index);

					if (machine_door_index != NONE)
					{
						real door_occlusion = game_sound_get_door_occlusion(machine_door_index);
						c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> door_cluster_pas[2];

						structure_get_door_portal_pas(structure, door_index, &door_cluster_pas[0], &door_cluster_pas[1]);

						long pas_index = NONE;

						if (door_cluster_pas[0].test(listener->cluster_index))
						{
							pas_index = 1;
						}
						else if (door_cluster_pas[1].test(listener->cluster_index))
						{
							pas_index = 0;
						}

						if (pas_index != NONE)
						{
							for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
							{
								if (cluster_index != listener->cluster_index && door_cluster_pas[pas_index].test(cluster_index))
								{
									real cluster_occlusion = global_sound_transmission.cluster_occlusions[cluster_index];

									global_sound_transmission.cluster_occlusions[cluster_index] = MAX(cluster_occlusion, door_occlusion);
								}
							}
						}
					}
				}
			}
		}

		{
			c_sound_profile bsp_profile(L"sound_transmission_bsp");

			for (long source_index = 0, source_count = obstruction_parameters->sources.count(); source_index < source_count; source_index++)
			{
				s_game_sound_transmission_source *transmission_source = obstruction_parameters->sources.get(source_index);

				if (transmission_source->listener_index == listener_index)
				{
					compute_structure_obstruction(&global_sound_transmission, listener, transmission_source);
				}
			}
		}
	}

	collision_log_end_user(THIS_FILE, 669);
}

bool sound_occluded_simply(long user_index, s_sound_source const *source, real occlusion_multiplier)
{
	bool occluded = user_index == NONE;

	if (!occluded && !source->flags.test(_sound_source_dont_obstruct_bit) && source->spatialization_mode == _sound_spatialization_mode_absolute)
	{
		occluded = true;

		match_assert(THIS_FILE, 687, user_index!=NONE);

		s_sound_listener const *listener = sound_manager_get_listener(user_index);

		if (source->location.game_location.cluster_index != NONE && listener->cluster_index != NONE)
		{
			if (listener->leaf_index == source->location.game_location.leaf_index || listener->cluster_index == source->location.game_location.cluster_index)
			{
				occluded = false;
			}
			else
			{
				real path_distance = game_sound_get_cluster_distance(listener->cluster_index, source->location.game_location.cluster_index);

				if (path_distance * occlusion_multiplier < k_maximum_cluster_distance)
				{
					occluded = false;
				}
			}
		}
	}

	return occluded;
}

/* ---------- private code */

void compute_structure_obstruction(s_global_sound_transmission const *global_transmission, s_sound_listener const *listener, s_game_sound_transmission_source *transmission_source)
{
	c_sound_profile profile(L"sound_calc_bsp_obs");

	if (listener->leaf_index != transmission_source->leaf_index)
	{
		real structure_obstruction = 0.0f;
		structure_bsp *structure = global_structure_bsp_get();

		if (!transmission_source->use_large_sound_calculation)
		{
			collision_bsp_test_vector_result collision;
			unsigned long direct_path_flags = FLAG(_collision_bsp_test_front_facing_surfaces_bit);
			real_vector3d direction;

			vector_from_points3d(&listener->matrix.position, &transmission_source->position, &direction);

			collision_log_begin_user(THIS_FILE, 734, _collision_user_sounds);

			bool line_of_sight = !collision_bsp_test_vector(direct_path_flags, global_collision_bsp_get(), k_maximum_breakable_surfaces_per_structure_bsp, breakable_surface_flags_get(NONE),
				&listener->matrix.position, &direction, 1.0f, &collision);

			collision_log_end_user(THIS_FILE, 741);

			if (!line_of_sight)
			{
				collision_bsp_test_vector_result exit_collision;
				real_vector3d reverse_direction;

				negate_vector3d(&direction, &reverse_direction);

				if (collision_bsp_test_vector(direct_path_flags, global_collision_bsp_get(), k_maximum_breakable_surfaces_per_structure_bsp, breakable_surface_flags_get(NONE),
						&transmission_source->position, &reverse_direction, 1.0f, &exit_collision))
				{
					structure_obstruction = 1.0f - exit_collision.t - collision.t;
					structure_obstruction = PIN(structure_obstruction, 0.0f, 1.0f);

					if (structure_obstruction > 0.0f)
					{
						transmission_source->use_interior_end_points = true;
						point_from_line3d(&listener->matrix.position, &direction, collision.t, &transmission_source->interior_end_points[0]);
						transmission_source->interior_obstruction_scales[0] = collision.t;
						point_from_line3d(&transmission_source->position, &reverse_direction, exit_collision.t, &transmission_source->interior_end_points[1]);
						transmission_source->interior_obstruction_scales[1] = exit_collision.t;
					}
				}
				else
				{
					structure_obstruction = 1.0f - collision.t;
				}
			}
		}
		else if (!transmission_source->ignore_position && listener->cluster_index != transmission_source->cluster_index)
		{
			real path_distance = structure_get_cluster_distance(structure, listener->cluster_index, transmission_source->cluster_index);
			real direct_distance = distance3d(&listener->matrix.position, &transmission_source->position);

			structure_obstruction = 1.0f - direct_distance / MAX(direct_distance + path_distance, k_minimum_sound_path_distance);
		}

		if (listener->cluster_index != NONE && transmission_source->cluster_index != NONE && listener->cluster_index != transmission_source->cluster_index)
		{
			if (transmission_source->ignore_position)
			{
				transmission_source->environment_parameters.exclusion = 0.0f;
				transmission_source->environment_parameters.occlusion = global_transmission->cluster_occlusions[transmission_source->cluster_index];
			}
			else
			{
				s_sound_environment_propagation propagation;

				compute_sound_portal_propagation(global_transmission, &listener->matrix.position, listener->cluster_index,
					&transmission_source->position, transmission_source->cluster_index, &propagation);

				long listener_sound_cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 808, structure)->clusters, listener->cluster_index, structure_cluster)->reverb_sound_cluster_index;
				long source_sound_cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 809, structure)->clusters, transmission_source->cluster_index, structure_cluster)->reverb_sound_cluster_index;

				if (listener_sound_cluster_index != source_sound_cluster_index)
				{
					transmission_source->environment_parameters.exclusion = propagation.exclusion;
					transmission_source->environment_parameters.occlusion = propagation.portal_occlusion;
				}
				else
				{
					transmission_source->environment_parameters.exclusion = 0.0f;
					transmission_source->environment_parameters.occlusion = propagation.portal_occlusion;
				}
			}
		}

		transmission_source->environment_parameters.obstruction += structure_obstruction;
	}
}

static void compute_sound_portal_propagation(s_global_sound_transmission const *global_transmission, real_point3d const *listener_position, long listener_cluster_index, real_point3d const *source_position, long source_cluster_index, s_sound_environment_propagation *out_sound_propagation)
{
	structure_bsp *structure = global_structure_bsp_get();
	real listener_portal_distance;
	long closest_listener_portal_index = game_sound_find_closest_portal(listener_position, listener_cluster_index, &listener_portal_distance);

	if (closest_listener_portal_index != NONE)
	{
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 845, structure)->cluster_portals, closest_listener_portal_index, cluster_portal);
		real portal_obstruction = global_transmission->cluster_occlusions[source_cluster_index];
		real source_to_listener_portal_distance = structure_distance_to_portal(structure, portal, source_position);

		out_sound_propagation->exclusion = 1.0 - 1.0f / (1.0f + source_to_listener_portal_distance);
		out_sound_propagation->portal_occlusion = portal_obstruction;
	}
	else
	{
		out_sound_propagation->exclusion = 1.0f;
		out_sound_propagation->portal_occlusion = 0.0f;
	}
}
