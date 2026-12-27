#ifndef __EDITOR_CAN_EDIT_H__
#define __EDITOR_CAN_EDIT_H__
#pragma once

/* ---------- prototypes */

struct tag_block_definition;

bool editor_can_edit_block(long tag_index, tag_block_definition const *definition);

#endif // __EDITOR_CAN_EDIT_H__
