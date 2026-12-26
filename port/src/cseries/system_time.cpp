/* ---------- headers */

#include "cseries/cseries_windows.h"

#include <SDL3/SDL_timer.h>
#include <time.h>

/* ---------- public code */

unsigned long system_milliseconds(void)
{
	/* Match the wrapping 32-bit counter used by sep27. */
	return (unsigned long)SDL_GetTicks();
}

unsigned long system_seconds(void)
{
	return (unsigned long)time(NULL);
}
