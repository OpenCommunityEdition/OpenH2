#ifndef __FILE_HELPERS_H__
#define __FILE_HELPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"

#include <stdarg.h>

/* ---------- constants */

#define FILE_HELPERS_H "e:\\h2v\\main\\source\\toolbox\\file_helpers.h"

/* ---------- classes */

/* Something that formatted text can be written to. */
class c_formatted_output
{
public:
	virtual void printf(char const *format, ...) = 0;
};

/* Collects formatted text and writes it to an open file in large pieces. */
class c_file_formatted_output : public c_formatted_output
{
public:
	c_file_formatted_output(s_file_reference *file) :
		m_text_length(0),
		m_file(file)
	{
	}

	~c_file_formatted_output()
	{
		flush();
	}

	virtual void printf(char const *format, ...)
	{
		va_list arguments;

		va_start(arguments, format);
		if (!append(format, arguments))
		{
			flush();

			bool success = append(format, arguments);

			match_vwarn(FILE_HELPERS_H, 56, success, "output was greater than buffered output size");
			if (!success)
			{
				match_assert(FILE_HELPERS_H, 59, m_text_length==0);
				file_vprintf(m_file, format, arguments);
			}
		}
		va_end(arguments);
	}


private:
	bool append(char const *format, va_list arguments)
	{
		long offset = m_text_length;
		long length = cvsnzprintf(m_text + offset, sizeof(m_text) - offset, sizeof(m_text) - offset, format, arguments);

		if (length != -1)
		{
			m_text_length += length;
		}

		return length != -1;
	}

	void flush()
	{
		if (m_text_length > 0)
		{
			file_write(m_file, m_text_length, m_text);
		}
		m_text_length = 0;
	}

	char m_text[65536];
	long m_text_length;
	s_file_reference *m_file;
};

class c_file_finder
{
public:
	c_file_finder(unsigned long flags, s_file_reference const *starting_directory);
	c_file_finder(unsigned long flags, s_file_reference const *starting_directory, char const *file_spec);
	~c_file_finder();

	bool next(s_file_reference *out_file_reference, s_file_last_modification_date *out_modification_date);

private:
	s_find_file_data m_find_file_data;
};

#endif // __FILE_HELPERS_H__
