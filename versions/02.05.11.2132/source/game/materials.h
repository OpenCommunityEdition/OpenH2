#ifndef __MATERIALS_H__
#define __MATERIALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/static_arrays.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_material_types = 256
};

/* s_global_material_definition.sound_sweeteners */
enum
{
	_material_sound_sweetener_small = 0,
	_material_sound_sweetener_medium,
	_material_sound_sweetener_large,
	NUMBER_OF_MATERIAL_SOUND_SWEETENERS
};

/* ---------- forward declarations */

enum string_id;
struct s_game_globals;
struct s_global_material_definition;

/* ---------- types */

struct s_global_material_index
{
	long index;
};

struct s_material_physics_properties
{
	unsigned long flags;
	real friction;
	real restitution;
	real density;
};

struct s_global_material_definition
{
	string_id material_name;
	string_id parent_name;
	s_global_material_index parent_index;
	short old_material_type;
	short inheritance_depth;                      /* 0 for a material without a parent */
	string_id general_armor;
	string_id specific_armor;
	s_material_physics_properties physics_properties;
	tag_reference material_physics;               /* s_material_physics_definition */
	tag_reference breakable_surface;              /* s_breakable_surface_definition */
	tag_reference sound_sweeteners[NUMBER_OF_MATERIAL_SOUND_SWEETENERS];
};

/* ---------- prototypes */

s_global_material_index global_material_name_resolve(string_id name);
s_global_material_index global_material_name_resolve_internal(s_game_globals *game_globals, string_id name);
s_global_material_definition *global_name_get_material(string_id name);
s_global_material_definition *global_get_material(s_global_material_index index);
s_global_material_index global_old_material_get_material_index(short old_material_type);
s_global_material_definition *global_old_material_get_material(short old_material_type);
short global_material_index_get_old_material_type(s_global_material_index index);

/* ---------- globals */

static s_global_material_index const k_global_material_index_none = { NONE };

#endif // __MATERIALS_H__
