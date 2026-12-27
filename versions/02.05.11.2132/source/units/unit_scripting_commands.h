#ifndef __UNIT_SCRIPTING_COMMANDS_H__
#define __UNIT_SCRIPTING_COMMANDS_H__
#pragma once

/* ---------- prototypes/UNIT_SCRIPTING_COMMANDS.CPP */

void unit_scripting_set_maximum_vitality(long unit_index, real body_vitality, real shield_vitality);
void units_scripting_set_maximum_vitality(long object_list_index, real body_vitality, real shield_vitality);
void unit_scripting_set_current_vitality(long unit_index, real body_vitality, real shield_vitality);
void units_scripting_set_current_vitality(long object_list_index, real body_vitality, real shield_vitality);
real unit_scripting_get_health(long unit_index);
real unit_scripting_get_shield(long unit_index);
short unit_scripting_get_grenade_count(long unit_index);
void unit_scripting_impervious(long object_list_index, bool impervious);
bool unit_scripting_start_user_animation_list(long object_list_index, long animation_graph_index, char const *animation_name, bool interpolate);
bool unit_scripting_has_weapon(long unit_index, long weapon_definition_index);
bool unit_scripting_has_weapon_readied(long unit_index, long weapon_definition_index);
void unit_scripting_actively_controlled(long unit_index, bool actively_controlled);

#endif // __UNIT_SCRIPTING_COMMANDS_H__
