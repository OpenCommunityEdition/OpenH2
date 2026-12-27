#ifndef __FILE_HELPERS_H__
#define __FILE_HELPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"

/* ---------- classes */

class c_file_finder
{
public:
	c_file_finder(unsigned long flags, file_reference const *starting_directory);
	~c_file_finder();

	bool next(file_reference *out_file_reference, file_last_modification_date *out_modification_date);

private:
	find_file_data m_find_file_data;
};

#endif // __FILE_HELPERS_H__
