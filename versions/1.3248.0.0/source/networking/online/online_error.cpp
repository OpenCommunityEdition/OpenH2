#include "mcc/vista.h"

/*
ONLINE_ERROR.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "networking/online/online_error.h"

/* ---------- globals */

static char unknown_error_string[256];

/* ---------- code */

char const *online_error_get_string(dword hresult)
{
	char const *result = NULL;

	if (result == NULL)
	{
		csnzprintf(
			unknown_error_string,
			sizeof(unknown_error_string),
			"<unknown %s 0x%08X>",
			((long)hresult >= 0) ? "success" : "error",
			hresult);
		result = unknown_error_string;
	}

	return result;
}
