#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "memory/data.h"
#include "physics/havok_component.h"
#include "physics/havok_entity_iterator.h"
#include "havok_listeners.h"

#include "objects/objects.h"
#include "havok_entity_layout.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_listeners.cpp"

c_entity_listener *c_entity_listener::get_global_entity_listener()
{
	match_assert(THIS_FILE, 498, g_entity_listener != NULL);
	return g_entity_listener;
}

void c_entity_listener::dispose_from_old_map()
{
	match_assert(THIS_FILE, 514, g_entity_listener != NULL);
	delete g_entity_listener;
	g_entity_listener = NULL;
}

c_world_entity_listener *c_world_entity_listener::get_global_entity_listener()
{
	match_assert(THIS_FILE, 584, g_entity_listener!=NULL);
	return g_entity_listener;
}

void c_world_entity_listener::intialize_for_new_map()
{
	match_assert(THIS_FILE, 592, g_entity_listener == NULL);
	g_entity_listener = new c_world_entity_listener();
}

void c_world_entity_listener::dispose_from_old_map()
{
	match_assert(THIS_FILE, 602, g_entity_listener != NULL);
	delete g_entity_listener;
	g_entity_listener = NULL;
}

void c_entity_listener::entityActivatedCallback(hkEntity *entity)
{
	c_havok_entity_iterator::notify_entity_activation_change();

	long havok_component_index = havok_entity_get_havok_component_index(entity);
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		havok_component->notify_activated(havok_component_index);
	}
}

void c_entity_listener::activate_deactivated_entity_queue()
{
	match_assert(THIS_FILE, 474, !m_deactivated_entity_queue_active);
	m_deactivated_entity_queue_active = true;
}

void c_entity_listener::deactivate_deactivated_entity_queue()
{
	m_deactivated_entity_queue_active = false;
}

bool c_entity_listener::is_deactivated_entity_queue_empty()
{
	return m_deactivated_entity_current_queue_index + 1 >= m_deactivated_entity_array.count;
}

hkWorldPairwiseBackstepFilter *c_entity_listener::get_world_pairwise_backstep_filter()
{
	return reinterpret_cast<hkWorldPairwiseBackstepFilter *>(m_world_pairwise_backstep_filter);
}

void c_world_entity_listener::contactPointRemovedCallback(hkContactPointRemovedEvent &event)
{
}

void c_world_entity_listener::contactProcessCallback(hkContactProcessEvent &event)
{
}

void c_entity_listener::entityDeactivatedCallback(hkEntity *entity)
{
	queue_deactivated_entity(entity);
	c_havok_entity_iterator::notify_entity_activation_change();

	long havok_component_index = havok_entity_get_havok_component_index(entity);
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		havok_component->notify_deactivated();
	}
}

bool c_entity_listener::should_backstep(hkCollidable const *collidable_a, hkCollidable const *collidable_b) const
{
	enum { k_motion_keyframed = 6 };
	match_assert(THIS_FILE, 387, collidable_a != NULL);
	match_assert(THIS_FILE, 388, collidable_b != NULL);

	hkRigidBody *rigid_body_a = collidable_a->type == 1 ? collidable_a->rigid_body : NULL;
	hkRigidBody *rigid_body_b = collidable_b->type == 1 ? collidable_b->rigid_body : NULL;
	bool result = false;

	if (rigid_body_a != NULL && rigid_body_b != NULL)
	{
		if (rigid_body_a->fixed || rigid_body_b->fixed ||
			rigid_body_a->motion->get_motion_type() == k_motion_keyframed ||
			rigid_body_b->motion->get_motion_type() == k_motion_keyframed)
		{
			result = true;
		}
		else
		{
			long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
			long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);

			if (havok_component_index_a != NONE && havok_component_index_b != NONE)
			{
				c_havok_component *havok_component_a = havok_component_get(havok_component_index_a);
				/* An original bug: this is component a again. */
				c_havok_component *havok_component_b = havok_component_get(havok_component_index_a);
				object_header_datum *object_header_a = DATUM_GET(object_header_data, havok_component_a->get_object_index(), object_header_datum);
				object_header_datum *object_header_b = DATUM_GET(object_header_data, havok_component_b->get_object_index(), object_header_datum);
				bool no_vehicles = object_header_a->type != _object_type_vehicle && object_header_b->type != _object_type_vehicle ? true : false;
				bool one_vehicle_only = (object_header_a->type == _object_type_vehicle || object_header_b->type == _object_type_vehicle) && object_header_a->type != object_header_b->type ? true : false;

				result = one_vehicle_only || no_vehicles;
			}
		}
	}

	return result;
}

void c_entity_listener::queue_deactivated_entity(hkEntity *entity)
{
	if (m_deactivated_entity_queue_active)
	{
		entity->reference_count++;
		s_entity_queue &queue = m_deactivated_entity_array;
		if (queue.count == (queue.capacity_and_flags & 0x7fffffff))
		{
			queue.reserve_more(sizeof(hkEntity *));
		}
		queue.entries[queue.count++] = entity;
	}
}

hkEntity *c_entity_listener::dequeue_deactivated_entity()
{
	match_assert(THIS_FILE, 446, !is_deactivated_entity_queue_empty());

	m_deactivated_entity_current_queue_index++;
	hkEntity *entity = m_deactivated_entity_array.entries[m_deactivated_entity_current_queue_index];

	match_assert(THIS_FILE, 451, entity!=NULL);
	match_vassert(THIS_FILE, 452, entity->reference_count>1 || (entity->reference_count==1&&havok_entity_get_havok_component_index(entity)==NONE), "entity->getReferenceCount()>1 || (entity->getReferenceCount()==1&&havok_entity_get_havok_component_index(entity)==NONE)");

	// As in the original queue, dropping the last reference can invalidate the returned pointer.
	if (--entity->reference_count == 0)
	{
		if (halo_managed_memory_address(entity))
		{
			entity->reference_count = 1;
		}
		else
		{
			delete entity;
		}
	}

	return entity;
}

void c_entity_listener::clear_deactivated_entity_queue()
{
	while (!is_deactivated_entity_queue_empty())
	{
		dequeue_deactivated_entity();
	}

	m_deactivated_entity_current_queue_index = NONE;
	m_deactivated_entity_array.count = 0;
}
