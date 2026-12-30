/* ---------- headers */

#include "xbox/shell_storage.h"
#include "cache/retail.h"
#include "files/dvd.h"
#include "files/player_storage.h"
#include "xbox/preferences.h"
#include "xbox/font_files.h"

#include <stdio.h>

/* ---------- public code */

bool shell_platform_mount(void)
{
	char const *image = SDL_getenv("OPENH2_RETAIL_ISO");
	char const *directory = SDL_getenv("OPENH2_UTILITY_ROOT");
	long caches, references;
	if (!dvd_open(image))
	{
		fprintf(stderr, "OpenH2 cannot open OPENH2_RETAIL_ISO: %s\n", SDL_GetError());
		return false;
	}
	if (retail_verify(&caches, &references))
	{
		if (!directory || !*directory)
		{
			fprintf(stderr, "OpenH2: no OPENH2_UTILITY_ROOT, preferences will not persist\n");
#ifdef OPENH2_VERIFY_SEP27
			return true;
#else
			/* TU expects usable map handles even without a persistent drive. */
			if (retail_mount_utility_drives(directory))
				return true;
#endif
		}
		else if (retail_mount_utility_drives(directory) && preferences_key_initialize() &&
			player_storage_mount(SDL_getenv("OPENH2_PLAYER_ROOT")))
			return true;
	}
	fprintf(stderr, "OpenH2 mount failed: %s\n", SDL_GetError());
	preferences_key_dispose();
	dvd_close();
	return false;
}

void shell_platform_unmount(void)
{
	font_reset();
	global_preferences_reset();
	player_storage_unmount();
	preferences_key_dispose();
	dvd_close();
}
