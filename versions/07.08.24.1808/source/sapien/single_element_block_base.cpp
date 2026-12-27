/* ---------- headers */

#include "stdafx.h"
#include "sapien/single_element_block_base.h"
#include "sapien/generic_tag_block_interface.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\single_element_block_base.cpp"

/* ---------- code */

single_element_block_base::single_element_block_base() :
	m_child_block_interface(NULL),
	m_default_block_interface(NULL)
{

}

single_element_block_base::~single_element_block_base()
{
	reset_default_blocks();
}

bool single_element_block_base::is_physical_block() const
{
	return false;
}

void *single_element_block_base::get_element(long index)
{
	match_line_base(31);
	if (index != 0)
	{
		match_vwarn(THIS_FILE, __LINE__Var + 3, false, NULL);
	}

	return get_element_address_internal();
}

void single_element_block_base::get_element_name(long index, wchar_t *buffer, long buffer_size)
{
	match_line_base(44);
	if (index != 0)
	{
		match_vwarn(THIS_FILE, __LINE__Var + 3, false, NULL);
	}

	get_element_name_internal(buffer, buffer_size);
}

void single_element_block_base::get_field_value_name(long index, tag_field const *field, long field_offset, wchar_t *buffer, long buffer_size)
{
	match_line_base(61);
	if (index != 0)
	{
		match_vwarn(THIS_FILE, __LINE__Var + 3, false, NULL);
	}

	get_field_value_name_internal(field, field_offset, buffer, buffer_size);
}

long single_element_block_base::count() const
{
	return 1;
}

bool single_element_block_base::full() const
{
	match_line_base(81);
	match_vwarn(THIS_FILE, __LINE__Var + 1, false, NULL);

	return true;
}

void single_element_block_base::delete_elements(bit_vector const &elements)
{
	match_line_base(88);
	match_vwarn(THIS_FILE, __LINE__Var + 1, false, NULL);
}

long single_element_block_base::duplicate_element(long index)
{
	match_line_base(95);
	match_vwarn(THIS_FILE, __LINE__Var + 1, false, NULL);

	return NONE;
}

long single_element_block_base::insert_element(long index)
{
	match_line_base(102);
	match_vwarn(THIS_FILE, __LINE__Var + 1, false, NULL);

	return NONE;
}

long single_element_block_base::add_element()
{
	match_line_base(109);
	match_vwarn(THIS_FILE, __LINE__Var + 1, false, NULL);

	return NONE;
}

bool single_element_block_base::swap_elements(long index0, long index1)
{
	match_line_base(117);
	match_vwarn(THIS_FILE, __LINE__Var + 1, false, NULL);

	return false;
}

bool single_element_block_base::reorder_elements(long const *old_index_to_new_index_map, long count)
{
	match_line_base(125);
	match_vwarn(THIS_FILE, __LINE__Var + 1, false, NULL);

	return false;
}

bool single_element_block_base::matches_real_block(tag_block const *block) const
{
	return false;
}

long single_element_block_base::get_real_block_index(long index, tag_block const *block) const
{
	return NONE;
}

void single_element_block_base::add_child_block_interface(tag_block_interface *child)
{
	if (m_child_block_interface)
	{
		child->set_sibling_block_interface(m_child_block_interface);
	}

	m_child_block_interface = child;
}

void single_element_block_base::set_sibling_block_interface(tag_block_interface *sibling)
{
	match_line_base(158);
	match_vwarn(THIS_FILE, __LINE__Var + 1, false, NULL);
}

void single_element_block_base::remove_child_block_interface(tag_block_interface *child)
{
	tag_block_interface *block_interface = m_child_block_interface;
	tag_block_interface *previous_block_interface = NULL;

	while (block_interface && block_interface != child)
	{
		previous_block_interface = block_interface;
		block_interface = block_interface->get_sibling_block_interface();
	}

	if (block_interface)
	{
		tag_block_interface *next_block_interface = block_interface->get_sibling_block_interface();

		if (previous_block_interface)
		{
			previous_block_interface->set_sibling_block_interface(next_block_interface);
		}
		else
		{
			m_child_block_interface = next_block_interface;
		}
	}
}

tag_block_interface *single_element_block_base::get_child_block_interface()
{
	return m_child_block_interface;
}

tag_block_interface *single_element_block_base::get_sibling_block_interface()
{
	return NULL;
}

tag_block_interface *single_element_block_base::resolve_block_reference_on_failure(tag_block_definition const *definition)
{
	tag_block_interface *block_interface;

	for (block_interface = m_default_block_interface; block_interface && block_interface->get_definition() != definition; block_interface = block_interface->get_sibling_block_interface())
	{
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

void single_element_block_base::get_block_element_references(dynamic_array_wrapper<long> *out_block_element_references)
{
	long element_index = get_element_index();

	get_parent()->get_block_element_references(out_block_element_references);

	if (IN_RANGE(element_index, 0, out_block_element_references->size() - 1))
	{
		long reference_count = (*out_block_element_references)[element_index];

		out_block_element_references->resize(1);
		(*out_block_element_references)[element_index] = reference_count;
	}
}
