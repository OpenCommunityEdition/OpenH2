#ifndef __MATERIALS_H__
#define __MATERIALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MATERIALS_H "e:\\h2v\\main\\source\\game\\materials.h"

enum e_sweetener_size
{
	_small_sweetener = 0,
	_medium_sweetener,
	_large_sweetener,
	k_sweetener_size_count,

	_no_sweetener = NONE
};

enum e_global_material_bit
{
	_global_material_flammable_bit = 0,
	_global_material_biomass_bit,
	k_number_of_global_material_bits
};

#ifdef TAG_BUILD
enum e_sweetener_inheritance_bit
{
	_sweetener_inheritance_sound_small_bit = 0,
	_sweetener_inheritance_sound_medium_bit,
	_sweetener_inheritance_sound_large_bit,
	_sweetener_inheritance_sound_rolling_bit,
	_sweetener_inheritance_sound_grinding_bit,
	_sweetener_inheritance_sound_melee_bit,
	_sweetener_inheritance_sound_unused_bit,
	_sweetener_inheritance_effect_small_bit,
	_sweetener_inheritance_effect_medium_bit,
	_sweetener_inheritance_effect_large_bit,
	_sweetener_inheritance_effect_rolling_bit,
	_sweetener_inheritance_effect_grinding_bit,
	_sweetener_inheritance_effect_melee_bit,
	_sweetener_inheritance_effect_unused_bit,
	k_number_of_sweetener_inheritance_bits
};
#endif

/* ---------- forward declarations */

enum string_id;
struct s_game_globals;
struct s_global_material_definition;

/* ---------- classes */

class c_global_material_type
{
public:
	enum e_base_types
	{
		_base_type_invalid = 0,
		_base_type_default
	};

	c_global_material_type()
	{
		m_index = NONE;
	}

	c_global_material_type(e_base_types base_type)
	{
		switch (base_type)
		{
		case _base_type_invalid:
			m_index = NONE;
			break;
		case _base_type_default:
			m_index = 0;
			break;
		default:
			match_unreachable(MATERIALS_H, 266);
			break;
		}
	}

	c_global_material_type &operator=(c_global_material_type const &other)
	{
		m_index = other.m_index;

		return *this;
	}

	bool operator==(c_global_material_type const &other) const
	{
		return m_index == other.m_index;
	}

	bool operator!=(c_global_material_type const &other) const
	{
		return m_index != other.m_index;
	}

	bool valid() const
	{
		match_assert(MATERIALS_H, 282, m_index == NONE || m_index >= 0);

		return m_index != NONE;
	}

#ifdef TAG_BUILD
	short get_index() const
	{
		return m_index;
	}

	void next()
	{
		m_index++;
	}
#endif

	c_global_material_type(string_id global_material_name);
	c_global_material_type(s_game_globals const *game_globals, string_id global_material_name);
	s_global_material_definition *get_material(s_game_globals const *game_globals);

	short m_index;

private:
	short resolve_material_name(s_game_globals const *game_globals, string_id global_material_name);
};

/* ---------- types */

struct s_global_material_sweeteners_definition
{
	tag_reference sound[k_sweetener_size_count];
	tag_reference rolling_sound;
	tag_reference grinding_sound;
	tag_reference melee_sound;
#ifdef TAG_BUILD
	tag_reference unused_sound;
#else
	byte unknown30[0x8];
#endif
	tag_reference effect[k_sweetener_size_count];
	tag_reference rolling_effect;
	tag_reference grinding_effect;
	tag_reference melee_effect;
#ifdef TAG_BUILD
	tag_reference unused_effect;
	c_flags<e_sweetener_inheritance_bit, unsigned long, k_number_of_sweetener_inheritance_bits> inheritance_flags;
#else
	byte unknown68[0xC];
#endif
};

struct s_material_physics_properties
{
	unsigned long flags;
	real friction;
	real restitution;
	real density;
#ifdef TAG_BUILD
#else
	tag_block drag_block;
#endif
};

struct s_global_material_definition
{
	string_id material_name;
	string_id parent_name;
	c_global_material_type parent_type;
	c_flags_no_init<e_global_material_bit, word, k_number_of_global_material_bits> flags;
#ifdef TAG_BUILD
	short old_material_type;
	short inheritance_depth;
#else
	byte unknown0C[0x4];
#endif
	string_id general_armor;
	string_id specific_armor;
	s_material_physics_properties physics_properties;
#ifdef TAG_BUILD
	tag_reference old_material_physics;
#endif
	tag_reference breakable_surface;
	s_global_material_sweeteners_definition sweeteners;
	tag_reference material_effects;
};

/* ---------- prototypes */

s_global_material_definition *global_get_material(c_global_material_type type);
c_global_material_type object_get_default_material(long object_index);
c_global_material_type global_material_name_resolve(string_id name);
s_global_material_definition *global_name_get_material(string_id name);

/* ---------- globals */

extern c_global_material_type const k_global_material_type_default;
extern c_global_material_type const k_global_material_type_invalid;

#endif // __MATERIALS_H__
