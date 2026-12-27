/* ---------- headers */

#include "cseries/cseries.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_type_collection.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\simulation_type_collection.cpp"

/* ---------- public code */

void c_simulation_type_collection::clear_types()
{
	m_entity_type_count = NONE;
	csmemset(m_entity_definitions, 0, sizeof(m_entity_definitions));
	m_event_type_count = NONE;
	csmemset(m_event_definitions, 0, sizeof(m_event_definitions));
}

void c_simulation_type_collection::finish_types(long entity_type_count, long event_type_count)
{
	match_assert(THIS_FILE, 41, entity_type_count<=k_simulation_entity_type_maximum_count);
	match_assert(THIS_FILE, 42, m_entity_type_count==NONE);
	m_entity_type_count = entity_type_count;

	for (long entity_type = 0; entity_type < k_simulation_entity_type_maximum_count; entity_type++)
	{
		match_assert(THIS_FILE, 47, (entity_type<m_entity_type_count) == (m_entity_definitions[entity_type]!=NULL));
	}

	match_assert(THIS_FILE, 55, event_type_count<=k_simulation_event_type_maximum_count);
	match_assert(THIS_FILE, 56, m_event_type_count==NONE);
	m_event_type_count = event_type_count;

	for (long event_type = 0; event_type < k_simulation_event_type_maximum_count; event_type++)
	{
		match_assert(THIS_FILE, 61, (event_type<m_event_type_count) == (m_event_definitions[event_type]!=NULL));
	}
}

void c_simulation_type_collection::register_entity_definition(long entity_type, c_simulation_entity_definition *entity_definition)
{
	match_assert(THIS_FILE, 73, entity_type>=0 && entity_type<k_simulation_entity_type_maximum_count);
	match_assert(THIS_FILE, 74, entity_definition!=NULL);

	match_assert(THIS_FILE, 77, entity_definition->entity_type()==entity_type);
	match_assert(THIS_FILE, 78, entity_definition->entity_type_name()!=NULL);
	match_assert(THIS_FILE, 79, entity_definition->state_data_size()<=k_simulation_entity_maximum_state_data_size);
	match_assert(THIS_FILE, 80, entity_definition->creation_data_size()<=k_simulation_entity_maximum_creation_data_size);
	match_assert(THIS_FILE, 81, entity_definition->update_flag_count()<=k_simulation_entity_maximum_update_flag_count);
	match_assert(THIS_FILE, 82, (entity_definition->initial_update_mask()&~MASK(entity_definition->update_flag_count()))==0);

	match_assert(THIS_FILE, 85, m_entity_type_count==NONE);
	match_assert(THIS_FILE, 86, m_entity_definitions[entity_type]==NULL);
	m_entity_definitions[entity_type] = entity_definition;
}

long c_simulation_type_collection::get_entity_definition_count() const
{
	match_assert(THIS_FILE, 96, m_entity_type_count>=0);
	return m_entity_type_count;
}

c_simulation_entity_definition *c_simulation_type_collection::get_entity_definition(long entity_type) const
{
	match_assert(THIS_FILE, 106, entity_type>=0 && entity_type<m_entity_type_count);
	c_simulation_entity_definition *entity_definition = m_entity_definitions[entity_type];

	match_assert(THIS_FILE, 109, entity_definition!=NULL);
	match_assert(THIS_FILE, 110, entity_definition->entity_type()==entity_type);
	return entity_definition;
}

char const *c_simulation_type_collection::get_entity_type_name(long entity_type) const
{
	char const *type_name = "unknown";
	if (entity_type >= 0 && entity_type < m_entity_type_count)
	{
		c_simulation_entity_definition *entity_definition = get_entity_definition(entity_type);
		type_name = entity_definition->entity_type_name();
	}
	return type_name;
}

void c_simulation_type_collection::register_event_definition(long event_type, c_simulation_event_definition *event_definition)
{
	match_assert(THIS_FILE, 136, event_type>=0 && event_type<k_simulation_event_type_maximum_count);
	match_assert(THIS_FILE, 137, event_definition!=NULL);

	match_assert(THIS_FILE, 140, event_definition->event_type()==event_type);
	match_assert(THIS_FILE, 141, event_definition->event_type_name()!=NULL);
	match_assert(THIS_FILE, 142, event_definition->payload_size()<=k_simulation_event_maximum_payload_size);
	match_assert(THIS_FILE, 143, event_definition->number_of_entity_references()<=k_simulation_event_maximum_entity_references);
	match_assert(THIS_FILE, 144, !event_definition->reference_delays_entity_deletion() || event_definition->number_of_entity_references()>0);

	match_assert(THIS_FILE, 147, m_event_type_count==NONE);
	match_assert(THIS_FILE, 148, m_event_definitions[event_type]==NULL);
	m_event_definitions[event_type] = event_definition;
}

long c_simulation_type_collection::get_event_definition_count() const
{
	match_assert(THIS_FILE, 158, m_event_type_count>=0);
	return m_event_type_count;
}

c_simulation_event_definition *c_simulation_type_collection::get_event_definition(long event_type) const
{
	match_assert(THIS_FILE, 168, event_type>=0 && event_type<m_event_type_count);
	c_simulation_event_definition *event_definition = m_event_definitions[event_type];

	match_assert(THIS_FILE, 171, event_definition!=NULL);
	match_assert(THIS_FILE, 172, event_definition->event_type()==event_type);
	return event_definition;
}

char const *c_simulation_type_collection::get_event_type_name(long event_type) const
{
	char const *type_name = "unknown";
	if (event_type >= 0 && event_type < m_event_type_count)
	{
		c_simulation_event_definition *event_definition = get_event_definition(event_type);
		type_name = event_definition->event_type_name();
	}
	return type_name;
}
