/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_material.h"
#include "physics/havok_math.h"
#include "physics/havok_memory.h"
#include "physics/havok_memory_cleanup.h"
#include "physics/havok_simulation_island.h"
#include "simulation/game_interface/simulation_game_action.h"
#ifdef OPENH2_NATIVE
/* port: stop cleanup if an island cannot be processed as a unit. */
#include <stdexcept>
#endif

#include <hkbase/hkBase.h>
#include <hkcollide2/agent/hkCollisionAgent.h>
#include <hkcollide2/dispatch/hkCollisionDispatcher.h>
#include <hkcollide2/dispatch/contactmgr/hkContactMgrFactory.h>
#include <hkcollide2/filter/hkCollisionFilter.h>
#include <hkdynamics2/entity/hkRigidBody.h>
#include <hkdynamics2/world/hkSimulationIsland.h>
#include <hkdynamics2/world/hkWorld.h>
#include <hkdynamics2/world/listener/hkIslandActivationListener.h>
#include <hkdynamics2/world/listener/hkWorldPairwiseBackstepFilter.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\havok_memory_cleanup.cpp"

/* ---------- types */

class hkIslandAgentCleanupListener : public hkIslandActivationListener
{
public:
	virtual void islandActivatedCallback(hkSimulationIsland *island)
	{
		hkArray<hkCollidablePair> &collidablePairs = island->getCollisionCandidates();

		for (int i = 0; i < collidablePairs.getSize(); i++)
		{
			if (collidablePairs[i].m_collisionAgent == HK_NULL)
			{
				hkCollidable *collA = collidablePairs[i].getCollidableA();
				hkCollidable *collB = collidablePairs[i].getCollidableB();
				hkRigidBody const *rba = hkGetRigidBody(collA);
				hkRigidBody const *rbb = hkGetRigidBody(collB);
				match_assert(THIS_FILE, 49, rba!=NULL && rbb!=NULL);

				if ((island->getWorld()->getCollisionFilter() == HK_NULL) ||
					(island->getWorld()->getCollisionFilter()->isCollisionEnabled(*collA, *collB)))
				{
					hkContactMgrFactory *factory = island->getWorld()->getCollisionInput()->m_dispatcher->getContactMgrFactory(rba->getMaterial().getResponseType(), rbb->getMaterial().getResponseType());
					hkContactMgr *mgr = factory->createContactMgr(*collA, *collB, *island->getWorld()->getCollisionInput());

					collidablePairs[i].m_collisionAgent = island->getWorld()->getCollisionInput()->m_dispatcher->getNewCollisionAgent(*collA, *collB, *island->getWorld()->getCollisionInput(), mgr);
					if (collidablePairs[i].m_collisionAgent == HK_NULL || collidablePairs[i].m_collisionAgent->getContactMgr() == HK_NULL)
					{
						collidablePairs[i].m_collisionAgent = HK_NULL;
						mgr->cleanup();
					}
					else
					{
						hkRigidBody const *rba = hkGetRigidBody(collA);
						hkRigidBody const *rbb = hkGetRigidBody(collB);
						match_assert(THIS_FILE, 73, rba!=NULL && rbb!=NULL);

						if (((rba->getMotionType() == hkRigidBodyCinfo::MOTION_KEYFRAMED) || rba->isFixed()) &&
							((rbb->getMotionType() == hkRigidBodyCinfo::MOTION_KEYFRAMED) || rbb->isFixed()))
						{
							collidablePairs[i].m_internalData = -1;
						}
						else if (island->getWorld()->getPairwiseBackstepFilter()->shouldBackstep(*collA, *collB))
						{
							collidablePairs[i].m_internalData = 0;
						}
						else
						{
							collidablePairs[i].m_internalData = -1;
						}
					}
				}
				else
				{
					collidablePairs[i].m_collisionAgent = HK_NULL;
				}
			}
		}

		hkArray<hkEntity *> const &islandEntities = island->getEntities();

		for (int j = 0; j < islandEntities.getSize(); j++)
		{
			if (static_cast<hkRigidBody *>(islandEntities[j])->getDeactivator()->getRigidBodyDeactivatorType() == hkRigidBodyCinfo::DEACTIVATOR_NEVER)
			{
				static_cast<hkRigidBody *>(islandEntities[j])->setDeactivator(hkRigidBodyCinfo::DEACTIVATOR_SPATIAL);
			}
		}
	}

	virtual void islandDeactivatedCallback(hkSimulationIsland *island)
	{
		hkArray<hkCollidablePair> &collidablePairs = island->getCollisionCandidates();

		for (int i = 0; i < collidablePairs.getSize(); i++)
		{
			if (hkGetRigidBody(collidablePairs[i].getCollidableA())->isFixed() || hkGetRigidBody(collidablePairs[i].getCollidableB())->isFixed())
			{
				if (collidablePairs[i].m_collisionAgent)
				{
					hkContactMgr *mgr = collidablePairs[i].m_collisionAgent->getContactMgr();
					collidablePairs[i].m_collisionAgent->cleanup();
					mgr->cleanup();
				}
				collidablePairs[i].m_collisionAgent = HK_NULL;
			}
		}

		hkArray<hkEntity *> const &islandEntities = island->getEntities();

		for (int j = 0; j < islandEntities.getSize(); j++)
		{
			if (static_cast<hkRigidBody *>(islandEntities[j])->getDeactivator()->getRigidBodyDeactivatorType() == hkRigidBodyCinfo::DEACTIVATOR_SPATIAL)
			{
				static_cast<hkRigidBody *>(islandEntities[j])->setDeactivator(hkRigidBodyCinfo::DEACTIVATOR_NEVER);
			}
		}
	}
};

