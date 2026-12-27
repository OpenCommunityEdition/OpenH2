/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "networking/tools/http_stream.h"
#include "tag_files/files.h"

#include <stdarg.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\tools\\http_stream.cpp"

/* ---------- public code */

c_http_stream::c_http_stream()
{
	m_source_type = _contents_source_not_set_yet;
	m_content_type.set("text/plain");
	m_filename.set("blob");
}

void c_http_stream::set_source_as_buffer(byte const *contents_buffer, long contents_buffer_length)
{
	match_assert(THIS_FILE, 43, contents_buffer);

	m_source_type = _contents_source_buffer;
	m_contents_buffer = contents_buffer;
	m_contents_length = contents_buffer_length;
	reset();
}

bool c_http_stream::set_source_as_file(s_file_reference *contents_file)
{
	bool success = false;

	match_assert(THIS_FILE, 59, contents_file);

	m_source_type = _contents_source_file;
	m_contents_file = contents_file;
	if (file_get_size(m_contents_file, (unsigned long *)&m_contents_length))
	{
		match_vassert(
			THIS_FILE,
			66,
			PIN(m_contents_length, 0, LONG_MAX) == m_contents_length,
			"We shouldn't be uploading files larger than 2 GB anyway.");
		success = true;
	}
	reset();
	return success;
}

void c_http_stream::set_url(char const *url)
{
	match_assert(THIS_FILE, 79, url);
	match_assert(THIS_FILE, 80, strlen(url)<k_url_size);

	m_url.set(url);
}

void c_http_stream::set_content_type(char const *content_type)
{
	match_assert(THIS_FILE, 90, content_type);
	match_assert(THIS_FILE, 91, strlen(content_type)<k_content_type_length);

	m_content_type.set(content_type);
}

void c_http_stream::set_filename(char const *filename)
{
	match_assert(THIS_FILE, 101, filename);
	match_assert(THIS_FILE, 102, strlen(filename)<FILENAME_MAX);

	m_filename.set(filename);
}

void c_http_stream::clear_headers()
{
	m_extra_headers.clear();
}

void c_http_stream::add_header(char const *key, char const *value)
{
	match_assert(THIS_FILE, 121, key);
	match_assert(THIS_FILE, 122, value);

	m_extra_headers.append_print("%s: \"%s\"\r\n", key, value);
}

bool c_http_stream::read(byte *buffer, long buffer_max_length, long *bytes_read)
{
	bool success = false;

	match_assert(THIS_FILE, 136, buffer);
	match_assert(THIS_FILE, 137, bytes_read);

	byte *position = buffer;
	long bytes_remaining = buffer_max_length;
	long item_offset = m_overall_position;
	long bytes_to_read = 0;

	if (verify_nescessary_state_is_set())
	{
		if (m_overall_position == 0)
		{
			build_headers();
		}
		success = true;
		while (!at_end() && bytes_remaining > 0)
		{
			item_offset = m_overall_position;
			if (item_offset < m_http_header_length)
			{
				bytes_to_read = MIN(bytes_remaining, m_http_header_length - item_offset);
				csmemcpy(position, &m_http_header.get_string()[item_offset], bytes_to_read);
			}
			else
			{
				item_offset -= m_http_header_length;
				if (item_offset < m_mime_header_length)
				{
					bytes_to_read = MIN(bytes_remaining, m_mime_header_length - item_offset);
					csmemcpy(position, &m_mime_header.get_string()[item_offset], bytes_to_read);
				}
				else
				{
					item_offset -= m_mime_header_length;
					if (item_offset < m_contents_length)
					{
						bytes_to_read = MIN(bytes_remaining, m_contents_length - item_offset);
						if (m_source_type == _contents_source_buffer)
						{
							csmemcpy(position, &m_contents_buffer[item_offset], bytes_to_read);
						}
						else
						{
							if (!file_read_from_position(m_contents_file, item_offset, bytes_to_read, false, position))
							{
								success = false;
							}
						}
					}
					else
					{
						item_offset -= m_contents_length;
						if (item_offset < m_mime_footer_length)
						{
							bytes_to_read = MIN(bytes_remaining, m_mime_footer_length - item_offset);
							csmemcpy(position, &m_mime_footer.get_string()[item_offset], bytes_to_read);
						}
						else
						{
							match_vassert(
								THIS_FILE,
								210,
								!at_end(),
								"c_http_stream::read: Read past the maximum length of the stream.");
							success = false;
							break;
						}
					}
				}
			}
			position += bytes_to_read;
			m_overall_position += bytes_to_read;
			bytes_remaining = buffer_max_length - (position - buffer);
		}
		*bytes_read = position - buffer;
	}
	return success;
}

