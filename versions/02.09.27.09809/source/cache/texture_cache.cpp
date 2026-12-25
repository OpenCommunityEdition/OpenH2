/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/texture_cache.h"

/* ---------- globals */

static c_texture_cache_allocation texture_cache_allocation;

c_texture_cache_allocation *g_texture_cache_allocation = &texture_cache_allocation;

/* ---------- public code */

c_texture_cache_allocation::c_texture_cache_allocation() :
	m_idle_proc(NULL),
	m_termination_proc(NULL)
{
}

c_texture_cache_allocation::c_texture_cache_allocation(void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *)) :
	m_idle_proc(idle_proc),
	m_termination_proc(termination_proc)
{
}

void *c_texture_cache_allocation::ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	void *pointer = texture_cache_malloc(size, _texture_cache_allocation_more_reliable, file, line, NULL, m_idle_proc, m_termination_proc);

	return pointer;
}

void c_texture_cache_allocation::DEALLOCATE(void *pointer, char const *file, long line)
{
	texture_cache_free(pointer, file, line);
}