struct s_havok_simulation_island_cleanup_globals
{
	s_havok_simulation_island_cleanup_globals()
	{
		collide_starting_overflow_memory_level = 0;
		merge_starting_overflow_memory_level = 0;
		colliding_simulation_island = NULL;
		merging_simulation_island = NULL;
		simulation_island_requiring_cleanup = false;
	}

	bool simulation_island_requiring_cleanup;
	unsigned long merge_starting_overflow_memory_level;
	unsigned long collide_starting_overflow_memory_level;
	hkSimulationIsland *colliding_simulation_island;
	hkSimulationIsland *merging_simulation_island;
};

/* ---------- globals */

s_havok_simulation_island_cleanup_globals g_havok_simulation_island_cleanup_globals;

/* ---------- public code */

void __cdecl havok_notify_simulation_island_collide_start(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 185, g_havok_simulation_island_cleanup_globals.colliding_simulation_island==NULL);
	g_havok_simulation_island_cleanup_globals.colliding_simulation_island = simulation_island;
	g_havok_simulation_island_cleanup_globals.collide_starting_overflow_memory_level = havok_get_overflow_memory_usage();
}

void __cdecl havok_notify_simulation_island_collide_end(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 196, g_havok_simulation_island_cleanup_globals.colliding_simulation_island==simulation_island);
	g_havok_simulation_island_cleanup_globals.colliding_simulation_island = NULL;

	unsigned long overflow_memory_used = havok_get_overflow_memory_usage() - g_havok_simulation_island_cleanup_globals.collide_starting_overflow_memory_level;
	if (overflow_memory_used != 0)
	{
		static_cast<s_havok_simulation_island *>(simulation_island)->requires_cleanup = true;
		g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup = true;
	}
}

void __cdecl havok_notify_simulation_island_merge_start(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 214, g_havok_simulation_island_cleanup_globals.merging_simulation_island==NULL);
	g_havok_simulation_island_cleanup_globals.merging_simulation_island = simulation_island;
	g_havok_simulation_island_cleanup_globals.merge_starting_overflow_memory_level = havok_get_overflow_memory_usage();
}

void __cdecl havok_notify_simulation_island_merge_end(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 225, g_havok_simulation_island_cleanup_globals.merging_simulation_island==simulation_island);
	g_havok_simulation_island_cleanup_globals.merging_simulation_island = NULL;

	unsigned long overflow_memory_used = havok_get_overflow_memory_usage() - g_havok_simulation_island_cleanup_globals.merge_starting_overflow_memory_level;
	if (overflow_memory_used != 0)
	{
		static_cast<s_havok_simulation_island *>(simulation_island)->requires_cleanup = true;
		g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup = true;
	}
}

