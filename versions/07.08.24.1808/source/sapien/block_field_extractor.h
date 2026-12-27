#ifndef __BLOCK_FIELD_EXTRACTOR_H__
#define __BLOCK_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/block_field_extractor_base.h"

/* ---------- types */

struct tag_block;

typedef void (*block_element_initialize_function)(long index, void *element);
typedef void (*block_element_name_function)(tag_block *block, void *element);

/* What all extractors of a block have in common. */
struct block_constant_data
{
	tag_block_definition const *definition;
	long name_offset;
	char const *name;
	tag_field const *name_field;
	block_element_initialize_function initialize_function;
	block_element_name_function name_function;
	/* from the element that has the block to the elements of the block: see field_information_extractor::get_tag_offset */
	__int64 parent_tag_offset;
};

/* Shows and edits a block that is a field of the element of its parent. */
class block_field_extractor : public c_generic_block_field_extractor
{
public:
	block_field_extractor(field_information_extractor *parent, unsigned long active_commands, long block_offset, block_constant_data const &block_data);

	virtual __int64 get_tag_offset();
	virtual void initialize_for_new_map();
	virtual void reset();

	virtual void verify();
	virtual void initialize_new_element(long index, void *element);
	virtual tag_block_definition const *get_block_definition();

protected:
	long block_offset;
	block_constant_data const &block_data;
};

class __declspec(novtable) block_field_extractor_base_factory : public field_extractor_factory
{
public:
	virtual block_field_extractor_base *create(field_information_extractor *parent) = 0;
};

class block_field_extractor_factory : public block_field_extractor_base_factory
{
public:
	block_field_extractor_factory(unsigned long active_commands, long block_offset, block_element_initialize_function initialize_function, block_element_name_function name_function);

	virtual block_field_extractor *create(field_information_extractor *parent);

protected:
	void initialize_block_data(field_information_extractor *parent);

	unsigned long active_commands;
	long block_offset;
	block_constant_data block_data;
};

#endif // __BLOCK_FIELD_EXTRACTOR_H__
