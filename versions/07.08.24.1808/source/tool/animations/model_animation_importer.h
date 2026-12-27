#ifndef __MODEL_ANIMATION_IMPORTER_H__
#define __MODEL_ANIMATION_IMPORTER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_definitions.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "tag_files/files.h"
#include "tool/animations/model_animation_container.h"

/* ---------- constants */

enum e_model_animation_import_flags
{
	_import_animations_verbose_bit = 0,
	_import_animations_uncompressed_bit,
	_import_animations_reset_compression_bit,
	_import_animations_world_relative_bit,
	_import_animations_first_person_bit,
	_import_animations_object_space_bit,
	k_model_animation_import_flag_count
};

enum e_import_message_type
{
	_import_message_comment = 0,
	_import_message_warning,
	_import_message_error,
	k_import_message_type_count
};

enum
{
	k_maximum_import_report_size = 0x20000
};

/* ---------- types */

class c_animation_graph_tokens;
class intermediate_animation;
class intermediate_animation_actor;
struct intermediate_node;

struct s_import_node_lists
{
	bool model_enabled;
	array_template<intermediate_node> model_nodes;
	array_template<long> model_node_remap;
	unsigned long model_checksum;
	bool hands_enabled;
	array_template<intermediate_node> hands_nodes;
	array_template<long> hands_node_remap;
	unsigned long hands_checksum;
	array_template<intermediate_node> export_nodes;
	array_template<intermediate_node> import_nodes;
};

class c_model_animation_importer
{
public:
	c_model_animation_importer();
	~c_model_animation_importer();

	bool import(wchar_t const *import_path, char const *character_path, char const *weapon_path, unsigned long flags);
	bool import_animation(s_file_reference *file, char animation_type, short frame_info_type, word flags);

	unsigned long get_flags() const
	{
		return m_flags;
	}

	array_template<byte> const *get_report() const
	{
		return &m_last_report;
	}

private:
	void append_report(char const *prefix, char const *format, char **arguments);
	void print(long message_type, char const *format, ...);
	void print_results();
	bool prepare_graph(c_model_animation_graph *graph);
	bool should_skip_file(s_file_reference const *file);
	bool can_import_file(s_file_reference const *file);
	bool load_intermediate_animation(s_file_reference *reference, intermediate_animation **pp_intermediate, long flags);
	c_model_animation const *find_old_animation(c_model_animation const *animation);
	void restore_old_animation_settings(c_model_animation *animation);
	bool add_animation_entry(tag_block *block, string_id name, long animation_index);
	bool add_suspension(tag_block *block, string_id name, long animation_index);
	bool add_object_overlay(tag_block *block, string_id name, long animation_index);
	bool finish_animations();
	void restore_old_graph_data();
	bool add_to_weapon_type(c_model_animation_graph *graph, c_weapon_type *weapon_type, c_animation_graph_tokens *token_string, long animation_index, unsigned long token_index);
	bool add_to_modes(c_model_animation_graph *animation_graph, char const *animation_name, c_animation_graph_tokens *token_string, long animation_index, long animation_type);
	bool add_animation_to_graph(c_model_animation_graph *graph, char const *animation_name, long animation_index, long animation_type);
	bool process_rename_file();
	bool populate_graph();
	bool open_graphs(char const *character_path, char const *weapon_path, unsigned long flags);
	void build_pill_offsets(c_model_animation_graph const *graph, intermediate_animation_actor const *actor, c_model_animation *animation);
	bool close_graphs();
	intermediate_node const *get_model_node(long node_index);
	bool build_static_data(unsigned long const *animated_translation_flags, unsigned long const *animated_rotation_flags, unsigned long const *animated_scale_flags, unsigned long *static_translation_flags, unsigned long *static_rotation_flags, unsigned long *static_scale_flags, array_template<byte> *static_data, long node_count, intermediate_animation_actor const *actor);
	bool match_nodes(c_model_animation_graph *new_graph, string_id animation_name, intermediate_animation_actor *intermediate_actor, unsigned long *node_flags, long bit_count);

	wchar_t m_tag_directory[256];
	wchar_t m_tag_name[256];
	unsigned long m_flags;
	s_file_reference m_directory;
	char m_report[k_maximum_import_report_size];
	long m_message_counts[k_import_message_type_count];
	c_model_animation_container m_old_graph;
	c_model_animation_container m_new_graph;
	s_import_node_lists m_nodes;

	/* the root of the weapon in the graph, behind the nodes of the hands */
	long m_weapon_root_node_index;
	long unknown_2038C;
	array_template<byte> m_last_report;
};

/* ---------- prototypes/MODEL_ANIMATION_IMPORTER.CPP */

void model_animation_reset_compression(wchar_t **arguments);
void import_model_animations(wchar_t **arguments);
void import_model_animations_uncompressed(wchar_t **arguments);
void import_model_animations_verbose(wchar_t **arguments);
void import_model_animations_reset(wchar_t **arguments);
void import_first_person_model_animations(wchar_t **arguments);
void import_first_person_model_animations_uncompressed(wchar_t **arguments);
void import_first_person_model_animations_verbose(wchar_t **arguments);
void import_first_person_model_animations_reset(wchar_t **arguments);

#endif // __MODEL_ANIMATION_IMPORTER_H__
