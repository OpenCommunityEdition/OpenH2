/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs.h"
#include "hs/hs_remote.h"
#include "networking/tools/remote_command.h"
#include "networking/tools/xbox_connection_manager.h"

#ifndef _XBOX

/* ---------- constants */

enum
{
	MAXIMUM_REMOTE_COMMAND_LENGTH = 768,
	MAXIMUM_REMOTE_FIELD_LENGTH = 512
};

/* ---------- prototypes */

void hs_remote_command_build_expression(char const *command, c_hs_remote_command_field *const *fields, long field_count, char *expression, long expression_size);

#endif

/* ---------- public code */

#ifndef _XBOX

/* sends the command with the values of its fields to the game */
bool hs_send_remote_command(char const *command, c_hs_remote_command_field **fields, long field_count)
{
	char command_string[MAXIMUM_REMOTE_COMMAND_LENGTH + 1];

	// the tools of 2007 have no connection to a console: nothing is sent
	hs_remote_command_build_expression(command, fields, field_count, command_string, sizeof(command_string));

	return true;
}

#endif

bool hs_process_remote_command(char const *command_string)
{
	return hs_compile_and_evaluate(command_string, false);
}

#ifndef _XBOX

void xbox_connection_state_changed(long connection_state)
{
	remote_command_handle_connection_change(connection_state);
}

/* ---------- private code */

void hs_remote_command_build_expression(char const *command, c_hs_remote_command_field *const *fields, long field_count, char *expression, long expression_size)
{
	csstrnzcpy(expression, "(", expression_size);
	csstrnzcat(expression, command, expression_size);

	for (long field_index = 0; field_index < field_count; field_index++)
	{
		char parameter_string[MAXIMUM_REMOTE_FIELD_LENGTH];

		fields[field_index]->to_string(parameter_string, sizeof(parameter_string));
		csstrnzcat(expression, " ", expression_size);
		csstrnzcat(expression, parameter_string, expression_size);
	}

	csstrnzcat(expression, ")", expression_size);
}

#endif
