#ifndef __PERSIST_H__
#define __PERSIST_H__
#pragma once

/* ---------- types */

class c_persist_stream
{
public:
	virtual bool read(void *buffer, long size) = 0;
	virtual bool write(void const *buffer, long size) = 0;
	virtual bool move_position(long offset) = 0;
	virtual bool set_position(unsigned long position) = 0;
	virtual bool get_position(unsigned long *out_position) = 0;
	virtual bool get_total_size(unsigned long *out_total_size) = 0;
};

class c_datum_persister
{
public:
	virtual bool persist(void const *datum, c_persist_stream *persist_stream) = 0;
	virtual bool restore(void *datum, c_persist_stream *persist_stream) = 0;
};

#endif // __PERSIST_H__
