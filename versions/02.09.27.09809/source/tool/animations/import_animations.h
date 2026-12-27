#ifndef __IMPORT_ANIMATIONS_H__
#define __IMPORT_ANIMATIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

class error_report_state;
class intermediate_animation;
struct animation_graph;
struct s_file_reference;
struct intermediate_node;

struct original_animation
{
	c_old_string_id name;
	bool imported;
};

struct import_animation_globals_s
{
	error_report_state *errors;
	char const *error;
	char *animation_graph_name;
	long flags;
	animation_graph *animation_graph;
	long animation_graph_index;
	struct animation_graph *old_animation_graph;
	long old_animation_graph_index;
	short original_animation_count;
	original_animation *original_animations;

	bool ignore_node_checksums;
	array_template<intermediate_node> model_nodes;
	array_template<long> model_node_remap;
	unsigned long model_nodes_list_checksum;

	bool first_person;
	array_template<intermediate_node> first_person_hands_nodes;
	array_template<long> first_person_hands_node_remap;
	unsigned long first_person_hands_nodes_list_checksum;

	array_template<intermediate_node> export_model_nodes;
	array_template<intermediate_node> import_model_nodes;
};

/* ---------- prototypes/IMPORT_ANIMATIONS.CPP */

void target_animations(char **arguments);
void export_animations(char **arguments);
void import_animations(char **arguments);
void import_animations_uncompressed(char **arguments);
void import_animations_internal(char *source_name, long flags);
void import_animations_export(intermediate_animation *animation, s_file_reference *file);
bool import_animation_find_model_nodes(s_file_reference *directory, array_template<intermediate_node> *nodes, unsigned long *checksum);

/* ---------- globals */

extern import_animation_globals_s *import_animation_globals;

#endif // __IMPORT_ANIMATIONS_H__
