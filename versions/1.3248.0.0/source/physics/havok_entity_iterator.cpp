#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/data.h"
#include "physics/havok_component.h"
#include "physics/havok_entity_iterator.h"
#include "havok_entity_layout.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_entity_iterator.cpp"

/* ---------- globals */

short c_havok_entity_iterator::g_num_entity_iterators_in_use;

/* ---------- public code */

c_havok_entity_iterator::c_havok_entity_iterator(hkWorld *world, e_iteration_type iteration_type)
{
	m_world = world;
	m_iteration_type = iteration_type;
	match_assert(THIS_FILE, 25, m_world != NULL);
	match_assert(THIS_FILE, 26, IN_RANGE(iteration_type, 0, k_iteration_type_count));
	m_iterating = false;
}

c_havok_entity_iterator::~c_havok_entity_iterator()
{
	match_vassert(THIS_FILE, 36, !m_iterating, "you must call end before finishing with this iterator");
}

void c_havok_entity_iterator::notify_entity_activation_change()
{
	match_vassert(THIS_FILE, 45, g_num_entity_iterators_in_use == 0, "there are c_havok_entity_iterator's in use.  Adding or remoing entities from the world or activating or deactivating entites won't fly right now.");
}

void c_havok_entity_iterator::begin()
{
	match_assert(THIS_FILE, 54, m_world != NULL);
	match_assert(THIS_FILE, 55, !m_iterating);
	m_active_islands_processed = false;
	m_island_index = NONE;
	m_entity_index = NONE;
	m_iterating = true;
	g_num_entity_iterators_in_use++;
}

void c_havok_entity_iterator::end()
{
	match_assert(THIS_FILE, 70, m_iterating);
	m_iterating = false;
	g_num_entity_iterators_in_use--;
}

__declspec(noinline) hkEntity *c_havok_entity_iterator::get_entity()
{
	match_assert(THIS_FILE, 82, m_iterating);
	match_assert(THIS_FILE, 83, m_world != NULL);
	match_assert(THIS_FILE, 84, m_island_index != NONE && m_entity_index != NONE);

	hkEntity *entity = NULL;
	if (!m_active_islands_processed)
	{
		entity = m_world->active_islands[m_island_index]->entities[m_entity_index];
	}
	else
	{
		entity = m_world->inactive_islands[m_island_index]->entities[m_entity_index];
	}

	return entity;
}

long c_havok_entity_iterator::get_object_index()
{
	match_assert(THIS_FILE, 102, m_iterating);

	hkEntity *entity = get_entity();
	long havok_component_index = havok_entity_get_havok_component_index(entity);
	c_havok_component *havok_component = havok_component_get(havok_component_index);

	return havok_component->get_object_index();
}

bool c_havok_entity_iterator::next()
{
	bool result = false;

	match_assert(THIS_FILE, 116, m_iterating);
	match_assert(THIS_FILE, 117, m_world != NULL);

	if (m_island_index == NONE)
	{
		m_island_index = 0;
		m_entity_index = 0;
		if (m_iteration_type == _iteration_type_inactive_entities)
		{
			m_active_islands_processed = true;
		}
	}
	else
	{
		m_entity_index++;
	}

	if (!m_active_islands_processed)
	{
		while (m_island_index < m_world->active_island_count)
		{
			if (m_entity_index < m_world->active_islands[m_island_index]->entity_count)
			{
				result = true;
				break;
			}
			else
			{
				m_island_index++;
				m_entity_index = 0;
			}
		}

		if (!result)
		{
			m_active_islands_processed = true;
			m_island_index = 0;
			m_entity_index = 0;
		}
	}

	if (m_active_islands_processed && (m_iteration_type == _iteration_type_all_entities || m_iteration_type == _iteration_type_inactive_entities))
	{
		match_assert(THIS_FILE, 165, !result);
		while (m_island_index < m_world->inactive_island_count)
		{
			if (m_entity_index < m_world->inactive_islands[m_island_index]->entity_count)
			{
				result = true;
				break;
			}
			else
			{
				m_island_index++;
				m_entity_index = 0;
			}
		}
	}

	if (result)
	{
		if (!m_active_islands_processed)
		{
			match_vassert(THIS_FILE, 188, get_entity()->isActive().value != 0, "get_entity()->isActive()");
		}
		else
		{
			match_vassert(THIS_FILE, 192, !get_entity()->isActive().value, "!get_entity()->isActive()");
		}
	}

	return result;
}
