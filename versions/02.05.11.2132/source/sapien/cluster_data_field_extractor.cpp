/* ---------- headers */

#include "stdafx.h"
#include "cluster_data_field_extractor.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- code */

static long get_valid_bsp_index(void)
{
	long bsp_index = global_structure_bsp_index_get();

	if (bsp_index == NONE)
	{
		match_vassert("cluster_data_field_extractor.cpp", 18, global_scenario_get()->cluster_data.count > 0, "global_scenario_get()->cluster_data_block.count>0");

		bsp_index = 0;
	}

	return bsp_index;
}

c_cluster_data_field_extractor::c_cluster_data_field_extractor(field_information_extractor *parent) :
	field_extractor_base(parent),
	m_block_interface(parent->get_tag_block()),
	m_element_interface(&m_block_interface)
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

void c_cluster_data_field_extractor::initialize_for_new_map()
{
	m_block_interface.reset_block(&global_scenario_get()->cluster_data);
	m_element_interface.reset_index(get_valid_bsp_index());
	field_extractor_base::initialize_for_new_map();
}

void c_cluster_data_field_extractor::reset()
{
	m_block_interface.reset_block(&global_scenario_get()->cluster_data);
	m_element_interface.reset_index(get_valid_bsp_index());
	field_extractor_base::reset();
}

field_information_extractor *c_cluster_data_field_extractor_factory::create(field_information_extractor *parent)
{
	field_information_extractor *extractor = new c_cluster_data_field_extractor(parent);

	if (parent)
	{
		parent->add_child_info(extractor);
	}

	return extractor;
}
