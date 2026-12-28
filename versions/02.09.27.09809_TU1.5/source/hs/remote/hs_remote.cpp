/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs.h"
#include "hs/remote/hs_remote.h"

/* ---------- public code */

bool hs_process_remote_command(char const *command_string)
{
#ifdef OPENH2_NATIVE
	/* port: only local game paths may request script evaluation. */
	return false;
#else
	return hs_compile_and_evaluate(command_string, false);
#endif
}
