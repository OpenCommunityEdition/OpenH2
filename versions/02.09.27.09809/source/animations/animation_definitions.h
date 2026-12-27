#ifndef __ANIMATION_DEFINITIONS_H__
#define __ANIMATION_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_id.h"
#include "animations/codecs/quantized_data_types.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* c_model_animation.internal_flags */
enum e_animation_internal_flags
{
	_animation_world_relative_bit = 1,
#ifdef TAG_BUILD
	_animation_unused_bit, /* only while the unused animations are looked for */
#endif
	_animation_written_to_cache_bit = 4,
	_animation_compression_disabled_bit,
	_animation_old_production_checksum_bit,
	_animation_valid_production_checksum_bit,
#ifdef TAG_BUILD
	k_total_animation_internal_flags
#endif
};

#ifdef TAG_BUILD
/* c_model_animation.production_flags */
enum e_animation_production_flags
{
	_animation_do_not_monitor_changes_bit = 0,
	_animation_verify_sound_events_bit,
	_animation_do_not_inherit_for_player_graphs_bit,
	k_total_animation_production_flags
};

/* c_model_animation.desired_compression_setting and current_compression_setting */
enum e_animation_compression_settings
{
	_animation_compression_best_score = 0,
	_animation_compression_best_compression,
	_animation_compression_best_accuracy,
	_animation_compression_best_fullframe,
	_animation_compression_best_small_keyframe,
	_animation_compression_best_large_keyframe,
	k_total_animation_compression_settings
};

/* the parts of the data of an animation, in the order they are stored */
enum e_animation_data_types
{
	_animation_default_data = 0,
	_animation_compressed_data,
	_animation_static_node_flags_data,
	_animation_animated_node_flags_data,
	_animation_movement_data,
	_animation_pill_offset_data,
	_animation_uncompressed_data,
	k_total_animation_data_types
};

/* c_animation_graph_resources.flags */
enum e_animation_graph_flags
{
	k_prepared_for_cache_bit = 0,
	k_imported_with_codec_compressors_bit = 2,
	k_written_to_cache_bit = 4,
	k_animation_data_reordered_bit,
	k_total_animation_graph_flags
};
#endif

/* s_animation_transition_state.transition_type */
enum e_transition_types
{
	k_transition_none = NONE,
	k_transition_all = 0,
	k_transition_type_a,
	k_transition_type_b,
	k_transition_type_c,
	k_transition_type_d,
	k_total_transition_types
};

enum e_animation_graph_inheritance_flags
{
	k_inherit_root_trans_scale_only = 0,
	k_inherit_for_use_on_player,
#ifdef TAG_BUILD
	k_total_animation_graph_inheritance_flags
#endif
};

#ifdef TAG_BUILD
enum
{
	k_max_animation_data_size = 0x2029700,
	k_max_sound_references_per_graph = 512,
	k_max_effect_references_per_graph = 512,
	k_max_blend_screens_per_block = 64,
	k_max_animations_per_graph = 2048,
	k_max_frame_events = 512,
	k_max_transition_animations = 32,
	k_max_animations_per_block = 256,
	k_max_ik_points = 8,
	k_total_damage_regions = 11,
	k_total_damage_directions = 4,
	k_max_death_and_damage_actions = 8,
	k_max_vehicle_suspensions = 32,
	k_max_weapon_types = 64,
	k_max_weapon_classes = 64,
	k_max_modes_per_graph = 512,
	k_max_object_overlays_per_graph = 32,
	k_max_animation_inheritence_levels = 8
};
#endif

/* ---------- forward declarations */

enum string_id;
struct s_animation_block_info;

#ifdef TAG_BUILD
struct dynamic_array;
struct s_file_reference;
template<typename t_type> struct array_template;
class c_model_animation;
class c_model_animation_graph;
class c_tag_file_cache_writer;
#endif

/* ---------- types */

struct animation_graph_sound_reference
{
	tag_reference sound;
	word flags;
	word pad;
};

struct animation_graph_effect_reference
{
	tag_reference effect;
	word flags;
	word pad;
};

