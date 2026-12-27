#ifndef __HAVOK_LISTENERS_H__
#define __HAVOK_LISTENERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/havok_referenced_object.h"

#include <hkbase/hkBase.h>
#include <hkdynamics2/collide/hkCollisionListener.h>
#include <hkdynamics2/entity/hkEntityActivationListener.h>
#include <hkdynamics2/phantom/hkPhantomOverlapListener.h>
#include <hkdynamics2/world/listener/hkWorldDeletionListener.h>
#include <hkdynamics2/world/listener/hkWorldPairwiseBackstepFilter.h>

/* ---------- constants */

#define HAVOK_LISTENERS_H "e:\\h2v\\main\\source\\physics\\havok_listeners.h"

/* ---------- forward declarations */

class c_global_material_type;
class hkCdBody;
class hkCollidable;
class hkContactPointProperties;
class hkDynamicsContactMgr;
class hkEntity;
class hkRigidBody;
class hkWorld;

/* ---------- types */

class c_entity_listener :
	public hkEntityActivationListener,
	public hkCollisionListener
{
public:
	class c_world_pairwise_backstep_filter :
		public hkWorldPairwiseBackstepFilter
	{
	public:
		c_world_pairwise_backstep_filter();

		virtual hkBool shouldBackstep(hkCollidable const &collidable_a, hkCollidable const &collidable_b) const
		{
			match_assert(HAVOK_LISTENERS_H, 79, m_entity_listener != NULL);
			return m_entity_listener->should_backstep(&collidable_a, &collidable_b);
		}

		void set_entity_listener(c_entity_listener const *entity_listener);

	private:
		c_entity_listener const *m_entity_listener;
	};

	c_entity_listener();

	virtual void entityDeactivatedCallback(hkEntity *entity);
	virtual void entityActivatedCallback(hkEntity *entity);
	virtual void contactPointAddedCallback(hkContactPointAddedEvent &event);
	virtual void contactPointRemovedCallback(hkContactPointRemovedEvent &event);
	virtual void contactProcessCallback(hkContactProcessEvent &event);

	void clear_deactivated_entity_queue();
	hkEntity *dequeue_deactivated_entity();
	void activate_deactivated_entity_queue();
	void deactivate_deactivated_entity_queue();
	bool is_deactivated_entity_queue_empty();
	hkWorldPairwiseBackstepFilter *get_world_pairwise_backstep_filter();

	static c_entity_listener *get_global_entity_listener();
	static void intialize_for_new_map();
	static void dispose_from_old_map();

private:
	virtual bool should_backstep(hkCollidable const *collidable_a, hkCollidable const *collidable_b) const;

	long add_contact_point_to_havok_component(bool reversed, real inverse_mass_scale, hkDynamicsContactMgr *dynamics_contact_mgr, hkContactPointProperties *contact_point_properties, unsigned short contact_point_id, hkCdBody const *body_a, hkCdBody const *body_b, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, hkCdBody const *contact_body);
	void calculate_contact_point_properties(real *friction, real *restitution, c_global_material_type *global_material_type_a, c_global_material_type *global_material_type_b, hkCdBody const *body_a, hkCdBody const *body_b, long havok_component_index_a, long havok_component_index_b, hkRigidBody const *rigid_body_a, hkRigidBody const *rigid_body_b);
	void queue_deactivated_entity(hkEntity *entity);

	hkArray<hkEntity *> m_deactivated_entity_array;
	long m_deactivated_entity_current_queue_index;
	bool m_deactivated_entity_queue_active;
	c_world_pairwise_backstep_filter m_world_pairwise_backstep_filter;

	static c_entity_listener *g_entity_listener;
};

class c_world_entity_listener :
	public hkCollisionListener
{
public:
	virtual void contactPointAddedCallback(hkContactPointAddedEvent &event);
	virtual void contactPointRemovedCallback(hkContactPointRemovedEvent &event);
	virtual void contactProcessCallback(hkContactProcessEvent &event);

	static c_world_entity_listener *get_global_entity_listener();
	static void intialize_for_new_map();
	static void dispose_from_old_map();

private:
	static c_world_entity_listener *g_entity_listener;
};

/* Deletes the objects that leave the broad phase. */
class c_broad_phase_border_listener :
	public hkReferencedObject,
	protected hkWorldDeletionListener,
	protected hkPhantomOverlapListener
{
public:
	c_broad_phase_border_listener(hkWorld *world);

	virtual void collidableAddedCallback(hkCollidableAddedEvent const &event);
	virtual void collidableRemovedCallback(hkCollidableRemovedEvent const &event);

protected:
	virtual void worldDeletedCallback(hkWorld *world);

	hkWorld *m_world;
};

#endif // __HAVOK_LISTENERS_H__
