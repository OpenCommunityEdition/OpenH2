/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/string_conversion.h"

/* ---------- code */

bool convert_string(char const* string, long length, char* out_string, long out_string_size)
{
	if (length > out_string_size)
	{
		return false;
	}

	if (!string || !out_string)
	{
		return false;
	}

	if (out_string_size <= 0)
	{
		return false;
	}

	if (!length)
	{
		if (out_string_size > 0)
		{
			*out_string = 0;
		}

		return true;
	}

	if (!csstrnzcpy(out_string, string, length))
	{
		out_string[out_string_size - 1] = 0;

		return false;
	}

	out_string[out_string_size - 1] = 0;

	return true;
}

bool convert_string(wchar_t const* string, long length, char* out_string, long out_string_size)
{
	if (length > out_string_size)
	{
		return false;
	}

	if (!string || !out_string)
	{
		return false;
	}

	if (!length)
	{
		if (out_string_size > 0)
		{
			*out_string = 0;
		}

		return true;
	}

	if (!WideCharToMultiByte(CP_ACP, 0, string, length, out_string, out_string_size, "X", NULL))
	{
		out_string[out_string_size - 1] = 0;

		return false;
	}

	out_string[out_string_size - 1] = 0;

	return true;
}

bool convert_string(char const* string, long length, wchar_t* out_string, long out_string_size)
{
	if (length > out_string_size)
	{
		return false;
	}

	if (!string || !out_string)
	{
		return false;
	}

	if (!length)
	{
		if (out_string_size > 0)
		{
			*out_string = 0;
		}

		return true;
	}

	if (!MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, string, length, out_string, out_string_size))
	{
		out_string[out_string_size - 1] = 0;

		return false;
	}

	out_string[out_string_size - 1] = 0;

	return true;
}

bool convert_string(wchar_t const* string, long length, wchar_t* out_string, long out_string_size)
{
	if (length > out_string_size)
	{
		return false;
	}

	if (!string || !out_string)
	{
		return false;
	}

	if (!length)
	{
		if (out_string_size > 0)
		{
			*out_string = 0;
		}

		return true;
	}

	/* wcscpy_s returns zero when it succeeds */
	if (!wcscpy_s(out_string, out_string_size, string))
	{
		out_string[out_string_size - 1] = 0;

		return false;
	}

	out_string[out_string_size - 1] = 0;

	return true;
}

bool convert_string(CAtlStringA const& string, CAtlStringA& out_string)
{
	out_string = string;

	return true;
}

bool convert_string(CAtlStringA const& string, CAtlStringW& out_string)
{
	bool success = false;

	if (string == "")
	{
		out_string = L"";

		return true;
	}

	long out_string_size = MultiByteToWideChar(CP_ACP, 0, string, string.GetLength(), NULL, 0) + 1;
	wchar_t* buffer = out_string.GetBuffer(out_string_size);

	if (!buffer)
	{
		out_string = L"";

		return false;
	}

	if (!MultiByteToWideChar(CP_ACP, 0, string, string.GetLength(), buffer, out_string_size))
	{
		success = false;
	}

	buffer[out_string_size - 1] = 0;
	out_string.ReleaseBuffer(out_string_size);

	return success;
}

bool convert_string(CAtlStringW const& string, CAtlStringW& out_string)
{
	out_string = string;

	return true;
}

bool convert_string(CAtlStringW const& string, CAtlStringA& out_string)
{
	bool success = true;

	if (string == L"")
	{
		out_string = "";

		return true;
	}

	long out_string_size = WideCharToMultiByte(CP_ACP, 0, string, string.GetLength(), NULL, 0, NULL, NULL) + 1;
	char* buffer = out_string.GetBuffer(out_string_size);

	if (!WideCharToMultiByte(CP_ACP, 0, string, string.GetLength(), buffer, out_string_size, "X", NULL))
	{
		success = false;
	}

	buffer[out_string_size - 1] = 0;
	out_string.ReleaseBuffer(out_string_size);

	return success;
}
