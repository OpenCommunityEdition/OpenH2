#ifndef __ARRAY_HELPERS_H__
#define __ARRAY_HELPERS_H__
#pragma once

/* ---------- prototypes */

/* The name is not known. Where the elements of an array are after those with a bit in the vector were deleted; a deleted one is NONE. */
void build_old_to_new_index_map(unsigned long const *deleted_items_bit_vector, long *out_old_to_new_index_map, long old_index_count);

#endif // __ARRAY_HELPERS_H__
