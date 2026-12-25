#ifndef __SIMULATION_TYPE_COLLECTION_H__
#define __SIMULATION_TYPE_COLLECTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_simulation_entity_type_bits = 5,
	k_simulation_event_type_bits = 5,
	k_simulation_entity_type_maximum_count = 32,
	k_simulation_event_type_maximum_count = 32
};

/* ---------- forward declarations */

class c_simulation_entity_definition;
class c_simulation_event_definition;

/* ---------- types */

class c_simulation_type_collection
{
public:
	c_simulation_type_collection()
	{
		clear_types();
	}

	~c_simulation_type_collection()
	{
	}

	void clear_types();
	void finish_types(long entity_type_count, long event_type_count);
	void register_entity_definition(long entity_type, c_simulation_entity_definition *entity_definition);
	long get_entity_definition_count() const;
	c_simulation_entity_definition *get_entity_definition(long entity_type) const;
	char const *get_entity_type_name(long entity_type) const;
	void register_event_definition(long event_type, c_simulation_event_definition *event_definition);
	long get_event_definition_count() const;
	c_simulation_event_definition *get_event_definition(long event_type) const;
	char const *get_event_type_name(long event_type) const;

private:
	long m_entity_type_count;
	c_simulation_entity_definition *m_entity_definitions[k_simulation_entity_type_maximum_count];
	long m_event_type_count;
	c_simulation_event_definition *m_event_definitions[k_simulation_event_type_maximum_count];
};

#endif // __SIMULATION_TYPE_COLLECTION_H__
