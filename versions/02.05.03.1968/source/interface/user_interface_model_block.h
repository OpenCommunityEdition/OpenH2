#ifndef __USER_INTERFACE_MODEL_BLOCK_H__
#define __USER_INTERFACE_MODEL_BLOCK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

struct s_model_block_reference
{
	unsigned long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	short model_type;
	short pad;
	real_point3d centroid;
	real scale;
	byte unknown1C[0x10];
};

class c_model_widget : public c_user_interface_widget
{
public:
	c_model_widget(s_model_block_reference *tag_block);
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual long get_intro_animation_delay_milliseconds();

protected:
	s_model_block_reference *m_tag_block;
	long unknown70;
	real_point3d unknown74;
};

#endif // __USER_INTERFACE_MODEL_BLOCK_H__
