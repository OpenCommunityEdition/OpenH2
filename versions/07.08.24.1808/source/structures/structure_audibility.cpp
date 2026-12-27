/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_portals.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "structures/structure_audibility.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\structures\\structure_audibility.cpp"

/* Distances between clusters are stored in a byte. What is in between is spread over the range of the structure. */
enum
{
	k_zero_encoded_cluster_distance = 0,
	k_max_encoded_cluster_distance = UNSIGNED_CHAR_MAX
};

/* Structures without audibility have the older sound cluster data: a distance and a flag in a byte. */
enum
{
	_encoded_sound_ai_deafening_bit = 7
};

static real const k_maximum_cluster_distance = 256.0f;

/* ---------- prototypes */

static long encoded_matrix_get_element_count(long matrix_rank);
static long encode_row_and_column_to_index(long row_index, long column_index, long matrix_rank);
static bool valid_dword_bit_vector_index(unsigned long bit_index, long bit_vector_dword_size);
static byte structure_bsp_get_cluster_encoded_sound_distance(structure_bsp *structure_bsp, short from_cluster_index, short to_cluster_index);
static byte *structure_bsp_get_cluster_encoded_sound_data(structure_bsp *structure_bsp, short row_index, short column_index);

/* ---------- globals */

#ifdef TAG_BUILD

TAG_BLOCK(door_encoded_pas_block, k_maximum_machine_door_portal_associations*2*BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE), sizeof(dword), NULL, NULL, NULL)
{
	{ _field_long_integer, "" },
	FIELD_TERMINATOR
};

TAG_BLOCK(cluster_door_portal_encoded_pas_block, MAXIMUM_CLUSTERS_PER_STRUCTURE*BIT_VECTOR_SIZE_IN_LONGS(k_maximum_machine_door_portal_associations), sizeof(dword), NULL, NULL, NULL)
{
	{ _field_long_integer, "" },
	FIELD_TERMINATOR
};

TAG_BLOCK(ai_deafening_encoded_pas_block, BIT_VECTOR_SIZE_IN_LONGS((MAXIMUM_CLUSTERS_PER_STRUCTURE*(MAXIMUM_CLUSTERS_PER_STRUCTURE-1))/2), sizeof(dword), NULL, NULL, NULL)
{
	{ _field_long_integer, "" },
	FIELD_TERMINATOR
};

TAG_BLOCK(encoded_cluster_distances_block, (MAXIMUM_CLUSTERS_PER_STRUCTURE*(MAXIMUM_CLUSTERS_PER_STRUCTURE-1))/2, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "" },
	FIELD_TERMINATOR
};

TAG_BLOCK(occluder_to_machine_door_mapping, k_maximum_machine_door_portal_associations, sizeof(char), NULL, NULL, NULL)
{
	{ _field_char_integer, "machine door index" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(structure_bsp_audibility_block, 1, sizeof(s_structure_audibility), NULL, NULL, NULL)
{
	{ _field_long_integer, "door portal count" },
	{ _field_real_bounds, "cluster distance bounds" },
	{ _field_block, "encoded door pas", &door_encoded_pas_block },
	{ _field_block, "cluster door portal encoded pas", &cluster_door_portal_encoded_pas_block },
	{ _field_block, "ai deafening pas", &ai_deafening_encoded_pas_block },
	{ _field_block, "cluster distances", &encoded_cluster_distances_block },
	{ _field_block, "machine door mapping", &occluder_to_machine_door_mapping },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- public code */

bool structure_get_cluster_ai_deafening(structure_bsp *structure, long listener_cluster_index, long source_cluster_index)
{
	bool ai_deafening = false;

	match_assert(THIS_FILE, 125, structure);

	if (listener_cluster_index != source_cluster_index)
	{
		if (structure->audibility.count > 0)
		{
			s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 131, structure)->audibility, 0, s_structure_audibility);
			unsigned long const *ai_defening_bit_vector = TAG_BLOCK_GET_RANGE(&audibility->ai_deafening_encoded_pas, 0, audibility->ai_deafening_encoded_pas.count, unsigned long);
			long bit_index = encode_row_and_column_to_index(listener_cluster_index, source_cluster_index, structure->clusters.count);

			match_assert(THIS_FILE, 135, valid_dword_bit_vector_index(bit_index, audibility->ai_deafening_encoded_pas.count));

			ai_deafening = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 136, ai_defening_bit_vector), bit_index);
		}
		else
		{
			byte encoded_distance = structure_bsp_get_cluster_encoded_sound_distance(structure, (short)listener_cluster_index, (short)source_cluster_index);

			ai_deafening = TEST_BIT(encoded_distance, _encoded_sound_ai_deafening_bit);
		}
	}

	return ai_deafening;
}

