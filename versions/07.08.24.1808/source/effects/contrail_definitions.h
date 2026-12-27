#ifndef __CONTRAIL_DEFINITIONS_H__
#define __CONTRAIL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#ifdef TAG_BUILD
enum
{
	MAXIMUM_CONTRAIL_POINT_STATES_PER_CONTRAIL = 16
};
#endif

/* contrail_definition.scale_flags */
enum
{
	_contrail_point_generation_rate_bit = 0,
	_contrail_point_velocity_bit,
	_contrail_point_velocity_delta_bit,
	_contrail_point_velocity_cone_angle_bit,
	_contrail_point_velocity_fraction_bit,
	_contrail_animation_rate_scales_bit,
	_contrail_texture_repeats_u_bit,
	_contrail_texture_repeats_v_bit,
	_contrail_texture_animation_u_bit,
	_contrail_texture_animation_v_bit,
	NUMBER_OF_CONTRAIL_DEFINITION_SCALEABLE_VALUES
};

/* contrail_point_state.scale_flags */
enum
{
	_contrail_state_duration_bit = 0,
	_contrail_state_duration_delta_bit,
	_contrail_state_transition_duration_bit,
	_contrail_state_transition_duration_delta_bit,
	_contrail_state_width_bit,
	_contrail_state_color_bit,
	NUMBER_OF_CONTRAIL_POINT_STATE_SCALEABLE_VALUES
};

/* contrail_definition.flags */
enum
{
	_contrail_first_point_unfaded_bit = 0,
	_contrail_last_point_unfaded_bit,
	_contrail_points_start_on_media_bit,
	_contrail_points_start_on_ground_bit,
	_contrail_points_pinned_to_media_bit,
	_contrail_points_pinned_to_ground_bit,
	_contrail_fades_slowly_bit,
	_contrail_ignore_object_change_color_bit,
	NUMBER_OF_CONTRAIL_DEFINITION_FLAGS
};

/* contrail_definition.render_type */
enum
{
	_contrail_render_type_vertical = 0,
	_contrail_render_type_horizontal,
	_contrail_render_type_media,
	_contrail_render_type_ground,
	_contrail_render_type_viewer,
	_contrail_render_type_linked,
	NUMBER_OF_CONTRAIL_DEFINITION_RENDER_TYPES
};

/* _shader_effect.framebuffer_fade_mode */
enum
{
	_shader_framebuffer_fade_mode_none = 0,
	_shader_framebuffer_fade_mode_fade_when_perpendicular,
	_shader_framebuffer_fade_mode_fade_when_parallel,
	NUMBER_OF_SHADER_FRAMEBUFFER_FADE_MODES
};

/* ---------- macros */

#define contrail_definition_get(index) ((::contrail_definition *)tag_get(CONTRAIL_DEFINITION_TAG, index))

#ifdef TAG_BUILD
/* the fields of a shader_effect */
#define SHADER_EFFECT_FIELDS \
	FIELD_PAD(40), \
	{ _field_word_flags, "shader flags", &shader_effect_flags }, \
	{ _field_enum, "framebuffer blend function", &shader_framebuffer_blend_functions_enum }, \
	{ _field_enum, "framebuffer fade mode", &shader_framebuffer_fade_modes_enum }, \
	{ _field_word_flags, "map flags", &shader_effect_map_flags }, \
	FIELD_PAD(28), \
	FIELD_EXPLANATION("Secondary Map", "Optional multitextured second map"), \
	{ _field_tag_reference, "bitmap", &global_bitmap_reference }, \
	{ _field_enum, "anchor", &shader_effect_secondary_map_anchors_enum }, \
	{ _field_word_flags, "flags", &shader_effect_map_flags }, \
	FIELD_PAD(2), \
	{ _field_enum, "u-animation function", &global_periodic_functions_enum }, \
	{ _field_real, "u-animation period:seconds#0 defaults to 1" }, \
	{ _field_real, "u-animation phase" }, \
	{ _field_real, "u-animation scale:repeats#0 defaults to 1" }, \
	FIELD_PAD(2), \
	{ _field_enum, "v-animation function", &global_periodic_functions_enum }, \
	{ _field_real, "v-animation period:seconds#0 defaults to 1" }, \
	{ _field_real, "v-animation phase" }, \
	{ _field_real, "v-animation scale:repeats#0 defaults to 1" }, \
	FIELD_PAD(2), \
	{ _field_enum, "rotation-animation function", &global_periodic_functions_enum }, \
	{ _field_real, "rotation-animation period:seconds#0 defaults to 1" }, \
	{ _field_real, "rotation-animation phase" }, \
	{ _field_real, "rotation-animation scale:degrees#0 defaults to 360" }, \
	{ _field_real_point2d, "rotation-animation center" }, \
	FIELD_PAD(4), \
	{ _field_real, "zsprite radius scale" }, \
	FIELD_PAD(20)
#endif

/* ---------- types */

struct _shader
{
	byte unknown0[0x24];
	short type;
	word pad;
};

struct _shader_effect
{
	word flags;
	short framebuffer_blend_function;
	short framebuffer_fade_mode;
	word primary_map_flags;
	long unused1[7];
	tag_reference secondary_map;
	short secondary_map_anchor;
	word secondary_map_flags;
	byte unknown30[0x54];
};

struct shader_effect
{
	_shader shader;
	_shader_effect effect;
};

struct contrail_point_state
{
	real duration_lower_bound;
	real duration_upper_bound;
	real transition_duration_lower_bound;
	real transition_duration_upper_bound;
	tag_reference physics;
	real width;
	real_argb_color color_lower_bound;
	real_argb_color color_upper_bound;
	unsigned long scale_flags;
};

struct contrail_definition
{
	word flags;
	word scale_flags;
	real point_generation_rate;
	real point_velocity_lower_bound;
	real point_velocity_upper_bound;
	real point_velocity_cone_angle;
	real point_inherited_velocity_fraction;
	short render_type;
	word pad;
	real texture_repeats_u;
	real texture_repeats_v;
	real texture_animation_u;
	real texture_animation_v;
	real frames_per_second;
	tag_reference bitmap;
	short first_sequence_index;
	short sequence_count;
	shader_effect shader;
	tag_block states;                             /* contrail_point_state */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_contrail_reference;

/* of the old shaders */
extern flags_definition shader_effect_flags;
extern flags_definition shader_effect_map_flags;
extern enum_definition shader_effect_secondary_map_anchors_enum;
extern enum_definition shader_framebuffer_blend_functions_enum;
extern enum_definition shader_framebuffer_fade_modes_enum;
#endif

#endif // __CONTRAIL_DEFINITIONS_H__
