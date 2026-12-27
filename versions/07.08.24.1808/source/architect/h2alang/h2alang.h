#ifndef __H2ALANG_H__
#define __H2ALANG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#ifdef TAG_BUILD
#include <new>
#endif
#include <stdlib.h>
#include <windows.h>

/* ---------- constants */

enum
{
	k_maximum_string_resource_length = 4096,
	k_last_string_resource_id = 5209
};

/* ---------- classes */

/* The texts of the tools are string resources of h2alang.dll.
The assertions name the file, `string` and `m_astr`; the other names are not in the programs. */
class c_string_resource
{
public:
	c_string_resource(long id)
	{
		load(id);
	}

	/* a text in UTF-8 in place of a resource */
	c_string_resource(char const *utf8_string)
	{
		load((long)utf8_string);
	}

	~c_string_resource()
	{
		if (string == NULL)
		{
			return;
		}

		delete[] string;
	}

	wchar_t const *c_str() const
	{
		return get_string();
	}

private:
	enum e_string_source
	{
		_string_source_none = 0,
		_string_source_resource,
		_string_source_utf8
	};

	wchar_t *string;

	static wchar_t s_buffer[k_maximum_string_resource_length];
	static bool s_module_loaded;
	static HMODULE s_module;

	void load(long id)
	{
		long length = 0;
		long source = _string_source_none;

		string = NULL;
		s_buffer[k_maximum_string_resource_length - 1] = 0;

		if (id == 0)
		{
			return;
		}

		if (!s_module_loaded)
		{
			load_module();
		}

		if (!s_module_loaded)
		{
			return;
		}

		/* an identifier or a pointer */
		if (id <= k_last_string_resource_id)
		{
			source = _string_source_resource;

			switch (id)
			{
			case 87:
				length = 1;
				s_buffer[0] = 0;
				break;
			default:
				length = LoadStringW(s_module, id, s_buffer, k_maximum_string_resource_length);
				if (length < 0)
				{
					length = 0;
				}
				if (length >= k_maximum_string_resource_length)
				{
					length = k_maximum_string_resource_length - 1;
				}
				s_buffer[length++] = 0;
			}
		}
		else
		{
			source = _string_source_utf8;
		}

		if (source == _string_source_resource)
		{
			string = new wchar_t[length];
			match_assert("e:\\h2v\\main\\source\\architect\\h2alang\\h2alang.h", 94, string);
			csstrnzcpy(string, s_buffer, length);
			string[length - 1] = 0;

			if (*string == ')')
			{
				*string = 0;
			}
		}
		else if (source == _string_source_utf8)
		{
			char const *utf8_string = (char const *)id;
			long utf8_length = csstrnlen(utf8_string, k_maximum_string_resource_length) + 1;
			long wide_length = MultiByteToWideChar(CP_UTF8, 0, utf8_string, utf8_length, NULL, 0);

			if (wide_length <= 0)
			{
				string = NULL;
				return;
			}

			string = new wchar_t[wide_length];
			match_assert("e:\\h2v\\main\\source\\architect\\h2alang\\h2alang.h", 115, string);

			if (!MultiByteToWideChar(CP_UTF8, 0, utf8_string, utf8_length, string, wide_length))
			{
				delete[] string;
				string = NULL;
				return;
			}

			string[wide_length - 1] = 0;
		}
	}

	void load_module()
	{
		if (s_module_loaded)
		{
			return;
		}

		s_module = LoadLibraryW(L"h2alang.dll");

		if (s_module == NULL)
		{
			return;
		}

		s_module_loaded = true;
		atexit(free_module);
	}

	static void __cdecl free_module()
	{
		if (!s_module_loaded)
		{
			return;
		}

		if (FreeLibrary(s_module))
		{
			s_module_loaded = false;
		}
	}

	wchar_t const *get_string() const
	{
		return string ? string : L"BORK BORK BORK!";
	}
};

__declspec(selectany) wchar_t c_string_resource::s_buffer[k_maximum_string_resource_length];
__declspec(selectany) bool c_string_resource::s_module_loaded;
__declspec(selectany) HMODULE c_string_resource::s_module;

/* a string that converts itself between UTF-8 and UTF-16 when it is read */
class c_string_converter
{
public:
	c_string_converter(char const *utf8_string)
	{
		m_source_wstr = NULL;
		m_source_astr = utf8_string;
		initialize();
	}

	c_string_converter(wchar_t const *wide_string)
	{
		m_source_wstr = wide_string;
		m_source_astr = NULL;
		initialize();
	}

	~c_string_converter()
	{
		if (m_wstr_valid)
		{
			delete[] m_wstr;
		}

		if (m_astr_valid)
		{
			delete[] m_astr;
		}
	}

	wchar_t const *get_wide()
	{
		if (m_source_wstr)
		{
			return m_source_wstr;
		}

		if (!m_source_astr)
		{
			return NULL;
		}

		if (!m_wstr_valid)
		{
			c_string_resource string_resource(m_source_astr);

			m_wstr_length = csstrnlen(string_resource.c_str(), k_maximum_string_resource_length) + 1;
			m_wstr = new wchar_t[m_wstr_length];
			csstrnzcpy(m_wstr, string_resource.c_str(), m_wstr_length);
			m_wstr[m_wstr_length - 1] = 0;
			m_wstr_valid = true;
		}

		return m_wstr;
	}

	char const *get_utf8()
	{
		if (m_astr_valid)
		{
			return m_astr;
		}

		if (m_source_astr)
		{
			c_string_resource string_resource(m_source_astr);
			long wide_length = csstrnlen(string_resource.c_str(), k_maximum_string_resource_length) + 1;

			m_astr_length = WideCharToMultiByte(CP_UTF8, 0, string_resource.c_str(), wide_length, NULL, 0, NULL, NULL);
			if (m_astr_length < 0)
			{
				return NULL;
			}

			m_astr = new char[m_astr_length];
			match_assert("e:\\h2v\\main\\source\\architect\\h2alang\\h2alang.h", 220, m_astr);

			if (!WideCharToMultiByte(CP_UTF8, 0, string_resource.c_str(), wide_length, m_astr, m_astr_length, NULL, NULL))
			{
				return NULL;
			}

			m_astr_valid = true;
			return m_astr;
		}

		if (!m_source_wstr)
		{
			return NULL;
		}

		long wide_length = csstrnlen(m_source_wstr, k_maximum_string_resource_length) + 1;

		m_astr_length = WideCharToMultiByte(CP_UTF8, 0, m_source_wstr, wide_length, NULL, 0, NULL, NULL);
		if (m_astr_length < 0)
		{
			return NULL;
		}

		m_astr = new char[m_astr_length];

		if (!WideCharToMultiByte(CP_UTF8, 0, m_source_wstr, wide_length, m_astr, m_astr_length, NULL, NULL))
		{
			return NULL;
		}

		m_astr_valid = true;
		return m_astr;
	}

private:
	wchar_t *m_wstr;
	wchar_t const *m_source_wstr;
	long m_wstr_length;
	bool m_wstr_valid;
	char *m_astr;
	char const *m_source_astr;
	long m_astr_length;
	bool m_astr_valid;
	bool m_unused; // cleared, never read

	void initialize()
	{
		m_unused = false;
		m_wstr_valid = false;
		m_astr_valid = false;
	}
};

#endif // __H2ALANG_H__
