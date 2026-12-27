#ifndef __NETWORK_UTILITIES_H__
#define __NETWORK_UTILITIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"

/* ---------- constants */

enum e_network_executable_type
{
	_network_executable_type_tags = 0,
	_network_executable_type_symbols,
	_network_executable_type_debug,
	_network_executable_type_profile,
	_network_executable_type_release,
	k_network_executable_type_count
};

enum e_bandwidth_usage_type
{
	_bandwidth_usage_type_motion = 0,
	_bandwidth_usage_type_prediction,
	_bandwidth_usage_type_message,
	_bandwidth_usage_type_simulation_event,
	_bandwidth_usage_type_simulation_entity_creation,
	_bandwidth_usage_type_simulation_entity_update,
	_bandwidth_usage_type_breakable_surfaces,
	_bandwidth_usage_type_statborg,
	_bandwidth_usage_type_game_engine,
	_bandwidth_usage_type_player,
	_bandwidth_usage_type_objects,
	_bandwidth_usage_type_unit,
	_bandwidth_usage_type_item,
	_bandwidth_usage_type_generic,
	_bandwidth_usage_type_vehicle,
	_bandwidth_usage_type_projectile,
	_bandwidth_usage_type_weapon,
	_bandwidth_usage_type_turret,
	_bandwidth_usage_type_device,
	k_bandwidth_usage_type_count
};

/* ---------- forward declarations */

class c_bitstream;
struct s_player_appearance;

/* ---------- prototypes */

void bandwidth_profiler_record_push(e_bandwidth_usage_type usage_type, c_bitstream *bitstream);
void bandwidth_profiler_record_pop(e_bandwidth_usage_type usage_type, c_bitstream *bitstream);
void bandwidth_profiler_render(void);
void network_remote_reporting_initialize(void);
void network_remote_reporting_dispose(void);
real_rgb_color network_get_team_color(short team_index);
void network_get_player_colors(short team_index, bool observer, s_player_appearance const *appearance, real_rgb_color change_colors[4]);
void network_set_machine_name_ascii(char const *name);
bool network_build_is_compatible(long executable_type, long executable_version, long compatible_version);
bool network_get_machine_name(wchar_t *name, long name_length);
void network_get_build_identifiers(long *executable_type, long *executable_version, long *compatible_version);
char const *network_describe_executable_type(long executable_type);
bool network_get_unique_player_name(wchar_t *name, long name_length, wchar_t const *preferred_name, long existing_name_count, wchar_t const **existing_names);

/* ---------- globals */

/* The Xbox build gives each user of the bandwidth groups its own table. */
static char const *k_bandwidth_usage_type_names[k_bandwidth_usage_type_count] =
{
	"control:motion",
	"control:prediction",
	"message",
	"sim:event",
	"sim:entity:creation",
	"sim:entity:update",
	"sim:entity:break_surf",
	"sim:entity:statborg",
	"sim:entity:game_engine",
	"sim:entity:player",
	"sim:entity:objects",
	"sim:entity:obj:unit",
	"sim:entity:obj:item",
	"sim:entity:obj:generic",
	"sim:entity:obj:vehicle",
	"sim:entity:obj:projectile",
	"sim:entity:obj:weapon",
	"sim:entity:obj:turret",
	"sim:entity:obj:device",
};

extern bool g_bandwidth_profiler;

#endif // __NETWORK_UTILITIES_H__
