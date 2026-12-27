#ifndef __EDITOR_FOLDERS_H__
#define __EDITOR_FOLDERS_H__
#pragma once

/* ---------- types */

class bit_vector;
class tag_block_interface;

/* ---------- prototypes */

/* The folders that the elements of a block of the scenario are in. The block is given by its offset in the tag. */
void editor_folders_initialize();
void editor_folders_dispose();
void editor_folders_initialize_for_new_map();
void editor_folders_dispose_from_old_map();
void editor_folders_update(long tag_offset, tag_block_interface *block);
bool editor_folders_exist(long tag_offset);
long editor_folders_get_count(long tag_offset);
long editor_folders_get_folder(long tag_offset, long index);
void editor_folders_add_folder(long tag_offset, long folder_index);
void editor_folders_remove_folder(long folder_index);
void editor_folders_set_folder(tag_block_interface *block, bit_vector const &elements, long folder_index);

#endif // __EDITOR_FOLDERS_H__
