#ifndef __HAVOK_ENTITY_ITERATOR_H__
#define __HAVOK_ENTITY_ITERATOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class hkEntity;
class hkWorld;

/* ---------- types */

class c_havok_entity_iterator
{
public:
	enum e_iteration_type
	{
		_iteration_type_active_entities = 0,
		_iteration_type_inactive_entities,
		_iteration_type_all_entities,

		k_iteration_type_count
	};

	c_havok_entity_iterator(hkWorld *world, e_iteration_type iteration_type);
	~c_havok_entity_iterator();

#ifdef DEBUG
	static void notify_entity_activation_change();
#else
	static void notify_entity_activation_change() {}
#endif

	void begin();
	void end();
	bool next();
	hkEntity *get_entity();
	long get_object_index();

private:
	bool m_iterating;
	bool m_active_islands_processed;
	long m_island_index;
	long m_entity_index;
	hkWorld *m_world;
	e_iteration_type m_iteration_type;

	static short g_num_entity_iterators_in_use;
};

#endif // __HAVOK_ENTITY_ITERATOR_H__
