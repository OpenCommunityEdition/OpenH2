/* ---------- headers */

#include "cseries/cseries.h"
#ifndef _XBOX
#include "architect/h2alang/h2alang.h"
#include "math/color_math.h"
#endif
#include "toolbox/misc_helpers.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "..\\toolbox\\misc_helpers.cpp"

#ifndef _XBOX
/* ---------- globals */

/* In the order of global_real_argb_color_table, except that yellow and cyan are swapped: that is how the original has it. The names are texts of h2alang.dll. */
static long const color_names[] =
{
	540, /* white */
	541, /* grey */
	542, /* black */
	543, /* red */
	544, /* green */
	545, /* blue */
	546, /* yellow */
	547, /* cyan */
	548, /* magenta */
	549, /* pink */
	550, /* lightblue */
	551, /* orange */
	552, /* purple */
	553, /* aqua */
	554, /* darkgreen */
	555, /* salmon */
	556  /* violet */
};
#endif

/* ---------- public code */

#ifndef _XBOX
bool string_to_color(wchar_t const *string, real_argb_color *out_color)
{
	bool result = false;

	match_assert(THIS_FILE, 81, out_color);

	if (*string)
	{
		if (isalpha((unsigned char)*string))
		{
			for (long color_index = 0; color_index < (long)NUMBEROF(color_names); color_index++)
			{
				if (_wcsicmp(string, c_string_resource(color_names[color_index]).c_str()) == 0)
				{
					*out_color = global_real_argb_color_table[color_index];
					result = true;
					break;
				}
			}
		}

		if (!result)
		{
			wchar_t *end;
			unsigned long pixel = wcstol(string, &end, 16);

			if (end > string && !isalpha((unsigned char)*end))
			{
				pixel32_to_real_argb_color(pixel, out_color);
				result = true;
			}
		}
	}

	return result;
}

/* These four do nothing in 2007. */
void xbox_reboot_cold(void)
{
}

void xbox_reboot_warm(void)
{
}

void xbox_reboot_to_tag_build(void)
{
}

void xbox_reboot_to_cache_build(void)
{
}
#endif

char const *path_add_parent_directory(char const *original_path, char const *stripped_path)
{
	char const *path_end = original_path + strlen(original_path);
	char const *new_stripped_path;

	/* the three tools have line 259, the game 283 */
#ifdef TAG_BUILD
	match_assert(THIS_FILE, 259, IN_RANGE(stripped_path, original_path, path_end));
#else
	match_assert(THIS_FILE, 283, IN_RANGE(stripped_path, original_path, path_end));
#endif

	new_stripped_path = MAX(stripped_path - 1, original_path);
	while (new_stripped_path > original_path && new_stripped_path[-1] != '\\')
	{
		new_stripped_path--;
	}

	return new_stripped_path;
}
