#ifndef __CONNECTED_GEOMETRY_SERIALIZE_H__
#define __CONNECTED_GEOMETRY_SERIALIZE_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"
#include "tool/serialize.h"

/* ---------- forward declarations */

class connected_geometry;

/* ---------- classes */

/* Reads or writes a connected geometry as a text file. */
class c_connected_geometry_serializer : public c_file_serializer
{
public:
	c_connected_geometry_serializer(connected_geometry *geometry, s_file_reference const *file, bool writing);
	~c_connected_geometry_serializer(void);

	bool serialize(void);

private:
	connected_geometry *m_geometry;
};

/* ---------- templates */

/* The assertions place this in tool/serialize.h.
   An array as a block of its elements, each with the serialize_element() of its type. */
template<class T>
void serialize_array(c_serializer *serializer, wchar_t const *name, array_template<T> *array)
{
	wchar_t namebuf[k_serializer_value_length];
	long count;
	long index;

	match_assert("e:\\h2v\\main\\source\\h2tool\\serialize.h", 131, serializer);
	match_assert("e:\\h2v\\main\\source\\h2tool\\serialize.h", 132, name);
	match_assert("e:\\h2v\\main\\source\\h2tool\\serialize.h", 133, array);

	csnzprintf(namebuf, NUMBEROF(namebuf), L"array %s", name);
	serializer->begin_block(namebuf);

	if (serializer->writing())
	{
		count = array->count;
	}

	serializer->serialize_long(L"count", &count);

	if (!serializer->writing() && !serializer->error_occurred())
	{
		array->clear();
		array->resize(count);
	}

	for (index = 0; index < count; index++)
	{
		serialize_element(serializer, index, array->get_element(index));
	}

	serializer->end_block(namebuf);
}

#endif // __CONNECTED_GEOMETRY_SERIALIZE_H__
