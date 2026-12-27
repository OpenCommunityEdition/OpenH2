/* ---------- headers */

#include "stdafx.h"
#include "sapien/single_block_element_field_extractor.h"

#include "math/real_math.h"
#include "sapien/editor_can_edit.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE ".\\single_block_element_field_extractor.cpp"

/* ---------- prototypes */

/* in editor_scenario_palette.cpp, which keeps the sizes it has calculated */
__int64 editor_get_max_element_size(tag_block_definition const *definition);

static long get_first_element_index(void);

/* ---------- code */

void c_single_block_element_field_extractor::reset_block_interfaces()
{
	tag_block *block = (tag_block *)offset_pointer(parent->get_address(), m_block_offset);

	if (m_element_index_proc == get_first_element_index && !block->count)
	{
		tag_block_resize(block, 1);
	}

	m_block_interface.reset_block(block);
	m_element_interface.reset_index(m_element_index_proc());
}

void c_single_block_element_field_extractor::initialize_for_new_map()
{
	reset_block_interfaces();
	field_extractor_base::initialize_for_new_map();
}

void c_single_block_element_field_extractor::reset()
{
	reset_block_interfaces();
	field_extractor_base::reset();
}

tag_block_interface *c_single_block_element_field_extractor::resolve_block_reference(tag_block_definition const *definition)
{
	return m_element_interface.resolve_block_reference(definition);
}

tag_block_interface *c_single_block_element_field_extractor::get_tag_block()
{
	return &m_element_interface;
}

tag_field const *c_single_block_element_field_extractor::get_fields()
{
	return m_block_definition->current_field_set->field_ptr;
}

void *c_single_block_element_field_extractor::get_address()
{
	long element_index = m_element_index_proc();

	if (IN_RANGE(element_index, 0, m_element_interface.get_parent()->count() - 1))
	{
		return m_element_interface.get_element(0);
	}

	return NULL;
}

__int64 c_single_block_element_field_extractor::get_tag_offset()
{
	long element_index = m_element_index_proc();
	__int64 tag_offset;

	if (IN_RANGE(element_index, 0, m_element_interface.get_parent()->count() - 1))
	{
		field_information_extractor *parent = get_parent();

		tag_offset = element_index * editor_get_max_element_size(m_element_interface.get_definition()) + parent->get_tag_offset() + m_parent_tag_offset;
	}
	else
	{
		tag_offset = NONE;
	}

	return tag_offset;
}

bool c_single_block_element_field_extractor::can_edit()
{
	return editor_can_edit_block(m_block_interface.get_tag_index(), &m_block_interface);
}

c_single_block_element_field_extractor::c_single_block_element_field_extractor(field_information_extractor *parent, long block_offset, get_element_index_proc element_index_proc) :
	field_extractor_base(parent),
	m_block_offset(block_offset),
	m_element_index_proc(element_index_proc),
	m_parent_tag_offset(0),
	m_block_definition(NULL),
	m_block_interface(parent->get_tag_block()),
	m_element_interface(&m_block_interface)
{
	/* Addresses that start at 1 instead of 0, because the scanner takes no NULL. */
	tag_field const *fields = parent->get_fields();
	tag_field_scan_state scan;

	tag_field_scan_state_new(&scan, fields, pointer_from_address(1));
	tag_field_scan_state_add_field_type(&scan, _field_block);

	match_assert(THIS_FILE, 39, m_element_index_proc);

	while (tag_field_scan(&scan))
	{
		match_assert(THIS_FILE, 43, scan.field->type==_field_block);

		tag_block_definition const *definition = (tag_block_definition const *)scan.field->definition;

		if (address_from_pointer(scan.address) == m_block_offset + 1)
		{
			m_block_definition = definition;
		}

		/* the blocks before this one lie between it and the element */
		if (!m_block_definition)
		{
			m_parent_tag_offset += editor_get_max_element_size(definition) * definition->maximum_element_count;
		}
	}

	match_assert(THIS_FILE, 57, m_block_definition);

	m_parent_tag_offset += scan.next_offset;
}

static long get_first_element_index(void)
{
	return 0;
}

c_single_block_element_field_extractor_factory::c_single_block_element_field_extractor_factory(long block_offset, get_element_index_proc element_index_proc) :
	m_element_index_proc(element_index_proc ? element_index_proc : get_first_element_index),
	m_block_offset(block_offset)
{
}

field_information_extractor *c_single_block_element_field_extractor_factory::create(field_information_extractor *parent)
{
	c_single_block_element_field_extractor *extractor = new c_single_block_element_field_extractor(parent, m_block_offset, m_element_index_proc);

	if (parent)
	{
		parent->add_child_info(extractor);
	}

	return extractor;
}
