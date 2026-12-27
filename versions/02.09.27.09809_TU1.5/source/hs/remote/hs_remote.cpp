/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs.h"
#include "hs/remote/hs_remote.h"

/* ---------- public code */

bool hs_process_remote_command(char const *command_string)
{
	return hs_compile_and_evaluate(command_string, false);
}
