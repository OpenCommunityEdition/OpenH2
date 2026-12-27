#ifndef __MAP_FILE_VALIDATION_H__
#define __MAP_FILE_VALIDATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct map_descriptor;

/* ---------- types */

/* a piece of a map file; the name of the type is ours */
struct s_file_extent
{
	long offset;
	long size;
};

/* ---------- prototypes */

bool extent_within(s_file_extent const *outer, s_file_extent const *inner);
bool validate_map_file(map_descriptor *map_descriptor);

/* agent 09's first name of extent_within */
#define file_extent_contains extent_within

#endif // __MAP_FILE_VALIDATION_H__
