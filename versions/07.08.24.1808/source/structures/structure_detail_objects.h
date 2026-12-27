#ifndef __STRUCTURE_DETAIL_OBJECTS_H__
#define __STRUCTURE_DETAIL_OBJECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void structure_detail_objects_initialize(void);
void structure_detail_objects_initialize_for_new_map(void);
void structure_detail_objects_dispose_from_old_map(void);
void structure_detail_objects_dispose(void);
void structure_detail_objects_flush(long game_state_proc_flags);
void structure_render_detail_objects(void);
void detail_object_offset(real offset);
void render_debug_detail_objects(void);

/* ---------- globals */

extern bool debug_detail_objects;

#endif // __STRUCTURE_DETAIL_OBJECTS_H__
