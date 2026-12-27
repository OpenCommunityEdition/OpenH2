#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/firing_positions.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_scenario_definitions.cpp"

enum
{
	MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT = 6
};

enum
{
	_zone_manual_structure_bsp_index_bit = 0
};

/* ---------- public code */

short ai_scenario_find_cluster_index(structure_bsp *structure_bsp, real_point3d const *position)
{
	short cluster_index = NONE;
	real_point3d adjusted_position;

	point_from_line3d(position, global_up3d, 0.1f, &adjusted_position);
	long leaf_index = bsp3d_test_point(
		(bsp3d const *)TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 647, structure_bsp)->collision_bsp, 0, collision_bsp),
		0,
		&adjusted_position);
	if (leaf_index != NONE)
	{
		cluster_index = (TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 651, structure_bsp)->leaves, leaf_index, structure_leaf const))->cluster_index;
	}

	return cluster_index;
}




short choose_random_array_element(void *array, short element_size, short element_count, short weight_field_offset, unsigned long *used_bit_vector)
{
	short random_index = NONE;
	real total_weight = 0.0f;
	short index;
	real *weight;

	for (index = 0, weight = (real *)((byte *)array + weight_field_offset);
		index < element_count;
		index++, weight = (real *)((byte *)weight + element_size))
	{
		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 678, used_bit_vector), index))
		{
			total_weight += *weight;
		}
	}

	if (total_weight > 0.0f)
	{
		real random_weight = _real_random_range(get_random_seed_address(), "ai-random-array", THIS_FILE, 687, 0.0f, total_weight);

		total_weight = 0.0f;
		for (index = 0, weight = (real *)((byte *)array + weight_field_offset);
			index < element_count;
			index++, weight = (real *)((byte *)weight + element_size))
		{
			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 694, used_bit_vector), index))
			{
				total_weight += *weight;
				if (random_weight <= total_weight)
				{
					random_index = index;
					break;
				}
			}
		}
	}

	return random_index;
}