void structure_get_door_portal_pas(structure_bsp *structure, long door_occluder_index, c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> *out_front_pas, c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> *out_back_pas)
{
	match_assert(THIS_FILE, 154, structure);
	match_assert(THIS_FILE, 155, out_front_pas);
	match_assert(THIS_FILE, 156, out_back_pas);
	match_assert(THIS_FILE, 158, structure);

	if (structure->audibility.count > 0)
	{
		s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 161, structure)->audibility, 0, s_structure_audibility);

		match_assert(THIS_FILE, 163, IN_RANGE(door_occluder_index, 0, audibility->door_occluder_count-1));

		long portal_pas_index = 2 * door_occluder_index;
		long cluster_pas_size = BIT_VECTOR_SIZE_IN_LONGS(structure->clusters.count);
		unsigned long const *front_side_pas = TAG_BLOCK_GET_RANGE(&audibility->door_portals_encoded_pas, portal_pas_index * cluster_pas_size, cluster_pas_size, unsigned long);
		unsigned long const *back_side_pas = TAG_BLOCK_GET_RANGE(&audibility->door_portals_encoded_pas, (portal_pas_index + 1) * cluster_pas_size, cluster_pas_size, unsigned long);

		out_front_pas->set_bits_direct_destructive(structure->clusters.count, front_side_pas);
		out_back_pas->set_bits_direct_destructive(structure->clusters.count, back_side_pas);
	}
	else
	{
		out_front_pas->clear();
		out_back_pas->clear();
	}
}

void structure_get_cluster_potential_door_set(structure_bsp *structure, long cluster_index, c_static_flags<k_maximum_machine_door_portal_associations> *out_cluster_door_flags)
{
	match_assert(THIS_FILE, 188, structure);
	match_assert(THIS_FILE, 189, out_cluster_door_flags);
	match_assert(THIS_FILE, 190, IN_RANGE(cluster_index, 0, structure->clusters.count-1));

	if (structure->audibility.count > 0)
	{
		s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 194, structure)->audibility, 0, s_structure_audibility);

		if (audibility->door_occluder_count > 0)
		{
			long door_portal_dword_count = BIT_VECTOR_SIZE_IN_LONGS(audibility->door_occluder_count);
			long offset = cluster_index * door_portal_dword_count;
			unsigned long const *cluster_door_portal_flags = TAG_BLOCK_GET_RANGE(&audibility->cluster_door_portal_encoded_pas, offset, door_portal_dword_count, unsigned long);

			out_cluster_door_flags->set_bits_direct_destructive(audibility->door_occluder_count, cluster_door_portal_flags);
		}
	}
	else
	{
		out_cluster_door_flags->clear();
	}
}

real structure_get_cluster_distance(structure_bsp *structure, long start_cluster_index, long end_cluster_index)
{
	match_assert(THIS_FILE, 218, structure);
	match_assert(THIS_FILE, 219, IN_RANGE(start_cluster_index, 0, structure->clusters.count-1));
	match_assert(THIS_FILE, 220, IN_RANGE(end_cluster_index, 0, structure->clusters.count-1));

	real cluster_distance = start_cluster_index != end_cluster_index ? 255.0f : 0.0f;

	if (start_cluster_index != end_cluster_index)
	{
		if (structure->audibility.count > 0)
		{
			s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 230, structure)->audibility, 0, s_structure_audibility);
			long encoded_distance_index = encode_row_and_column_to_index(start_cluster_index, end_cluster_index, structure->clusters.count);
			byte encoded_distance = *match_assert_return(THIS_FILE, 233, TAG_BLOCK_GET_ELEMENT(&audibility->cluster_to_cluster_encoded_distances, encoded_distance_index, byte));

			if (encoded_distance == k_zero_encoded_cluster_distance)
			{
				cluster_distance = 0.0f;
			}
			else if (encoded_distance == k_max_encoded_cluster_distance)
			{
				cluster_distance = k_maximum_cluster_distance;
			}
			else
			{
				real normalized_distance = (encoded_distance - 1) / 253.0f;

				cluster_distance = interpolate_linear(audibility->minimum_cluster_distance, audibility->maximum_cluster_distance, normalized_distance);
			}
		}
		else
		{
			byte encoded_distance = structure_bsp_get_cluster_encoded_sound_distance(structure, (short)start_cluster_index, (short)end_cluster_index);

			cluster_distance = (encoded_distance & ~FLAG(_encoded_sound_ai_deafening_bit)) * 256.0f / 127.0f;
		}
	}

	return cluster_distance;
}

