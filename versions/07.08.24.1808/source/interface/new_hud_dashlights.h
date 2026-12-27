#ifndef __NEW_HUD_DASHLIGHTS_H__
#define __NEW_HUD_DASHLIGHTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_hud_dashlight
{
	_hud_dashlight_no_grenades = 0,
	_hud_dashlight_low_ammo,
	_hud_dashlight_empty_ammo,
	_hud_dashlight_low_battery,
	_hud_dashlight_empty_battery,
	_hud_dashlight_flag_dropped,
	_hud_dashlight_flag_taken,
	_hud_dashlight_reload,
	_hud_dashlight_bomb_planted,
	k_hud_dashlight_count
};

/* ---------- prototypes */

void new_hud_pulse_dashlight(long user_index, long dashlight_index, long pulse_count, long cancel_dashlight_index);
void new_hud_render_dashlights(long user_index);
void new_hud_update_user_dashlights(long user_index);

#endif // __NEW_HUD_DASHLIGHTS_H__
