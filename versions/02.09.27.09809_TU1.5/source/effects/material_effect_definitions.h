#ifndef __MATERIAL_EFFECT_DEFINITIONS_H__
#define __MATERIAL_EFFECT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MATERIAL_EFFECTS_DEFINITION_TAG 'foot'

enum e_effect_type
{
	_material_effect_biped_walk = 0,
	_material_effect_biped_run,
	_material_effect_biped_sliding,
	_material_effect_biped_shuffle,
	_material_effect_biped_jump,
	_material_effect_biped_jump_land,
	_material_effect_biped_sprint,
	_material_effect_biped_bodyfall,
	_material_effect_biped_unused_1,
	_material_effect_biped_unused_2,
	_material_effect_collision_small,
	_material_effect_collision_medium,
	_material_effect_collision_large,
	_material_effect_grinding,
	_material_effect_rolling,
	_material_effect_impact,
	_material_effect_fizzle,
	_material_effect_overpenetrate,
	_material_effect_attach,
	_material_effect_bounce,
	_material_effect_ricochet,
	k_material_effect_type_count,

	_material_effect_none = NONE
};

enum e_sweetener_mode
{
	_sweetener_mode_default = 0,
	_sweetener_mode_enabled,
	_sweetener_mode_disabled,
	k_sweetener_mode_count
};

/* ---------- types */

struct s_material_effect_material
{
	union
	{
		tag_reference effect;
		tag_reference sound;
	};
	union
	{
		tag_reference secondary_effect;
		tag_reference secondary_sound;
	};
	string_id material_name;
	c_global_material_type runtime_material_type;
	byte sweetener_mode;
	byte pad;
};

struct s_material_effect
{
	tag_block old_materials;
	tag_block sounds;                             /* s_material_effect_material */
	tag_block effects;                            /* s_material_effect_material */
};

struct s_material_effects_definition
{
	tag_block effects;                            /* s_material_effect */
};

/* ---------- prototypes */

e_effect_type get_collision_material_effect_type_from_sweetener_size(long sweetener_size);

#endif // __MATERIAL_EFFECT_DEFINITIONS_H__
