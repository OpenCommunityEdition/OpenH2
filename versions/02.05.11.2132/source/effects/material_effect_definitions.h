#ifndef __MATERIAL_EFFECT_DEFINITIONS_H__
#define __MATERIAL_EFFECT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MATERIAL_EFFECTS_DEFINITION_TAG 'foot'

enum
{
	_material_effect_biped_walk = 0,
	_material_effect_biped_run,
	_material_effect_biped_sliding,
	_material_effect_biped_shuffle,
	_material_effect_biped_jump,
	_material_effect_biped_jump_land,
	_material_effect_biped_unused1,
	_material_effect_biped_unused2,
	_material_effect_impact,
	_material_effect_vehicle_slip_nonmetallic,
	_material_effect_vehicle_slip_metallic,
	_material_effect_vehicle_unused1,
	_material_effect_vehicle_unused2,
	NUMBER_OF_MATERIAL_EFFECT_TYPES
};

/* ---------- macros */

#define material_effects_definition_get(index) ((material_effects_definition *)tag_get(MATERIAL_EFFECTS_DEFINITION_TAG, index))

/* ---------- types */

struct material_effect_material
{
	tag_reference effect;
	tag_reference sound;
	long unused[4];
};

struct material_effect
{
	tag_block materials;                          /* material_effect_material */
	long unused[4];
};

struct material_effects_definition
{
	tag_block effects;                            /* material_effect */
	long unused[32];
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_material_effects_reference;
#endif

#endif // __MATERIAL_EFFECT_DEFINITIONS_H__
