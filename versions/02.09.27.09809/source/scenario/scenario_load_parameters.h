#ifndef __SCENARIO_LOAD_PARAMETERS_H__
#define __SCENARIO_LOAD_PARAMETERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- types */

/* What a tag does with itself when one scenario is loaded: a command with its argument in every line. */
struct s_scenario_load_parameters
{
	tag_reference scenario;
	tag_data parameters;                          /* char[] */
	long unused[8];
};

/* ---------- prototypes */

void scenario_load_parameters_begin(char const *scenario_path);
void scenario_load_parameters_end(void);
s_scenario_load_parameters *scenario_load_parameters_find(long tag_index, tag_block const *parameters_block);
bool scenario_load_parameters_next_command(tag_data const *parameters_text, long *string_offset, long command_buffer_length, char *command_buffer, long argument_buffer_length, char *argument_buffer);

/* ---------- globals */

extern tag_block_definition global_scenario_load_parameters_block;

#endif // TAG_BUILD

#endif // __SCENARIO_LOAD_PARAMETERS_H__
