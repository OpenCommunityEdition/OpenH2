#ifndef __GAMESHELL_BACKGROUND_CHANNEL_H__
#define __GAMESHELL_BACKGROUND_CHANNEL_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_channel.h"
#include "interface/user_interface_widget.h"

/* ---------- constants */

enum
{
	k_maximum_background_animation_keyframes = 2
};

/* How deep the player is in the menus. */
enum e_gameshell_background_state
{
	_gameshell_background_state_none = NONE,
	_gameshell_background_state_press_start,
	_gameshell_background_state_main_menu,
	_gameshell_background_state_top_level_screen,
	_gameshell_background_state_other_screen
};

/* ---------- classes */

class c_gameshell_background_channel : public c_user_interface_channel
{
public:
	c_gameshell_background_channel();
	virtual void initialize();
	virtual void initialize_for_new_map();
	virtual void dispose_from_old_map();
	virtual void update();
	s_animation_keyframe_reference *get_gameshell_background_animation_keyframes(
		short animation_index,
		long *period_milliseconds,
		short *direction,
		short *number_of_keyframes);
	virtual void prepare_for_tag_reload();
	virtual void recover_from_tag_load();
	void load_appropriate_screen();

private:
	s_animation_keyframe_reference m_keyframes[k_maximum_background_animation_keyframes];
	long m_transition_period_milliseconds;
	e_gameshell_background_state m_current_state;
};

#endif // __GAMESHELL_BACKGROUND_CHANNEL_H__
