#ifndef __ROCKALL_HEAP_H__
#define __ROCKALL_HEAP_H__
#pragma once

/* ---------- types */

class ROCKALL_FRONT_END;

class c_rockall_heap
{
public:
	~c_rockall_heap();

	void *allocate(long size);
	void deallocate(void *pointer);
	void *reallocate(void *pointer, long new_size);
	bool verify_pointer(void *pointer);

	void *allocate_aligned(long size, long alignment_bits);
	void *reallocate_aligned(void *pointer, long size, long alignment_bits);
	void deallocate_aligned(void *pointer, long alignment_bits);
	bool verify_pointer_aligned(void *pointer);

	long get_allocation_size(void *pointer);

protected:
	c_rockall_heap(ROCKALL_FRONT_END *rockall_front_end, bool is_debug_heap);

private:
	bool can_use_default_allocation(long alignment_bits) const;
	long align_allocation_size(long size, long alignment_bits) const;

	ROCKALL_FRONT_END *m_rockall_front_end;
	long m_extant_allocation_count;
	bool m_is_debug_heap;
};

class c_capped_rockall_heap :
	public c_rockall_heap
{
public:
	c_capped_rockall_heap(long maximum_allocated_size, bool single_threaded_access);

	long get_backend_allocation_size() const;

private:
	long m_allocated_size_tracker;
};

class c_fixed_memory_rockall_heap :
	public c_rockall_heap
{
public:
	c_fixed_memory_rockall_heap(void *start_address, long size, bool single_threaded_access);

	long get_backend_allocation_size() const;

private:
	long m_allocated_page_count_tracker;
};

#endif // __ROCKALL_HEAP_H__
