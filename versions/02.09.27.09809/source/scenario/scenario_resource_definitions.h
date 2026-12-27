#ifndef __SCENARIO_RESOURCE_DEFINITIONS_H__
#define __SCENARIO_RESOURCE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- constants */

enum scenario_resource_type
{
	_scenario_resource_scenery = 0,
	_scenario_resource_bipeds,
	_scenario_resource_vehicles,
	_scenario_resource_equipment,
	_scenario_resource_weapons,
	_scenario_resource_sound_scenery,
	_scenario_resource_lights,
	_scenario_resource_devices,
	_scenario_resource_decals,
	_scenario_resource_cinematics,
	_scenario_resource_trigger_volumes,
	_scenario_resource_cluster_data,
	_scenario_resource_comment_flags,
	_scenario_resource_creatures,
	_scenario_resource_structure_lighting,
	_scenario_resource_decorators,
	NUMBER_OF_SCENARIO_RESOURCE_TYPES
};

enum scenario_ai_resource_type
{
	_scenario_ai_resource0 = 0,
	_scenario_ai_resource1,
	k_number_of_scenario_ai_types
};

/* ---------- forward declarations */

struct scenario;

/* ---------- types */

/* The tags that a scenario is split into, so that several people can edit it. */
struct scenario_resources_definition
{
	tag_block references;                         /* tag_reference, by scenario_resource_type */
	tag_block script_sources;                     /* tag_reference 'hsc*' */
	tag_block ai_resources;                       /* tag_reference 'ai**', by scenario_ai_resource_type */
};

/* a copy of a scenario's resources, to restore them later */
struct s_scenario_split_resource_state
{
	tag_block resources;                          /* scenario_resources_definition */
};

/* ---------- prototypes */

void scenario_resources_initialize(void);
bool tag_is_scenario_resource(long tag_index);
char const *scenario_get_scenario_resource_name(scenario_resource_type type);
scenario_ai_resource_type scenario_get_active_ai_type(void);
char const *scenario_get_ai_type_name(scenario_ai_resource_type type);
bool scenario_has_split_resources(struct scenario const *scenario);
bool scenario_has_split_scenario_resources(struct scenario const *scenario);
bool scenario_has_split_hs_source(struct scenario const *scenario);
bool scenario_has_split_ai_resources(struct scenario const *scenario);
void scenario_delete_data_in_resources(struct scenario *scenario);
bool scenario_cluster_data_is_out_of_date(long scenario_index, long cluster_data_index);
void scenario_update_cluster_data(long scenario_index, long cluster_data_index);
bool scenario_unsplit_resources(long scenario_index);
bool scenario_has_split_resources(long scenario_index);
bool scenario_has_split_scenario_resources(long scenario_index);
bool scenario_has_split_hs_source(long scenario_index);
bool scenario_has_split_ai_resources(long scenario_index);
bool scenario_resource_make_valid_for_scenario(long scenario_index);
void scenario_initialize_resource_state(s_scenario_split_resource_state *state);
void scenario_save_resource_state(long scenario_index, s_scenario_split_resource_state *state);
void scenario_restore_resource_state(long scenario_index, s_scenario_split_resource_state const *state);
void scenario_destroy_resource_state(s_scenario_split_resource_state *state);
bool scenario_load_scenario_resources_for_editing(long scenario_index);
bool scenario_merge_scenario_resources(long scenario_index);
bool scenario_merge_hs_source(long scenario_index);
bool scenario_unsplit_hs_source(long scenario_index);
bool scenario_add_hs_source(long scenario_index, char const *name);
bool scenario_rebuild_hs_source(long scenario_index);
bool scenario_split_hs_source(long scenario_index);
bool scenario_save_ai_resource(long scenario_index, scenario_ai_resource_type type);
bool scenario_split_ai_resources(long scenario_index, scenario_ai_resource_type type);
bool scenario_merge_ai_resources(long scenario_index, bool for_editing);
bool scenario_active_ai_resource_editable(long scenario_index);
void scenario_rename_ai_resources(long scenario_index);
bool scenario_delete_split_ai(struct scenario *scenario);
bool scenario_set_active_ai_resource(long scenario_index, scenario_ai_resource_type type);
bool scenario_block_writeable(long scenario_index, tag_block_definition const *definition, bool *block_in_resource);
void scenario_resource_save_begin(scenario_resources_definition *resources, bool create_references);
bool scenario_resource_save(long scenario_index, char const *name, scenario_resources_definition *resources, scenario_resource_type type, bool check_read_only);
bool scenario_resource_save_end(scenario_resources_definition *resources, bool cancelled, bool save);

/* ---------- globals */

extern long default_scenario_ai_type;
extern tag_block_definition scenario_resources_block;

#endif // __SCENARIO_RESOURCE_DEFINITIONS_H__
