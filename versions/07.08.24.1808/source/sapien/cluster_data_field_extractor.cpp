/* ---------- headers */

#include "stdafx.h"
#include "sapien/cluster_data_field_extractor.h"

#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\cluster_data_field_extractor.cpp"

/* ---------- globals */

extern tag_block_definition scenario_cluster_data_block;

/* ---------- code */

/* The name is a guess. */
inline long get_cluster_data_index(void)
{
	match_line_base(12);

	long cluster_data_index = global_structure_bsp_index_get();

	if (cluster_data_index == NONE)
	{
		match_vassert(THIS_FILE, __LINE__Var + 6, global_scenario_get()->cluster_data.count>0, "global_scenario_get()->cluster_data_block.count>0");

		cluster_data_index = 0;
	}

	return cluster_data_index;
}

c_cluster_data_field_extractor::c_cluster_data_field_extractor(field_information_extractor *parent) :
	field_extractor_base(parent),
	m_cluster_data_interface(parent->get_tag_block()),
	m_element_interface(&m_cluster_data_interface)
{
}

tag_field const *c_cluster_data_field_extractor::get_fields()
{
	return scenario_cluster_data_block.current_field_set->field_ptr;
}

void *c_cluster_data_field_extractor::get_address()
{
	return m_element_interface.get_element(0);
}

__int64 c_cluster_data_field_extractor::get_tag_offset()
{
	return NONE;
}

void c_cluster_data_field_extractor::initialize_for_new_map()
{
	m_cluster_data_interface.reset_block(&global_scenario_get()->cluster_data);
	m_element_interface.reset_index(get_cluster_data_index());
	field_extractor_base::initialize_for_new_map();
}

void c_cluster_data_field_extractor::reset()
{
	m_cluster_data_interface.reset_block(&global_scenario_get()->cluster_data);
	m_element_interface.reset_index(get_cluster_data_index());
	field_extractor_base::reset();
}

field_information_extractor *c_cluster_data_field_extractor_factory::create(field_information_extractor *parent)
{
	c_cluster_data_field_extractor *extractor = new c_cluster_data_field_extractor(parent);

	if (parent)
	{
		parent->add_child_info(extractor);
	}

	return extractor;
}
