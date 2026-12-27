/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile_fastcap.h"
#include "interface/terminal.h"
#include "math/color_math.h"

#include "cseries/system_headers.h"
#include <xbdm.h>

/* ---------- globals */

char g_profile_fastcap_file_name[256];
long g_profile_fastcap_active;

/* ---------- public code */

bool profile_fastcap_instrumented(void)
{
	bool instrumented = false;

	if (DmIsFastCAPEnabled() == XBDM_FASTCAPENABLED)
	{
		instrumented = true;
	}

	return instrumented;
}

void profile_fastcap_reset(void)
{
	if (g_profile_fastcap_active)
	{
		g_profile_fastcap_active = false;
	}
}

void profile_fastcap_start_profiling(char const *path, long buffer_size)
{
	DmStartProfiling(path, buffer_size);
	csstrnzcpy(g_profile_fastcap_file_name, path, sizeof(g_profile_fastcap_file_name));
	g_profile_fastcap_active = true;
}

void profile_fastcap_stop_profiling(bool save)
{
	if (save)
	{
		DmStopProfiling();
		terminal_printf(global_real_argb_violet, "profile dumping %s", g_profile_fastcap_file_name);
	}

	g_profile_fastcap_active = false;
}
