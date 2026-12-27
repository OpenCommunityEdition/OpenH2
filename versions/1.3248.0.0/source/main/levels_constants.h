#ifndef __LEVELS_CONSTANTS_H__
#define __LEVELS_CONSTANTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_level_constant_count = 40
};

/* ---------- types */

struct s_level_constant
{
	long map_id;
	long mcc_map_id;
	char const *scenario_path;
	wchar_t const *scenario_path_wide;
};

/* ---------- globals */

extern s_level_constant const k_level_constants[k_level_constant_count];

/* ---------- prototypes */

long levels_constants_get_mcc_map_id_from_map_id(long map_id);
long levels_constants_get_mcc_map_id_from_path(wchar_t const *scenario_path);
long levels_constants_get_map_id_from_mcc_map_id(long mcc_map_id);
char const *levels_constants_get_map_name_from_mcc_map_id(long mcc_map_id);

#endif // __LEVELS_CONSTANTS_H__
