#ifndef __CONTRAILS_H__
#define __CONTRAILS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum
{
	MAXIMUM_CONTRAILS_PER_MAP = 256,
	MAXIMUM_CONTRAIL_POINTS_PER_MAP = 1024,
	MAXIMUM_INSTANCES_PER_CONTRAIL = 4
};

/* contrail_datum.flags */
enum
{
	_contrail_active_bit = 0,
	NUMBER_OF_CONTRAIL_FLAGS
};

/* contrail_point_datum.flags */
enum
{
	_contrail_point_new_bit = 0,
	_contrail_point_transitioning_bit,
	_contrail_point_living_dead_bit,
	NUMBER_OF_CONTRAIL_POINT_FLAGS
};

/* ---------- macros */

#define contrail_get(index) (DATUM_GET(contrail_data, index, contrail_datum))
#define contrail_point_get(index) (DATUM_GET(contrail_point_data, index, contrail_point_datum))

/* ---------- forward declarations */

enum string_id;

/* ---------- types */

struct contrail_datum
{
	short identifier;
	word flags;
	long definition_index;
	long object_index;
	short attachment_index;
	string_id density_function_reference;
	real density;
	short sequence_index;
	short frame_index;
	real texture_offset_u;
	real texture_offset_v;
	real time_until_point;
	real frame_time;
	real expired_dt;
	short contrail_point_counts[MAXIMUM_INSTANCES_PER_CONTRAIL];
	long first_contrail_point_indices[MAXIMUM_INSTANCES_PER_CONTRAIL];
};

struct contrail_point_datum
{
	short identifier;
	byte flags;
	char state_index;
	real time;
	real delta;
	real density;
	real width;
	location location;
	real_point3d position;
	real_vector3d velocity;
	long next_contrail_point_index;
};

/* ---------- prototypes */

void contrails_initialize(void);
void contrails_dispose(void);
void contrails_initialize_for_new_map(void);
void contrails_dispose_from_old_map(void);
void contrails_reset(void);
void contrails_initialize_for_new_structure_bsp(void);
void contrails_dispose_from_old_structure_bsp(void);
long contrail_new(long definition_index, long object_index, short attachment_index);
void contrails_update(real dt);
inline real contrail_scale_value(real density, real value, unsigned long scale_flags, short bit_index);
real contrail_scale_random_value(real density, real lower_bound, real upper_bound, unsigned long scale_flags, short first_bit_index);
void contrail_delete(long contrail_index);
void contrail_owner_collision(long contrail_index, bool object_dying, real dt);

/* ---------- globals */

extern s_data_array *contrail_data;
extern s_data_array *contrail_point_data;

/* ---------- inline code */

inline real contrail_scale_value(real density, real value, unsigned long scale_flags, short bit_index)
{
	real scaled_value = value;

	if (TEST_FLAG(scale_flags, bit_index))
	{
		scaled_value *= density;
	}

	return scaled_value;
}

#endif // __CONTRAILS_H__
