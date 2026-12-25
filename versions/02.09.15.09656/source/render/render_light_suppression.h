#ifndef __RENDER_LIGHT_SUPPRESSION_H__
#define __RENDER_LIGHT_SUPPRESSION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	MAXIMUM_LIGHT_SUPPRESSOR_LIGHTS = 32
};

/* debug_light_suppressor */
enum
{
	_debug_light_suppressor_none = 0,
	_debug_light_suppressor_decisions,
	_debug_light_suppressor_lights,
	_debug_light_suppressor_lightmap_shadows
};

/* ---------- types */

/* A light, or an object with a lightmap shadow, that wants to be rendered. */
struct s_incoming_light
{
	bool first_person;
	bool render_first_person_only;                /* a flashlight */
	bool attached_to_weapon;
	bool framerate_killer;
	long light_index;                             /* or the index of the object that casts the shadow */
	long object_index;
	real scale;
	real screen_size;
};

struct s_light_suppressor_light
{
	s_incoming_light light;
	real fade_velocity;
	real fade;
	long last_frame_index;
	long first_frame_index;
};

/* ---------- classes */

/* Limits how many lights are rendered in a frame, and fades those that come and go. */
class c_environment_light_suppressor
{
public:
	c_environment_light_suppressor(real fade_rate);
	c_environment_light_suppressor();
	~c_environment_light_suppressor();

	void add_light_list(s_incoming_light *lights, long light_count);
	long get_light_render_list(s_incoming_light *lights, long maximum_light_count);

private:
	enum e_sort_variable
	{
		_sort_variable_fade = 0,
		_sort_variable_object_index,
		_sort_variable_screen_size
	};

	bool should_swap(long index0, long index1, e_sort_variable sort_variable);
	void sort_list_by(e_sort_variable sort_variable, long first_index, long last_index);

	c_static_array<s_light_suppressor_light, MAXIMUM_LIGHT_SUPPRESSOR_LIGHTS> m_lights;
	long m_light_count;
	real m_fade_rate;
};

/* ---------- prototypes */

char const *object_get_tag_name(long object_index);

/* ---------- globals */

extern bool render_light_suppressor_enabled;
extern long debug_light_suppressor;

#endif // __RENDER_LIGHT_SUPPRESSION_H__
