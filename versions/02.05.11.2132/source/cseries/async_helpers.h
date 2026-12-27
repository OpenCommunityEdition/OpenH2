#ifndef __ASYNC_HELPERS_H__
#define __ASYNC_HELPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/async.h"
#include "tag_files/files.h"

/* ---------- constants */

enum file_open_disposition
{
	_open_disposition_open_existing = 0,
	_open_disposition_open_create_always,
	_open_disposition_create_new,
	_open_disposition_open_always,
	_open_disposition_truncate_existing,
	k_open_dispositions_count,
	k_open_disposition_none = NONE
};

enum
{
	_file_flag_no_buffering_bit = 0,
	_file_flag_random_access_bit,
	_file_flag_sequential_scan_bit,
	k_file_flags_count
};

enum async_copy_status
{
	_async_copy_cancelled = 0,
	_async_copy_in_progress,
	_async_copy_succeeded,
	_async_copy_failed,
	_async_copy_failed_to_open_source,
	_async_copy_failed_to_open_destination,
	_async_copy_failed_to_read,
	_async_copy_failed_to_write,

	_async_copy_first_failure = _async_copy_failed,
	_async_copy_last_failure = _async_copy_failed_to_write
};

/* ---------- types */

struct async_copy_progress
{
	short status;
	unsigned long volatile bytes_copied;
	real fraction_done;
	unsigned long volatile write_milliseconds;
	unsigned long volatile read_milliseconds;
	real read_bytes_per_millisecond;
	real write_bytes_per_millisecond;
	unsigned long total_bytes;
};

/* ---------- prototypes */

async_completion async_create_file_callback(async_task *in_task);
long async_create_file(char const *file_name, unsigned long desired_access, file_open_disposition creation_disposition, unsigned long flags_and_attributes, async_category category, async_priority priority, file_handle volatile *file, bool volatile *done);
async_completion async_background_copy_file_callback(async_task *in_task);
long async_background_copy_file(char const *src_path, void *dst_file, async_category category, async_priority priority, async_copy_progress *progress, bool const volatile *cancel, bool volatile *done);
long async_background_copy_file_from_existing_file(file_handle src_file, file_handle dst_file, async_category category, async_priority priority, async_copy_progress *progress, bool const volatile *cancel, bool volatile *done);
long async_read_position(file_handle file, void *buffer, long size, long offset, async_category category, async_priority priority, long volatile *bytes_read, bool volatile *done);
long async_write_position(file_handle file, void *buffer, long size, long offset, async_category category, async_priority priority, long volatile *bytes_written, bool volatile *done);
long async_set_file_size(file_handle file, long size, async_category category, async_priority priority, bool volatile *success, bool volatile *done);
long async_read_entire_file(char const *path, void *buffer, unsigned long size, unsigned long volatile *file_size, async_category category, async_priority priority, bool volatile *success, bool volatile *done);
long async_close_file(file_handle file, async_category category, async_priority priority, bool volatile *done);
long async_get_file_size(file_handle file, unsigned long volatile *file_size, async_category category, async_priority priority, bool volatile *done);

inline bool in_range(short const &value, async_copy_status const &minimum, async_copy_status const &maximum);

/* ---------- inline code */

inline bool in_range(short const &value, async_copy_status const &minimum, async_copy_status const &maximum)
{
	return minimum <= value && value <= maximum;
}

#endif // __ASYNC_HELPERS_H__
