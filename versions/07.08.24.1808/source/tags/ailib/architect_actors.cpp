/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actors.h"
#include "ai/ai_reference_frame.h"
#include "ai/firing_positions.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"

/* ---------- constants */

#define THIS_FILE "..\\architect\\tags\\ailib\\architect_actors.cpp"

enum
{
	k_actor_firing_position_hash_buckets = 1024,
	k_actor_firing_position_hash_maximum_elements = 256
};

/* ---------- globals */

s_data_array *actor_data;
c_hash_table<long, long> g_actor_firing_position_hash;

/* ---------- code */

bool firing_position_ref_hash_compare(void const *key1, void const *key2)
{
	return key1 == key2;
}

unsigned long firing_position_ref_hash_function(void const *key)
{
	unsigned long result;
	firing_position_ref fp_ref = *(firing_position_ref const *)&key;

	result = fp_ref.firing_position_index & 0xFF;
	result <<= 2;

	return result;
}

void actors_initialize(void)
{
	actor_data = data_new("actor", MAXIMUM_ACTORS_PER_MAP, sizeof(actor_datum), 0, THIS_FILE, 34, g_gamestate_allocation);
	match_assert(THIS_FILE, 35, actor_data);
	g_ai_reference_frame_data = (ai_reference_frame *)game_state_malloc("ai_reference_frame", NULL, k_maximum_reference_frames_per_map * sizeof(ai_reference_frame));
	match_malloc_assert(THIS_FILE, 38, g_ai_reference_frame_data);
	g_actor_firing_position_hash.create(
		"actor firing-position owners",
		k_actor_firing_position_hash_buckets,
		k_actor_firing_position_hash_maximum_elements,
		firing_position_ref_hash_function,
		firing_position_ref_hash_compare,
		THIS_FILE,
		48,
		g_gamestate_allocation);
}

void actors_initialize_for_new_map(void)
{
	data_make_valid(actor_data);
	g_actor_firing_position_hash.reset();
}

void actors_dispose(void)
{
	g_actor_firing_position_hash.dispose(THIS_FILE, 65);
}
