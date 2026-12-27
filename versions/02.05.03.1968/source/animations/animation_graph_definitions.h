#ifndef __ANIMATION_GRAPH_DEFINITIONS_H__
#define __ANIMATION_GRAPH_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "models/model_animation_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	ANIMATION2_GRAPH_DEFINITION_TAG = 'ant2'
};

/* c_animation2_impulse_definition.m_flags */
enum
{
	_impulse_function_extension_bit = 0,
	_impulse_modeless_bit,
	_impulse_parallel_impulse_bit,
	_impulse_interuptable_bit,
	_impulse_overlay_scale_bit,
	NUMBER_OF_IMPULSE_FLAGS
};

/* flags of the tag definition animation2_blend_flags, which no field uses */
enum
{
	_impulse_blend_referenced_once_bit = 0,
	NUMBER_OF_IMPULSE_BLEND_FLAGS
};

/* c_animation2_transition_definition.m_flags */
enum
{
	_transition_mode_same_as_source_bit = 0,
	_transition_is_interpolation_bit,
	NUMBER_OF_TRANSITION_FLAGS
};

/* c_animation2_rig_definition.m_flags */
enum
{
	_rig_weapon_class_list_is_range_bit = 0,
	_rig_weapon_type_list_is_range_bit,
	_rig_mode_list_is_range_bit,
	_rig_force_no_compression_bit,
	NUMBER_OF_RIG_FLAGS
};

/* c_animation2_impulse_definition.m_type_animation: what the index of the child depends on */
enum
{
	_impulse_animation_invalid_type = NONE,
	_impulse_animation_weaponless_type = 0,
	_impulse_animation_weapontype_type,
	_impulse_animation_weaponclass_type
};

/* c_animation2_impulse_definition.m_type_child */
enum
{
	_impulse_child_invalid_type = NONE,
	_impulse_child_animation_type = 0,
	_impulse_child_aim_type,
	_impulse_child_blend_type,
	_impulse_child_suspension_type
};

/* ---------- forward declarations */

class c_animation2_weapon_navigator;
struct animation;
struct animation_aiming_screen_bounds;
struct animation_graph;
struct animation_graph_node;
struct animation_graph_unit_seat;
struct animation_graph_vehicle_suspension_animation;
struct animation_graph_weapon_class;
struct animation_list;
struct real_matrix4x3;
struct real_orientation;
struct render_model_definition;

/* ---------- classes */

class c_indexing_list_definition
{
public:
#ifdef TAG_BUILD
	void resize(long element_count);

	long *add_element()
	{
		long *element = get_element(tag_block_add_element(&m_elements));

		*element = NONE;

		return element;
	}
#endif

	long *get_element(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&m_elements, index, long);
	}

	tag_block m_elements;                            /* long */
};

/* Where a name was found in an indexing list. */
class c_indexing_reference
{
public:
	c_indexing_reference();

	void clear();
	void internal_use_the_macros_instead_of_this_function_to_find_name(c_indexing_list_definition const *list, bool sorted, tag_block const *block, long element_size, long name_offset, string_id name, long begin_index);

	long get_offset() const
	{
		return m_offset;
	}

	long get_value() const
	{
		return m_value;
	}

private:
	long m_offset;
	long m_value;
};

class c_animation2_rig_definition
{
public:
	void node_matrices_from_orientations(real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_point3d const *origin, real_vector3d const *forward, real_vector3d const *up);
	bool build_model_mapping_table(long model_index, long *mapping_table);
	long find_animation(string_id name);
	void animation_get_blend_screen_node_orientations(long animation_index, real yaw, real pitch, animation_aiming_screen_bounds const *blend_screen, real_orientation *node_orientations) const;
	void animation_get_node_orientations(long animation_index, real frame_time, real scale, render_model_definition const *const render_model, real_orientation *node_orientations) const;
	void animation_get_root_matrix(long animation_index, real frame_time, render_model_definition const *render_model, real_matrix4x3 *matrix) const;
	void animation_get_root_velocity(long animation_index, real frame_time, render_model_definition const *render_model, real_vector3d *velocity) const;
	long animation_choose_random_permutation(long animation_index, bool affects_game_state);
#ifdef TAG_BUILD
	void copy_legacy_animation_graph(animation_graph const *old_graph);
	void clear();
#endif

