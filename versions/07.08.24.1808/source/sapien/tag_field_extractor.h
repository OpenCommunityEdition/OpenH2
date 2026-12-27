#ifndef __TAG_FIELD_EXTRACTOR_H__
#define __TAG_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/field_extractor_base.h"
#include "sapien/root_tag_block_interface.h"

/* ---------- types */

typedef long (*get_tag_index_proc)();

/* The fields of a whole tag. */
class tag_field_extractor : public field_extractor_base
{
public:
	tag_field_extractor(field_information_extractor *parent, get_tag_index_proc tag_index_thunk, unsigned long group_tag);

	virtual long get_tag_index();
	virtual tag_field const *get_fields();
	virtual void *get_address();
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition);
	virtual tag_block_interface *get_tag_block();
	virtual __int64 get_tag_offset();
	virtual void update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selected_items);
	virtual void initialize_for_new_map();
	virtual void reset();
	virtual bool can_edit();

	virtual void set_selection(long index, bit_vector const &selected_items);

private:
	get_tag_index_proc get_tag_index_thunk;
	root_tag_block_interface root_block;
};

/* Makes the extractor of the tag that the function returns. */
class tag_field_extractor_factory : public field_extractor_factory
{
public:
	tag_field_extractor_factory(get_tag_index_proc tag_index_thunk, unsigned long group_tag);

	virtual field_information_extractor *create(field_information_extractor *parent);

private:
	get_tag_index_proc get_tag_index_thunk;
	unsigned long group_tag;
};

#endif // __TAG_FIELD_EXTRACTOR_H__
