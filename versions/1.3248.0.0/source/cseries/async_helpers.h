#ifndef __ASYNC_HELPERS_H__
#define __ASYNC_HELPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/async.h"
#include "tag_files/files.h"

/* ---------- constants */

enum e_file_open_disposition
{
	_open_disposition_open_existing = 0,
	_open_disposition_open_create_always,
	_open_disposition_create_new,
	_open_disposition_open_always,
	_open_disposition_open_always_create_directories,
	_open_disposition_truncate_existing,
	k_open_dispositions_count,
	k_open_disposition_none = NONE
};

enum
{
	_file_flag_no_buffering_bit = 0,
	_file_flag_random_access_bit,
	_file_flag_sequential_scan_bit,
	_file_flag_temporary_bit,
	_file_flag_delete_on_close_bit,
	k_file_flags_count
};

enum e_write_position_flags
{
	_write_position_flush_bit = 0,
	k_write_position_flags_count
};

typedef c_flags<e_write_position_flags, unsigned long, k_write_position_flags_count> c_write_position_flags;

/* ---------- types */

struct s_cache_file_compression_info;

struct s_compare_tasks_data
{
	s_file_handle handle;
	unsigned long offset;
	bool valid;
};

/* ---------- globals */

extern unsigned long k_maximum_async_read_size;
extern unsigned long k_maximum_async_write_size;

/* ---------- prototypes */

e_async_completion async_create_file_callback(s_async_task *in_task);
long async_create_file(wchar_t const *file_name, unsigned long desired_access, e_file_open_disposition creation_disposition, unsigned long flags_and_attributes, e_async_category category, e_async_priority priority, s_file_handle volatile *file, bool volatile *done);
e_async_completion async_copy_file_callback(s_async_task *in_task);
bool async_copy_file_from_existing_file_blocking(s_file_handle source_file, s_file_handle dest_file, e_async_category category);
long async_nb_read_position(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done);
bool async_read_position_blocking(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done);
long async_comp_read_position(s_file_handle file, s_cache_file_compression_info const *compression_info, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done);
long async_read_position(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done);
int read_file_overlapped_blocking(void *file, void *buffer, unsigned long size, unsigned long *bytes_read, unsigned long offset);
long async_write_position_ex(s_file_handle file, void *buffer, long size, unsigned long offset, c_write_position_flags flags, e_async_category category, e_async_priority priority, long volatile *bytes_written, bool volatile *done);
long async_write_position(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_written, bool volatile *done);
long async_copy_position(s_file_handle src, s_file_handle dst, void *buffer, long size, long src_offset, long dst_offset, e_async_category category, e_async_priority priority, long volatile *bytes_copied, bool volatile *done);
long async_set_file_size(s_file_handle file, long size, e_async_category category, e_async_priority priority, bool volatile *success, bool volatile *done);
long async_read_entire_file(char const *path, void *buffer, unsigned long size, unsigned long volatile *file_size, e_async_category category, e_async_priority priority, bool volatile *success, bool volatile *done);
long async_close_file(s_file_handle file, e_async_category category, e_async_priority priority, bool volatile *done);
long async_get_file_size(s_file_handle file, unsigned long volatile *file_size, e_async_category category, e_async_priority priority, bool volatile *done);
long async_flush_file(s_file_handle file, e_async_category category, e_async_priority priority, bool volatile *done);
void async_create_file_from_reference_blocking(s_file_reference *file_reference, unsigned long desired_access, e_file_open_disposition creation_disposition, unsigned long flags_and_attributes, e_async_category category, s_file_handle volatile *file);
void async_flush_file_blocking(s_file_handle file, e_async_category category);
void async_compare_tasks_start(s_compare_tasks_data *compare_task_data);
bool async_compare_tasks(s_compare_tasks_data *compare_tasks_data, e_async_completion (*callback_1)(s_async_task *), e_async_completion (*callback_2)(s_async_task *), e_async_priority async_priority_1, e_async_priority async_priority_2, s_async_task const *task_1, s_async_task const *task_2);
e_async_completion async_simple_callback_task_callback(s_async_task *in_task);
long async_queue_simple_callback(e_async_completion (*callback)(s_async_task *, void *, long), void const *data, long data_size, e_async_priority priority, bool volatile *done);

// The access modes, state names and buffer field names are inferred from the read and write paths.
enum e_async_buffer_disposition
{
	_async_buffer_create,
	_async_buffer_open_existing
};

enum e_async_buffer_access
{
	_async_buffer_access_write,
	_async_buffer_access_read,
	_async_buffer_access_read_write,
	k_async_buffer_access_count,
	k_async_buffer_access_none = NONE
};

enum e_async_buffer_state
{
	_async_buffer_state_read,
	_async_buffer_state_write,
	k_async_buffer_state_none = NONE
};

struct s_async_buffer
{
	byte *data;
	long buffer_size;
	bool externally_allocated;
	long read_offset;
	long data_size;
	long volatile bytes_transferred;
	long expected_bytes;
	bool volatile async_ready;
};

class c_allocation_base;

class c_async_buffer_set
{
public:
	c_async_buffer_set(long buffer_count);

	long get_buffer_count() const
	{
		return m_buffer_count;
	}

	void release_storage(c_allocation_base *allocator);
	void use_storage(void **storage, long buffer_count, long buffer_size);
	bool open_file(char const *file_path, e_async_buffer_access access, e_async_buffer_disposition disposition);
	bool close_file();
	void read(void *destination, long bytes_to_read, long *bytes_read);
	void initialize();
	bool ready_to_read() const;
	bool ready_to_write() const;
	bool at_end_of_file() const;
	bool io_pending();
	bool has_pending_writes();
	bool flush();
	void block_until_flushed();
	long get_file_position() const;
	bool set_file_position(long file_position);
	bool set_state(e_async_buffer_state new_state);

private:
	enum { k_maximum_buffer_count = 3 };
	bool is_open() const
	{
		return file_handle_is_valid(m_async_file_handle) && m_access >= 0 && m_access < k_async_buffer_access_count;
	}

	s_async_buffer *get_buffer(long index);
	void initialize_buffer(long index);
	void initialize_buffers();
	void async_read(long index);
	void async_write(long index);
	void prime_buffers();
	void complete_pending_async_buffer_activity();
	void swap_buffers();
	long copy_to_buffer(void const *source, long bytes_to_write);
	long copy_from_buffer(void *destination, long bytes_to_read);
	bool internal_set_state(e_async_buffer_state new_state);

	long m_buffer_count;
	c_static_array<s_async_buffer, k_maximum_buffer_count> m_buffers;
	e_async_buffer_access m_access;
	e_async_buffer_state m_state;
	s_file_handle m_async_file_handle;
	long m_async_file_position;
	long m_file_position;
	long m_file_size;
	long m_buffer_index;
	bool m_storage_initialized;
	bool m_at_end_of_file;
	bool m_fatal_error;
	bool m_flush_pending;
};

static_assert(sizeof(s_async_buffer) == 0x28, "async buffer");
static_assert(sizeof(c_async_buffer_set) == 0xA8, "async buffer set");

#endif // __ASYNC_HELPERS_H__