	animation_graph_node const *get_node(long node_index) const
	{
		return node_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_nodes, node_index, animation_graph_node);
	}

	animation const *get_animation(long animation_index) const
	{
		return animation_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_animations, animation_index, animation);
	}

	animation_graph_sound_reference const *get_sound_reference(long sound_index) const
	{
		return sound_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_sound_references, sound_index, animation_graph_sound_reference);
	}

	unsigned long m_flags;
	string_id m_default_mode_name;
	real m_default_interpolation_duration;
	tag_block m_sound_references;                    /* animation_graph_sound_reference */
	long m_rig_parent_index;
	c_indexing_list_definition m_mode_list;
	c_indexing_list_definition m_weapon_type_list;
	c_indexing_list_definition m_weapon_class_list;
	c_indexing_list_definition m_parallel_impulse_list;
	c_indexing_list_definition m_fulltime_parallel_impulse_list;  /* overlays that follow the functions of an object, or the position and power of a device */
	c_indexing_list_definition m_inherited_nodes_list;
	c_indexing_list_definition m_mirroring_nodes_list;
	tag_block m_nodes;                               /* animation_graph_node */
	unsigned long m_node_list_checksum;
	tag_block m_animations;                          /* animation */
	tag_block m_animation_rename_list;               /* s_animation2_rename_definition */
};

struct s_animation2_rename_definition
{
	string_id new_filename;
	string_id old_filename;
};

struct s_animation2_ik_point_definition
{
	string_id marker;
	string_id attach_to_marker;
};

class c_animation2_mode_definition
{
public:
	long acceleration_impulse_index(long index) const;

	long mouth_aperature_impulse_index() const
	{
		return m_mouth_aperature_impulse_index;
	}

	s_animation2_ik_point_definition *get_ik_point(long index) const
	{
		return index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_ik_points, index, s_animation2_ik_point_definition);
	}

#ifdef TAG_BUILD
	void clear();
#endif

	string_id m_name;
	c_indexing_list_definition m_weapon_class_list;
	c_indexing_list_definition m_weapon_type_list;
	c_indexing_list_definition m_state_list;
	c_indexing_list_definition m_parallel_impulse_list;
	c_indexing_list_definition m_fulltime_parallel_impulse_list;
	string_id m_parent_name;
	byte m_pad[4];
	string_id m_default_weapon_type_name;
	real m_interpolation_duration;
	tag_block m_ik_points;                        /* s_animation2_ik_point_definition */
	long m_acceleration_impulse_indices[k_total_acceleration_impulses];
	long m_mouth_aperature_impulse_index;
};

class c_animation2_state_definition
{
public:
#ifdef TAG_BUILD
	void clear();
#endif

	string_id m_name;
	word m_flags;
	word m_pad;
	long m_transition_hub_index;
	long m_transition_list_index;
	long m_default_impulse_index;
	long m_impulse_list_index;
};

class c_animation2_transition_definition
{
public:
#ifdef TAG_BUILD
	void clear();
#endif

	string_id m_state_name;
	string_id m_mode_name;
	real m_interpolation_duration;
	unsigned long m_flags;
	long m_default_impulse_index;
	long m_impulse_list_index;
};

class c_animation2_impulse_definition
{
public:
	long get_animation_index(c_animation2_weapon_navigator const *weapon) const;
	long get_animation_index_by_offsets(long weapon_class_offset, long weapon_type_offset) const;
#ifdef TAG_BUILD
	void set_animation_index(long animation_index, long offset);
	void clear();
#endif

