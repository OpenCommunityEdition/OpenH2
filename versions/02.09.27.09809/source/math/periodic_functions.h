#ifndef __PERIODIC_FUNCTIONS_H__
#define __PERIODIC_FUNCTIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_transition_function
{
	_transition_function_linear = 0,
	_transition_function_early,
	_transition_function_very_early,
	_transition_function_late,
	_transition_function_very_late,
	_transition_function_cosine,
	_transition_function_one,
	_transition_function_zero,
	k_transition_functions_count,
};

enum e_periodic_function
{
	_periodic_function_one = 0,
	_periodic_function_zero,
	_periodic_function_cosine,
	_periodic_function_cosine_with_random_period,
	_periodic_function_diagonal_wave,
	_periodic_function_diagonal_wave_with_random_period,
	_periodic_function_slide,
	_periodic_function_slide_with_random_period,
	_periodic_function_noise,
	_periodic_function_jitter,
	_periodic_function_wander,
	_periodic_function_spark,
	k_periodic_functions_count,
};

enum
{
	FUNCTION_TABLE_SIZE = 1024,
};

/* ---------- types */

#ifdef OPENH2_NATIVE
/* port: use the host FILE type for byte_table_writer. */
#include <stdio.h>
#else
typedef struct _iobuf FILE;
#endif

/* ---------- prototypes */

void byte_table_writer(FILE *stream, void *ptr, long i, long j);
void periodic_functions_initialize(void);
void periodic_functions_dispose(void);
real periodic_function_evaluate(short function_type, real time);
real transition_function_evaluate(short function_type, real value);

/* ---------- globals */

extern unsigned char periodic_function_tables[k_periodic_functions_count][FUNCTION_TABLE_SIZE];
extern unsigned char transition_function_tables[k_transition_functions_count][FUNCTION_TABLE_SIZE];

#ifdef TAG_BUILD
struct enum_definition;

extern enum_definition global_periodic_functions_enum;
#endif

#endif // __PERIODIC_FUNCTIONS_H__
