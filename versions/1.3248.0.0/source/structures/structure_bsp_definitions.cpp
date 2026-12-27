#include "mcc/vista.h"

/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "geometry/geometry_definitions_new.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_globals.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility_portal_activation.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\structures\\structure_bsp_definitions.cpp"

#undef memcpy
#undef memset
#undef memcmp
extern "C" void *memcpy(void *dest, void const *src, size_t size);
extern "C" void *memset(void *dest, int value, size_t size);
extern "C" int memcmp(void const *left, void const *right, size_t size);

/* ---------- classes */

class c_bit_vector_iterator
{
public:
	void begin(unsigned long *bit_vector, long size_in_bits)
	{
		match_assert(THIS_FILE, 3193, bit_vector);
		match_assert(THIS_FILE, 3193, size_in_bits>0);

		m_bit_vector = bit_vector;
		m_size_in_longs = BIT_VECTOR_SIZE_IN_LONGS(size_in_bits);
		m_current_long_index = 0;
		m_current_long = m_bit_vector[0];
	}

	bool next_index(long *index)
	{
		while (!m_current_long && ++m_current_long_index < m_size_in_longs)
		{
			m_current_long = m_bit_vector[m_current_long_index];
		}

		if (m_current_long_index < m_size_in_longs)
		{
			long bit_index = lowest_bit_set(m_current_long);

			*index = m_current_long_index * LONG_BITS + bit_index;
			m_current_long &= ~(1UL << bit_index);

			return true;
		}

		return false;
	}

private:
	short m_size_in_longs;
	short m_current_long_index;
	unsigned long m_current_long;
	unsigned long *m_bit_vector;
};

/* ---------- public code */

void structure_bsp_compute_cluster_active_pvs(structure_bsp const *structure_bsp, short cluster_index, unsigned long *destination_pvs, short destination_size_in_bytes)
{
	structure_cluster const *starting_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3233, structure_bsp)->clusters, cluster_index, structure_cluster);
	long pvs_size_in_elements = structure_bsp->clusters.count;
	long pvs_size_in_longs = BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count);
	long pvs_size_in_bytes = pvs_size_in_longs * sizeof(unsigned long);
	unsigned long *open_door_pvs = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index);

	match_assert(THIS_FILE, 3239, destination_size_in_bytes==pvs_size_in_bytes);

	if (TEST_BIT(starting_cluster->flags, _structure_cluster_pvs_affected_by_door_portal_bit))
	{
		unsigned long visited_portal_indices[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE)];
		unsigned long expanded_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
		bool expanding_pvs = false;

		memcpy(destination_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, cluster_index), pvs_size_in_bytes);
		memcpy(expanded_pvs, destination_pvs, pvs_size_in_bytes);
		memset(visited_portal_indices, 0, BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->cluster_portals.count) * sizeof(unsigned long));

		do
		{
			c_bit_vector_iterator iterator;
			long iterated_cluster_index;

			expanding_pvs = false;
			iterator.begin(destination_pvs, pvs_size_in_elements);

			while (iterator.next_index(&iterated_cluster_index))
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3267, structure_bsp)->clusters, iterated_cluster_index, structure_cluster);

				for (long cluster_portal_index = 0; cluster_portal_index < cluster->portal_indices.count; cluster_portal_index++)
				{
					long structure_portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3271, cluster)->portal_indices, cluster_portal_index, short);

					if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3273, visited_portal_indices), structure_portal_index))
					{
						cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3275, structure_bsp)->cluster_portals, structure_portal_index, cluster_portal);

						if (TEST_BIT(portal->flags, _cluster_portal_door_bit) && portal_activation_portal_is_active(structure_portal_index))
						{
							unsigned long local_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];

							memcpy(local_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, portal->cluster_indices[0]), pvs_size_in_bytes);
							bit_vector_or(pvs_size_in_elements, local_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, portal->cluster_indices[1]), local_pvs);
							bit_vector_and(pvs_size_in_elements, local_pvs, open_door_pvs, local_pvs);
							bit_vector_or(pvs_size_in_elements, local_pvs, expanded_pvs, expanded_pvs);
						}

						BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3291, visited_portal_indices), structure_portal_index, true);
					}
				}
			}

			if (memcmp(expanded_pvs, destination_pvs, pvs_size_in_bytes) != 0)
			{
				match_assert(THIS_FILE, 3299, pvs_size_in_bytes <= sizeof(expanded_pvs));
				memcpy(destination_pvs, expanded_pvs, pvs_size_in_bytes);
				expanding_pvs = true;
			}
		}
		while (expanding_pvs);
	}
	else
	{
		if (game_mode_get() != _game_mode_multiplayer
			&& (memcmp(open_door_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, cluster_index), pvs_size_in_bytes) == 0) == false)
		{
			static bool x_warned = false;

			if (!x_warned)
			{
				error(_error_silent, "close door pvs not same as regular pvs");
				x_warned = true;
			}
		}

		memcpy(destination_pvs, open_door_pvs, pvs_size_in_bytes);
	}
}