	string_id m_name;
	word m_flags;
	char m_type_child;
	char m_type_animation;
	real m_interpolation_duration;
	c_indexing_list_definition m_child_list;
	union
	{
		long m_extension_index;                      /* what it is the index of depends on m_type_child */
		long m_blend_screen_index;                   /* a list of them unless the type is _impulse_animation_weaponless_type */
		long m_object_function_index;                /* with _impulse_function_extension_bit */
	};

private:
	long *get_pointer_to_child_index(long weapon_class_offset, long weapon_type_offset) const;
};

class c_animation2_weapon_type_definition
{
public:
#ifdef TAG_BUILD
	void clear();
#endif

	string_id m_name;
	string_id m_weapon_class_name;
	string_id m_default_mode_name;
};

class c_animation2_weapon_class_definition
{
public:
	s_animation2_ik_point_definition *get_ik_point(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&m_ik_points, index, s_animation2_ik_point_definition);
	}

#ifdef TAG_BUILD
	void clear();
#endif

	string_id m_name;
	string_id m_grip_marker_name;
	string_id m_hand_marker_name;
	tag_block m_ik_points;                        /* s_animation2_ik_point_definition */
};

class c_animation2_blend_weight_definition
{
public:
#ifdef TAG_BUILD
	void clear();
#endif

	long m_blend_value;
	real m_blend_weight0;
	real m_blend_weight1;
};

/* How far a mass point of a vehicle goes in and out. */
class c_animation2_suspension_definition
{
public:
#ifdef TAG_BUILD
	void clear();
#endif

	short m_mass_point_index;
	short m_animation_index;
	real m_full_extension_ground_depth;
	real m_full_compression_ground_depth;
};

class c_animation2_graph_definition
{
public:
	c_indexing_reference mode_find_weapon_type(long mode_index, string_id name) const;
	c_indexing_reference mode_find_weapon_class(long mode_index, string_id name) const;
	long rig_find_weapon_class(long rig_index, string_id name) const;
	long rig_find_weapon_type(long rig_index, string_id name) const;
	long rig_find_mode(long rig_index, string_id name) const;
	long state_find_impulse(long state_index, string_id impulse_name) const;
	long state_find_transition(long state_index, string_id mode_name, string_id state_name) const;
	long mode_find_state(long mode_index, string_id name) const;
	long rig_find_parallel_impulse(long rig_index, string_id impulse_name) const;
	long mode_find_parallel_impulse(long mode_index, string_id impulse_name) const;
	long transition_find_impulse(long transition_index, string_id name) const;
	long impulse_find_impulse(long impulse_index, string_id blend_name) const;
	long impulse_get_blend_screen(long impulse_index, c_animation2_weapon_navigator const *const weapon) const;
	long impulse_get_animation(long impulse_index, c_animation2_weapon_navigator const *weapon) const;
#ifdef TAG_BUILD
	void clear();
	bool impulse_add_impulse(long impulse_index, string_id name, char type_animation);
	bool mode_add_weapon_class(long rig_index, long mode_index, string_id name);
	bool mode_add_weapon_type(long rig_index, long mode_index, string_id name, string_id weapon_class_name);
	bool rig_add_mode(long rig_index, string_id name);
	bool state_add_impulse(long state_index, string_id name, char type_child, char type_animation);
	long add_unlinked_impulse(string_id name, char type_child, char type_animation);
	long add_blend_screen(animation_aiming_screen_bounds const *aim_data);
	long add_suspension_data(animation_graph_vehicle_suspension_animation const *const data);
	long copy_legacy_animation(long mode_index, char type_animation, long offset, string_id name, short old_animation_type, short old_animation_index, bool fulltime);
	void copy_legacy_animation_list(long mode_index, char type_animation, long offset, animation_graph const *old_graph, animation_list const *const list, tag_block const *const animations, bool fulltime);
	void copy_legacy_suspension_data(long impulse_index, animation_graph_vehicle_suspension_animation *data, long offset);
	void copy_legacy_aiming_screen(long impulse_index, animation_aiming_screen_bounds const *aim_data, long offset);
	void copy_legacy_weaponclass_ik(c_indexing_reference weapon_class_reference, animation_graph_weapon_class *old_weapon_class);
	void copy_legacy_seat_ik(long mode_index, animation_graph_unit_seat *old_mode);
	void copy_legacy_animation_graph(animation_graph *animation_graph);
	long add_indexing_list();
	bool state_add_transition(long mode_index, long state_index, string_id mode_name, string_id state_name);
	bool mode_add_state(long mode_index, string_id name);
	bool rig_add_parallel_impulse(long rig_index, string_id name, char animation_type_child, char animation_type_enum, bool fulltime);
	bool mode_add_parallel_impulse(long mode_index, string_id name, char animation_type_child, char animation_type_enum);
	bool transition_add_impulse(long transition_index, string_id name, char type_child, char type_animation);
#endif

