#ifndef __EMOTION_ANIMATION_H__
#define __EMOTION_ANIMATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_id.h"
#include "memory/static_arrays.h"

/* ---------- constants */

/* The order of k_emotion_state_names. NONE is no emotion. */
enum
{
	_emotion_state_asleep = 0,
	_emotion_state_amorous,
	_emotion_state_happy,
	_emotion_state_inquisitive,
	_emotion_state_repulsed,
	_emotion_state_disappointed,
	_emotion_state_shocked,
	_emotion_state_scared,
	_emotion_state_arrogant,
	_emotion_state_annoyed,
	_emotion_state_angry,
	_emotion_state_pensive,
	_emotion_state_pain,
	k_emotion_state_count
};

/* ---------- forward declarations */

class c_animation_manager;
enum string_id;
struct real_orientation;
struct render_model_definition;

/* ---------- types */

struct s_emotion_animation_data
{
	c_animation_id animation_id;
	real transition_rate;
	real transition_ticks;
	real desired_weight;
	short current_emotion;
	byte weights[k_emotion_state_count];
};

/* ---------- prototypes */

void setup_emotional_data(long unit_index);
void unit_set_emotional_state_by_name(long unit_index, string_id emotion_name, real weight, real seconds);
void unit_set_emotional_state(long unit_index, short emotion, real weight, real seconds);
short unit_get_emotional_state(long unit_index);
bool unit_update_emotional_state(long unit_index);
void unit_animation_apply_emotional_state(long unit_index, c_animation_manager *animation_manager, render_model_definition const *render_model, c_static_flags<255> const *node_flags, long node_count, real_orientation *node_orientations, c_static_flags<255> *animated_node_flags);
bool unit_has_active_emotional_state(long unit_index);
void emotion_animation_render_debug(long unit_index);

/* ---------- globals */

extern string_id const k_emotion_state_names[k_emotion_state_count];

#endif // __EMOTION_ANIMATION_H__
