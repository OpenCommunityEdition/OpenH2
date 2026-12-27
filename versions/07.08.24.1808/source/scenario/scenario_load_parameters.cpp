/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "scenario/scenario_load_parameters.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <ctype.h>
#include <string.h>

#include "architect/h2alang/h2alang.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "..\\scenario\\scenario_load_parameters.cpp"

enum
{
	k_scenario_load_maximum_parameter_blocks = 32,
	k_scenario_path_length = 256
};

/* ---------- globals */

static tag_reference_definition global_scenario_load_parameters_scenario_reference = { 2, SCENARIO_GROUP_TAG };

static TAG_DATA_DEFINITION(parameters_text_definition, 6, 0, UNSIGNED_SHORT_MAX, NULL, NULL);

GLOBAL_TAG_BLOCK_NAMED(global_scenario_load_parameters_block, "scenario load parameters", k_scenario_load_maximum_parameter_blocks, sizeof(struct s_scenario_load_parameters), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("SCENARIO LOAD PARAMETERS",
		"strip-variant <variant-name>\n"
		"strips a given variant out of the model tag\n"
		"strip-dialogue\n"
		"strips all the dialogue for this model i.e. cinematic only"),
	{ _field_tag_reference, "scenario^", &global_scenario_load_parameters_scenario_reference },
	{ _field_data, "parameters", &parameters_text_definition },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

static char g_scenario_path[k_scenario_path_length];
static bool g_scenario_load_in_progress;

/* ---------- code */

void scenario_load_parameters_begin(char const *scenario_path)
{
	match_assert(THIS_FILE, 59, scenario_path);
	match_assert(THIS_FILE, 60, !g_scenario_load_in_progress);

	csstrnzcpy(g_scenario_path, scenario_path, sizeof(g_scenario_path));
	g_scenario_load_in_progress = true;
}

void scenario_load_parameters_end(void)
{
	match_assert(THIS_FILE, 71, g_scenario_load_in_progress);

	g_scenario_load_in_progress = false;
}

s_scenario_load_parameters *scenario_load_parameters_find(long tag_index, tag_block const *parameters_block)
{
	s_scenario_load_parameters *result = NULL;

	match_assert(THIS_FILE, 83, parameters_block);

	if (g_scenario_load_in_progress)
	{
		for (long parameters_index = 0; parameters_index < parameters_block->count; parameters_index++)
		{
			s_scenario_load_parameters *parameters = TAG_BLOCK_GET_ELEMENT(parameters_block, parameters_index, s_scenario_load_parameters);

			if (parameters->scenario.name_length > 0 && strncmp(parameters->scenario.name, g_scenario_path, sizeof(g_scenario_path)) == 0)
			{
				if (!result)
				{
					result = parameters;
				}
				else
				{
					error(_error_silent, c_string_resource(2800).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(g_scenario_path).get_wide());
					break;
				}
			}
		}
	}

	return result;
}

bool scenario_load_parameters_next_command(tag_data const *parameters_text, long *string_offset, long command_buffer_length, char *command_buffer, long argument_buffer_length, char *argument_buffer)
{
	bool result = false;

	match_assert(THIS_FILE, 129, parameters_text);
	match_assert(THIS_FILE, 130, string_offset);
	match_assert(THIS_FILE, 131, command_buffer_length>0);
	match_assert(THIS_FILE, 132, command_buffer);
	match_assert(THIS_FILE, 133, argument_buffer_length>0);
	match_assert(THIS_FILE, 134, argument_buffer);

	if (parameters_text->size - *string_offset > 1)
	{
		match_assert(THIS_FILE, 140, parameters_text->offset_from_base_address!=NONE);

		char const *string = (char const *)tag_data_get_address(parameters_text) + *string_offset;

		while (*string && isspace((byte)*string))
		{
			string++;
		}

		char const *command = string;
		long command_length = 0;

		while (*string && !isspace((byte)*string))
		{
			string++;
			command_length++;
		}
		command_length = MIN(command_length, command_buffer_length - 1);
		strncpy_s(command_buffer, command_buffer_length, command, command_length);
		command_buffer[command_length] = '\0';

		while (*string && *string != '\r' && *string != '\n' && isspace((byte)*string))
		{
			string++;
		}

		char const *argument = string;
		long argument_length = 0;

		while (*string && *string != '\r' && *string != '\n')
		{
			string++;
			argument_length++;
		}
		argument_length = MIN(argument_length, argument_buffer_length - 1);
		strncpy_s(argument_buffer, argument_buffer_length, argument, argument_length);
		argument_buffer[argument_length] = '\0';

		while (argument_length > 0 && isspace((byte)argument_buffer[argument_length - 1]))
		{
			argument_length--;
			argument_buffer[argument_length] = '\0';
		}

		*string_offset = string - (char const *)tag_data_get_address(parameters_text);
		result = *command_buffer != '\0';
	}

	return result;
}

#endif // TAG_BUILD
