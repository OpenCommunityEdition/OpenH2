#ifndef __SCENARIO_BLOCK_FIELD_EXTRACTOR_H__
#define __SCENARIO_BLOCK_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/block_field_extractor.h"
#include "memory/array.h"
#include "sapien/type_list_interface.h"

/* ---------- types */

enum e_object_type;
struct object_type_definition;

/* The fields of a block of the scenario whose elements are placed objects. It keeps the object of every element up to date. */
class scenario_block_field_extractor : public block_field_extractor
{
public:
	scenario_block_field_extractor(field_information_extractor *parent, long block_offset, block_constant_data const &block_data, e_object_type object_type, unsigned long group_tag);
	virtual ~scenario_block_field_extractor();

	virtual bool can_display_field(tag_field const *field);
	virtual bool can_edit_field_data(tag_field const *field, void const *data, bit_vector const &selection);
	virtual void set_selection(select_item_transaction const &transaction);
	virtual void update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selection);
	virtual void initialize_for_new_map();
	virtual void dispose_from_old_map();
	virtual void activate();
	virtual void deactivate();

	virtual bool can_display_element(long index);
	virtual void get_field_value_name(long index, tag_field const *field, long field_offset, wchar_t *name, long maximum_length);
	virtual long add_item();
	virtual void delete_selection(delete_item_transaction const &transaction);

	virtual void synchronize_objects();
	virtual long index_from_object_index(long object_index);

private:
	bool has_object_type() const;
	void synchronize_object(long index);

	e_object_type m_object_type;
	/* of the type list; NONE: the one of the object type */
	unsigned long group_tag;
	array_template<long> object_indices;
	object_type_definition *type_definition;
};

class scenario_block_field_extractor_factory : public block_field_extractor_factory
{
public:
	scenario_block_field_extractor_factory(long block_offset, e_object_type object_type, block_element_initialize_function initialize_element);
	scenario_block_field_extractor_factory(long block_offset, long unused, unsigned long group_tag, block_element_initialize_function initialize_element);

	virtual block_field_extractor *create(field_information_extractor *parent);

private:
	e_object_type m_object_type;
	unsigned long group_tag;
};

/* ---------- prototypes */

/* the type of the objects that are placed in the block, or NONE if it is another block */
e_object_type object_type_from_block_interface(tag_block_interface *block_interface);
e_object_type object_type_from_block(tag_block const *block);

long editor_get_object_index(e_object_type object_type, long scenario_datum_index);

#endif // __SCENARIO_BLOCK_FIELD_EXTRACTOR_H__
