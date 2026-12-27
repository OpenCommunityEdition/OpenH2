#ifndef __CRATES_H__
#define __CRATES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"

/* ---------- constants */

enum e_crate_flag
{
	_crate_non_collidable_bit = 0,
	_crate_does_not_block_aoe_bit,
	k_crate_flag_count
};

/* ---------- forward declarations */

enum string_id;
struct object_placement_data;

/* ---------- types */

struct _crate_datum
{
	c_flags_no_init<e_crate_flag, unsigned long, k_crate_flag_count> flags;
};

struct crate_datum
{
	long definition_index;
	_object_datum object;
	_crate_datum crate;
};

struct s_scenario_crate
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_object_permutation permutation;
};

/* ---------- macros */

#define crate_get(index) ((crate_datum *)object_get_and_verify_type(index, _object_mask_crate))

/* ---------- prototypes */

bool crate_new(long crate_index, object_placement_data *data, bool *out_of_memory);
bool crate_update(long crate_index);
bool crate_compute_function_value(long crate_index, string_id function, real *value, bool *active);

#endif // __CRATES_H__
