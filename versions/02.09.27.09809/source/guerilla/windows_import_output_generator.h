#ifndef __WINDOWS_IMPORT_OUTPUT_GENERATOR_H__
#define __WINDOWS_IMPORT_OUTPUT_GENERATOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "guerilla/tag_import_interfaces.h"

/* ---------- types */

class windows_import_output_generator : public import_output_generator
{
public:
	windows_import_output_generator() :
		m_first_message(true)
	{
	}

	virtual void add_error_message(const char* message)
	{
		if (strlen(message))
		{
			if (m_header_pending)
			{
				if (m_first_message)
				{
					m_output = "Tool output:\r\n";
					m_first_message = false;
				}
				else
				{
					m_output += "\r\n";
				}

				m_output += m_header + "\r\n";
				m_header_pending = false;
			}

			m_output += "\t";
			m_output += message;
			m_output += "\r\n";
		}
	}

	virtual void set_header(CString header)
	{
		m_header = header;
		m_header_pending = true;
	}

	CString m_output;
	bool m_first_message;
	bool m_header_pending;
	CString m_header;
};

#endif // __WINDOWS_IMPORT_OUTPUT_GENERATOR_H__
