#ifndef __UPLOAD_DEBUG_H__
#define __UPLOAD_DEBUG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"

/* ---------- types */

/* A file of memory blocks: the block count, then the size, address and contents of each. */
class c_minidump_stream
{
public:
	c_minidump_stream(char const *stream_file_name);
	c_minidump_stream(char const *stream_file_name, long memory_block_count);
	~c_minidump_stream();

#ifdef TAG_BUILD
	/* empty in the tools */
	void write_memory_block_to_stream(void const *address, long block_size)
	{
	}
#else
	void write_memory_block_to_stream(void const *address, long block_size);
#endif

	long get_memory_block_count();
	void *read_memory_from_stream(long *memory_block_size_out, __int64 *address_out);

private:
	bool open_stream_for_reading();
	bool open_stream_for_writing();
	bool write_stream_header();
	bool read_stream_header();

	long m_memory_block_count;
	long m_current_memory_block_index;
	void *m_current_memory_block;
	long m_current_memory_block_size;
	__int64 m_current_address;
	s_file_reference m_stream_file_reference;
	bool m_file_reference_initialized;
	bool m_reading_from_stream;
};

/* ---------- prototypes */

/* the tools have only the four with "bug" in their name */
bool upload_debug_start(void);
bool upload_debug_complete(void);
bool upload_debug_get_output(char *buffer, long buffer_length);
bool upload_debug_create_archive(void);
void crash_text_buffer_upload_callback(void *discard);
bool write_crash_text_buffer_to_disk(void);
void upload_crash_text_buffer(void);
long upload_screenshot_start(long maximum_file_count, s_file_reference *out_file_list);
void upload_screenshot_complete(void);
long crash_user_input_get_offset(long line_index, long *out_line_index, char const *buffer, long buffer_length);
void create_and_upload_bug_files_auto_name(bool include_minidump);
void create_and_upload_bug_files(char const *bug_name);
void create_and_upload_bug_files_no_minidump(char const *bug_name);
void bug_notify_core_creation(char const *core_name, bool success);
void crash_user_input_update(char *buffer, long buffer_length, long *line_index);
#ifndef _XBOX
bool upload_debug_create_crash_archive(void);
void crash_user_input_prompt(void);
void upload_crash_files(char **arguments);
void upload_debug_launch_tool(void);
bool write_application_window_to_file(char const *file_name);
#endif

/* ---------- globals */

extern bool suppress_upload_debug;

#endif // __UPLOAD_DEBUG_H__
