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
void serialize_array(c_serializer *serializer, char const *name, array_template<T> *array)
{
	char namebuf[k_serializer_value_length];
	long count;
	long index;

	match_assert("..\\..\\source\\tool\\serialize.h", 130, serializer);
	match_assert("..\\..\\source\\tool\\serialize.h", 131, name);
	match_assert("..\\..\\source\\tool\\serialize.h", 132, array);

	csnzprintf(namebuf, sizeof(namebuf), "array %s", name);
	serializer->begin_block(namebuf);

	if (serializer->writing())
	{
		count = array->count;
	}

	serializer->serialize_long("count", &count);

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