bool structure_cluster_is_in_door_pas(structure_bsp *structure, long door_occluder_index, long cluster_index)
{
	match_assert(THIS_FILE, 264, structure);
	match_assert(THIS_FILE, 265, IN_RANGE(cluster_index, 0, structure->clusters.count-1));

	s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 267, structure)->audibility, 0, s_structure_audibility);

	match_assert(THIS_FILE, 268, audibility);
	match_assert(THIS_FILE, 270, IN_RANGE(door_occluder_index, 0, audibility->door_occluder_count-1));

	long portal_pas_index = 2 * door_occluder_index;
	long cluster_pas_size = BIT_VECTOR_SIZE_IN_LONGS(structure->clusters.count);
	unsigned long const *front_side_pas = TAG_BLOCK_GET_RANGE(&audibility->door_portals_encoded_pas, portal_pas_index * cluster_pas_size, cluster_pas_size, unsigned long);
	unsigned long const *back_side_pas = TAG_BLOCK_GET_RANGE(&audibility->door_portals_encoded_pas, (portal_pas_index + 1) * cluster_pas_size, cluster_pas_size, unsigned long);

	return BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 278, front_side_pas), cluster_index) || BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 278, back_side_pas), cluster_index);
}

long structure_get_machine_door_index(structure_bsp *structure, long door_occluder_index)
{
	match_assert(THIS_FILE, 285, structure);

	s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 287, structure)->audibility, 0, s_structure_audibility);

	match_assert(THIS_FILE, 288, audibility);
	match_assert(THIS_FILE, 289, IN_RANGE(door_occluder_index, 0, audibility->door_occluder_count-1));

	return *match_assert_return(THIS_FILE, 291, TAG_BLOCK_GET_ELEMENT(&audibility->door_to_machine_door_index_mapping, door_occluder_index, char));
}

long structure_find_door_occluder_index(structure_bsp *structure, long machine_door_index)
{
	match_assert(THIS_FILE, 298, structure);

	long matching_door_occluder_index = NONE;

	if (machine_door_index != NONE && structure->audibility.count > 0)
	{
		s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 304, structure)->audibility, 0, s_structure_audibility);

		for (long door_occluder_index = 0; door_occluder_index < audibility->door_to_machine_door_index_mapping.count; door_occluder_index++)
		{
			long stored_machine_door_index = *TAG_BLOCK_GET_ELEMENT(&audibility->door_to_machine_door_index_mapping, door_occluder_index, char);

			if (stored_machine_door_index == machine_door_index)
			{
				matching_door_occluder_index = door_occluder_index;
				break;
			}
		}
	}

	return matching_door_occluder_index;
}

long structure_get_closest_door_portal_cluster_index_index(structure_bsp *structure, long door_occluder_index, long source_cluster_index)
{
	long portal_cluster_index_index = NONE;

	match_assert(THIS_FILE, 326, structure);
	match_assert(THIS_FILE, 327, IN_RANGE(source_cluster_index, 0, structure->clusters.count-1));

	if (structure->audibility.count > 0)
	{
		s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 331, structure)->audibility, 0, s_structure_audibility);

		match_assert(THIS_FILE, 333, IN_RANGE(door_occluder_index, 0, audibility->door_occluder_count-1));

		long portal_pas_index = 2 * door_occluder_index;
		long cluster_pas_size = BIT_VECTOR_SIZE_IN_LONGS(structure->clusters.count);
		unsigned long const *front_side_pas = TAG_BLOCK_GET_RANGE(&audibility->door_portals_encoded_pas, portal_pas_index * cluster_pas_size, cluster_pas_size, unsigned long);
		unsigned long const *back_side_pas = TAG_BLOCK_GET_RANGE(&audibility->door_portals_encoded_pas, (portal_pas_index + 1) * cluster_pas_size, cluster_pas_size, unsigned long);
		bool in_front_side = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 341, front_side_pas), source_cluster_index);
		bool in_back_side = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 342, back_side_pas), source_cluster_index);

		if (in_front_side)
		{
			portal_cluster_index_index = 0;
		}
		else if (in_back_side)
		{
			portal_cluster_index_index = 1;
		}
	}

	return portal_cluster_index_index;
}

