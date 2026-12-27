#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "networking/tools/http_stream.h"
#include "tag_files/files.h"

#include <stdarg.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\tools\\http_stream.cpp"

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

void c_http_stream::add_header(char const *key, char const *value)
{
	match_assert(THIS_FILE, 121, key);
	match_assert(THIS_FILE, 122, value);

	m_extra_headers.append_print("%s: \"%s\"\r\n", key, value);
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
