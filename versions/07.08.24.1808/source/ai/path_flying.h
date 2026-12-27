#ifndef __PATH_FLYING_H__
#define __PATH_FLYING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct actor_destination_orders;
struct ai_point3d;
struct firing_position_ref;
struct flight_evaluation_cache;
struct path_result;
union real_point3d;

/* ---------- prototypes */

bool path_3d_available(real_point3d const *start_point, ai_point3d const *end_point, long ignore_object_index, firing_position_ref firing_position_index, flight_evaluation_cache *flight_cache);
bool path_3d_build_path(long actor_index, actor_destination_orders *destination_orders, real_point3d const *start_point, ai_point3d const *raw_destination, firing_position_ref firing_position_index, flight_evaluation_cache *flight_cache, long ignore_target_object_index, path_result *path);
void flight_evaluation_cache_add_area(flight_evaluation_cache *cache, short zone_index, short area_index);
void flight_evaluation_cache_new(flight_evaluation_cache *cache);
#ifdef TAG_BUILD
void flight_hints_generate_area_references(void);
#endif

#endif // __PATH_FLYING_H__
