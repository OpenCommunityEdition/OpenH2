#ifndef __ZONE_H__
#define __ZONE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_reference_frame.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_area_flags_vehicle_bit = 0,
	_area_flags_perch_bit,
	_area_flags_manual_reference_frame_bit,
	k_area_flags_count
};

/* ---------- macros */

#define ZONE_AREA_REF_RAW(ref) (*(long const *)&(ref))

/* ---------- forward declarations */

struct structure_bsp;

/* ---------- types */

struct area_definition
{
	char name[32];
	unsigned long flags;
	ai_point3d mean_point;
	real std_dev;
	short starting_index;
	short count;
	unsigned long cluster_occupancy_bitvector[BIT_VECTOR_SIZE_IN_LONGS(512)];
	short manual_reference_frame;
	tag_block flight_hint_references;
};

struct zone_definition
{
	char name[32];
	unsigned long flags;
	short runtime_structure_bsp_reference_index;
	tag_block firing_points;
	tag_block areas;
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
zone_definition *zone_definition_get(long index);

/* ---------- globals */

extern zone_area_ref ZONE_AREA_REF_NONE;

#endif // __ZONE_H__