#ifdef TAG_BUILD

bool structure_audibility_new(structure_bsp *structure)
{
	match_assert(THIS_FILE, 361, structure);

	bool success = false;

	tag_block_delete_all_elements(&structure->audibility);

	if (tag_block_resize(&structure->audibility, 1))
	{
		s_structure_audibility *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 368, structure)->audibility, 0, s_structure_audibility);

		success = true;
		audibility->door_occluder_count = 0;
		audibility->minimum_cluster_distance = 1.0f;
		audibility->maximum_cluster_distance = k_maximum_cluster_distance;

		for (long portal_index = 0; portal_index < structure->cluster_portals.count; portal_index++)
		{
			cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 377, structure)->cluster_portals, portal_index, cluster_portal);

			if (TEST_FLAG(portal->flags, _cluster_portal_door_bit))
			{
				audibility->door_occluder_count++;
			}
		}

		long door_portals_encoded_pas_count = audibility->door_occluder_count * 2 * BIT_VECTOR_SIZE_IN_LONGS(structure->clusters.count);

		if (!tag_block_resize(&audibility->door_portals_encoded_pas, door_portals_encoded_pas_count))
		{
			error(_error_silent, c_string_resource(2657).c_str()); /* failed to allocate door audible set */
			success = false;
		}

		long cluster_door_count = BIT_VECTOR_SIZE_IN_LONGS(audibility->door_occluder_count) * structure->clusters.count;

		if (!tag_block_resize(&audibility->cluster_door_portal_encoded_pas, cluster_door_count))
		{
			error(_error_silent, c_string_resource(2658).c_str()); /* failed to allocate cluster=>door set */
			success = false;
		}

		long element_count = encoded_matrix_get_element_count(structure->clusters.count);

		if (!tag_block_resize(&audibility->ai_deafening_encoded_pas, BIT_VECTOR_SIZE_IN_LONGS(element_count)))
		{
			error(_error_silent, c_string_resource(2659).c_str()); /* failed to allocate ai deafening set */
			success = false;
		}

		if (!tag_block_resize(&audibility->cluster_to_cluster_encoded_distances, element_count))
		{
			error(_error_silent, c_string_resource(2660).c_str()); /* failed to allocate encoded cluster distances */
			success = false;
		}
		else if (element_count > 0)
		{
			csmemset(TAG_BLOCK_GET_RANGE(&audibility->cluster_to_cluster_encoded_distances, 0, element_count, byte), k_max_encoded_cluster_distance, element_count);
		}

		if (!tag_block_resize(&audibility->door_to_machine_door_index_mapping, audibility->door_occluder_count))
		{
			error(_error_silent, c_string_resource(2661).c_str()); /* failed to allocate occluder to door portal index mapping */
		}
		else if (audibility->door_occluder_count > 0)
		{
			csmemset(TAG_BLOCK_GET_RANGE(&audibility->door_to_machine_door_index_mapping, 0, audibility->door_occluder_count, char), NONE, audibility->door_occluder_count);
		}
	}

	return success;
}

void structure_set_cluster_ai_deafening(structure_bsp *structure, long listener_cluster_index, long source_cluster_index, bool ai_deafening)
{
	match_assert(THIS_FILE, 468, structure);

	s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 470, structure)->audibility, 0, s_structure_audibility);
	unsigned long *ai_defening_bit_vector = TAG_BLOCK_GET_RANGE(&audibility->ai_deafening_encoded_pas, 0, audibility->ai_deafening_encoded_pas.count, unsigned long);
	long bit_index = encode_row_and_column_to_index(listener_cluster_index, source_cluster_index, structure->clusters.count);

	match_assert(THIS_FILE, 474, valid_dword_bit_vector_index(bit_index, audibility->ai_deafening_encoded_pas.count));

	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 476, ai_defening_bit_vector), bit_index, ai_deafening);
}

