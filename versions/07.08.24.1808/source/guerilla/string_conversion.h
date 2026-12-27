#ifndef __STRING_CONVERSION_H__
#define __STRING_CONVERSION_H__
#pragma once

/* ---------- headers */

#include <atlstr.h>

/* ---------- prototypes */

/* Between the code page of the system and wide characters. The programs do not show a name of this file, its functions or its class. */
bool convert_string(char const* string, long length, char* out_string, long out_string_size);
bool convert_string(wchar_t const* string, long length, char* out_string, long out_string_size);
bool convert_string(char const* string, long length, wchar_t* out_string, long out_string_size);
bool convert_string(wchar_t const* string, long length, wchar_t* out_string, long out_string_size);
bool convert_string(CAtlStringA const& string, CAtlStringA& out_string);
bool convert_string(CAtlStringA const& string, CAtlStringW& out_string);
bool convert_string(CAtlStringW const& string, CAtlStringW& out_string);
bool convert_string(CAtlStringW const& string, CAtlStringA& out_string);

/* ---------- types */

/* a string that is converted when somebody asks for the other form */
class c_converted_string
{
public:
	c_converted_string(CAtlStringA const& string)
	{
		initialize();
		m_ansi_string = string;
		m_ansi_string_valid = true;
	}

	c_converted_string(CAtlStringW const& string)
	{
		initialize();
		m_wide_string = string;
		m_wide_string_valid = true;
	}

	operator CAtlStringW()
	{
		if (!m_wide_string_valid)
		{
			convert_string(m_ansi_string, m_wide_string);
			m_wide_string_valid = true;
		}

		return m_wide_string;
	}

private:
	void initialize()
	{
		m_unused = false;
		m_wide_string_valid = false;
		m_ansi_string_valid = false;
	}

	CAtlStringW m_wide_string;
	bool m_wide_string_valid;
	CAtlStringA m_ansi_string;
	bool m_ansi_string_valid;
	bool m_unused; // cleared, never read
};

#endif // __STRING_CONVERSION_H__
