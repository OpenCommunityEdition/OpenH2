/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs_remote.h"
#include "hs/hs.h"
#include "networking/tools/remote_command.h"

/* ---------- constants */

enum
{
	MAXIMUM_REMOTE_COMMAND_LENGTH = 1024,
	MAXIMUM_REMOTE_FIELD_LENGTH = 512,
};

/* ---------- code */

bool hs_send_remote_command(char const *name, c_hs_remote_command_field **fields, long field_count)
{
	char expression[MAXIMUM_REMOTE_COMMAND_LENGTH + 1];

	csstrnzcpy(expression, name, sizeof(expression));

	for (long field_index = 0; field_index < field_count; field_index++)
	{
		char field_string[MAXIMUM_REMOTE_FIELD_LENGTH];

		fields[field_index]->to_string(field_string, sizeof(field_string));
		csstrnzcat(expression, " ", sizeof(expression));
		csstrnzcat(expression, field_string, sizeof(expression));
	}

	remote_hs_expression_send(expression);

	return true;
}

bool hs_process_remote_command(char const *expression)
{
	return hs_compile_and_evaluate(expression, false);
}
