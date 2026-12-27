#ifndef __HS_SCENARIO_DEFINITIONS_H__
#define __HS_SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_hs_scripts_per_scenario = 512,
	k_maximum_hs_globals_per_scenario = 128,
	k_maximum_hs_references_per_scenario = 256,
	k_maximum_hs_source_files_per_scenario = 8,
	k_maximum_hs_source_data_per_file = 0x40000,
	MAXIMUM_HS_STRING_DATA_PER_SCENARIO = 0x40000,
	k_maximum_hs_syntax_nodes_per_scenario = 0x7C00,
	k_maximum_hs_syntax_nodes_free_space = 512
};

/* ---------- types */

struct hs_script
{
	char name[32];
	short script_type;
	short return_type;
	long root_expression_index;
	long unused[13];
};

struct hs_tag_reference
{
	long runtime_instance_index;
	long runtime_timestamp;
	long unused[4];
	tag_reference reference;
};

struct hs_source_file
{
	char name[32];
	tag_data source;
};

#ifdef TAG_BUILD
/* ---------- forward declarations */

struct file_reference;

/* ---------- prototypes */

bool hs_initialize_source_file(hs_source_file *source_file, file_reference *file);
bool hs_rebuild_source_file(hs_source_file *source_file, file_reference const *directory);

/* ---------- globals */

extern enum_definition hs_script_types_enum;
extern enum_definition hs_types_enum;
extern tag_block_definition hs_scripts_block;
extern tag_block_definition hs_globals_block;
extern tag_block_definition hs_references_block;
extern tag_block_definition hs_source_files_block;
extern tag_data_definition hs_old_syntax_data_definition;
extern tag_data_definition hs_string_data_definition;
#endif

#endif // __HS_SCENARIO_DEFINITIONS_H__
