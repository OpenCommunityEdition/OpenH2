#ifndef __EDITOR_STUBS_H__
#define __EDITOR_STUBS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_rgb_color;
struct structure_cluster;
struct tag_field;

/* ---------- prototypes */

void editor_render(void);
bool game_in_editor(void);
bool editor_should_render_object(long object_index);
void editor_initialize(void);
void editor_dispose(void);
void editor_initialize_for_new_map(void);
void editor_dispose_from_old_map(void);
void editor_initialize_for_new_structure_bsp(void);
void editor_dispose_from_old_structure_bsp(void);
void editor_update(void);
bool editor_should_resolve_block_references(tag_field const *block_field);
bool editor_should_resolve_tag_reference(tag_field const *reference_field);
void editor_save_progress(void);
void editor_get_cluster_color(structure_cluster const *cluster, real_rgb_color *color);

#endif // __EDITOR_STUBS_H__
