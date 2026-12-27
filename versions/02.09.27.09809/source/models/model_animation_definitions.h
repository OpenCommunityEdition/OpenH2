#ifndef __MODEL_ANIMATION_DEFINITIONS_H__
#define __MODEL_ANIMATION_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "animations/animation_constants.h"
#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_FRAMES_PER_ANIMATION = 2048,
	MAXIMUM_NODES_PER_ANIMATION = 64,
	MAXIMUM_ANIMATIONS_PER_GRAPH = 512,
	MAXIMUM_SOUND_REFERENCES_PER_ANIMATION_GRAPH = 513,
	MAXIMUM_OBJECT_OVERLAYS_PER_ANIMATION_GRAPH = 4,
	MAXIMUM_IK_POINTS_PER_LIST = 4,
	MAXIMUM_WEAPON_TYPES_PER_WEAPON_CLASS = 16,
	MAXIMUM_WEAPON_CLASSES_PER_SEAT = 16,
	MAXIMUM_UNIT_SEATS_PER_GRAPH = 128,
	MAXIMUM_ANIMATION_FRAME_INFO_DATA_SIZE = 32768,
	MAXIMUM_ANIMATION_FRAME_DATA_SIZE = 1048576,
	MAXIMUM_ANIMATION_DEFAULT_DATA_SIZE = 16384
};

/* the animations of each kind: the lists in model_animation_definitions.cpp have their names */
enum
{
	NUMBER_OF_UNIT_WEAPON_TYPE_ANIMATIONS = 10,
	NUMBER_OF_UNIT_WEAPON_CLASS_ANIMATIONS = 55,
	NUMBER_OF_UNIT_SEAT_ANIMATIONS = 30,
	NUMBER_OF_FIRST_PERSON_WEAPON_ANIMATIONS = 0x0c000074, /* an original bug: a string id + 1 (_string_id_melee_1sthit), not a count */
	NUMBER_OF_WEAPON_ANIMATIONS = 11,
	NUMBER_OF_VEHICLE_ANIMATIONS = 0x0a00007c, /* the same kind of number */
	NUMBER_OF_DEVICE_ANIMATIONS = 2,
	NUMBER_OF_DAMAGE_ANIMATIONS = 176
};

enum
{
	_object_overlay_function_a_out = 0,
	_object_overlay_function_b_out,
	_object_overlay_function_c_out,
	_object_overlay_function_d_out,
	NUMBER_OF_OBJECT_OVERLAY_FUNCTIONS
};

enum
{
	_object_overlay_function_controls_frame = 0,
	_object_overlay_function_controls_scale,
	NUMBER_OF_OBJECT_OVERLAY_FUNCTION_CONTROLS
};

enum
{
	_animation_compressed_bit = 0,
	_animation_world_relative_bit,
	_animation_25Hz_bit,
	NUMBER_OF_ANIMATION_FLAGS
};

/* animation.compression_setting */
enum
{
	_animation_compression_setting_high = 0,
	_animation_compression_setting_medium,
	_animation_compression_setting_low,
	_animation_compression_setting_off,
	NUMBER_OF_ANIMATION_COMPRESSION_SETTINGS
};

/* animation_graph_node.flags */
enum
{
	_animation_graph_node_ball_socket_bit = 0,
	_animation_graph_node_hinge_bit,
	_animation_graph_node_no_movement_bit,
	NUMBER_OF_ANIMATION_GRAPH_NODE_FLAGS
};

/* animation_graph.flags */
enum
{
	_animation_graph_compress_all_animations_bit = 0,
	_animation_graph_force_idle_compression_bit,
	_animation_graph_inheritance_completed_bit,
	_animation_graph_uses_animation2_bit,
	NUMBER_OF_ANIMATION_GRAPH_FLAGS
};

/* ---------- forward declarations */

enum string_id;

/* ---------- types */

