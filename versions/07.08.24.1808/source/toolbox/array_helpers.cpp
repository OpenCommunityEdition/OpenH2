/* ---------- headers */

#include "cseries/cseries.h"
#include "toolbox/array_helpers.h"

/* ---------- constants */

#define THIS_FILE "..\\toolbox\\array_helpers.cpp"

/* ---------- code */

void build_old_to_new_index_map(unsigned long const *deleted_items_bit_vector, long *out_old_to_new_index_map, long old_index_count)
{
	long old_index;
	long deleted_count;

	match_assert(THIS_FILE, 14, out_old_to_new_index_map);
	match_assert(THIS_FILE, 15, deleted_items_bit_vector || old_index_count==0);

	for (old_index = 0, deleted_count = 0; old_index < old_index_count; old_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 19, deleted_items_bit_vector), old_index))
		{
			deleted_count++;
			out_old_to_new_index_map[old_index] = NONE;
		}
		else
		{
			out_old_to_new_index_map[old_index] = old_index - deleted_count;
		}
	}
}