unsigned long *structure_bsp_get_cluster_pvs(structure_bsp const *structure_bsp, short cluster_index)
{
	match_assert(THIS_FILE, 3330, cluster_index>=0 && cluster_index<structure_bsp->clusters.count);
	match_assert(THIS_FILE, 3331, (cluster_index+1)*BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count)<=structure_bsp->cluster_pvs_data.size);

	return TAG_DATA_GET_POINTER(&structure_bsp->cluster_pvs_data, cluster_index * (BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count) * sizeof(unsigned long)), sizeof(unsigned long), unsigned long);
}

/* The bit vectors for closed doors follow those for open doors, unless the structure has none. */
unsigned long *structure_bsp_get_cluster_closed_door_pvs(structure_bsp const *structure_bsp, short cluster_index)
{
	match_assert(THIS_FILE, 3346, structure_bsp);

	long pvs_size_in_longs = BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count);
	long total_regular_pvs_data_size_in_longs = pvs_size_in_longs * structure_bsp->clusters.count;

	match_assert(THIS_FILE, 3351, cluster_index>=0 && cluster_index<structure_bsp->clusters.count);
	match_assert(THIS_FILE, 3352, total_regular_pvs_data_size_in_longs <= LONG_MAX/sizeof(long));

	if (total_regular_pvs_data_size_in_longs * sizeof(unsigned long) < structure_bsp->cluster_pvs_data.size)
	{
		return TAG_DATA_GET_POINTER(&structure_bsp->cluster_pvs_data, 0, structure_bsp->cluster_pvs_data.size, unsigned long) + total_regular_pvs_data_size_in_longs + cluster_index * pvs_size_in_longs;
	}
	else
	{
		return structure_bsp_get_cluster_pvs(structure_bsp, cluster_index);
	}
}

void structure_bsp_find_material_for_strip_index(structure_cluster_data const *cluster_data, long section_strip_index, long *lightmap_group_index, long *part_index, long *part_strip_index)
{
	long index;

	match_assert(THIS_FILE, 3381, cluster_data && lightmap_group_index && part_index && part_strip_index);

	*lightmap_group_index = 0;

	for (index = 0; index < cluster_data->section.parts.count; index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.parts, index, geometry_part);

		if (part->indices_start_index <= section_strip_index && part->indices_length + part->indices_start_index > section_strip_index)
		{
			*part_strip_index = section_strip_index - part->indices_start_index;
			break;
		}
	}

	if (index == cluster_data->section.parts.count)
	{
		*part_index = NONE;
	}
	else
	{
		*part_index = index;
	}
}

extern bool (*g_render_original_scene_callback)(void);