void structure_set_door_portal_pas(structure_bsp *structure, long door_occluder_index, c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> const *in_front_pas, c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> const *in_back_pas)
{
	match_assert(THIS_FILE, 487, structure);
	match_assert(THIS_FILE, 488, in_front_pas);
	match_assert(THIS_FILE, 489, in_back_pas);

	s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 491, structure)->audibility, 0, s_structure_audibility);

	match_assert(THIS_FILE, 493, IN_RANGE(door_occluder_index, 0, audibility->door_occluder_count-1));

	long portal_pas_index = 2 * door_occluder_index;
	long cluster_pas_size = BIT_VECTOR_SIZE_IN_LONGS(structure->clusters.count);
	unsigned long *front_side_pas = TAG_BLOCK_GET_RANGE(&audibility->door_portals_encoded_pas, portal_pas_index * cluster_pas_size, cluster_pas_size, unsigned long);
	unsigned long *back_side_pas = TAG_BLOCK_GET_RANGE(&audibility->door_portals_encoded_pas, (portal_pas_index + 1) * cluster_pas_size, cluster_pas_size, unsigned long);

	csmemcpy(front_side_pas, in_front_pas->get_bits_direct(), BIT_VECTOR_SIZE_IN_LONGS(structure->clusters.count) * sizeof(unsigned long));
	csmemcpy(back_side_pas, in_back_pas->get_bits_direct(), BIT_VECTOR_SIZE_IN_LONGS(structure->clusters.count) * sizeof(unsigned long));
}

void structure_set_cluster_potential_door_set(structure_bsp *structure, long cluster_index, c_static_flags<k_maximum_machine_door_portal_associations> const *in_cluster_door_flags)
{
	match_assert(THIS_FILE, 512, structure);
	match_assert(THIS_FILE, 513, in_cluster_door_flags);

	s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 514, structure)->audibility, 0, s_structure_audibility);

	match_assert(THIS_FILE, 516, IN_RANGE(cluster_index, 0, structure->clusters.count-1));

	long door_portal_dword_count = BIT_VECTOR_SIZE_IN_LONGS(audibility->door_occluder_count);
	long offset = cluster_index * door_portal_dword_count;
	unsigned long *cluster_door_portal_flags = TAG_BLOCK_GET_RANGE(&audibility->cluster_door_portal_encoded_pas, offset, door_portal_dword_count, unsigned long);

	csmemcpy(cluster_door_portal_flags, in_cluster_door_flags->get_bits_direct(), BIT_VECTOR_SIZE_IN_LONGS(audibility->door_occluder_count) * sizeof(unsigned long));
}

void structure_set_cluster_distance_bounds(structure_bsp *structure, real minimum_cluster_distance, real maximum_cluster_distance)
{
	match_assert(THIS_FILE, 532, structure);

	s_structure_audibility *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 533, structure)->audibility, 0, s_structure_audibility);

	audibility->minimum_cluster_distance = minimum_cluster_distance;
	audibility->maximum_cluster_distance = maximum_cluster_distance;
}

void structure_set_cluster_distance(structure_bsp *structure, long start_cluster_index, long end_cluster_index, real cluster_distance)
{
	match_assert(THIS_FILE, 547, structure);

	s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 548, structure)->audibility, 0, s_structure_audibility);

	match_assert(THIS_FILE, 550, IN_RANGE(start_cluster_index, 0, structure->clusters.count-1));
	match_assert(THIS_FILE, 551, IN_RANGE(end_cluster_index, 0, structure->clusters.count-1));

	long encoded_distance_index = encode_row_and_column_to_index(start_cluster_index, end_cluster_index, structure->clusters.count);
	byte *encoded_distance = TAG_BLOCK_GET_ELEMENT(&audibility->cluster_to_cluster_encoded_distances, encoded_distance_index, byte);

	if (realcmp(cluster_distance, 0.0f))
	{
		*encoded_distance = k_zero_encoded_cluster_distance;
	}
	else if (cluster_distance >= k_maximum_cluster_distance)
	{
		*encoded_distance = k_max_encoded_cluster_distance;
	}
	else
	{
		real normalized_distance = normalize_and_clamp_linear(audibility->minimum_cluster_distance, audibility->maximum_cluster_distance, cluster_distance, true);
		long distance;

		cluster_distance = interpolate_linear(audibility->minimum_cluster_distance, audibility->maximum_cluster_distance, normalized_distance);
		distance = real_to_long_round(normalized_distance * 253.0f);
		*encoded_distance = (byte)(PIN(distance, 0, 253) + 1);
	}
}

