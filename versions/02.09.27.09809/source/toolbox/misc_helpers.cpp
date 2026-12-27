/* ---------- headers */

#include "cseries/cseries.h"
#ifndef _XBOX
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"
#include "math/color_math.h"
#include "tag_files/tag_files_sync_pc.h"
#endif
#include "toolbox/misc_helpers.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#ifndef _XBOX
#include <windows.h>
#include <xboxdbg.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\toolbox\\misc_helpers.cpp"

#ifndef _XBOX
/* ---------- globals */

/* In the order of global_real_argb_color_table, except that yellow and cyan are swapped: that is how the original has it. */
static char const *color_names[] =
{
	"white",
	"grey",
	"black",
	"red",
	"green",
	"blue",
	"yellow",
	"cyan",
	"magenta",
	"pink",
	"lightblue",
	"orange",
	"purple",
	"aqua",
	"darkgreen",
	"salmon",
	"violet"
};
#endif

/* ---------- public code */

#ifndef _XBOX
bool string_to_color(char const *string, real_argb_color *out_color)
{
	match_assert(THIS_FILE, 48, out_color);

	if (*string)
	{
		if (isalpha(*string))
		{
			for (long color_index = 0; color_index < (long)NUMBEROF(color_names); color_index++)
			{
				if (csstricmp(string, color_names[color_index]) == 0)
				{
					real_argb_color const *colors = global_real_argb_color_table;

					*out_color = colors[color_index];
					return true;
				}
			}
		}

		char *end;
		unsigned long pixel = strtol(string, &end, 16);

		if (end > string && !isalpha(*end))
		{
			pixel32_to_real_argb_color(pixel, out_color);
			return true;
		}

		return false;
	}

	return false;
}

void xbox_reboot_cold(void)
{
	DmReboot(0);
}

void xbox_reboot_warm(void)
{
	DmReboot(DMBOOT_WARM);
}

static void xbox_launch(char const *executable_name)
{
	char xbox_name[256];
	char title_path[260];
	char directory[260];
	char xbox_directory[260];
	unsigned long xbox_name_length;
	int address[4];
	unsigned long start_time;

	tag_files_sync_get_xbox_directory(directory, sizeof(directory));

	xbox_name_length = sizeof(xbox_name);
	if (DmGetXboxName(xbox_name, &xbox_name_length) == XBDM_NOERR && sscanf(xbox_name, "%d.%d.%d.%d", &address[0], &address[1], &address[2], &address[3]) == 4)
	{
		DmSetConnectionTimeout(50, 1000);
	}

	DmReboot(DMBOOT_WAIT | DMBOOT_WARM);
	progress_update_with_description(1, 3, "rebooting xbox");

	csstrnzcpy(xbox_directory, "xe:\\", sizeof(xbox_directory));
	csstrnzcat(xbox_directory, directory, sizeof(xbox_directory));
	csstrnzcpy(title_path, directory, sizeof(title_path));
	csstrnzcat(title_path, executable_name, sizeof(title_path));

	start_time = system_milliseconds();
	do
	{
		HRESULT result = DmSetTitle(xbox_directory, title_path, "");

		progress_update_with_description(2, 3, "starting prophets");
		if (result == XBDM_NOERR)
		{
			DmGo();
			progress_update_with_description(3, 3, "starting game");
			break;
		}
	}
	while (system_milliseconds() - start_time < 15000);
}
#endif

char const *path_add_parent_directory(char const *original_path, char const *stripped_path)
{
	char const *path_end = original_path + strlen(original_path);
	char const *new_stripped_path;

	match_assert(THIS_FILE, 192, IN_RANGE(stripped_path, original_path, path_end));

	new_stripped_path = MAX(stripped_path - 1, original_path);
	while (new_stripped_path > original_path && new_stripped_path[-1] != '\\')
	{
		new_stripped_path--;
	}

	return new_stripped_path;
}

#ifndef _XBOX
void xbox_reboot_to_tag_build(void)
{
	progress_new("rebooting xbox to prophets (TAG BUILD)");
	xbox_launch("tagdebug.xbe");
	progress_done();
}

void xbox_reboot_to_cache_build(void)
{
	progress_new("rebooting xbox to prophets (CACHE BUILD)");
	xbox_launch("profile.xbe");
	progress_done();
}
#endif
