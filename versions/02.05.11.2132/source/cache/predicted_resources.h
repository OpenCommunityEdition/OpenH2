#ifndef __PREDICTED_RESOURCES_H__
#define __PREDICTED_RESOURCES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/console.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_predicted_resource_type
{
	_predicted_resource_bitmap = 0,
	_predicted_resource_sound,
	_predicted_resource_render_model_geometry,
	_predicted_resource_cluster_geometry,
	_predicted_resource_lightmap_cluster_geometry,
	_predicted_resource_lightmap_scenery_object_geometry,
	k_number_of_predicted_resource_types
};

/* ---------- forward declarations */

struct structure_bsp;

/* ---------- types */

struct predicted_resource
{
	short type;
	short resource_index;
	long tag_index;
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition predicted_resource_block;
#endif

/* ---------- prototypes */

void predicted_resources_initialize(void);
void predicted_resources_dispose(void);
void predicted_resources_initialize_for_new_map(void);
void predicted_resources_dispose_from_old_map(void);
void predicted_resources_initialize_for_new_structure_bsp(void);
void predicted_resources_dispose_from_old_structure_bsp(void);
void predicted_resources_precache(tag_block *predicted_resources);

#ifdef TAG_BUILD
void predicted_resources_clear(tag_block *predicted_resources);
void predicted_resources_add_resource(tag_block *predicted_resources, short type, long tag_index, short resource_index);
void predicted_resources_add_resoures_from_object_index(tag_block *predicted_resources, long object_index);
void predicted_resources_add_resources_from_model_tag(tag_block *predicted_resources, long model_index);
void predicted_resources_add_resources_from_render_model_tag(tag_block *predicted_resources, long render_model_index);
void predicted_resources_add_resources_from_cluster(tag_block *predicted_resources, long structure_bsp_index, long structure_bsp_block_index, long cluster_index);
void predicted_resources_add_resources_from_effect_tag(tag_block *predicted_resources, long effect_index);
void predicted_resources_add_resources_from_particle_tag(tag_block *predicted_resources, long particle_index);
void predicted_resources_add_resources_from_weapon_tag(tag_block *predicted_resources, long weapon_index);
#else
long predicted_resources_get_global_scenario_structure_bsp_block_index(structure_bsp *structure);
#endif

#endif // __PREDICTED_RESOURCES_H__
