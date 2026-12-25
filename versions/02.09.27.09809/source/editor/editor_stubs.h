#ifndef __EDITOR_STUBS_H__
#define __EDITOR_STUBS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_object_type;
union real_point3d;
union real_rgb_color;
struct structure_cluster;
struct tag_block;
struct tag_field;

/* ---------- prototypes */

bool game_in_editor(void);
void editor_initialize(void);
void editor_dispose(void);
void editor_initialize_for_new_map(void);
void editor_dispose_from_old_map(void);
void editor_initialize_for_new_structure_bsp(void);
void editor_dispose_from_old_structure_bsp(void);
void editor_update(void);
void editor_save_progress(void);
void editor_register_new_object(e_object_type object_type, long scenario_datum_index, long object_index);
void editor_orphan_object(e_object_type object_type, long scenario_datum_index);
bool editor_switch_structure_bsp(short structure_bsp_index);
bool editor_should_render_object(long object_index);
void editor_reset_script_referenced_blocks(void);
void editor_register_script_referenced_block(tag_block *block);
void editor_prepare_for_tag_reload(bool reloading_scenario);
void editor_handle_tag_reload(bool reloading_scenario);
void editor_flag_new(char const *flag_name, char const *description, real_point3d const *point);
bool editor_should_resolve_block_references(tag_field const *block_field);
bool editor_should_resolve_tag_reference(tag_field const *reference_field);
void editor_get_cluster_color(structure_cluster const *cluster, real_rgb_color *color);

#endif // __EDITOR_STUBS_H__
