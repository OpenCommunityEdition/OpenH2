/* ---------- headers */

#include "cseries/cseries.h"

#include <atlbase.h>
#include <wchar.h>

/* ---------- prototypes */

/* Only tool has these four, and nothing calls them. The names of the file and of the functions are guesses. */
bool string_convert(char const *source, long source_length, char *destination, long destination_length);
bool string_convert(wchar_t const *source, long source_length, char *destination, long destination_length);
bool string_convert(char const *source, long source_length, wchar_t *destination, long destination_length);
bool string_convert(wchar_t const *source, long source_length, wchar_t *destination, long destination_length);

/* ---------- code */

bool string_convert(char const *source, long source_length, char *destination, long destination_length)
{
	if (source_length > destination_length)
	{
		return false;
	}

	if (source == NULL || destination == NULL)
	{
		return false;
	}

	if (destination_length <= 0)
	{
		return false;
	}

	if (source_length == 0)
	{
		if (destination_length > 0)
		{
			destination[0] = '\0';
		}

		return true;
	}

	if (!csstrnzcpy(destination, source, source_length))
	{
		destination[destination_length - 1] = '\0';
		return false;
	}

	destination[destination_length - 1] = '\0';
	return true;
}

bool string_convert(wchar_t const *source, long source_length, char *destination, long destination_length)
{
	if (source_length > destination_length)
	{
		return false;
	}

	if (source == NULL || destination == NULL)
	{
		return false;
	}

	if (source_length == 0)
	{
		if (destination_length > 0)
		{
			destination[0] = '\0';
		}

		return true;
	}

	if (!WideCharToMultiByte(CP_ACP, 0, source, source_length, destination, destination_length, "X", NULL))
	{
		destination[destination_length - 1] = '\0';
		return false;
	}

	destination[destination_length - 1] = '\0';
	return true;
}

bool string_convert(char const *source, long source_length, wchar_t *destination, long destination_length)
{
	if (source_length > destination_length)
	{
		return false;
	}

	if (source == NULL || destination == NULL)
	{
		return false;
	}

	if (source_length == 0)
	{
		if (destination_length > 0)
		{
			destination[0] = L'\0';
		}

		return true;
	}

	if (!MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, source, source_length, destination, destination_length))
	{
		destination[destination_length - 1] = L'\0';
		return false;
	}

	destination[destination_length - 1] = L'\0';
	return true;
}

/* an original bug: wcscpy_s returns zero when it succeeds */
bool string_convert(wchar_t const *source, long source_length, wchar_t *destination, long destination_length)
{
	if (source_length > destination_length)
	{
		return false;
	}

	if (source == NULL || destination == NULL)
	{
		return false;
	}

	if (source_length == 0)
	{
		if (destination_length > 0)
		{
			destination[0] = L'\0';
		}

		return true;
	}

	if (!wcscpy_s(destination, destination_length, source))
	{
		destination[destination_length - 1] = L'\0';
		return false;
	}

	destination[destination_length - 1] = L'\0';
	return true;
}
