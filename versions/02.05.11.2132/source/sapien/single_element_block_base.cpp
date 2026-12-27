/* ---------- headers */

#include "stdafx.h"
#include "sapien/single_element_block_base.h"
#include "sapien/generic_tag_block_interface.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "single_element_block_base.cpp"

/* ---------- code */

void *single_element_block_base::get_element(long index)
{
	match_vwarn(THIS_FILE, 33, index == 0, NULL);

	return get_element_address_internal();
}

void single_element_block_base::get_element_name(long index, char *buffer, long buffer_size) const
{
	match_vwarn(THIS_FILE, 46, index == 0, NULL);
	get_element_name_internal(buffer, buffer_size);
}

long single_element_block_base::count() const
{
	match_vwarn(THIS_FILE, 57, false, NULL);

	return 1;
}

bool single_element_block_base::full() const
{
	match_vwarn(THIS_FILE, 64, false, NULL);

	return true;
}

void single_element_block_base::delete_elements(bit_vector const &elements)
{
	match_vwarn(THIS_FILE, 71, false, NULL);
}

long single_element_block_base::duplicate_element(long index)
{
	match_vwarn(THIS_FILE, 78, false, NULL);

	return NONE;
}

long single_element_block_base::insert_element(long index)
{
	match_vwarn(THIS_FILE, 85, false, NULL);

	return NONE;
}

long single_element_block_base::add_element()
{
	match_vwarn(THIS_FILE, 92, false, NULL);

	return NONE;
}

bool single_element_block_base::swap_elements(long index0, long index1)
{
	match_vwarn(THIS_FILE, 100, false, NULL);

	return false;
}

bool single_element_block_base::resize(long count)
{
	match_vwarn(THIS_FILE, 107, false, NULL);

	return false;
}

long single_element_block_base::get_real_block_index(long index, tag_block const *block) const
{
	return NONE;
}

void single_element_block_base::add_child_block_interface(tag_block_interface *child)
{
	if (!m_child_block_interface)
	{
		child->set_sibling_block_interface(NULL);
	}

	m_child_block_interface = child;
}

void single_element_block_base::set_sibling_block_interface(tag_block_interface *sibling)
{
	match_vwarn(THIS_FILE, 140, false, NULL);
}

tag_block_interface *single_element_block_base::resolve_block_reference_on_failure(tag_block_definition const *definition)
{
	tag_block_interface *block_interface;

	for (block_interface = m_default_block_interface; block_interface; block_interface = block_interface->get_sibling_block_interface())
	{
		if (block_interface->get_definition() == definition)
		{
			break;
		}
	}

	if (!block_interface)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, get_fields(), get_element(0));
		tag_field_scan_state_add_field_type(&state, _field_block);

		while (tag_field_scan(&state))
		{
			if (state.field->definition == definition)
			{
				generic_tag_block_interface *default_block_interface = new generic_tag_block_interface(this, _dont_add_generic_block_to_parent);

				default_block_interface->reset_block((tag_block *)state.address);

				if (m_default_block_interface)
				{
					default_block_interface->set_sibling_block_interface(m_default_block_interface);
				}

				m_default_block_interface = default_block_interface;
				block_interface = default_block_interface;
				break;
			}
		}
	}

	return block_interface;
}

void single_element_block_base::reset_default_blocks()
{
	while (m_default_block_interface != NULL)
	{
		tag_block_interface *block_interface = m_default_block_interface;

		m_default_block_interface = m_default_block_interface->get_sibling_block_interface();
		delete block_interface;
	}
}

single_element_block_base::single_element_block_base() :
	m_child_block_interface(NULL),
	m_default_block_interface(NULL)
{
}

single_element_block_base::~single_element_block_base()
{
	reset_default_blocks();
}
