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
	c_file_finder(unsigned long flags, s_file_reference const *starting_directory);
	c_file_finder(unsigned long flags, s_file_reference const *starting_directory, char const *file_spec);
	~c_file_finder();

	bool next(s_file_reference *out_file_reference, s_file_last_modification_date *out_modification_date);

private:
	s_find_file_data m_find_file_data;
};

#endif // __FILE_HELPERS_H__