struct animation_graph_node
{
	string_id name;
	short next_sibling_node_index;
	short first_child_node_index;
	short parent_node_index;
	byte model_flags;
	byte flags;
	real_vector3d base_vector;
	real range;
	real z_pos;
};

struct s_frame_event
{
	short event_type;
	short frame_index;
};

struct s_sound_event
{
	short sound_index;
	short frame_index;
	string_id marker_name;
};

struct s_effect_event
{
	short effect_index;
	short frame_index;
};

struct s_animation_transition_state
{
	string_id name;
	char transition_type;
	char pad;
	char index_a;
	char index_b;
};

struct s_animation_transition_destination
{
	string_id full_name;
	string_id mode_name;
	s_animation_transition_state state;
	c_animation_id animation;
};

struct s_animation_transition_source
{
	string_id full_name;
	s_animation_transition_state state;
	tag_block destinations; /* s_animation_transition_destination */
};

struct s_animation_ik_point
{
	string_id marker;
	string_id parent;
};

struct s_animation_damage_direction
{
	tag_block region; /* c_animation_id */
};

struct s_animation_damage_actions
{
	string_id name;
	tag_block direction; /* s_animation_damage_direction */
};

struct s_animation_entry
{
	string_id name;
	c_animation_id animation;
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

struct s_animation_blend_screen
{
	string_id name;
	animation_aiming_screen_bounds bounds;
};

struct s_animation_inheritence
{
	tag_reference inherited_tag_reference;
	tag_block node_remap; /* short */
	tag_block node_remap_flags; /* unsigned long */
	real z_scale;
	unsigned long inheritance_flags;
};

struct s_object_overlay
{
	string_id name;
	c_animation_id animation;
	short pad;
	short mode;
	string_id object_function_reference;
	long unused;
};

struct s_weapon_class_listing
{
	string_id weapon_name;
	string_id weapon_class;
};

struct s_additional_node_data
{
	string_id name;
	real_orientation default_orientation;
	real_point3d min_corner;
	real_point3d max_corner;
};

/* c_model_animation.object_space_nodes */
struct s_object_space_node_data
{
	short node_index;
	word component_flags;
	c_quantized_orientation orientation;
};

#ifdef TAG_BUILD
typedef void (*for_each_animation_id_proc)(c_model_animation_graph *graph, c_model_animation *animation, c_animation_id *animation_id, long data);
#endif

/* ---------- classes */

class object_overlay_iterator
{
public:
	object_overlay_iterator()
	{
		clear();
	}

	void clear()
	{
		animation_id.clear();
		object_function_reference = (string_id)0;
		mode = NONE;
		subgraph = NONE;
		index = NONE;
	}

	c_animation_id animation_id;
	string_id object_function_reference;
	short mode;
	short subgraph;
	short index;
};

class suspension_animation_iterator
{
public:
	suspension_animation_iterator()
	{
		clear();
	}

	void clear();

	string_id marker_name;
	string_id region_name;
	real offset;
	real extension_distance;
	real compression_distance;
	real destroyed_offset;
	real destroyed_extension_distance;
	real destroyed_compression_distance;
	long suspension_index;
	c_animation_id animation_id;
	short subgraph;
	short index;
};

class ik_point_iterator
{
public:
	enum e_weapon_iterator_search_pass
	{
		_source_mode_and_weapon = 0,
		_source_mode_universal_weapon,
		_universal_mode_source_weapon,
		_universal_mode_universal_weapon,
		k_total_weapon_search_passes
	};

	enum e_mode_iterator_search_pass
	{
		_source_mode = 0,
		_universal_mode,
		k_total_mode_search_passes
	};

	ik_point_iterator()
	{
		clear();
	}

	void clear();

