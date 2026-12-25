#ifndef __SCREEN_VARIANT_SETTINGS_NEW_H__
#define __SCREEN_VARIANT_SETTINGS_NEW_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_multiplayer_game_settings_group.h"

/* ---------- forward declarations */

enum e_user_interface_channel;
enum e_window_index;

/* ---------- prototypes */

void invoke_variant_category_setting_screen(e_game_engine_setting setting, e_user_interface_channel channel, e_window_index window_index, short controller_mask);
void invoke_variant_parameter_setting_screen(e_game_variant_parameter parameter, e_user_interface_channel channel, e_window_index window_index, short controller_mask, bool quick_options);

#endif // __SCREEN_VARIANT_SETTINGS_NEW_H__
