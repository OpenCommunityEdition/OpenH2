/* ---------- headers */

#include "cseries/cseries.h"
#include "toolbox/file_helpers.h"

/* ---------- public code */

c_file_finder::c_file_finder(unsigned long flags, file_reference const *starting_directory)
{
	find_files_start(&m_find_file_data, flags, starting_directory);
}

c_file_finder::~c_file_finder()
{
	find_files_end(&m_find_file_data);
}

bool c_file_finder::next(file_reference *out_file_reference, file_last_modification_date *out_modification_date)
{
	return find_files_next(&m_find_file_data, out_file_reference, out_modification_date);
}