	string_id marker_name;
	string_id attach_to_marker_name;
	short index;
	short pass;
	string_id mode_name;
	string_id weapon_class_name;
};

class c_model_animation
{
public:
	string_id get_string_id() const;
	char const *get_name() const;
	long get_total_keyframe_events() const;
	s_frame_event const *get_keyframe_event(long index) const;
	long get_total_sound_events() const;
	s_sound_event const *get_sound_event(long index) const;
	long get_total_effect_events() const;
	s_effect_event const *get_effect_event(long index) const;
	short find_first_key_of_type(long type) const;
	short find_next_key_of_type(long type, long previous_frame) const;
	short find_first_sound_event(long *sound_reference_index) const;
	short get_primary_key_frame_index() const;
	short get_secondary_key_frame_index() const;
	short get_left_foot_frame_index() const;
	short get_right_foot_frame_index() const;
	short get_sound_frame_index() const;
	short get_loop_frame_index() const;
	short get_frame_count() const;
	real get_max_frame_time() const;
	real get_frame_time_from_fractional_time(real fractional_time) const;
	short get_animation_type() const;
	short get_frame_info_type() const;
	short get_node_count() const;
	unsigned long get_node_checksum() const;
	short get_sound_reference_index() const;
	bool same_variation_family(c_model_animation const *animation) const;
	bool animation_is_world_relative() const;
	char get_static_node_flags_data_size() const;
	char get_animated_node_flags_data_size() const;
	short get_movement_data_size() const;
	short get_pill_offset_data_size() const;
	short get_default_data_size() const;
	long get_uncompressed_data_size() const;
	long get_compressed_data_size() const;
	bool member_of_variation_family() const;
	void get_local_animation_data(c_animation_data *animation_data) const;

	bool contains_compressed_data() const
	{
		return data_sizes.contains_compressed_data();
	}

	bool contains_movement_data() const
	{
		return data_sizes.contains_movement_data();
	}

#ifdef TAG_BUILD
	bool contains_default_data() const
	{
		return data_sizes.contains_default_data();
	}

	bool contains_static_node_flags_data() const
	{
		return data_sizes.contains_static_node_flags_data();
	}

	bool contains_uncompressed_data() const
	{
		return data_sizes.contains_uncompressed_data();
	}

	bool clear();
	bool insert_animation_data(dynamic_array const *data, char data_type);
	bool remove_animation_data(char data_type);
	bool set_animated_node_flags(unsigned long const *rotation_flags, unsigned long const *translation_flags, unsigned long const *scale_flags, long size_in_longs);
	bool set_static_node_flags(unsigned long const *rotation_flags, unsigned long const *translation_flags, unsigned long const *scale_flags, long size_in_longs);
	bool set_movement_data(dynamic_array const *data);
	bool set_pill_offset_data(dynamic_array const *data);
	bool set_default_data(dynamic_array const *data);
	bool set_uncompressed_data(dynamic_array const *data);
	bool set_compressed_data(dynamic_array const *data);
	bool remove_compressed_data();
	bool remove_uncompressed_data();
	bool remove_default_data();
	bool remove_movement_data();
	bool remove_pill_offset_data();
	bool remove_animated_node_flags();
	bool remove_static_node_flags();
	void choose_desired_compression_setting();
	bool validate_old_uncompressed_data() const;
	bool validate_old_default_data() const;
	bool convert_old_uncompressed_data();
	bool convert_old_default_data();
#endif

	string_id name;
	unsigned long node_list_checksum;
	unsigned long production_checksum;
	unsigned long import_checksum;
	char animation_type;
	char frame_info_type;
	char blend_screen_index;
	byte node_count;
	short frame_count;
	byte internal_flags;
	byte production_flags;
	word playback_flags;
	char desired_compression_setting;
	char current_compression_setting;
	real weight;
	long parent_graph_index;
	long parent_graph_block_index;
	long parent_graph_block_offset;
	short parent_graph_starting_index;
	short private_loop_frame_index;
	short runtime_parent_animation_index;
	short next_animation_index;
	tag_data animation_tag_data;
	c_animation_data_sizes data_sizes;
	tag_block frame_events; /* s_frame_event */
	tag_block sound_events; /* s_sound_event */
	tag_block effect_events; /* s_effect_event */
	tag_block object_space_nodes;
};

class c_weapon_type
{
public:
	c_animation_id find_action(string_id name) const;
	c_animation_id find_overlay(string_id name) const;
	c_animation_id find_damage_animation(string_id name, long direction_index, long region_index) const;
	c_animation_id find_transition(string_id src_action, char src_index_a, char src_index_b, string_id dest_mode, string_id dest_action, char dest_index_a, char dest_index_b, char transition_type) const;

#ifdef TAG_BUILD
	void sort();
#endif

