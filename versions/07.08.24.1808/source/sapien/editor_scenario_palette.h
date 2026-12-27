#ifndef __EDITOR_SCENARIO_PALETTE_H__
#define __EDITOR_SCENARIO_PALETTE_H__
#pragma once

/* ---------- headers */

#include "sapien/utility_wrappers.h"

/* ---------- types */

class bit_vector;
struct tag_block;

/* ---------- prototypes */

void editor_delete_palette_entry(tag_block *block, long index, long tag_index);
void editor_delete_block_elements(long tag_index, tag_block *block, bit_vector const &deleted_items);
void editor_reorder_block_elements(long tag_index, tag_block *block, long const *old_index_to_new_index_map, long count);
void editor_get_block_element_references(long tag_index, tag_block *block, dynamic_array_wrapper<long> *out_block_element_references);

#endif // __EDITOR_SCENARIO_PALETTE_H__
