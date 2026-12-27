#ifndef __GAMESHELL_BACKGROUND_CHANNEL_H__
#define __GAMESHELL_BACKGROUND_CHANNEL_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_channel.h"
#include "interface/user_interface_widget.h"

/* ---------- constants */

enum
{
	k_maximum_gameshell_background_animations = 32,
	k_gameshell_background_animation_keyframe_count = 2
};

/* ---------- types */

/* The background is there when the player is that many screens deep. */
struct s_gameshell_background_keyframe_definition
{
	long gameshell_depth;
	real alpha;
	real_point3d position;
};

struct s_gameshell_background_animation_definition
{
	long unused;
	long period_milliseconds;
	tag_block keyframes; /* s_gameshell_background_keyframe_definition */
};

/* The background moves with every step into the menus and back again. */
class c_gameshell_background_channel : public c_user_interface_channel
{
public:
	c_gameshell_background_channel();
	virtual void initialize();
	virtual void initialize_for_new_map();
	virtual void dispose_from_old_map();
	virtual void go_forward(c_screen_widget *new_screen, s_screen_widget_setup_parameters *parameters);
	virtual void go_backward();

	void update_gameshell_background_animation_keyframes(short direction);
	s_animation_keyframe_reference *get_gameshell_background_animation_keyframes(short animation_index, long *period_milliseconds, short *direction, short *number_of_keyframes);

private:
	s_animation_keyframe_reference m_gameshell_background_animation_keyframes[k_maximum_gameshell_background_animations][k_gameshell_background_animation_keyframe_count];
	long m_gameshell_background_animation_period_milliseconds[k_maximum_gameshell_background_animations];
	long m_gameshell_background_animation_direction;
	long m_gameshell_depth;
};

#endif // __GAMESHELL_BACKGROUND_CHANNEL_H__
