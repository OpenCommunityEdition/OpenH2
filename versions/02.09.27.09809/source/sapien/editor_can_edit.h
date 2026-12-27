#ifndef __EDITOR_CAN_EDIT_H__
#define __EDITOR_CAN_EDIT_H__
#pragma once

/* ---------- prototypes */

class tag_block_interface;

bool editor_can_edit_block(long tag_index, tag_block_interface const *block_interface);

#endif // __EDITOR_CAN_EDIT_H__
