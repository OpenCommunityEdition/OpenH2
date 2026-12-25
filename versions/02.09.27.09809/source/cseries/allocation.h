#ifndef __ALLOCATION_H__
#define __ALLOCATION_H__
#pragma once

/* ---------- macros */

// Release versions leave out where the allocation was made and what it is for.
#ifdef DEBUG
#define ALLOCATE(size, file, line, type, subtype, name) allocate(size, file, line, type, subtype, name)
#define DEALLOCATE(pointer, file, line) deallocate(pointer, file, line)
#else
#define ALLOCATE(size, file, line, type, subtype, name) allocate(size)
#define DEALLOCATE(pointer, file, line) deallocate(pointer)
#endif

/* ---------- types */

class c_allocation_base
{
public:
	virtual void *ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name) = 0;
	virtual void DEALLOCATE(void *pointer, char const *file, long line) = 0;
};

class c_system_allocation : public c_allocation_base
{
public:
	virtual void *ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void DEALLOCATE(void *pointer, char const *file, long line);
};

class c_normal_allocation : public c_allocation_base
{
public:
	virtual void *ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void DEALLOCATE(void *pointer, char const *file, long line);
};

class c_no_allocation : public c_allocation_base
{
public:
	virtual void *ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void DEALLOCATE(void *pointer, char const *file, long line);
};

/* ---------- globals */

extern c_system_allocation *g_system_allocation;
extern c_normal_allocation *g_normal_allocation;
extern c_no_allocation *g_no_allocation;

#endif // __ALLOCATION_H__
