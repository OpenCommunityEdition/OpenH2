#ifndef __EDITOR_BLOCK_FILTER_H__
#define __EDITOR_BLOCK_FILTER_H__
#pragma once

/* ---------- constants */

/* the id of a custom field whose definition is a c_editor_block_filter */
#define EDITOR_BLOCK_FILTER_ID 'cflt'

/* ---------- types */

/* Sorts the elements of a block into folders that belong to no enumeration and no block index: an element is in the
folders of all values that it has. The class name is original, the names of its functions and of this file are guesses. */
class c_editor_block_filter
{
public:
	virtual long get_value_count() = 0;
	virtual long get_value(long index) = 0;
	virtual void get_value_name(long index, wchar_t *name, unsigned long name_size) = 0;
	virtual bool element_has_value(void const *element, long value) = 0;
	virtual void element_set_value(void *element, long value) = 0;
};

#endif // __EDITOR_BLOCK_FILTER_H__
