#pragma once

class c_allocation_base
{
public:
	virtual void *allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name) = 0;
	virtual void deallocate(void *pointer, char const *file, long line) = 0;
};

class c_system_allocation : public c_allocation_base
{
public:
	virtual void *allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void deallocate(void *pointer, char const *file, long line);
};

class c_normal_allocation : public c_allocation_base
{
public:
	virtual void *allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void deallocate(void *pointer, char const *file, long line);
};

class c_no_allocation : public c_allocation_base
{
public:
	virtual void *allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void deallocate(void *pointer, char const *file, long line);
};