struct animation
{
	c_old_string_id name;
	short type;
	short frame_count;
	short frame_size;
	short frame_info_type;
	unsigned long node_list_checksum;
	short node_count;
	short private_loop_frame_index;
	real weight;
	short private_key_frame_index;
	short private_second_key_frame_index;
	short next_animation_index;
	word flags;
	short sound_index;
	short private_sound_frame_index;
	byte private_left_foot_frame_index;
	byte private_right_foot_frame_index;
	short runtime_parent_animation_index;
	real runtime_normalized_weight;
	tag_data frame_info;
	unsigned long nodes_with_translation_flags[2];
	long unique_identifier;
	short compression_setting;
	short pad;
	unsigned long nodes_with_rotation_flags[2];
	long unused_rotation[2];
	unsigned long nodes_with_scale_flags[2];
	long unused_scale[1];
	long compressed_data_offset;
	tag_data default_data;
	tag_data data;
};

struct animation_frame_info_xy_translation
{
	real_vector2d offset;
};

struct animation_frame_info_xy_translation_yaw_rotation
{
	real_vector2d offset;
	real yaw;
};

struct animation_frame_info_xyz_translation_yaw_rotation
{
	real_vector3d offset;
	real yaw;
};

/* Starts the compressed data; the offsets count from here. */
struct animation_compression_table_of_contents
{
	long rotation_keyframe_indices_offset;
	long rotation_first_frame_data_offset;
	long rotation_keyframe_data_offset;
	long translation_keyframe_node_info_offset;
	long translation_keyframe_indices_offset;
	long translation_first_frame_data_offset;
	long translation_keyframe_data_offset;
	long scale_keyframe_node_info_offset;
	long scale_keyframe_indices_offset;
	long scale_first_frame_data_offset;
	long scale_keyframe_data_offset;
};

struct compressed_quaternion_8byte
{
	short i;
	short j;
	short k;
	short w;
};

/* Has 8 bytes by now, in spite of its name. */
struct compressed_quaternion_6byte
{
	short i;
	short j;
	short k;
	short w;
};

struct animation_graph_node
{
	c_old_string_id name;
	short next_sibling_node_index;
	short first_child_node_index;
	short parent_node_index;
	word pad;
	unsigned long flags;
	real_vector3d base_vector;
	real range;
	long pad1;
};

struct animation_graph_sound_reference
{
	tag_reference sound;
	long crazy_unused;
};

struct animation_graph_object_overlay
{
	short animation_index;
	short function_index;
	short mode;
	word pad;
	long unused[3];
};

struct animation_aiming_screen_bounds
{
	real negative_yaw_delta;
	real positive_yaw_delta;
	short negative_yaw_frame_count;
	short positive_yaw_frame_count;
	real negative_pitch_delta;
	real positive_pitch_delta;
	short negative_pitch_frame_count;
	short positive_pitch_frame_count;
};

struct animation_graph_animation_index
{
	short animation_index;
};

struct animation_graph_ik_point
{
	c_old_string_id marker_name;
	c_old_string_id attach_to_marker_name;
};

struct animation_graph_weapon_type
{
	c_old_string_id label;
	long unused[4];
	tag_block animations;                            /* animation_graph_animation_index */
};

struct animation_graph_weapon_class
{
	c_old_string_id label;
	c_old_string_id grip_marker_name;
	c_old_string_id hand_marker_name;
	animation_aiming_screen_bounds aiming_screen_bounds;
	long unused[8];
	tag_block animations;                            /* animation_graph_animation_index */
	tag_block ik_points;                             /* animation_graph_ik_point */
	tag_block weapon_types;                          /* animation_graph_weapon_type */
};

struct animation_graph_unit_seat
{
	c_old_string_id label;
	animation_aiming_screen_bounds looking_screen_bounds;
	long unused[2];
	tag_block animations;                            /* animation_graph_animation_index */
	tag_block ik_points;                             /* animation_graph_ik_point */
	tag_block weapon_classes;                        /* animation_graph_weapon_class */
};

struct animation_graph_weapon_animations
{
	long unused[4];
	tag_block animations;                            /* animation_graph_animation_index */
};

struct animation_graph_vehicle_suspension_animation
{
	short mass_point_index;
	short animation_index;
	real full_extension_ground_depth;
	real full_compression_ground_depth;
	long unused[2];
};

struct animation_graph_vehicle_animations
{
	animation_aiming_screen_bounds steering_screen_bounds;
	long unused[17];
	tag_block animations;                            /* animation_graph_animation_index */
	tag_block suspension_animations;                 /* animation_graph_vehicle_suspension_animation */
};

