#ifndef __EDITOR_SCENARIO_PALETTE_H__
#define __EDITOR_SCENARIO_PALETTE_H__
#pragma once

/* ---------- types */

class bit_vector;
struct tag_block;

/* ---------- prototypes */

void editor_delete_palette_entry(tag_block *block, long index, long tag_index);
void editor_delete_block_elements(long tag_index, tag_block *block, bit_vector const &deleted_items);

#endif // __EDITOR_SCENARIO_PALETTE_H__
