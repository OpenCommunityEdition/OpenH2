#ifndef __TAG_FIELD_SCAN_H__
#define __TAG_FIELD_SCAN_H__
#pragma once

/* ---------- constants */

enum
{
	TAG_FIELD_SCAN_STACK_SIZE = 16,
	TAG_FIELD_TYPE_BIT_VECTOR_SIZE = 2
};

enum
{
	/* return the fields of type struct instead of their contents */
	_tag_field_scan_structs_bit = 0,
	NUMBER_OF_TAG_FIELD_SCAN_FLAGS
};

/* ---------- forward declarations */

struct tag_field;

/* ---------- types */

struct tag_field_scan_stack_element
{
	tag_field const *fields;
	short field_index;
	short count;
};

struct tag_field_scan_state
{
	tag_field const *fields;
	void const *base_address;
	unsigned long flags;
	unsigned long type_masks[TAG_FIELD_TYPE_BIT_VECTOR_SIZE];
	short field_index;
	long size;
	long offset;
	bool done;
	short stack_index;
	tag_field_scan_stack_element stack[TAG_FIELD_SCAN_STACK_SIZE];

	/* the result of the scan */
	tag_field const *field;
	void *address;
};

/* ---------- prototypes */

void tag_field_scan_state_new(tag_field_scan_state *state, tag_field const *fields, void const *address);
void tag_field_scan_state_add_field_type(tag_field_scan_state *state, short field_type);
void tag_field_scan_state_add_all_field_types(tag_field_scan_state *state);
bool tag_field_scan(tag_field_scan_state *state);

#endif // __TAG_FIELD_SCAN_H__
