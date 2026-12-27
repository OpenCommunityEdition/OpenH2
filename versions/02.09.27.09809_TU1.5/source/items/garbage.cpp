/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "items/garbage.h"
#include "math/random_math.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\items\\garbage.cpp"

static real const k_garbage_minimum_lifetime = 10.0f;
static real const k_garbage_maximum_lifetime = 20.0f;

/* ---------- public code */

bool garbage_new(long garbage_index, object_placement_data *data, bool *out_of_memory)
{
	garbage_datum *garbage = garbage_get(garbage_index);
	real lifetime;

	object_set_garbage(garbage_index, true, 0);
	garbage->object.flags.set(_object_deleted_when_deactivated_bit, true);
	lifetime = _real_random_range(
		get_random_seed_address(),
		"garbage-timer",
		THIS_FILE,
		33,
		k_garbage_minimum_lifetime,
		k_garbage_maximum_lifetime);
	/* nothing reads destroy_time, so the lifetime has no effect */
	garbage->garbage.destroy_time = game_time_get() + game_seconds_to_ticks_round(lifetime);
	garbage->object.flags.set(_object_shadowless_bit, true);

	return true;
}
