#ifndef __EDITOR_SAVE_H__
#define __EDITOR_SAVE_H__
#pragma once

/* ---------- prototypes */

long editor_get_current_tag_index(void);

void editor_initialize_save_data(void);
void editor_dispose_save_data(void);
void editor_initialize_save_data_for_new_map(void);
void editor_dispose_save_data_for_old_map(void);

void editor_set_modified(long tag_index, bool modified);
bool editor_is_tag_modified(long tag_index);

bool editor_save_scenario(void);
bool editor_save_as_scenario(void);

bool editor_save_tag(long tag_index);
bool editor_save_tag_as(long tag_index);
bool editor_save(void);
bool editor_save_as(void);

long editor_check_should_save_tag(long tag_index);
long editor_check_should_save(void);

#endif // __EDITOR_SAVE_H__
