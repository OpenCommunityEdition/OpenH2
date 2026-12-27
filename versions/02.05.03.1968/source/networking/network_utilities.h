#ifndef __NETWORK_UTILITIES_H__
#define __NETWORK_UTILITIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"

/* ---------- prototypes */

void network_set_machine_name_ascii(char const *name);
void network_set_machine_name(wchar_t const *name);
void network_get_machine_name(wchar_t *name, long name_length);
bool network_get_random_player_name(wchar_t *name, long name_length);

#endif // __NETWORK_UTILITIES_H__
