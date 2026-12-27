#ifndef __OBJECT_PLACEMENT_H__
#define __OBJECT_PLACEMENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_object_bsp_placement_policy;
enum e_object_type;
struct object_definition;
struct object_placement_data;
struct s_scenario_object;
struct scenario;
struct scenario_object_palette_entry;
struct tag_block;

/* ---------- prototypes */

void object_placement_initialize(void);
void object_placement_dispose(void);
void object_placement_initialize_for_new_map(void);
void object_placement_dispose_from_old_map(void);
void object_placement_initialize_for_new_structure_bsp(void);
void object_placement_dispose_from_old_structure_bsp(void);
void object_placement_prepare_to_switch_structure_bsp(short new_structure_bsp_index);
void object_placement_reset_from_teleport(long object_index);
bool object_placement_data_new_from_scenario_object(e_object_type object_type, long scenario_datum_index, s_scenario_object const *scenario_object, tag_block *palette, bool force_physically_simulated_objects_at_rest, object_placement_data *out_placement_data);
long object_placement_bsp_index_key_from_bsp_indices(long first_bsp_index, long second_bsp_index);
bool object_placement_inside_structure_bsp(e_object_type object_type, s_scenario_object const *scenario_object);
void object_placement_create_global_objects(long game_mode, bool test_object_existence_before_creation);
void object_placement_create_bsp_objects(void);
tag_block *scenario_get_object_type_scenario_datums(scenario *scenario, e_object_type object_type, long *size);
tag_block *scenario_get_object_type_scenario_palette(scenario *scenario, e_object_type object_type);
scenario_object_palette_entry *scenario_object_get_palette_entry(scenario *scenario, s_scenario_object const *scenario_object);
object_definition *scenario_object_get_object_definition(scenario *scenario, s_scenario_object const *scenario_object);
bool scenario_object_can_be_placed_in_active_bsp(e_object_type object_type, s_scenario_object const *scenario_object, unsigned long flags);
e_object_bsp_placement_policy get_runtime_object_placement_policy(s_scenario_object const *scenario_object);
bool simulation_scenario_object_is_placed_globally(s_scenario_object const *scenario_object);
real scenario_object_get_scale(s_scenario_object const *scenario_object);
void object_placement_restore(long game_state_flags);
#ifdef TAG_BUILD
void scenario_placement_postprocess_object_names(scenario *scenario, bool for_editing);
#endif

#ifdef TAG_BUILD
void scenario_placement_postprocess_object_names(scenario *scenario, bool for_editing);
void object_placement_reindex_scenario_datums(e_object_type object_type, long *old_to_new_index_map, long index_count);
void object_placement_reindex_object_names(long *old_to_new_index_map, long index_count);
void object_placement_reconnect_to_map(void);
long object_placement_synchronize_object(long object_index, e_object_type object_type, long scenario_datum_index, bool include_not_automatically_placed);
void object_placement_synchronize_in_game(e_object_type object_type, long scenario_datum_index);
#endif

#endif // __OBJECT_PLACEMENT_H__
