#ifndef __CS_SCENARIO_DEFINITIONS_H__
#define __CS_SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct cs_point_set;

/* ---------- prototypes */

short cs_point_set_index_by_name(char const *name);
short cs_point_index_by_name(cs_point_set *pset, char const *name);

#endif // __CS_SCENARIO_DEFINITIONS_H__
