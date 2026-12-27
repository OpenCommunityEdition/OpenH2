/* ---------- headers */

#include "cseries/cseries.h"
#include "items/garbage.h"
#include "math/random_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\items\\garbage.cpp"

/* ---------- code */

bool garbage_new(long garbage_index)
{
	garbage_datum *garbage = garbage_get(garbage_index);

	object_set_garbage(garbage_index, true);
	SET_FLAG(garbage->object.flags, _object_deleted_when_deactivated_bit, true);
	SET_FLAG(garbage->object.flags, _object_shadowless_bit, true);
	garbage->garbage.destroy_timer = _random_range(get_global_random_seed_address(), THIS_FILE, 27, 300, 600);

	return true;
}

bool garbage_update(long garbage_index)
{
	garbage_datum *garbage = garbage_get(garbage_index);
	bool exists;

	garbage->garbage.destroy_timer--;
	exists = garbage->garbage.destroy_timer > 0;

	if (!exists)
	{
		object_delete(garbage_index);
	}

	return exists;
}
