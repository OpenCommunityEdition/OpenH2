#ifndef __TAG_FILE_CACHE_WRITER_H__
#define __TAG_FILE_CACHE_WRITER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- classes */

/* Tags write their resources with it. The file that is written is a cache file, or the file of a tag that is reloaded.
Only write_data() is used by code we know: the names and arguments of the other two are guesses. */
class c_tag_file_cache_writer
{
public:
	virtual void *allocate(long size)
	{
		return NULL;
	}

	virtual void *read_data(long offset, long size)
	{
		return NULL;
	}

	virtual bool write_data(long section, void const *address, long size, unsigned long *offset) = 0;
};

#endif // __TAG_FILE_CACHE_WRITER_H__