long c_http_stream::get_position()
{
	return m_overall_position;
}

void c_http_stream::set_position(long position)
{
	m_overall_position = position;
}

long c_http_stream::get_length()
{
	return m_http_header_length + m_mime_header_length + m_contents_length + m_mime_footer_length;
}

bool c_http_stream::at_end()
{
	return m_overall_position == m_http_header_length + m_mime_header_length + m_contents_length + m_mime_footer_length;
}

bool c_http_stream::reset()
{
	bool success = true;

	if (m_source_type == _contents_source_file)
	{
		if (!file_set_position(m_contents_file, 0, false))
		{
			success = false;
		}
	}
	m_overall_position = 0;
	return success;
}

bool c_http_stream::unit_test()
{
	bool success = false;

	c_static_string<1024> contents;
	contents.set("01234567890123456789012345678901234567890123456789012345678901234567890123456789-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------640");

	c_static_string<1024> expected;
	expected.print(
		"POST /webstats/stats.ashx HTTP/1.0\r\n"
		"Content-type: multipart/form-data; boundary=BUNGIEr0x0rz\r\n"
		"Content-Length: 780\r\n"
		"random-header: \"I'm a header!\"\r\n"
		"\r\n"
		"--BUNGIEr0x0rz\r\n"
		"Content-Disposition: form-data; name=\"upload\"; filename=\"blob\"\r\n"
		"Content-Type: application/x-halo2pcr\r\n"
		"\r\n"
		"%s\r\n"
		"--BUNGIEr0x0rz--\r\n",
		contents.get_string());

	byte buffer[64] = { 0 };
	long bytes_read = 0;
	long position = 0;

	c_http_stream stream;
	stream.set_source_as_buffer((byte const *)contents.get_string(), contents.length());
	stream.set_url("/webstats/stats.ashx");
	stream.set_content_type("application/x-halo2pcr");
	stream.add_header("random-header", "I'm a header!");

	while (position < expected.length())
	{
		if (stream.read(buffer, NUMBEROF(buffer), &bytes_read))
		{
			if (csmemcmp(buffer, &expected.get_string()[position], bytes_read) != 0)
			{
				break;
			}
			if (position + bytes_read == expected.length())
			{
				success = true;
			}
			position += bytes_read;
		}
		else
		{
			break;
		}
	}
	return success;
}

void c_http_stream::build_headers()
{
	m_mime_footer.set("\r\n--BUNGIEr0x0rz--\r\n");
	m_mime_footer_length = m_mime_footer.length();

	m_mime_header.print(
		"--BUNGIEr0x0rz\r\nContent-Disposition: form-data; name=\"upload\"; filename=\"%s\"\r\nContent-Type: %s\r\n\r\n",
		m_filename.get_string(),
		m_content_type.get_string());
	m_mime_header_length = m_mime_header.length();

	m_http_header.print(
		"POST %s HTTP/1.0\r\nContent-type: multipart/form-data; boundary=BUNGIEr0x0rz\r\nContent-Length: %d\r\n%s\r\n",
		m_url.get_string(),
		m_mime_header_length + m_contents_length + m_mime_footer_length,
		m_extra_headers.get_string());
	m_http_header_length = m_http_header.length();
}

bool c_http_stream::verify_nescessary_state_is_set()
{
	bool success = true;

	if (m_source_type != _contents_source_file && m_source_type != _contents_source_buffer)
	{
		success = false;
	}
	if (m_url.length() == 0)
	{
		success = false;
	}
	return success;
}