void havok_simulation_island_cleanup_resources()
{
	if (!game_in_editor() && g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup && !havok_garbage_collection_locked())
	{
		bool cleaned_up_island = false;

		havok_garbage_collection_lock(true);
#ifdef OPENH2_NATIVE
		/* port: cleanup and body rebuilds may stop before the normal unlock. */
		struct s_cleanup_lock
		{
			~s_cleanup_lock()
			{
				if (havok_garbage_collection_locked())
					havok_garbage_collection_lock(false);
			}
		} cleanup_lock;
#endif

		for (long island_type_index = 0; island_type_index < 2; island_type_index++)
		{
			hkArray<hkSimulationIsland *> const &simulation_island_array = island_type_index == 0 ? g_havok_world->getActiveSimulationIslands() : g_havok_world->getInactiveSimulationIslands();

			for (long simulation_island_index = 0; simulation_island_index < simulation_island_array.getSize(); simulation_island_index++)
			{
				hkSimulationIsland *simulation_island = simulation_island_array[simulation_island_index];

				if (static_cast<s_havok_simulation_island *>(simulation_island)->requires_cleanup)
				{
					long delete_object_indexes[128];
					long reset_object_indexes[128];
					long delete_object_count;
					long reset_object_count;

					simulation_island_index--;
					static_cast<s_havok_simulation_island *>(simulation_island)->requires_cleanup = false;
					cleaned_up_island = true;

					delete_object_count = 0;
					reset_object_count = 0;
					match_assert(THIS_FILE, 271, simulation_island->getEntities().getSize()>0);

					for (long pass_index = 0; pass_index < 2; pass_index++)
					{
						delete_object_count = 0;
						reset_object_count = 0;

						for (long entity_index = 0; entity_index < simulation_island->getEntities().getSize(); entity_index++)
						{
							hkEntity *entity = simulation_island->getEntities()[entity_index];

							if (!entity->isFixed())
							{
								long havok_component_index = havok_entity_get_havok_component_index(entity);
								long object_index = havok_component_get(havok_component_index)->get_object_index();
								object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);
								bool delete_object = pass_index > 0 || (!TEST_FLAG(_object_mask_biped, object_header->type) && !TEST_FLAG(_object_mask_machine, object_header->type));
								bool found = false;

#ifndef OPENH2_NATIVE
								/* port: check capacity after identifying duplicate objects. */
								match_assert(THIS_FILE, 291, IN_RANGE(delete_object_count, 0, static_cast<long>(NUMBEROF(delete_object_indexes))-1));
								match_assert(THIS_FILE, 292, IN_RANGE(reset_object_count, 0, static_cast<long>(NUMBEROF(reset_object_indexes))-1));
#endif

								for (long delete_index = 0; delete_index < delete_object_count; delete_index++)
								{
									if (delete_object_indexes[delete_index] == object_index)
									{
										found = true;
										break;
									}
								}

								for (long reset_index = 0; reset_index < reset_object_count; reset_index++)
								{
									if (reset_object_indexes[reset_index] == object_index)
									{
										found = true;
										break;
									}
								}

								if (!found)
								{
#ifdef OPENH2_NATIVE
									/* port: leave this island pending until its entire work list fits. */
									if (delete_object ? delete_object_count >= NUMBEROF(delete_object_indexes) :
										reset_object_count >= NUMBEROF(reset_object_indexes))
									{
										static_cast<s_havok_simulation_island *>(simulation_island)->requires_cleanup = true;
										throw std::runtime_error("Too many objects in island cleanup");
									}
#endif
									if (delete_object)
									{
										match_assert(THIS_FILE, 318, IN_RANGE(delete_object_count, 0, static_cast<long>(NUMBEROF(delete_object_indexes))-1));
										delete_object_indexes[delete_object_count] = object_index;
										delete_object_count++;
									}
									else
									{
										match_assert(THIS_FILE, 325, IN_RANGE(reset_object_count, 0, static_cast<long>(NUMBEROF(reset_object_indexes))-1));
										reset_object_indexes[reset_object_count] = object_index;
										reset_object_count++;
									}
								}
							}
						}

						if (delete_object_count > 0)
						{
							break;
						}
					}

					match_assert(THIS_FILE, 340, delete_object_count+reset_object_count > 0);
					match_assert(THIS_FILE, 341, IN_RANGE(delete_object_count, 0, static_cast<long>(NUMBEROF(delete_object_indexes))));

					for (long delete_index = 0; delete_index < delete_object_count; delete_index++)
					{
						long object_index = delete_object_indexes[delete_index];
						object_datum *object = object_get(object_index);
						bool predicted = simulation_query_object_is_predicted(object_index);

						error(_error_silent, "had to %s object (%s) due to it consuming too much memory during the collison phase at {%f, %f, %f}",
							predicted ? "disable simulation of" : "delete",
							object_describe(object_index),
							object->object.relative_position.x,
							object->object.relative_position.y,
							object->object.relative_position.z);

						if (predicted)
						{
							object->object.physics_flags.set(_object_dynamic_simulation_disabled_bit, true);
							havok_object_rebuild(object_index);
						}
						else
						{
							havok_object_delete(object_index);
							object_delete(object_index);
						}
					}

					match_assert(THIS_FILE, 364, IN_RANGE(reset_object_count, 0, static_cast<long>(NUMBEROF(reset_object_indexes))));

					for (long reset_index = 0; reset_index < reset_object_count; reset_index++)
					{
						long object_index = reset_object_indexes[reset_index];
						object_datum *object = object_get(object_index);

						error(_error_silent, "had to had to reset the physics of (%s) due to it consuming inordinate resources during the collison phase at {%f, %f, %f}",
							object_describe(object_index),
							object->object.relative_position.x,
							object->object.relative_position.y,
							object->object.relative_position.z);

						object_disconnect_from_physics(object_index);
						object_reconnect_to_physics(object_index);
					}

#ifndef OPENH2_NATIVE
					/* port: the inclusive capacity check before the reset loop also covers a full list. */
					match_assert(THIS_FILE, 377, IN_RANGE(reset_object_count, 0,static_cast<long>(NUMBEROF(reset_object_indexes))-1));
#endif
				}
			}
		}

		match_assert(THIS_FILE, 382, cleaned_up_island);

		havok_garbage_collection_lock(false);
		g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup = false;
	}
}

void havok_simulation_island_cleanup_resources_dispose_from_old_structure_bsp()
{
	g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup = false;
}

hkIslandActivationListener *havok_memory_cleanup_initialize_agent_cleanup_listener()
{
	return new hkIslandAgentCleanupListener();
}

void havok_memory_cleanup_dispose_agent_cleanup_listener(hkIslandActivationListener *agent_cleanup_listener)
{
	match_assert(THIS_FILE, 409, agent_cleanup_listener!=NULL);

	delete agent_cleanup_listener;
}