bool structure_bsp_cluster_has_planar_fog(long cluster_index, long expected_planar_fog_definition_index)
{
	scenario const *scenario = global_scenario_get();
	structure_bsp const *structure = global_structure_bsp_get();
	bool has_planar_fog = false;

	if (g_render_original_scene_callback && !g_render_original_scene_callback())
	{
		return false;
	}

	if (scenario && structure && cluster_index != NONE)
	{
		if (scenario_fog_override_is_active(true))
		{
			has_planar_fog = true;
		}
		else
		{
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3440, structure)->clusters, cluster_index, structure_cluster);

			match_assert(THIS_FILE, 3442, cluster);

			if (cluster->planar_fog_designator != NONE)
			{
				if (expected_planar_fog_definition_index != NONE && rasterizer_debug_options.fog_planar_give_a_shit)
				{
					long scenario_planar_fog_index = NONE;

					if (cluster->planar_fog_designator & k_planar_fog_designator_fog_plane_flag)
					{
						long fog_plane_index = cluster->planar_fog_designator & k_planar_fog_designator_index_mask;
						s_structure_fog_plane const *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3454, structure)->fog_planes, fog_plane_index, s_structure_fog_plane);

						match_assert(THIS_FILE, 3456, fog_plane);
						scenario_planar_fog_index = fog_plane->scenario_planar_fog_index;
					}
					else
					{
						scenario_planar_fog_index = cluster->planar_fog_designator & k_planar_fog_designator_index_mask;
					}

					if (scenario_planar_fog_index != NONE)
					{
						s_scenario_planar_fog_palette_entry const *planar_fog_palette_entry = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3466, scenario)->planar_fog_palette, scenario_planar_fog_index, s_scenario_planar_fog_palette_entry);

						match_assert(THIS_FILE, 3468, planar_fog_palette_entry);

						if (planar_fog_palette_entry->planar_fog.index == expected_planar_fog_definition_index)
						{
							has_planar_fog = true;
						}
					}
				}
				else
				{
					has_planar_fog = true;
				}
			}
		}
	}

	return has_planar_fog;
}

bool structure_bsp_cluster_data_available(structure_cluster const *cluster)
{
	match_assert(THIS_FILE, 3494, cluster);

	return !geometry_cache_in_use() || geometry_cache_block_loaded(&cluster->block_info);
}

structure_cluster_data const *structure_bsp_cluster_get_cached_data(structure_cluster const *cluster)
{
	structure_cluster_data const *cluster_data = NULL;

	if (structure_bsp_cluster_data_available(cluster))
	{
		cluster_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3506, cluster)->cluster_data, 0, structure_cluster_data);
	}

	match_vassert(THIS_FILE, 3509, cluster_data, "structure_bsp_cluster_data is unavailable (you must load it using geometry_cache_block_load!)");

	return cluster_data;
}

struct s_collision_bsp_physics_definition
{
	byte unknown00[0x18];
	collision_bsp const *bsp;
	byte unknown20[0xA0 - 0x20];
};
static_assert(sizeof(s_collision_bsp_physics_definition) == 0xA0);

void collision_bsp_physics_fixup(s_collision_bsp_physics_definition *definition, collision_bsp const *bsp);
extern bool g_havok_skip_game_state_procs;

void structure_bsp_fixup(long structure_bsp_definition_index)
{
	if (g_havok_skip_game_state_procs)
	{
		return;
	}

	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_definition_index);

	for (long definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; definition_index++)
	{
		structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);

		if (definition->bsp.surfaces.count > 0)
		{
			s_collision_bsp_physics_definition *bsp_physics = TAG_BLOCK_GET_ELEMENT(&definition->bsp_physics, 0, s_collision_bsp_physics_definition);

			collision_bsp_physics_fixup(bsp_physics, &definition->bsp);
		}
	}
}

char const *structure_bsp_cluster_debug_info_get_error_string_const(long flag_index)
{
	switch (flag_index)
	{
	case _structure_cluster_debug_info_error_multiple_fog_plane_bit:
		return "multiple fog planes";
	case _structure_cluster_debug_info_error_fog_zone_collision_bit:
		return "fog plane / zone different media";
	case _structure_cluster_debug_info_error_fog_zone_immersion_bit:
		return "multiple immersed fog zones";
	default:
		return "unknown";
	}
}

char const *structure_bsp_cluster_debug_info_get_warning_string_const(long flag_index)
{
	switch (flag_index)
	{
	case _structure_cluster_debug_info_warning_multiple_visible_fog_plane_bit:
		return "multiple visible fog planes";
	case _structure_cluster_debug_info_warning_visible_fog_plane_omission_bit:
		return "visible fog plane omission";
	case _structure_cluster_debug_info_warning_fog_plane_missed_bit:
		return "fog plane missed BSP";
	default:
		return "unknown";
	}
}