	c_animation2_suspension_definition *get_suspension_data(long suspension_index) const
	{
		return suspension_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_suspensions, suspension_index, c_animation2_suspension_definition);
	}

	c_indexing_list_definition *get_indexing_list(long list_index) const
	{
		return list_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_indexing_lists, list_index, c_indexing_list_definition);
	}

	c_animation2_rig_definition *get_rig(long rig_index) const
	{
		return rig_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_rigs, rig_index, c_animation2_rig_definition);
	}

	c_animation2_mode_definition *get_mode(long mode_index) const
	{
		return mode_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_modes, mode_index, c_animation2_mode_definition);
	}

	c_animation2_state_definition *get_state(long state_index) const
	{
		return state_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_states, state_index, c_animation2_state_definition);
	}

	c_animation2_transition_definition *get_transition(long transition_index) const
	{
		return transition_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_transitions, transition_index, c_animation2_transition_definition);
	}

	c_animation2_impulse_definition *get_impulse(long impulse_index) const
	{
		return impulse_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_impulses, impulse_index, c_animation2_impulse_definition);
	}

	animation_aiming_screen_bounds *get_blend_screen(long blend_screen_index) const
	{
		return blend_screen_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_blend_screens, blend_screen_index, animation_aiming_screen_bounds);
	}

	c_animation2_weapon_type_definition *get_weapon_type(long weapon_type_index) const
	{
		return weapon_type_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_weapon_types, weapon_type_index, c_animation2_weapon_type_definition);
	}

	c_animation2_weapon_class_definition *get_weapon_class(long weapon_class_index) const
	{
		return weapon_class_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&m_weapon_classes, weapon_class_index, c_animation2_weapon_class_definition);
	}

	byte m_unused[16];
	tag_reference m_parent_graph;
	long m_graph_index;                              /* of the graph itself */
	long m_default_rig_index;
	string_id m_default_state_name;
	tag_block m_indexing_lists;                      /* c_indexing_list_definition */
	tag_block m_rigs;                                /* c_animation2_rig_definition */
	tag_block m_modes;                               /* c_animation2_mode_definition */
	tag_block m_states;                              /* c_animation2_state_definition */
	tag_block m_transitions;                         /* c_animation2_transition_definition */
	tag_block m_impulses;                            /* c_animation2_impulse_definition */
	tag_block m_blend_screens;                       /* animation_aiming_screen_bounds */
	tag_block m_blend_weights;                       /* c_animation2_blend_weight_definition */
	tag_block m_weapon_types;                        /* c_animation2_weapon_type_definition */
	tag_block m_weapon_classes;                      /* c_animation2_weapon_class_definition */
	tag_block m_import_info;                         /* tag_import_info */
	tag_block m_suspensions;                         /* c_animation2_suspension_definition */
};

/* ---------- macros */

#define animation2_graph_definition_get(index) ((c_animation2_graph_definition *)tag_get(ANIMATION2_GRAPH_DEFINITION_TAG, index))

#endif // __ANIMATION_GRAPH_DEFINITIONS_H__
