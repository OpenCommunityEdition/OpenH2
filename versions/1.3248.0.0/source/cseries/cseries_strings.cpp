#include "cseries/cseries.h"
#include "memory/wrapped_arrays.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\cseries_strings.cpp"

extern "C"
{
	char *strchr(char *, int);
	__declspec(dllimport) void *_memccpy(void *, void const *, int, size_t);
	__declspec(dllimport) size_t strcspn(char const *, char const *);
	__declspec(dllimport) int MultiByteToWideChar(unsigned int, unsigned long, char const *, int, wchar_t *, int);
	__declspec(dllimport) int WideCharToMultiByte(unsigned int, unsigned long, wchar_t const *, int, char *, int, char const *, int *);
}

#define strlen strlen_debug
#define strcmp strcmp_debug

enum { CP_UTF8 = 65001 };

char const *string_find_delimiter(char const *string, char const *delimiters)
{
	match_assert(THIS_FILE, 14, string);
	match_assert(THIS_FILE, 15, delimiters);

	return string + strcspn(string, delimiters);
}

char const *string_find_non_delimiter(char const *string, char const *delimiters)
{
	match_assert(THIS_FILE, 27, string);
	match_assert(THIS_FILE, 28, delimiters);

	return string + strspn(string, delimiters);
}

long string_list_find(char const *string, long count, char const *const *strings)
{
	long result = NONE;
	for (long i = 0; i < count; i++)
	{
		if (!ascii_stricmp(string, strings[i]))
		{
			result = i;
			break;
		}
	}

	return result;
}

long string_list_find(c_wrapped_array<char const> const &string, c_wrapped_array<char const *> const &strings)
{
	long result = NONE;
	for (long i = 0; i < strings.count(); i++)
	{
		char const *candidate = strings[i];
		long length = (long)strlen(candidate);
		if (length == string.count() && !ascii_strnicmp(string.begin(), candidate, string.count()))
		{
			result = i;
			break;
		}
	}

	return result;
}

void string_insert_character(char *string, long max_length, long index, char new_character)
{
	match_assert(THIS_FILE, 99, index >=0 && index < max_length && index + 1 < max_length);
	match_assert(THIS_FILE, 100, strlen(string) + 1 + 1 < max_length);

	long size = (long)strlen(&string[index]) + 1;
	memmove(&string[index + 1], &string[index], size);
	string[index] = new_character;
}

void string_insert_characters(char *string, long max_length, long index, char const *new_characters)
{
	unsigned int new_characters_length = (unsigned int)strlen(new_characters);

	match_assert(THIS_FILE, 117, index >=0 && index < max_length && index + new_characters_length < max_length);
	match_assert(THIS_FILE, 118, strlen(string) + new_characters_length + 1 < max_length);

	long size = (long)strlen(&string[index]) + 1;
	memmove(&string[index + new_characters_length], &string[index], size);
	memcpy(&string[index], new_characters, new_characters_length);
}

void string_replace_character(char *string, char old_character, char new_character)
{
	char *position = strchr(string, old_character);
	while (position)
	{
		*position = new_character;
		position = strchr(position + 1, old_character);
	}
}

void string_replace_character(char *string, long max_length, char old_character, char const *new_characters)
{
	unsigned int new_characters_length = (unsigned int)strlen(new_characters);
	char *position = strchr(string, old_character);
	while (position)
	{
		match_assert(THIS_FILE, 155, strlen(string) + new_characters_length < max_length);

		long size = (long)strlen(position + 1) + 1;
		memmove(position + new_characters_length, position + 1, size);
		memcpy(position, new_characters, new_characters_length);
		position = strchr(position + new_characters_length, old_character);
	}
}

void string_terminate_at_delimiter(char *string, char const *delimiters)
{
	string[strcspn(string, delimiters)] = 0;
}

void string_copy_to_delimiter(c_wrapped_array<char> out_dest_string, char const *source, char const *delimiters)
{
	csstrnzcpy(out_dest_string.begin(), source, out_dest_string.count());
	string_terminate_at_delimiter(out_dest_string.begin(), delimiters);
}

void string_copy(c_wrapped_array<char> out_dest_string, c_wrapped_array<char const> source)
{
	match_assert(THIS_FILE, 182, out_dest_string.count()>0);

	long length = MIN(out_dest_string.count() - 1, source.count());
	_memccpy(out_dest_string.begin(), source.begin(), 0, length);
	out_dest_string[length] = 0;
}

bool string_to_boolean(char const *string, bool *value)
{
	if (string && value)
	{
		if (!csstricmp(string, "true") || !csstricmp(string, "on") || !strcmp(string, "1"))
		{
			*value = true;
			return true;
		}
		if (!csstricmp(string, "false") || !csstricmp(string, "off") || !strcmp(string, "0"))
		{
			*value = false;
			return true;
		}
	}

	return false;
}

long wide_to_ascii(wchar_t const *string, long length, char *ascii_buffer, long buffer_size)
{
	long result = 0;

	if (string && buffer_size > 0)
	{
		match_assert(THIS_FILE, 212, ascii_buffer);

		if (length == 0)
		{
			*ascii_buffer = 0;
			result = 1;
		}
		else if (length == NONE || length > 0)
		{
			result = WideCharToMultiByte(CP_UTF8, 0, string, length, ascii_buffer, buffer_size, 0, 0);
		}
	}

	return result;
}

long ascii_to_wide(char const *string, long length, wchar_t *wide_buffer, long buffer_size)
{
	long result = 0;

	if (string && buffer_size > 0)
	{
		match_assert(THIS_FILE, 282, wide_buffer);

		if (length == 0)
		{
			*wide_buffer = 0;
			result = 1;
		}
		else if (length == NONE || length > 0)
		{
			result = MultiByteToWideChar(CP_UTF8, 0, string, length, wide_buffer, buffer_size);
		}
	}

	return result;
}

// Names inferred from the three null and empty string tests.
bool string_is_not_empty(char const *string)
{
	return string && string[0] != 0;
}

bool string_is_null_or_empty(char const *string)
{
	return !string || string[0] == 0;
}

bool wide_string_is_null_or_empty(wchar_t const *string)
{
	return !string || string[0] == 0;
}
