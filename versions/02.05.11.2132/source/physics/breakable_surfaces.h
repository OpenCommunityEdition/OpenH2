#ifndef __BREAKABLE_SURFACES_H__
#define __BREAKABLE_SURFACES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_BREAKABLE_SURFACES_PER_MAP = 256,
	MAXIMUM_PARTICLE_EFFECTS_PER_BREAKABLE_SURFACE_DEFINITION = 8
};

enum
{
	_breakable_surface_particle_effect_color_interpolate_in_hsv_bit = 0,
	_breakable_surface_particle_effect_color_interpolate_along_farthest_hue_path_bit,
	NUMBER_OF_BREAKABLE_SURFACE_PARTICLE_EFFECT_FLAGS
};

/* ---------- forward declarations */

struct damage_data;

/* ---------- types */

struct breakable_surface_datum
{
	real vitality;
};

struct structure_breakable_surface
{
	real_point3d centroid;
	real bounding_radius;
	long collision_surface_index;
};

struct s_breakable_surface_definition
{
	real maximum_vitality;
	tag_reference effect;
	tag_reference sound;
	tag_block particle_effects;                   /* breakable_surface_particle_effect */
};

struct breakable_surface_particle_effect
{
	tag_reference particle;
	unsigned long flags;
	real density;
	real velocity_scale_lower_bound;
	real velocity_scale_upper_bound;
	real velocity_cone_angle;
	real angular_velocity_lower_bound;
	real angular_velocity_upper_bound;
	unsigned long unused1[2];
	real radius_lower_bound;
	real radius_upper_bound;
	unsigned long unused2[2];
	real_argb_color tint_lower_bound;
	real_argb_color tint_upper_bound;
	unsigned long unused3[7];
};

/* ---------- prototypes */

bool breakable_surface_extant(short breakable_surface_index);
void breakable_surface_damage(short breakable_surface_index, damage_data const *damage_data, long seed_surface_index);
breakable_surface_datum *breakable_surface_get(short breakable_surface_index);
s_breakable_surface_definition *breakable_surface_get(long breakable_surface_index);
byte const *breakable_surface_flags_get(void);
byte const *breakable_surface_flags_get(short structure_bsp_index);
void breakable_surface_damage_area_of_effect(damage_data const *damage_data);
void breakable_surfaces_initialize(void);
void breakable_surfaces_dispose(void);
void breakable_surfaces_initialize_for_new_map(void);
void breakable_surfaces_dispose_from_old_map(void);
void breakable_surfaces_reset(void);
void breakable_surfaces_enable(bool state);

/* ---------- globals */

extern bool breakable_surface_effect_enabled;

#endif // __BREAKABLE_SURFACES_H__
