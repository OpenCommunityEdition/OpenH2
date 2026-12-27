#ifndef __SERIALIZE_H__
#define __SERIALIZE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/files.h"
#include "tool/string_parser.h"

/* ---------- constants */

enum
{
	k_serializer_value_length = 1024,
	k_serializer_line_length = 2048
};

/* ---------- classes */

/* Reads or writes named values of known types; the same code of a structure does both. */
class c_serializer
{
public:
	c_serializer(long version, bool writing)
	{
		match_assert("..\\..\\source\\tool\\serialize.h", 72, version>=0);
		m_version = version;
		m_writing = writing;
		m_error_occurred = false;
		m_block_level = 0;
	}

	~c_serializer(void)
	{
	}

	virtual void begin(void) = 0;
	virtual void read_value(char const *type, char const *name, char *value, unsigned long value_size) = 0;
	virtual void write_value(char const *type, char const *name, char const *value) = 0;
	virtual void end(void) = 0;

	void __cdecl report_error(char const *format, ...);

	void begin_block(char const *name);
	void end_block(char const *name);

	void serialize_string(char const *name, char *string, long string_length);
	void serialize_bool(char const *name, bool *value);
	void serialize_short(char const *name, short *value);
	void serialize_long(char const *name, long *value);
	void serialize_word(char const *name, word *value);
	void serialize_dword(char const *name, dword *value);
	void serialize_real(char const *name, real *value);
	void serialize_real_point2d(char const *name, real_point2d *value);
	void serialize_real_point3d(char const *name, real_point3d *value);
	void serialize_real_vector3d(char const *name, real_vector3d *value);
	void serialize_real_quaternion(char const *name, real_quaternion *value);
	void serialize_real_rectangle3d(char const *name, real_rectangle3d *value);
	void serialize_real_plane3d(char const *name, real_plane3d *value);
	void serialize_real_orientation(char const *name, real_orientation *value);
	void serialize_real_matrix4x3(char const *name, real_matrix4x3 *value);
	void serialize_file_reference(char const *name, s_file_reference *value);

	long get_version(void) const { return m_version; }
	bool writing(void) const { return m_writing; }
	bool error_occurred(void) const { return m_error_occurred; }
	long get_block_level(void) const { return m_block_level; }

protected:
	long m_version;
	bool m_writing;
	bool m_error_occurred;
	long m_block_level;
};

/* The values as lines of a text file. */
class c_file_serializer : public c_serializer
{
public:
	c_file_serializer(char const *name, s_file_reference const *file, long version, bool writing);
	~c_file_serializer(void);

	virtual void begin(void);
	virtual void read_value(char const *type, char const *name, char *value, unsigned long value_size);
	virtual void write_value(char const *type, char const *name, char const *value);
	virtual void end(void);

private:
	char m_name[k_maximum_filename_length];
	s_file_reference m_file;
	bool m_file_open;
	c_string_parser m_parser;
	char *m_file_data;
	unsigned long m_file_size;
};

#endif // __SERIALIZE_H__