struct animation_graph_device_animations
{
	long unused[21];
	tag_block animations;                            /* animation_graph_animation_index */
};

struct animation_graph_first_person_weapon_animations
{
	long unused[4];
	tag_block animations;                            /* animation_graph_animation_index */
};

struct animation_graph
{
	tag_block object_overlays;                       /* animation_graph_object_overlay */
	tag_block unit_seats;                            /* animation_graph_unit_seat */
	tag_block weapon_animations;                     /* animation_graph_weapon_animations */
	tag_block vehicle_animations;                    /* animation_graph_vehicle_animations */
	tag_block device_animations;                     /* animation_graph_device_animations */
	tag_block unit_damage_animations;                /* animation_graph_animation_index */
	tag_block first_person_weapon_animations;        /* animation_graph_first_person_weapon_animations */
	tag_block sound_references;                      /* animation_graph_sound_reference */

	real limp_body_node_collision_radius;
	word flags;
	word pad;
	tag_block nodes;                                 /* animation_graph_node */
	tag_block animations;                            /* animation */
	tag_reference inherited_animation_graph;
	tag_data inherited_animation_graph_nodes_remap_table;
	unsigned long node_list_checksum;
	long animation2_graph_index;
	long unused[10];
};

struct string_list
{
	long count;
	char const **strings;
};

/* the animations of a block, in the order of its elements */
struct animation_list
{
	long count;
	char const **names;
};

/* ---------- macros */

#define animation_graph_definition_get(index) ((struct animation_graph *)tag_get(MODEL_ANIMATION_GRAPH_TAG, index))
#define animation_graph_get_animation2_graph(graph) ((graph)->animation2_graph_index == NONE ? NULL : animation2_graph_definition_get((graph)->animation2_graph_index))

/* ---------- prototypes/MODEL_ANIMATION_DEFINITIONS.CPP */

void *animation_get_frame_data(animation const *animation, short frame_index);
void *animation_get_frame_info(animation const *animation, short frame_index, short size);
animation *animation_graph_get_animation(animation_graph const *animation_graph, short animation_index);

#ifdef TAG_BUILD
char *animation_list_get_string(animation_list const *list, short index);
animation_graph_unit_seat *find_or_add_seat(animation_graph *animation_graph, char const *name, bool *added);
animation_graph_weapon_class *find_weapon_class(animation_graph_unit_seat *seat, char const *name);
animation_graph_weapon_class *find_or_add_weapon_class(animation_graph_unit_seat *seat, char const *name, bool *added);
animation_graph_weapon_type *find_or_add_weapon_type(animation_graph_weapon_class *weapon_class, char const *name, bool *added);
#endif

/* ---------- globals */

#ifdef TAG_BUILD
extern string_list damage_type_strings;
extern string_list damage_direction_strings;
extern string_list damage_part_strings;

extern animation_list weapon_type_animation_list;
extern animation_list weapon_class_animation_list;
extern animation_list unit_seat_animation_list;
extern animation_list first_person_weapon_animation_list;
extern animation_list weapon_animation_list;
extern animation_list vehicle_animation_list;
extern animation_list device_animation_list;

extern tag_block_definition animation_block;
extern tag_block_definition animation_graph_node_block;
extern tag_block_definition animation_graph_sound_reference_block;
extern tag_struct_definition animation_aiming_screen_struct;
#endif

extern string_id damage_type_string_id_list[NUMBER_OF_ANIMATION_DAMAGE_TYPES];
extern string_id damage_direction_string_id_list[NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS];
extern string_id damage_part_string_id_list[];

/* ---------- public code */

inline short animation_loop_frame_index(animation const *animation)
{
	return animation->private_loop_frame_index;
}

inline short animation_key_frame_index(animation const *animation)
{
	return animation->private_key_frame_index;
}

inline short animation_second_key_frame_index(animation const *animation)
{
	return animation->private_second_key_frame_index;
}

inline short animation_sound_frame_index(animation const *animation)
{
	return animation->private_sound_frame_index;
}

inline byte animation_left_foot_frame_index(animation const *animation)
{
	return animation->private_left_foot_frame_index;
}

inline byte animation_right_foot_frame_index(animation const *animation)
{
	return animation->private_right_foot_frame_index;
}

#endif // __MODEL_ANIMATION_DEFINITIONS_H__