	string_id name;
	tag_block actions; /* s_animation_entry */
	tag_block overlays; /* s_animation_entry */
	tag_block damage_animations; /* s_animation_damage_actions */
	tag_block transitions; /* s_animation_transition_source */
	tag_block high_precache_list; /* long, an index into animation_cache_blocks */
	tag_block low_precache_list;
};

class c_weapon_class
{
public:
	c_weapon_type const *find_type(string_id type_name) const;

	string_id name;
	tag_block types; /* c_weapon_type */
	tag_block ik_points; /* s_animation_ik_point */
};

class c_animation_mode
{
public:
	c_weapon_class const *find_class(string_id class_name) const;

	string_id name;
	tag_block weapon_class; /* c_weapon_class */
	tag_block ik_points; /* s_animation_ik_point */
};

class c_vehicle_suspension
{
public:
	string_id name;
	c_animation_id animation;
	string_id marker_name;
	real offset;
	real extension_distance;
	real compression_distance;
	string_id region_name;
	real destroyed_offset;
	real destroyed_extension_distance;
	real destroyed_compression_distance;
};

class c_animation_graph_resources
{
public:
	tag_reference parent_tag_reference;
	byte inheritance_flags;
	byte flags;
	short compression_codec_version;
	tag_block node_list; /* animation_graph_node */
	tag_block sound_references; /* animation_graph_sound_reference */
	tag_block effect_references; /* animation_graph_effect_reference */
	tag_block blend_screens; /* s_animation_blend_screen */
	tag_block animations; /* c_model_animation */
};

class c_model_animation_graph_contents
{
public:
#ifdef TAG_BUILD
	void sort();
#endif

	tag_block modes; /* c_animation_mode */
	tag_block suspensions; /* c_vehicle_suspension */
	tag_block object_overlays; /* s_object_overlay */
};

class c_model_animation_runtime_data
{
public:
	tag_block inheritence_block; /* s_animation_inheritence */
	tag_block weapon_block; /* s_weapon_class_listing */
	c_static_flags<k_max_nodes_per_animation> left_arm_bit_vector;
	c_static_flags<k_max_nodes_per_animation> right_arm_bit_vector;
};

class c_model_animation_graph
{
public:
	static c_model_animation_graph const *get(long index);
	static c_model_animation_graph *get_writable(long index);

#ifdef TAG_BUILD
	static long create(char const *name);
	static long load(char const *name, unsigned long flags);

	/* tag procedures */
	bool postprocess(long graph_index, bool for_editing);
	bool prepare_to_save(long graph_index);
	bool prepare_for_cache(long graph_index, bool compress);
	bool write_to_cache(long graph_index, c_tag_file_cache_writer *tag_file_cache_writer);

	/* editing */
	void reset();
	void sort_contents();
	void build_variation_links();
	void sort_animations(short *output_list, unsigned long buffer_size);
	void remove_animation(s_file_reference *file, long animation_index);
	void for_each_animation_id(for_each_animation_id_proc callback, long data);
	void cull_unused_animations(s_file_reference *file, array_template<string_id> *seat_array, array_template<string_id> *class_array, array_template<string_id> *weapon_array);
	void cull_graph_and_parents(long graph_index, s_file_reference *file, array_template<string_id> *seat_array, array_template<string_id> *class_array, array_template<string_id> *weapon_array);
	void rebuild_inheritance(long graph_index);
	void choose_desired_compression_settings();
	bool convert_old_animation_data_order(long graph_index);
	bool recompress_animations(long graph_index, bool force, bool compress);
	void build_animation_starting_points();
#endif


