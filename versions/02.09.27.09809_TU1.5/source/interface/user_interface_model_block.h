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

/* ---------- forward declarations */

enum e_player_character_type;
struct s_emblem_info;
struct s_player_appearance;

/* ---------- types */

struct s_ui_model_scene_reference
{
	unsigned long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	short render_depth_bias;
	short padA;
	tag_block objects;             /* s_ui_model_scene_name_reference */
	tag_block lights;              /* s_ui_model_scene_name_reference */
	real_vector3d camera_offset_scale;
	real_point3d camera_position;
	real fov_degrees;
	rectangle2d bounds;
	byte unused_animation_names[0xC];
};

class c_model_widget : public c_user_interface_widget
{
public:
#ifdef OPENH2_NATIVE
	/* port: check the entire scene list before allocating its model widgets. */
	static void check_model_scenes(tag_block const &scenes);
#endif
	c_model_widget(s_ui_model_scene_reference *tag_block);
	virtual void initialize();
	virtual void render(rectangle2d const *window_bounds);
	virtual long get_intro_animation_delay_milliseconds();

	virtual c_user_interface_text *get_text()
	{
		return NULL;
	}

	void set_appearance(s_player_appearance const *appearance, e_player_character_type character_type);
	void set_biped_animation_state_by_name(string_id seat_name);

private:
	void set_object_base_change_color_by_index(long color_index, real_rgb_color const *color);
	void set_object_emblem_info(s_emblem_info const *emblem_info);

	s_ui_model_scene_reference *m_tag_block;
};

#endif // __USER_INTERFACE_MODEL_BLOCK_H__
