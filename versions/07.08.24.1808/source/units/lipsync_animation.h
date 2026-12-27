#ifndef __LIPSYNC_ANIMATION_H__
#define __LIPSYNC_ANIMATION_H__
#pragma once

/* ---------- headers */

#include "animations/animation_id.h"
#include "cseries/cseries.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_lipsync_total_slots = 12
};

/* ---------- types */

struct s_lipsync_packed_data
{
	c_animation_id mouth_replacement_animation_id;
	c_animation_id mouth_phoneme_animation_id;
	long sound_definition_index;
	real time;
	real speak_scale;
	char track_indices[k_lipsync_total_slots];
	char track_weights[k_lipsync_total_slots];
};

/* ---------- forward declarations */

class c_animation_manager;
struct real_orientation;
struct render_model_definition;
struct s_lipsync_header;
struct s_lipsync_key;
struct tag_data;

/* ---------- prototypes */

bool unit_is_recieving_lipsync_data(long unit_index);
bool unit_can_animate_lipsync(long unit_index);
bool unit_requires_facial_animation(long unit_index);
void setup_lipsync_data(long unit_index);
void unit_lipsync_notify_sound_ending(long unit_index, long sound_definition_index);
bool unit_update_lipsync_state(long unit_index);
void lipsync_pack_track_data(s_lipsync_packed_data *packed_data, long slot_index, long track_index, real track_weight);
void lipsync_unpack_track_data(s_lipsync_packed_data const *packed_data, long slot_index, long *track_index, real *track_weight);
void lipsync_pack_data_for_frame(s_lipsync_packed_data *packed_data, long sound_definition_index, tag_data const *lipsync_data, real time, real attack_weight, bool prevent_head_movement);
void lipsync_pack_key_data(s_lipsync_header const *header, s_lipsync_key *key, real time, real weight);
void lipsync_unpack_key_data(s_lipsync_header const *header, s_lipsync_key const *key, real *time, real *weight);
void unit_animation_process_lipsync_data(long unit_index, long sound_definition_index, tag_data const *lipsync_data, real time);
void unit_animation_apply_facial_animation(long unit_index, c_animation_manager *animation_manager, render_model_definition const *render_model, c_static_flags<255> const *node_flags, long node_count, real_orientation *node_orientations, c_static_flags<255> *animated_node_flags);
void lipsync_animation_render_debug(long unit_index, bool verbose);

#endif // __LIPSYNC_ANIMATION_H__
