#ifndef __UNIT_ANIMATION_H__
#define __UNIT_ANIMATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/string_ids.h"

/* ---------- forward declarations */

class c_animation2_impulse_navigator;

/* ---------- prototypes */

bool unit_animation_reset_aiming_screen(long unit_index);
bool unit_animation_reset_looking_screen(long unit_index);
void unit_animation_update_impulses_on_weapon_change(long unit_index);
void unit_animation_update_impulses_on_graph_change(long unit_index);
bool unit_animation_find_parallel_impulse(long unit_index, c_animation2_impulse_navigator *impulse_navigator, string_id impulse_name);
void unit_animation_set_impulse(long unit_index, c_animation2_impulse_navigator *impulse_navigator, long impulse_index);
bool unit_animation_next_impulse(long unit_index, string_id impulse_name);
bool unit_animation_default_impulse(long unit_index, string_id impulse_name);
bool unit_animation_callback_impulse(long unit_index, c_animation2_impulse_navigator *impulse_navigator);
bool unit_animation_callback_transition(long unit_index, bool mode_changed, bool state_changed);
short unit_animation_compute_interpolation_frame_count(long old_state, long new_state);
bool unit_animation_set_seat_and_state(long unit_index, string_id new_seat, string_id new_state, bool use_default_weapon);
bool unit_animation_set_seat(long unit_index, string_id new_seat, bool use_default_weapon);
bool unit_animation_validate_impulse(long unit_index);
bool unit_animation_set_state(long unit_index, string_id new_state);
bool unit_animation_state_interruptable(long unit_index, long new_state);
bool unit_animation_busy(long unit_index);
bool unit_animation_action_loops(long unit_index);
bool unit_animation_state_loops(long unit_index);
long unit_animation_get_aiming_screen_index(long state_name);

#endif // __UNIT_ANIMATION_H__