	void get_xaxis_offsets(c_animation_id animation_id, real *key_frame_offset_reference, real *last_frame_offset_reference) const;
	c_model_animation const *get_local_animation(long index) const;
	c_model_animation *get_local_writable_animation(long index);
	c_model_animation const *get_animation(c_animation_id animation_id) const;
	c_model_animation const *get_animation_interface(c_animation_id animation_id) const;
	animation_aiming_screen_bounds const *get_local_blend_screen_bounds(long index) const;
	animation_aiming_screen_bounds const *get_blend_screen_bounds(c_animation_id animation_id) const;
	c_model_animation_graph const *get_parent_graph() const;
	animation_graph_node *get_node(long index) const;
	c_model_animation_graph const *get_inherited_graph(long index) const;
#ifdef TAG_BUILD
	bool inherited_graph_is_orphan() const;
#endif
	s_animation_inheritence const *get_node_remap_data_for_animation(long graph_index, c_animation_id animation_id) const;
	short get_node_count() const;
	short get_animation_count() const;
	c_animation_mode const *find_mode(string_id name) const;
	c_vehicle_suspension const *find_suspension(string_id name) const;
	s_object_overlay const *find_object_overlay(string_id name) const;
	c_weapon_class const *find_weapon_class(string_id mode_name, string_id class_name) const;
	c_weapon_type const *find_weapon_type(string_id mode_name, string_id class_name, string_id type_name) const;
	string_id find_weapon_class_name(string_id weapon_name) const;
	c_animation_id find_state_animation_in_mode(string_id mode_name, string_id state_name, string_id *weapon_class_name, string_id *weapon_type_name) const;
	c_animation_id find_action(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id action_name, string_id *actual_mode_name, string_id *actual_weapon_class_name, string_id *actual_weapon_type_name) const;
	c_animation_id find_overlay(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id overlay_name, string_id *actual_mode_name, string_id *actual_weapon_class_name, string_id *actual_weapon_type_name) const;
	c_animation_id find_damage_animation(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id damage_name, long direction, long region, string_id *actual_mode_name, string_id *actual_weapon_class_name, string_id *actual_weapon_type_name) const;
	c_animation_id find_transition(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id action_name, char src_index_a, char src_index_b, string_id dest_mode, string_id dest_action, char dest_index_a, char dest_index_b, char transition_type) const;
	bool find_next_object_overlay(object_overlay_iterator *iterator) const;
	bool find_next_vehicle_suspension(suspension_animation_iterator *iterator) const;
	bool find_next_mode_ik_point(ik_point_iterator *iterator) const;
	bool find_next_weapon_ik_point(ik_point_iterator *iterator) const;
	c_animation_id find_animation(string_id name) const;
	void node_matrices_from_orientations(real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_point3d const *origin, real_vector3d const *forward, real_vector3d const *up) const;
	void node_matrices_from_orientations(real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_matrix4x3 const *root_matrix) const;
	void node_matrices_from_orientations_with_reparenting(real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_matrix4x3 const *root_matrix, short child_node_index, short alternate_parent_node_index) const;
	long find_node(string_id name) const;
	long find_node_with_flags(unsigned long flags) const;
	bool build_model_mapping_table(long model_index, long *model_node_count, long *model_node_indices_to_animation_node_indices) const;
	animation_graph_sound_reference const *get_sound_reference(long index) const;
	animation_graph_effect_reference const *get_effect_reference(long index) const;
	bool animation_is_part_of_a_variation_chain(c_animation_id animation_id) const;
	c_animation_id find_top_of_variation_chain(c_animation_id animation_id) const;
	c_animation_id choose_random_permutation(c_animation_id animation_id, bool randomness_affects_game_state) const;
	long count_max_chain_length_below_node(long node_index) const;
	long count_chain_length_above_node(long node_index) const;
	void build_left_arm_node_flags();
	s_additional_node_data const *get_additional_node_data(long node_index) const;
	void get_graph_and_animation(c_animation_id animation_id, c_model_animation_graph const **graph, c_model_animation const **animation) const;
	bool get_animation_starting_point(c_animation_id animation_id, real_orientation *orientation) const;
	void precache_animation(c_animation_id animation_id) const;
	void precache_all_animations() const;
	void get_animation_data(c_animation_id animation_id, c_animation_data *animation_data) const;
	void precache_animations_in_precache_lists(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, bool high_priority, bool low_priority) const;

