#ifndef __PERSIST_H__
#define __PERSIST_H__
#pragma once

/* ---------- types */

class c_persist_stream
{
public:
	virtual bool read(void *buffer, unsigned long size) = 0;
	virtual bool write(void const *buffer, unsigned long size) = 0;
};

class c_datum_persister
{
public:
	virtual bool persist(void const *datum, c_persist_stream *persist_stream) = 0;
	virtual bool restore(void *datum, c_persist_stream *persist_stream) = 0;
};

#endif // __PERSIST_H__
