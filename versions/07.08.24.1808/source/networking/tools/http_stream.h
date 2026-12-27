#ifndef __HTTP_STREAM_H__
#define __HTTP_STREAM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "tag_files/files.h"

#include <stdio.h>

/* ---------- types */

class c_http_stream
{
public:
	enum e_contents_source
	{
		_contents_source_not_set_yet = 0,
		_contents_source_buffer,
		_contents_source_file,
		k_contents_sources
	};

	c_http_stream();
	void set_source_as_buffer(byte const *contents_buffer, long contents_buffer_length);
	bool set_source_as_file(s_file_reference *contents_file);
	void set_url(char const *url);
	void set_content_type(char const *content_type);
	void set_filename(char const *filename);
	void clear_headers();
	void add_header(char const *key, char const *value);
	bool read(byte *buffer, long buffer_max_length, long *bytes_read);
	long get_position();
	void set_position(long position);
	long get_length();
	bool at_end();
	bool reset();
	static bool unit_test();

private:
	static long const k_url_size = 128;
	static long const k_http_header_size = 1024;
	static long const k_mime_header_size = 256;
	static long const k_mime_footer_size = 128;
	static long const k_content_type_length = 32;
	static long const k_extra_headers_size = 512;

	void build_headers();
	bool verify_nescessary_state_is_set();

	e_contents_source m_source_type;
	c_static_string<k_url_size> m_url;
	c_static_string<k_http_header_size> m_http_header;
	c_static_string<k_mime_header_size> m_mime_header;
	c_static_string<k_mime_footer_size> m_mime_footer;
	long m_http_header_length;
	long m_mime_header_length;
	long m_mime_footer_length;
	c_static_string<k_content_type_length> m_content_type;
	c_static_string<FILENAME_MAX> m_filename;
	c_static_string<k_extra_headers_size> m_extra_headers;
	byte const *m_contents_buffer;
	s_file_reference *m_contents_file;
	long m_contents_length;
	long m_overall_position;
};

#endif // __HTTP_STREAM_H__