void structure_build_machine_door_index_mapping(structure_bsp *structure)
{
	match_assert(THIS_FILE, 582, structure);

	if (structure->audibility.count > 0)
	{
		s_structure_audibility const *audibility = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 586, structure)->audibility, 0, s_structure_audibility);

		if (audibility->door_occluder_count > 0)
		{
			long machine_door_count = game_get_machine_door_portal_indices_count();
			c_static_array<long, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> portal_to_occluder_mapping;

			csmemset(TAG_BLOCK_GET_RANGE(&audibility->door_to_machine_door_index_mapping, 0, audibility->door_occluder_count, char), NONE, audibility->door_occluder_count);

			for (long portal_index = 0, door_occluder_index = 0; portal_index < structure->cluster_portals.count; portal_index++)
			{
				cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 601, structure)->cluster_portals, portal_index, cluster_portal);

				if (TEST_FLAG(portal->flags, _cluster_portal_door_bit))
				{
					match_assert(THIS_FILE, 605, door_occluder_index<audibility->door_occluder_count);

					portal_to_occluder_mapping[portal_index] = door_occluder_index++;
				}
				else
				{
					portal_to_occluder_mapping[portal_index] = NONE;
				}
			}

			for (long machine_door_index = 0; machine_door_index < machine_door_count; machine_door_index++)
			{
				long portal_index = game_get_machine_door_portal_index((word)machine_door_index);
				long door_occluder_index = portal_to_occluder_mapping[portal_index];

				*TAG_BLOCK_GET_ELEMENT(&audibility->door_to_machine_door_index_mapping, door_occluder_index, char) = (char)machine_door_index;
			}
		}
	}
}

#endif

/* ---------- private code */

/* The matrices are symmetric, so only what is right of the diagonal is stored. */
static long encoded_matrix_get_element_count(long matrix_rank)
{
	long last_index = matrix_rank - 1;

	return matrix_rank * last_index - last_index * (last_index + 1) / 2;
}

static long encode_row_and_column_to_index(long row_index, long column_index, long matrix_rank)
{
	match_assert(THIS_FILE, 633, IN_RANGE(row_index, 0, matrix_rank-1));
	match_assert(THIS_FILE, 634, IN_RANGE(column_index, 0, matrix_rank-1));
	match_assert(THIS_FILE, 635, row_index!=column_index);

	long min_index = MIN(row_index, column_index);
	long max_index = MAX(row_index, column_index);
	long start_offset = matrix_rank * min_index - min_index * (min_index + 1) / 2;

	return start_offset + max_index - min_index - 1;
}

static bool valid_dword_bit_vector_index(unsigned long bit_index, long bit_vector_dword_size)
{
	return IN_RANGE(bit_index, 0, bit_vector_dword_size * sizeof(unsigned long) * LONG_BITS - 1);
}

static byte structure_bsp_get_cluster_encoded_sound_distance(structure_bsp *structure_bsp, short from_cluster_index, short to_cluster_index)
{
	byte result;

	match_assert(THIS_FILE, 678, from_cluster_index>=0 && from_cluster_index<structure_bsp->clusters.count);
	match_assert(THIS_FILE, 679, to_cluster_index>=0 && to_cluster_index<structure_bsp->clusters.count);

	if (from_cluster_index != to_cluster_index)
	{
		if (from_cluster_index > to_cluster_index)
		{
			short temp = from_cluster_index;

			from_cluster_index = to_cluster_index;
			to_cluster_index = temp;
		}

		result = *structure_bsp_get_cluster_encoded_sound_data(structure_bsp, from_cluster_index, to_cluster_index);
	}
	else
	{
		result = 0;
	}

	return result;
}

static byte *structure_bsp_get_cluster_encoded_sound_data(structure_bsp *structure_bsp, short row_index, short column_index)
{
	long offset = structure_bsp->clusters.count * row_index - row_index * (row_index + 1) / 2 + column_index - row_index - 1;

	match_assert(THIS_FILE, 663, row_index<column_index);
	match_assert(THIS_FILE, 664, offset>=0 && offset<structure_bsp->sound_cluster_data.size);

	return TAG_DATA_GET_POINTER(&structure_bsp->sound_cluster_data, offset, structure_bsp->sound_cluster_data.size, byte);
}
