#ifndef __OBJECT_PLACEMENT_H__
#define __OBJECT_PLACEMENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct object_placement_data;
struct s_scenario_object;
struct scenario;
struct tag_block;

/* ---------- prototypes */

void object_placement_initialize(void);
void object_placement_dispose(void);
void object_placement_initialize_for_new_map(void);
void object_placement_dispose_from_old_map(void);
void object_placement_initialize_for_new_structure_bsp(void);
void object_placement_dispose_from_old_structure_bsp(void);
bool object_placement_data_new_from_scenario_object(short object_type, s_scenario_object const *scenario_object, tag_block *palette, object_placement_data *out_placement_data);
bool object_placement_inside_structure_bsp(short object_type, s_scenario_object const *scenario_object);
void object_placement_create_objects(long game_mode);
tag_block *scenario_get_object_type_scenario_datums(scenario *scenario, short object_type, long *size);
tag_block *scenario_get_object_type_scenario_palette(scenario *scenario, short object_type);

#ifdef TAG_BUILD
long object_placement_synchronize_in_editor(long object_index, short object_type, long scenario_datum_index);
void object_placement_synchronize_in_game(short object_type, long scenario_datum_index);
void scenario_placement_postprocess_object_names(scenario *scenario, bool for_editing);
s_scenario_object *object_get_scenario_object(long object_index);
#endif

#endif // __OBJECT_PLACEMENT_H__
