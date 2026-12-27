#ifndef __CLUSTER_DATA_FIELD_EXTRACTOR_H__
#define __CLUSTER_DATA_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/field_extractor_base.h"
#include "sapien/generic_tag_block_interface.h"
#include "sapien/single_element_block_interface.h"

/* ---------- classes */

/* The fields of the scenario's cluster data that belongs to the current structure bsp. */
class c_cluster_data_field_extractor : public field_extractor_base
{
public:
	c_cluster_data_field_extractor(field_information_extractor *parent);

	virtual tag_field const *get_fields();
	virtual void *get_address();
	virtual void initialize_for_new_map();
	virtual void reset();

private:
	generic_tag_block_interface m_block_interface;
	single_element_block_interface m_element_interface;
};

class c_cluster_data_field_extractor_factory : public field_extractor_factory
{
public:
	virtual field_information_extractor *create(field_information_extractor *parent);
};

#endif // __CLUSTER_DATA_FIELD_EXTRACTOR_H__
