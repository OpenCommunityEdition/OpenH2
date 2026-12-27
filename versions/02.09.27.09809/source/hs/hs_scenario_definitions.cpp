/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs.h"
#include "hs/hs_scenario_definitions.h"
#include "memory/data.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_hs_globals_per_scenario = 256,
	k_maximum_hs_references_per_scenario = 512,
	k_maximum_hs_source_files_per_scenario = 8,
	k_maximum_hs_source_data_per_file = 256 * 1024,
	MAXIMUM_HS_STRING_DATA_PER_SCENARIO = 600 * 1024
};

#define SIZEOF_HS_SYNTAX_DATA (sizeof(s_data_array) + k_maximum_hs_syntax_nodes_per_scenario * sizeof(hs_syntax_node))

/* ---------- globals */

enum_definition hs_script_types_enum =
{
	NUMBER_OF_HS_SCRIPT_TYPES,
	hs_script_type_names
};

enum_definition hs_types_enum =
{
	NUMBER_OF_HS_NODE_TYPES,
	hs_type_names
};

GLOBAL_TAG_BLOCK(hs_scripts_block, k_maximum_hs_scripts_per_scenario, sizeof(struct hs_script), NULL, NULL, NULL)
{
	{ _field_string, "name^*" },
	{ _field_enum, "script type*", &hs_script_types_enum },
	{ _field_enum, "return type*", &hs_types_enum },
	{ _field_long_integer, "root expression index*" },
	FIELD_USELESS_PAD(13 * sizeof(long)),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(hs_globals_block, k_maximum_hs_globals_per_scenario, sizeof(struct hs_global_internal), NULL, NULL, NULL)
{
	{ _field_string, "name*" },
	{ _field_enum, "type*", &hs_types_enum },
	FIELD_PAD(sizeof(word)),
	FIELD_USELESS_PAD(sizeof(long)),
	{ _field_long_integer, "initialization expression index*" },
	FIELD_USELESS_PAD(12 * sizeof(long)),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(hs_tag_reference_definition, NONE);

GLOBAL_TAG_BLOCK(hs_references_block, k_maximum_hs_references_per_scenario, sizeof(struct hs_tag_reference), NULL, NULL, NULL)
{
	FIELD_USELESS_PAD(6 * sizeof(long)),
	{ _field_tag_reference, "reference*^", &hs_tag_reference_definition },
	FIELD_TERMINATOR
};

TAG_DATA_DEFINITION(hs_source_data_definition, FLAG(_tag_data_is_text_bit), 0, k_maximum_hs_source_data_per_file, NULL, NULL);

GLOBAL_TAG_BLOCK(hs_source_files_block, k_maximum_hs_source_files_per_scenario, sizeof(struct hs_source_file), NULL, NULL, NULL)
{
	{ _field_string, "name*" },
	{ _field_data, "source*", &hs_source_data_definition },
	FIELD_TERMINATOR
};

static byte_swap_code data_array_header_byte_swap_codes[] =
{
	_begin_bs_array, 1,
		32,
		_2byte,
		_2byte,
		_1byte,
		3,
		_4byte,
		_2byte,
		_2byte,
		_2byte,
		_2byte,
		_4byte,
	_end_bs_array
};

static byte_swap_definition data_array_header_byte_swap_definition =
{
	"data_array_header",
	sizeof(s_data_array),
	data_array_header_byte_swap_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	false
};

static byte_swap_code syntax_node_byte_swap_codes[] =
{
	_begin_bs_array, 1,
		_2byte,
		_2byte,
		_2byte,
		_2byte,
		_4byte,
		_4byte,
		_4byte,
	_end_bs_array
};

static byte_swap_definition syntax_node_byte_swap_definition =
{
	"syntax_node",
	sizeof(hs_syntax_node),
	syntax_node_byte_swap_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	false
};

tag_data_definition hs_syntax_data_definition =
{
	"hs_syntax_data_definition",
	0,
	0,
	SIZEOF_HS_SYNTAX_DATA,
	"SIZEOF_HS_SYNTAX_DATA"
};

TAG_DATA_DEFINITION(hs_string_data_definition, 0, 0, MAXIMUM_HS_STRING_DATA_PER_SCENARIO, NULL, NULL);

GLOBAL_TAG_BLOCK(hs_unit_seat_block, k_maximum_hs_unit_seat_mappings, sizeof(s_hs_unit_seat_mapping), NULL, NULL, NULL)
{
	{ _field_long_integer, "" },
	{ _field_long_integer, "" },
	FIELD_TERMINATOR
};
