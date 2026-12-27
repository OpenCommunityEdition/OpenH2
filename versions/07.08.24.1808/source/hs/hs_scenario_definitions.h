#ifndef __HS_SCENARIO_DEFINITIONS_H__
#define __HS_SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_hs_scripts_per_scenario = 1024,
	k_maximum_hs_syntax_nodes_per_scenario = 0x9000,
	k_maximum_hs_syntax_nodes_free_space = 512,
	k_maximum_hs_unit_seats = 32,
	k_maximum_hs_unit_seat_mappings = 65536
};

/* ---------- macros */

#define scenario_get_hs_script(scenario, script_index) TAG_BLOCK_GET_ELEMENT(&(scenario)->hs_scripts, script_index, hs_script)

/* ---------- types */

struct hs_script
{
	char name[32];
	short script_type;
	short return_type;
	long root_expression_index;
};

struct hs_tag_reference
{
	tag_reference reference;
};

struct hs_source_file
{
	char name[32];
	tag_data source;
};

struct s_hs_unit_seat_mapping
{
	long unit_definition_index;
	c_static_flags<k_maximum_hs_unit_seats> unit_seats;
};

#endif // __HS_SCENARIO_DEFINITIONS_H__
