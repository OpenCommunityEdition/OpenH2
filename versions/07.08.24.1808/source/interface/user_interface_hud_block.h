#ifndef __USER_INTERFACE_HUD_BLOCK_H__
#define __USER_INTERFACE_HUD_BLOCK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget.h"
#include "math/integer_math.h"
#include "saved_games/player_profile.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_hud_block_reference_flags
{
	_hud_block_ignore_for_list_skin_size_calculations_bit = 0,
	_hud_block_player_rank_bit
};

/* ---------- types */

struct s_hud_block_reference
{
	long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	short render_depth_bias;
	short sequence_index;
	tag_reference bitmap;
	tag_reference shader;
	rectangle2d bounds;
};

class c_hud_widget : public c_user_interface_widget
{
public:
	c_hud_widget(s_hud_block_reference *tag_block);
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual long get_intro_animation_delay_milliseconds();

	virtual c_user_interface_text *get_text()
	{
		return NULL;
	}

	bool ignore_for_list_skin_size_calculations();
	void set_player_appearance(short team_index, short rank_index, s_player_appearance const *new_player_appearance);

private:
	s_hud_block_reference *m_tag_block;
	s_player_appearance m_player_appearance;
	short m_team_index;
	short m_player_rank_index;
};

#endif // __USER_INTERFACE_HUD_BLOCK_H__
