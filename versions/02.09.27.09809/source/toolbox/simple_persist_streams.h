#ifndef __SIMPLE_PERSIST_STREAMS_H__
#define __SIMPLE_PERSIST_STREAMS_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"
#include "memory/persist.h"
#include "tag_files/files.h"

/* ---------- types */

struct s_persist_chunk_header
{
	unsigned long signature;
	long version;
	unsigned long size;
};

/* The names of these classes and of their functions are not known. */

/* the whole of a file */
class c_simple_file_persist_stream : public c_persist_stream
{
public:
	c_simple_file_persist_stream(char const *path, unsigned long open_flags);
	c_simple_file_persist_stream(s_file_reference const *directory, char const *name, unsigned long open_flags);
	~c_simple_file_persist_stream();

	virtual bool read(void *buffer, long size);
	virtual bool write(void const *buffer, long size);
	virtual bool move_position(long offset);
	virtual bool set_position(unsigned long position);
	virtual bool get_position(unsigned long *out_position);
	virtual bool get_total_size(unsigned long *out_total_size);

	bool close();
	bool open(unsigned long open_flags);
	bool set_total_size(unsigned long total_size);
	void get_file_reference(s_file_reference *out_file_reference) const;

	bool is_open() const
	{
		return m_open;
	}

private:
	s_file_reference m_file_reference;
	unsigned long m_position;
	bool m_open;
};

/* a part of another stream */
class c_relative_persist_stream : public c_persist_stream
{
public:
	c_relative_persist_stream(c_persist_stream *parent_stream, unsigned long parent_offset, unsigned long total_size);

	virtual bool read(void *buffer, long size);
	virtual bool write(void const *buffer, long size);
	virtual bool move_position(long offset);
	virtual bool set_position(unsigned long position);
	virtual bool get_position(unsigned long *out_position);
	virtual bool get_total_size(unsigned long *out_total_size);

private:
	c_persist_stream *m_parent_stream;
	unsigned long m_parent_offset;
	unsigned long m_total_size;
	unsigned long m_position;
};

/* an array in memory, which grows when more is written if that is allowed */
class c_dynamic_memory_persist_stream : public c_persist_stream
{
public:
	c_dynamic_memory_persist_stream(array_template<byte> *array, bool can_grow);

	virtual bool read(void *buffer, long size);
	virtual bool write(void const *buffer, long size);
	virtual bool move_position(long offset);
	virtual bool set_position(unsigned long position);
	virtual bool get_position(unsigned long *out_position);
	virtual bool get_total_size(unsigned long *out_total_size);

	bool ensure_total_size(unsigned long total_size);

private:
	array_template<byte> *m_array;
	unsigned long m_position;
	bool m_can_grow;
};

/* writes chunks with a signature, a version and a size, one after the other */
class c_persist_chunk_writer
{
public:
	c_persist_chunk_writer(c_persist_stream *persist_stream);

	c_persist_stream *begin_chunk(unsigned long signature, long version, unsigned long size);
	void end_chunk(c_persist_stream *chunk_stream);

private:
	c_persist_stream *m_persist_stream;
	unsigned long m_position;
};

class c_persist_chunk_reader
{
public:
	void read_chunks(c_persist_stream *persist_stream);

protected:
	virtual void handle_chunk(unsigned long signature, long version, c_persist_stream *chunk_stream) = 0;
};

#endif // __SIMPLE_PERSIST_STREAMS_H__