	c_animation_graph_resources resources;
	c_model_animation_graph_contents contents;
	c_model_animation_runtime_data runtime_data;
	tag_data last_import_results;
	tag_block additional_node_data; /* s_additional_node_data */
	tag_block animation_cache_blocks; /* s_animation_block_info */
	tag_block animation_starting_points; /* c_quantized_orientation */

private:
#ifdef TAG_BUILD
	bool validate_variation_links(long graph_index);
	void normalize_variation_weights();
	bool build_node_remap(long graph_index, long parent_graph_index, s_animation_inheritence *inheritence_data, c_model_animation_graph const *parent_graph) const;
	void build_inheritance_list(long graph_index);
	void build_weapon_list();
	void inherit_contents();
	void remove_animations_not_used_on_player();
	void remove_data_not_used_at_runtime();
	long find_blend_screen(animation_aiming_screen_bounds const *bounds) const;
	void remove_unused_blend_screens();
	void validate_blend_screens(long graph_index);
	void report_unverified_sounds(long graph_index);
	bool animation_block_written_to_cache(long subblock_index) const;
	void clear_precache_lists();
	void build_precache_lists();
	void build_precache_lists_for_weapon_type(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, c_weapon_type *weapon_type) const;
	void add_animation_and_variations_to_precache_list(tag_block *precache_list, c_animation_id animation_id) const;
	void add_animation_to_precache_list(tag_block *precache_list, c_animation_id animation_id) const;
	s_animation_block_info *new_animation_cache_block(long graph_index, array_template<byte> const *animation_cache);
	void add_animation_to_cache(long graph_index, c_animation_id animation_id, array_template<byte> *animation_cache);
	void build_animation_cache(long graph_index, array_template<byte> *animation_cache);
	void release_animation_data_written_to_cache();
#endif

	void build_runtime_arm_node_bit_vectors();
	byte const *get_animation_data_address(c_animation_id animation_id) const;
	byte const *get_animation_data_address_from_local_animation(long local_index) const;
	byte const *get_animation_data_address(string_id animation_name, long subblock_index) const;
	void precache_animation_data_from_local_animation(long local_index) const;
	void precache_animation_data(long subblock_index, bool important) const;
	void update_parent_graph_index(long graph_index);
	bool test_inheritance_list() const;
	void precache_all_local_animations() const;
	void internal_precache_animations_for_weapon_type(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, bool high_priority, bool low_priority) const;
	void internal_precache_local_animations(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, bool high_priority, bool low_priority) const;
};

/* ---------- prototypes */

void *find_named_block_entry_with_size(tag_block const *block, string_id label, long size);
void animation_graph_flag_deterministic_nodes(long animation_graph_index, c_static_flags<k_max_nodes_per_animation> *flags);
bool animation_graph_verify_cached_data(long animation_graph_index);
void precache_animation_by_name(long animation_graph_index, string_id animation_name);

#ifdef TAG_BUILD
long find_next_named_block_entry_index(tag_block const *block, string_id label, long previous_index);
long find_named_block_entry_index(tag_block const *block, string_id label);
string_id *find_or_add_named_block_entry(tag_block *block, string_id label);
bool add_transition_destination(tag_block *block, string_id label, s_animation_transition_destination const *destination);
bool set_animation_id_in_block(tag_block const *block, long index, short subgraph, short animation_index);
bool set_animation_entry_in_block(tag_block const *block, long index, string_id name, short subgraph, short animation_index);
#endif

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_group model_animation_graph_group;
extern tag_reference_definition global_animation_graph_reference;
#endif

extern string_id damage_type_string_id_list[NUMBER_OF_ANIMATION_DAMAGE_TYPES];

#endif // __ANIMATION_DEFINITIONS_H__
