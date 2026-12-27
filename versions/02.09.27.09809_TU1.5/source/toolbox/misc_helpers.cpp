/* ---------- headers */

#include "cseries/cseries.h"
#include "toolbox/misc_helpers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\toolbox\\misc_helpers.cpp"

/* ---------- public code */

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
