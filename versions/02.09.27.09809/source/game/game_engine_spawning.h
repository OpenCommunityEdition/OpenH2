#ifndef __GAME_ENGINE_SPAWNING_H__
#define __GAME_ENGINE_SPAWNING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_definitions.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_maximum_spawn_influencer_proxies = 128
};

/* ---------- forward declarations */

enum string_id;
struct scenario_player;
union real_point3d;

/* ---------- types */

struct s_spawn_influencer_proxy
{
	real_point3d position;
	real inner_radius;
	real outer_radius;
	real upper_height;
	real lower_height;
	real weight;
	string_id name;
};

struct s_spawn_influencer_proxy_collection
{
	long count;
	s_spawn_influencer_proxy proxies[k_maximum_spawn_influencer_proxies];
};

struct s_spawn_zone
{
	real inner_radius;
	real outer_radius;
	real weight;
};

struct s_spawn_zone_globals
{
	real upper_height;
	real lower_height;
	c_static_array<s_spawn_zone, k_number_of_dynamic_spawn_zones> dynamic_spawn_zones;
	string_id *dynamic_spawn_zone_names;
};

/* ---------- prototypes */

void game_engine_populate_spawn_influencer_proxy_collection(long player_index, s_spawn_influencer_proxy_collection *collection);
real game_engine_rate_starting_location(long player_index, scenario_player *starting_location, bool use_seed, unsigned long *seed, s_spawn_influencer_proxy_collection *collection);
bool game_engine_validate_starting_location(long player_index, long biped_definition_index, scenario_player *starting_location);
void game_engine_build_spawn_zone_globals(void);
void game_engine_render_spawn_points(void);
void build_dynamic_spawn_zone(real_point3d const *point, long dynamic_spawn_zone_index, s_spawn_influencer_proxy_collection *collection);
void game_engine_debug_spawning(char const *player_name, bool initial);

/* ---------- globals */

extern s_spawn_zone_globals spawn_zone_globals;

#endif // __GAME_ENGINE_SPAWNING_H__
