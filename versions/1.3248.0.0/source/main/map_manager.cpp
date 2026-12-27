#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "main/map_manager.h"

#include <wchar.h>

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\map_manager.cpp"

#undef memcpy
#undef memset

extern "C" __declspec(dllimport) int *_errno(void);
extern "C" __declspec(dllimport) void _invalid_parameter_noinfo(void);

enum
{
	k_invalid_argument = 22,
	k_range_error = 34
};

// The size and parameter checks of the inlined CRT copy.
static inline void copy_map_name(wchar_t *destination, size_t capacity, wchar_t const *source, size_t length)
{
	if (!length)
	{
		return;
	}

	if (!destination)
	{
		*_errno() = k_invalid_argument;
		_invalid_parameter_noinfo();
	}
	else if (capacity >= length)
	{
		memcpy(destination, source, length);
	}
	else
	{
		memset(destination, 0, capacity);
		*_errno() = k_range_error;
		_invalid_parameter_noinfo();
	}
}

c_map_manager::c_map_manager(void)
{
	wcsncpy_s(m_map_path, L"", (size_t)-1);
}

void c_map_manager::initialize(void)
{
}

void c_map_manager::start_map_synchronize(void)
{
}

void c_map_manager::map_synchronize_process(bool asynchronous)
{
}

bool c_map_manager::replace_map(map_descriptor *map)
{
	return true;
}

void c_map_manager::set_map_path(wchar_t const *map_path)
{
	wcsncpy_s(m_map_path, map_path, (size_t)-1);
}

wchar_t const *c_map_manager::get_map_path(void)
{
	return m_map_path;
}

bool c_map_manager::open_map_file(s_map_id const *map_id, s_file_reference *out_file_reference)
{
	match_assert(THIS_FILE, 485, map_id);
	match_assert(THIS_FILE, 486, out_file_reference);

	return true;
}

bool c_map_manager::get_map_details(s_map_id const *in_map_id, map_descriptor **out_map_details)
{
	match_assert(THIS_FILE, 532, in_map_id!=NULL);
	match_assert(THIS_FILE, 533, out_map_details!=NULL);

	return false;
}

unsigned long c_map_manager::get_map_ids(s_map_id *out_map_ids, unsigned long maximum_map_count)
{
	return 0;
}

unsigned long c_map_manager::get_map_ids_by_name(wchar_t const *in_map_name, s_map_id *out_map_ids, unsigned long maximum_map_count)
{
	match_assert(THIS_FILE, 583, in_map_name!=NULL);

	return 0;
}

bool c_map_manager::create_map_name(wchar_t const *filename, wchar_t *map_name, long map_name_length)
{
	wchar_t const *start;
	wchar_t const *end;
	size_t length;

	match_assert(THIS_FILE, 180, filename);
	match_assert(THIS_FILE, 181, map_name);

	if (*filename == 0)
	{
		return false;
	}

	for (start = filename + wcslen(filename) - 1; start >= filename; start--)
	{
		if (*start == L'\\' || *start == L'/')
		{
			break;
		}
	}
	start++;

	for (end = start; *end != 0; end++)
	{
		if (*end == L'.')
		{
			break;
		}
	}

	if (*end == 0)
	{
		end = start + wcslen(start);
	}

	length = end - start;
	if (end <= start || length >= (size_t)map_name_length)
	{
		return false;
	}

	copy_map_name(map_name, map_name_length * sizeof(wchar_t), start, length * sizeof(wchar_t));
	map_name[length] = 0;

	return true;
}
