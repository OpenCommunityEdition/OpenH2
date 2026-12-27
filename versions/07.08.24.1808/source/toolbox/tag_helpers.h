#ifndef __TAG_HELPERS_H__
#define __TAG_HELPERS_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define TAG_HELPERS_H "e:\\h2v\\main\\source\\toolbox\\tag_helpers.h"

/* ---------- forward declarations */

struct tag_block_definition;

/* ---------- templates */

/* A tag_block whose elements have a type. */
template<typename t_type>
class tag_block_wrapper
{
public:
	typedef t_type *iterator;
	typedef t_type &reference;

	tag_block_wrapper() :
		block(NULL)
	{
	}

	tag_block_wrapper(tag_block *block) :
		block(block)
	{
	}

	void set_block(tag_block *new_block)
	{
		block = new_block;
	}

	tag_block *get_block() const
	{
		return block;
	}

	bool full() const
	{
		match_assert(TAG_HELPERS_H, 97, block);

		return block->count >= block->definition->maximum_element_count;
	}

	t_type &operator[](int index)
	{
		match_assert(TAG_HELPERS_H, 103, block);

		t_type *item = (t_type *)tag_block_get_element(block, index);

		match_assert(TAG_HELPERS_H, 105, item);

		return *item;
	}

	t_type const &operator[](int index) const
	{
		match_assert(TAG_HELPERS_H, 112, block);

		t_type const *item = (t_type const *)tag_block_get_element(block, index);

		match_assert(TAG_HELPERS_H, 114, item);

		return *item;
	}

	iterator begin() const
	{
		return (iterator)block->address;
	}

	iterator end() const
	{
		return begin() + block->count;
	}

	long append()
	{
		match_assert(TAG_HELPERS_H, 145, block);

		return tag_block_add_element(block);
	}

	long size() const
	{
		match_assert(TAG_HELPERS_H, 169, block);

		return block->count;
	}

	void remove(long index)
	{
		match_assert(TAG_HELPERS_H, 175, block);

		tag_block_delete_element(block, index);
	}

	tag_block *block;
};

/* ---------- structures */

/* The element of a tag that an offset belongs to: see tag_find_block_from_offset. */
struct s_tag_block_offset_result
{
	tag_block *block;
	long element_index;
	__int64 block_offset;
	__int64 element_offset;
};

/* ---------- prototypes */

/* whether a tag group is the other or one of its children */
bool tag_is_of_tag(unsigned long group_tag, unsigned long desired_group_tag);

/* ---------- classes */

/* A tag_reference with a name of its own. */
class c_auto_tag_reference : public tag_reference
{
public:
	c_auto_tag_reference(void);
	~c_auto_tag_reference(void);
};

/* Goes over the fields of one element of a block, without the blocks below it. */
class c_tag_field_scanner
{
public:
	c_tag_field_scanner(tag_field const *fields, void const *address);

	void set_scan_flags(unsigned long flags);
	void add_scan_type(short type);
	void add_all_scan_types(void);

	bool next(void);

	tag_field const *field(void) const;
	void const *address(void) const;
#ifdef TAG_BUILD
	long offset(void) const;
#endif
	char const *name(void) const;
	void const *definition(void) const;
	short type(void) const;
	unsigned long id(void) const;

private:
	tag_field_scan_state m_state;
};

/* Finds the blocks that contain fields of some types, themselves or in the blocks below them. */
class recursive_field_finder
{
public:
	recursive_field_finder(unsigned long const *valid_field_bit_vector, array_template<tag_block_definition const *> *blocks);

	void find(tag_field const *fields);

private:
	bool find_recursive(tag_field const *fields, tag_block_definition const *definition);

	array_template<tag_block_definition const *> *blocks;
	unsigned long const *valid_field_bit_vector;
};

/* Goes over the fields of a tag with all its blocks. */
class recursive_field_iterator
{
public:
	recursive_field_iterator(long tag_index);
	recursive_field_iterator(tag_field *fields, void *address);

	void add_scan_type(short type);
	void add_all_scan_types(void);
	bool next(void);
	tag_field_scan_state &get(void);
	tag_field_scan_state *get_parent(void);
	tag_field_scan_state *get_parent(tag_field_scan_state *state);

private:
	void initialize(tag_field *fields, void *address);

	array_template<tag_block_definition const *> blocks;
	array_template<tag_field_scan_state> scan_state_stack;
	array_template<long> block_indices;
	array_template<short> scan_types;
	bool blocks_found;
	long top;
};

/* ---------- prototypes */

__int64 tag_block_get_max_element_size(tag_block_definition const *definition);
bool tag_find_block_from_offset(long tag_index, __int64 tag_offset, s_tag_block_offset_result *result);

#endif // __TAG_HELPERS_H__
