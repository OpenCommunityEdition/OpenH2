/* ---------- headers */

#include "xbox/tu_shell.h"

#include <SDL3/SDL_stdinc.h>

/* ---------- public code */

DWORD WINAPI XGetLaunchInfo(DWORD *type, LAUNCH_DATA *data)
{
	/* TU accepts a zero result only for a supplied title. */
	char const *title = SDL_getenv("OPENH2_LAUNCH_TITLE");
	if (!title || !*title || SDL_strlen(title) >= sizeof(data->Data))
		return 1;

	*type = LDT_TITLE;
	SDL_strlcpy((char *)data->Data, title, sizeof(data->Data));
	return ERROR_SUCCESS;
}
