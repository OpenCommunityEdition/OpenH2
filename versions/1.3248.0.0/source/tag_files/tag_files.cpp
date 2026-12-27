#include "cseries/cseries.h"
#include "tag_files/tag_files.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\tag_files\\tag_files.cpp"

extern "C" char const *strrchr(char const *string, int character);
extern "C" wchar_t const *wcsrchr(wchar_t const *string, wchar_t character);
bool levels_path_is_ugc(char const *name);
bool levels_path_is_ugc(wchar_t const *name);

char const *tag_name_strip_path(char const *name)
{
	char const *name_without_path;

	match_assert(THIS_FILE, 618, name);
	match_assert(THIS_FILE, 620, !levels_path_is_ugc(name));

	name_without_path = strrchr(name, '\\');
	if (name_without_path)
	{
		name_without_path++;
	}
	else
	{
		name_without_path = name;
	}

	return name_without_path;
}

wchar_t const *tag_name_strip_path(wchar_t const *name)
{
	wchar_t const *name_without_path;

	match_assert(THIS_FILE, 634, name);
	match_assert(THIS_FILE, 636, !levels_path_is_ugc(name));

	name_without_path = wcsrchr(name, L'\\');
	if (name_without_path)
	{
		name_without_path++;
	}
	else
	{
		name_without_path = name;
	}

	return name_without_path;
}
