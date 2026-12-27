#ifndef __ANSI_STRING_H__
#define __ANSI_STRING_H__
#pragma once

/* ---------- headers */

#include <atlstr.h>

/* ---------- classes */

/* A wide string in the code page of the system, for as long as the object lives. All names are ours: the program shows only the code. */
class c_ansi_string
{
public:
	c_ansi_string(CAtlString const& string)
	{
		convert(string, string.GetLength() + 1);
	}

	c_ansi_string(wchar_t const* string, long length)
	{
		convert(string, length);
	}

	~c_ansi_string()
	{
		if (m_string)
		{
			delete[] m_string;
		}
	}

	bool failed()
	{
		return m_failed;
	}

	char const* c_str()
	{
		if (m_string)
		{
			return m_string;
		}
		else
		{
			return "";
		}
	}

private:
	void convert(wchar_t const* string, long length)
	{
		initialize();
		m_length = WideCharToMultiByte(CP_ACP, 0, string, length, NULL, 0, NULL, NULL);
		m_string = new char[m_length + 1];

		if (!WideCharToMultiByte(CP_ACP, 0, string, length, m_string, m_length, "X", NULL))
		{
			delete[] m_string;
			m_string = NULL;
			m_length = 0;
			m_failed = true;
		}
		else
		{
			m_string[m_length] = 0;
		}
	}

	void initialize()
	{
		m_string = NULL;
		m_length = 0;
		m_failed = false;
	}

	long m_length;
	char* m_string;
	bool m_failed;
};

#endif // __ANSI_STRING_H__
