/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "scenario/scenario_load_parameters.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <ctype.h>
#include <string.h>

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\scenario\\scenario_load_parameters.cpp"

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
	match_assert(THIS_FILE, 56, scenario_path);
	match_assert(THIS_FILE, 57, !g_scenario_load_in_progress);

	csstrnzcpy(g_scenario_path, scenario_path, sizeof(g_scenario_path));
	g_scenario_load_in_progress = true;
}

void scenario_load_parameters_end(void)
{
	match_assert(THIS_FILE, 68, g_scenario_load_in_progress);

	g_scenario_load_in_progress = false;
}

s_scenario_load_parameters *scenario_load_parameters_find(long tag_index, tag_block const *parameters_block)
{
	s_scenario_load_parameters *result = NULL;

	match_assert(THIS_FILE, 80, parameters_block);

	if (g_scenario_load_in_progress)
	{
		for (long parameters_index = 0; parameters_index < parameters_block->count; parameters_index++)
		{
			s_scenario_load_parameters *parameters = TAG_BLOCK_GET_ELEMENT(parameters_block, parameters_index, s_scenario_load_parameters);

			if (parameters->scenario.name_length > 0 && strncmp(parameters->scenario.name, g_scenario_path, sizeof(g_scenario_path)) == 0)
			{
				if (result)
				{
					error(_error_silent, "### ERROR: tag %s has more than one parameters block for scenario %s!", tag_get_name(tag_index), g_scenario_path);
					break;
				}

				result = parameters;
			}
		}
	}

	return result;
}

bool scenario_load_parameters_next_command(tag_data const *parameters_text, long *string_offset, long command_buffer_length, char *command_buffer, long argument_buffer_length, char *argument_buffer)
{
	bool result = false;

	match_assert(THIS_FILE, 121, parameters_text);
	match_assert(THIS_FILE, 122, string_offset);
	match_assert(THIS_FILE, 123, command_buffer_length>0);
	match_assert(THIS_FILE, 124, command_buffer);
	match_assert(THIS_FILE, 125, argument_buffer_length>0);
	match_assert(THIS_FILE, 126, argument_buffer);

	if (parameters_text->size - *string_offset > 1)
	{
		char const *string;
		char const *start;
		long length;

		match_assert(THIS_FILE, 132, parameters_text->address);

		string = (char const *)parameters_text->address + *string_offset;

		while (*string && isspace(*string))
		{
			string++;
		}

		start = string;
		length = 0;
		while (*string && !isspace(*string))
		{
			string++;
			length++;
		}
		length = MIN(length, command_buffer_length - 1);
		strncpy(command_buffer, start, length);
		command_buffer[length] = '\0';

		while (*string && *string != '\r' && *string != '\n' && isspace(*string))
		{
			string++;
		}

		start = string;
		length = 0;
		while (*string && *string != '\r' && *string != '\n')
		{
			string++;
			length++;
		}
		length = MIN(length, argument_buffer_length - 1);
		strncpy(argument_buffer, start, length);
		argument_buffer[length] = '\0';

		while (length > 0 && isspace(argument_buffer[length - 1]))
		{
			length--;
			argument_buffer[length] = '\0';
		}

		*string_offset = string - (char const *)parameters_text->address;
		result = *command_buffer != '\0';
	}

	return result;
}

#endif // TAG_BUILD
