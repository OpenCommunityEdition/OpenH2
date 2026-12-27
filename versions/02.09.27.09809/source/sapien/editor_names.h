#ifndef __EDITOR_NAMES_H__
#define __EDITOR_NAMES_H__
#pragma once

/* ---------- prototypes */

void editor_names_initialize_for_new_map(void);
void editor_names_dispose_from_old_map(void);
void editor_names_preprocess_before_save(void);
void editor_names_update_name(long name_index, char const *name);
long editor_names_get_count(char const *name);
void editor_names_render(void);
void editor_reregister_objects(void);
bool validate_names(CString *out_error_string);

#endif // __EDITOR_NAMES_H__
