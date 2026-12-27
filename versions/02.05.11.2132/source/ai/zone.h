#ifndef __ZONE_H__
#define __ZONE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_area_flags_vehicle_bit = 0,
	_area_flags_perch_bit,
	_area_flags_manual_reference_frame_bit,
	k_area_flags_count
};

enum
{
	_zone_manual_structure_bsp_index_bit = 0,
	NUMBER_OF_ZONE_FLAGS
};

/* ---------- macros */

#define ZONE_AREA_REF_RAW(ref) (*(long const *)&(ref))
#define zone_definition_get(zone_index) (TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_zones, DATUM_INDEX_TO_ABSOLUTE_INDEX(zone_index), struct zone_definition))

/* ---------- forward declarations */

struct structure_bsp;

/* ---------- types */

struct area_definition
{
	char name[32];
	unsigned long flags;
	byte unknown24[0x1C];
	real_point3d mean_point;
	real std_dev;
	short starting_index;
	short count;
	unsigned long cluster_occupancy_bitvector[BIT_VECTOR_SIZE_IN_LONGS(512)];
	byte unknown94[0x30];
};

struct zone_definition
{
	char name[32];
	unsigned long flags;
	short runtime_structure_bsp_reference_index;
	byte unknown26[0x1A];
	tag_block firing_points;                      /* firing_position_definition */
	tag_block areas;                              /* area_definition */
};

struct zone_area_ref
{
	short zone_index;
	short area_index;
};

/* ---------- prototypes */

void zones_initialize_for_new_map(void);
bool zone_in_structure_bsp(long zone_index, structure_bsp *structure_bsp);
long zone_get_by_name(char const *zone_name);

/* ---------- globals */

extern zone_area_ref ZONE_AREA_REF_NONE;

#ifdef TAG_BUILD
extern tag_block_definition areas_block;
extern tag_block_definition zone_block;
#endif

#endif // __ZONE_H__
