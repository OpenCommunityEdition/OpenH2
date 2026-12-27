/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <process.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_collision_damage.h"
#include "physics/havok_debug.h"
#include "physics/havok_dump.h"
#include "physics/havok_memory.h"
#include "physics/havok_memory_cleanup.h"
#include "physics/havok_memory_interface.h" /* before any header of the SDK */
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/progress.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "creatures/creature_definitions.h"
#include "editor/editor_stubs.h"
#include "effects/effects.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/havok_component.h"
#include "physics/havok_constants.h"
#include "physics/havok_entity_iterator.h"
#include "physics/havok_listeners.h"
#include "physics/havok_material.h"
#include "physics/havok_math.h"
#include "physics/havok_shapes.h"
#include "physics/havok_simulation_island.h"
#include "physics/havok_utilities.h"
#include "physics/impacts.h"
#include "physics/physics_model_definitions.h"
#include "physics/physics_models.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "visibility/visibility_collection.h"

#include <float.h>
#ifdef _XBOX
#include <xmmintrin.h>
#endif

#include <exception>

#include <hkbase/hkBase.h>
#include <hkbase/basesystem/hkBaseSystem.h>
#include <hkbase\debugutil\hkMonitorCaptureStreamUtility.h>
#include <hkbase/debugutil/hkMonitorStream.h>
#include <hkbase/stream/hkOstream.h>
#include <hkbase/string/hkString.h>
#include <hkmath2/hkMath.h>
#include <hkmath2/basetypes/hkSphere.h>
#include <hkcollide2/shape/collection/hkShapeCollection.h>
#include <hkcollide2/algorithms/mopp/code/hkMoppCode.h>
#include <hkcollide2/shape/convexwelder/hkConvexWelderShape.h>
#include <hkcollide2/shape/mopp/hkMoppBvTreeShape.h>
#ifdef TAG_BUILD
#include <hkcollide2/shape/mopp/hkMoppFitToleranceRequirements.h>
#include <hkcollide2/shape/mopp/hkMoppUtility.h>
#endif
#include <hkmath2/basetypes/hkAabb.h>
#include <hkcollide2/agent/hkCollidable.h>
#include <hkcollide2/agent/hkCollisionAgentConfig.h>
#include <hkcollide2/agent/hkProcessCdPoint.h>
#include <hkcollide2/agent/bv/hkBvAgent.h>
#include <hkcollide2/agent/boxbox/hkBoxBoxAgent.h>
#include <hkcollide2/agent/bvtree/hkBvTreeAgent.h>
#include <hkcollide2/agent/bvtree/hkMoppAgent.h>
#include <hkcollide2/agent/capsulecapsule/hkCapsuleCapsuleAgent.h>
#include <hkcollide2/agent/capsuletriangle/hkCapsuleTriangleAgent.h>
#include <hkcollide2/agent/convexwelder/hkConvexConvexWelderAgent.h>
#include <hkcollide2/agent/convexwelder/hkConvexWelderAgent.h>
#include <hkcollide2/agent/convexwelder/hkSphereConvexWelderAgent.h>
#include <hkcollide2/agent/gjk/hkGskConvexConvexAgent.h>
#include <hkcollide2/agent/list/hkListAgent.h>
#include <hkcollide2/agent/multirayconvex/hkMultiRayConvexAgent.h>
#include <hkcollide2/agent/multisphere/hkMultiSphereAgent.h>
#include <hkcollide2/agent/multispheretriangle/hkMultiSphereTriangleAgent.h>
#include <hkcollide2/agent/phantom/hkPhantomAgent.h>
#include <hkcollide2/agent/shapecollection/hkShapeCollectionAgent.h>
#include <hkcollide2/agent/spherebox/hkSphereBoxAgent.h>
#include <hkcollide2/agent/spherecapsule/hkSphereCapsuleAgent.h>
#include <hkcollide2/agent/spheresphere/hkSphereSphereAgent.h>
#include <hkcollide2/agent/spheretriangle/hkSphereTriangleAgent.h>
#include <hkcollide2/agent/transform/hkTransformAgent.h>
#include <hkcollide2/dispatch/hkCollidablePair.h>
#include <hkcollide2/dispatch/hkCollisionDispatcher.h>
#include <hkcollide2/castutil/hkWorldRayCastInput.h>
#include <hkcollide2/castutil/hkWorldRayCastOutput.h>
#include <hkcollide2/shape/hkShapeRayCastInput.h>
#include <hkcollide2/shape/hkShapeRayCastOutput.h>
#include <hkdynamics2/common/hkStepInfo.h>
#include <hkdynamics2/constraint/hkConstraint.h>
#include <hkdynamics2/phantom/hkPhantom.h>
#include <hkdynamics2/world/hkSimulationIsland.h>
#include <hkdynamics2/collide/hkCollisionListener.h>
#include "physics/havok_rigid_body.h"
#include <hkcollide2/broadphase/hkBroadPhase.h>
#include <hkcollide2/filter/group/hkGroupFilter.h>
#include <hkcollide2/shape/transform/hkTransformShape.h>
#include <hkcollide2/shape/box/hkBoxShape.h>
#include <hkcollide2/shape/bv/hkBvShape.h>
#include <hkcollide2/shape/capsule/hkCapsuleShape.h>
#include <hkcollide2/shape/convexvertices/hkConvexVerticesShape.h>
#include <hkcollide2/shape/list/hkListShape.h>
#include <hkcollide2/shape/multisphere/hkMultiSphereShape.h>
#include <hkcollide2/shape/phantomcallback/hkPhantomCallbackShape.h>
#include <hkcollide2/shape/sphere/hkSphereShape.h>
#include <hkcollide2/shape/triangle/hkTriangleShape.h>
#include <hkdynamics2/phantom/hkAabbPhantom.h>
#include <hkdynamics2/phantom/hkAabbPhantomCinfo.h>
#include <hkdynamics2/phantom/hkPhantomOverlapListener.h>
#include <hkcollide2/broadphase/hkBroadPhaseCastCollector.h>
#include <hkcollide2/filter/hkCollisionFilter.h>
#include <hkdynamics2/phantom/hkSimpleShapePhantom.h>
#include <hkdynamics2/phantom/hkSimpleShapePhantomCinfo.h>
#include <hkcollide2/agent/hkCdBodyPairCollector.h>
#include <hkdynamics2/world/hkWorld.h>
#include <hkdynamics2/world/hkWorldCinfo.h>
#include <hkdynamics2/world/listener/hkIslandActivationListener.h>
#include <hkdynamics2/world/listener/hkWorldDeletionListener.h>
#include <hkdynamics2/world/listener/hkWorldPairwiseBackstepFilter.h>
#include <hkutilities2/simulation/hkClipVelocityListener.h>
#include <hkutilities2/simulation/hkConvexSweepConvexAgent.h>
#include <hkutilities2/simulation/hkConvexSweepShape.h>

/* ---------- constants */

#define THIS_FILE "..\\physics\\havok.cpp"

enum
{
	k_havok_maximum_broadphase_array_size = 1024
};

enum
{
	k_maximum_rigid_bodies_connected_to_world_count = 850
};

/* Fewer than e_havok_group has. */
enum
{
	k_havok_group_count = 12
};

enum
{
	_havok_environment_type_list = 0,
	_havok_environment_type_surface_mopp,

	k_havok_environment_type_count
};

static long const k_environement_body_user_data = 0xcabcabb0;

/* ---------- macros */

#define global_structure_physics_get() (&global_structure_bsp_get()->structure_physics)
#define BYTES_TO_KILOBYTES(bytes) ((bytes) / 1024.0f)

/* ---------- types */

/* The SDK has no header for the broadphase that hkWorld creates. */
class hk3AxisSweep :
	public hkBroadPhase
{
public:
	class hkBpNode
	{
	public:
		word min_y;
		word min_z;
		word max_y;
		word max_z;
		word min_x;
		word max_x;
		hkBroadPhaseHandle *m_handle;
	};

	class hkBpEndPoint
	{
	public:
		word m_value;
		word m_nodeIndex;
	};

	class hkBpAxis
	{
	public:
		hkArray<hkBpEndPoint> m_endPoints;
	};

	hk3AxisSweep(hkVector4 const &worldMin, hkVector4 const &worldMax, int numMarkers);
	virtual ~hk3AxisSweep();

	virtual void addObject(hkBroadPhaseHandle *object, hkAabb const &aabb, hkArray<hkBroadPhaseHandlePair> &pairsOut);
	virtual void addObjectBatch(hkArray<hkBroadPhaseHandle *> &addObjectList, hkArray<hkAabb> &addAabbList, hkArray<hkBroadPhaseHandlePair> &newPairs);
	virtual void removeObject(hkBroadPhaseHandle *object, hkArray<hkBroadPhaseHandlePair> &pairsOut);
	virtual void removeObjectBatch(hkArray<hkBroadPhaseHandle *> &removeObjectList, hkArray<hkBroadPhaseHandlePair> &delPairsOut);
	virtual void updateAabbs(hkBroadPhaseHandle *objects[], hkAabb const *aabbs, int numObjects, hkArray<hkBroadPhaseHandlePair> &addedPairs, hkArray<hkBroadPhaseHandlePair> &removedPairs);
	virtual void defragment();
	virtual void getAllAabbs(hkArray<hkAabb> &allAabbs);
	virtual void getAabb(hkBroadPhaseHandle *object, hkAabb &aabb) const;
	virtual void querySingleAabb(hkAabb const &aabb, hkArray<hkBroadPhaseHandlePair> &pairs_out) const;
	virtual void shiftAllObjects(hkVector4 const &shiftDistance, hkVector4 &effectiveShiftDistanceOut, hkArray<hkBroadPhaseHandle *> &objectsEnteringBroadphaseBorder);
	virtual void shiftBroadPhase(hkVector4 const &shiftDistance, hkVector4 &effectiveShiftDistanceOut, hkArray<hkBroadPhaseHandle *> &objectsEnteringBroadphaseBorder);
	virtual void castRay(hkCastRayInput const &input, hkBroadPhaseCastCollector *collectorBase, int collectorStriding) const;
	virtual int getAabbCacheSize();
	virtual void calcAabbCache(hkAabb const &aabb, hkBroadPhaseAabbCache *aabbCacheOut);
	virtual void castAabb(hkCastAabbInput const &input, hkBroadPhaseCastCollector &collector) const;

protected:
	hkVector4 m_offsetLow;
	hkVector4 m_offsetHigh;
	hkVector4 m_scale;
	hkArray<hkBpNode> m_nodes;
	hkBpAxis m_axis[3];
};

struct s_havok_globals
{
	s_havok_globals()
	{
		monitor_capture_stream_utility = NULL;
		environment_body = NULL;
		gamestate_disconnection_level = NONE;
		rigid_bodies_connected_to_world_count = 0;
		last_time_object_rigid_bodies_added_to_world = NONE;
		rigid_bodies_active = false;
		environment_active = true;
		disable_rebuilding_environment_mopp = false;
		garbage_collection_locked = false;
	}

	hkMonitorCaptureStreamUtility *monitor_capture_stream_utility;
	hkRigidBody *environment_body;
	long gamestate_disconnection_level;
	long rigid_bodies_connected_to_world_count;
	long last_time_object_rigid_bodies_added_to_world;
	bool rigid_bodies_active;
	bool environment_active;
	bool disable_rebuilding_environment_mopp;
	bool garbage_collection_locked;
};

struct s_havok_gamestate
{
	long havok_components_allocated;
};

/* ---------- prototypes */

static void havok_dispose_environment_rigid_bodies();
static void havok_initialize_environment_rigid_bodies();
static void havok_remove_environment_rigid_bodies_from_world();
static void havok_add_environment_rigid_bodies_to_world();
static void havok_initialize_object_rigid_bodies();
static void havok_dispose_object_rigid_bodies();
static void havok_initialize_havok_world();
static void havok_dispose_havok_world();
static void havok_build_environment_surface_mopp();
static c_environment_mopp_bv_tree_shape *havok_build_mopp(c_environment_surface_shape *environment_shape);
static void havok_set_initial_simulation_island_activity();
#ifdef DEBUG
static void havok_verify_tag_data_reference_counts();
#else
#define havok_verify_tag_data_reference_counts() ((void)0)
#endif
static void havok_object_new_internal(long object_index);
void havok_object_new_recursive(long ultimate_parent_object_index, long object_index);
static void havok_object_delete_internal(long object_index);
void havok_object_delete_recursive(long ultimate_parent_object_index, long object_index);
static void havok_make_space_for_connected_rigid_bodies(long havok_component_to_ignore_index);
static void havok_update_jumping_beans();
void havok_cleanup_large_simulation_islands();
static void havok_entity_post_update(hkEntity *entity);
static long havok_cull_objects_filter_rigid_body(e_havok_reclaim_memory_level havok_reclaim_memory_level, hkRigidBody *rigid_body, bool clean_active_halo_object, bool cull_predicted_objects, long havok_component_to_ignore_index);
static void havok_display_stats_printf(bool error_output, real_argb_color const *color, char const *format, ...);
static void havok_activate_object_neighbors(long object_index);
static void havok_register_all_agents(hkCollisionDispatcher *dispatcher);

/* ---------- globals */

extern char const *HK_KEYCODE;
extern unsigned int const HK_KEYVALUE;

char const *HK_KEYCODE = "Bungie";
unsigned int const HK_KEYVALUE = 0x880fff49;
static profile_section g_havok_profile_section = { "havok", NONE, true };

hkMoppBvTreeShape *g_breakable_surface_mopp_bv_tree;
s_havok_gamestate *g_havok_game_state;
hkWorld *g_havok_world;
hkIslandActivationListener *g_agent_cleanup_listener;
c_broad_phase_border_listener *g_broad_phase_border_listener;
static s_havok_globals g_havok_globals;
s_havok_constants g_havok_constants;
c_static_array<s_status_line, 2> g_physics_debug_status_lines;

/* ---------- code */

#ifdef DEBUG
s_havok_constants const *get_havok_constants()
{
	return &g_havok_constants;
}
#endif

s_havok_constants::s_havok_constants()
{
	havok_collision_tolerance = 0.0328f;
	havok_shape_radius = 0.01f;
	havok_environment_type = _havok_environment_type_surface_mopp;
	havok_debug_mode = _havok_debug_mode_network;
	havok_jumping_beans = false;
	havok_weld_environment = true;
	havok_enable_back_stepping = true;
	havok_enable_sweep_shapes = true;
	havok_display_stats = false;
	havok_back_step_penetration_depth = -0.00984f;
	havok_render_impacts = false;
	havok_render_collision_damage = false;
	havok_play_impact_effects = true;
	havok_play_biped_impact_effects = false;
	havok_render_shape_properties = false;
	havok_cleanup_inactive_agents = true;
}

bool havok_must_rebuild_environtment_when_tag_of_this_group_changes(unsigned long group_tag)
{
	bool must_rebuild = false;

	switch (group_tag)
	{
	case COLLISION_MODEL_DEFINITION_TAG:
	case MODEL_DEFINITION_TAG:
	case PHYSICS_MODEL_DEFINITION_TAG:
	case SCENERY_DEFINITION_TAG:
		must_rebuild = true;
		break;
	}

	return must_rebuild;
}

void havok_initialize()
{
	match_assert(THIS_FILE, 274, g_havok_game_state==NULL);
	match_assert(THIS_FILE, 275, havok_can_modify_state());

	g_havok_game_state = (s_havok_gamestate *)game_state_malloc("havok gamestate", NULL, sizeof(s_havok_gamestate));
	g_havok_game_state->havok_components_allocated = 0;

	status_lines_initialize(g_physics_debug_status_lines.get_elements(), &g_havok_constants.havok_render_shape_properties, g_physics_debug_status_lines.get_count());

	havok_shapes_initialize();
	impacts_initialize_global_allocations();
	havok_components_initialize_global_allocations();
	havok_memory_initialize_global_allocations();
	havok_memory_update_initialize();
}

void havok_dispose()
{
	match_assert(THIS_FILE, 304, havok_can_modify_state());

	havok_shapes_dispose();
	havok_memory_update_dispose();
	havok_memory_dispose_global_allocations();
	havok_components_dispose_global_allocations();
	impacts_dispose_global_allocations();

	match_assert(THIS_FILE, 318, g_havok_game_state!=NULL);
}

void havok_initialize_for_new_map()
{
	match_assert(THIS_FILE, 326, havok_can_modify_state());

	havok_shapes_initialize_for_new_map();
}

void havok_dispose_from_old_map()
{
	match_assert(THIS_FILE, 355, havok_can_modify_state());

	havok_shapes_dispose_from_old_map();
}

void havok_initialize_for_new_structure_bsp()
{
	match_assert(THIS_FILE, 387, havok_can_modify_state());
	match_assert(THIS_FILE, 391, g_havok_world==NULL);

	havok_memory_initialize();
	hkBaseSystem::init();
	impacts_initialize();
	havok_components_initialize();

	match_assert(THIS_FILE, 403, g_havok_globals.environment_body == NULL);
	g_havok_globals.gamestate_disconnection_level = 0;

	c_entity_listener::intialize_for_new_map();
	c_world_entity_listener::intialize_for_new_map();
	impacts_initialize_for_new_map();
	havok_components_initialize_for_new_map();
	havok_collision_damage_initialize_for_new_map();
	havok_debug_initialize_for_new_map();

	if (game_in_editor())
	{
		havok_shapes_initialize_for_new_map();
	}

	havok_verify_tag_data_reference_counts();

	match_assert(THIS_FILE, 432, g_havok_globals.rigid_bodies_connected_to_world_count==0);
	match_assert(THIS_FILE, 433, g_havok_globals.rigid_bodies_active==false);
	g_havok_globals.rigid_bodies_active = true;

	havok_initialize_environment_rigid_bodies();
	havok_initialize_havok_world();
	havok_set_active_memory_allocator(_memory_allocator_type_runtime);

	if (!is_havok_update_memory_initialized())
	{
		havok_memory_update_initialize();
	}

	havok_add_environment_rigid_bodies_to_world();
	havok_initialize_object_rigid_bodies();
	impacts_initialize_for_new_structure_bsp();
}

void havok_dispose_from_old_structure_bsp()
{
	bool garbage_collection_was_locked = havok_garbage_collection_locked();

	match_assert(THIS_FILE, 463, havok_can_modify_state());

	if (!garbage_collection_was_locked)
	{
		havok_garbage_collection_lock(true);
	}

	impacts_dispose_from_old_structure_bsp();
	havok_dispose_object_rigid_bodies();
	havok_set_active_memory_allocator(_memory_allocator_type_startup);
	havok_remove_environment_rigid_bodies_from_world();
	havok_dispose_havok_world();
	havok_dispose_environment_rigid_bodies();

	match_assert(THIS_FILE, 481, g_havok_globals.rigid_bodies_active==true);
	match_assert(THIS_FILE, 482, g_havok_globals.rigid_bodies_connected_to_world_count==0);
	g_havok_globals.rigid_bodies_active = false;

	havok_verify_tag_data_reference_counts();
	havok_debug_dispose_from_old_map();
	havok_collision_damage_dispose_from_old_map();
	havok_components_dispose_from_old_map();
	impacts_dispose_from_old_map();

	match_assert(THIS_FILE, 502, g_havok_globals.environment_body == NULL);
	g_havok_globals.gamestate_disconnection_level = NONE;

	c_world_entity_listener::dispose_from_old_map();
	c_entity_listener::dispose_from_old_map();
	havok_verify_tag_data_reference_counts();
	havok_components_dispose();
	impacts_dispose();
	hkBaseSystem::quit();
	havok_memory_dispose();

	match_assert(THIS_FILE, 524, g_havok_world==NULL);

	if (!garbage_collection_was_locked)
	{
		havok_garbage_collection_lock(false);
	}

	havok_simulation_island_cleanup_resources_dispose_from_old_structure_bsp();
}

#ifdef TAG_BUILD
void havok_editor_scenery_changed()
{
	match_assert(THIS_FILE, 542, game_in_editor());

	if (c_environment_surface_shape::get_environement_surface_shape_singleton() && c_environment_surface_shape::get_environement_surface_shape_singleton()->scenery_changed())
	{
		havok_remove_environment_rigid_bodies_from_world();
		havok_dispose_environment_rigid_bodies();
		havok_initialize_environment_rigid_bodies();
		havok_add_environment_rigid_bodies_to_world();
	}
}
#endif

static void havok_dispose_environment_rigid_bodies()
{
	if (g_breakable_surface_mopp_bv_tree)
	{
		match_assert(THIS_FILE, 562, g_breakable_surface_mopp_bv_tree->getReferenceCount()==1);
		g_breakable_surface_mopp_bv_tree->removeReference();
		g_breakable_surface_mopp_bv_tree = NULL;
	}

	match_assert(THIS_FILE, 570, g_havok_globals.environment_body!=NULL);
	match_assert(THIS_FILE, 571, g_havok_globals.environment_body->getReferenceCount()==1);
	g_havok_globals.environment_body->removeReference();
	g_havok_globals.environment_body = NULL;

	havok_shapes_dispose_mopp_object_index_array();
}

static void havok_initialize_environment_rigid_bodies()
{
#ifdef TAG_BUILD
	progress_new(c_string_resource(0x13a6 /* building havok representation for bsp */).c_str());
#else
	progress_new("building havok representation for bsp");
#endif

	match_assert(THIS_FILE, 590, g_havok_globals.environment_body==NULL);

	if (!g_havok_globals.disable_rebuilding_environment_mopp)
	{
		havok_shapes_initialize_mopp_object_index_array();
	}

	havok_build_environment_surface_mopp();

	match_assert(THIS_FILE, 599, g_breakable_surface_mopp_bv_tree==NULL);

	if (global_structure_bsp_get()->structure_physics.breakable_surface_mopp_code.size > 0)
	{
		class c_null_shape_collection :
			public hkShapeCollection
		{
		public:
			virtual hkShapeKey getFirstKey() const
			{
				match_unreachable(THIS_FILE, 606);
				return HK_INVALID_SHAPE_KEY;
			}

			virtual hkShapeKey getNextKey(hkShapeKey oldKey) const
			{
				match_unreachable(THIS_FILE, 607);
				return HK_INVALID_SHAPE_KEY;
			}

			virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const
			{
				match_unreachable(THIS_FILE, 608);
				return NULL;
			}
		};

		hkShapeCollection *shape_collection = new c_null_shape_collection();
		g_breakable_surface_mopp_bv_tree = new hkMoppBvTreeShape(shape_collection, mopp_code_data_get_mopp_code(&global_structure_bsp_get()->structure_physics.breakable_surface_mopp_code, 0));
		match_assert(THIS_FILE, 614, shape_collection->getReferenceCount()>0);
		shape_collection->removeReference();
	}

	progress_done();
}

static void havok_remove_environment_rigid_bodies_from_world()
{
	match_assert(THIS_FILE, 627, g_havok_globals.environment_body!=NULL);

	g_havok_globals.environment_body->removeCollisionListener(c_world_entity_listener::get_global_entity_listener());
	havok_world_remove_entity(g_havok_globals.environment_body);
}

static void havok_add_environment_rigid_bodies_to_world()
{
	match_assert(THIS_FILE, 637, g_havok_globals.environment_body!=NULL);

	havok_world_add_entity(g_havok_globals.environment_body, false);
	g_havok_globals.environment_body->addCollisionListener(c_world_entity_listener::get_global_entity_listener());
}

static void havok_initialize_object_rigid_bodies()
{
	match_assert(THIS_FILE, 648, g_havok_globals.rigid_bodies_active && g_havok_globals.environment_active);
	match_assert(THIS_FILE, 649, g_havok_component_data==NULL || g_havok_component_data->actual_count==0);

	c_object_iterator<object_datum> iterator;

	iterator.begin(0, 0);
	while (iterator.next())
	{
		object_datum *object = object_get(iterator.get_index());
		object->object.havok_component_index = NONE;
	}

	iterator.begin(0, 0);
	while (iterator.next())
	{
		object_datum *object = object_get(iterator.get_index());
		if (object->object.havok_component_index == NONE)
		{
			havok_object_new(iterator.get_index());
		}
	}

	havok_set_initial_simulation_island_activity();

#ifdef DEBUG
	{
		c_object_iterator<object_datum> local_iterator;
		long current_havok_components_allocated_count = 0;

		local_iterator.begin(0, 0);
		while (local_iterator.next())
		{
			object_datum *object = object_get(local_iterator.get_index());
			match_vassert(THIS_FILE, 688, object->object.havok_component_index==NONE || object->object.physics_flags.test(_object_allocated_havok_component_bit), "object->object.havok_component_index==NONE || TEST_FLAG(object->object.physics_flags, _object_allocated_havok_component_bit)");
			if (object->object.physics_flags.test(_object_allocated_havok_component_bit))
			{
				current_havok_components_allocated_count++;
			}
		}

		match_assert(THIS_FILE, 696, current_havok_components_allocated_count==g_havok_game_state->havok_components_allocated);
	}
#endif

	DEBUG_validate_havok_components();

	match_assert(THIS_FILE, 701, g_havok_component_data->maximum_count==c_havok_component::k_maximum_havok_component_count);
	match_assert(THIS_FILE, 702, g_havok_game_state->havok_components_allocated==g_havok_component_data->actual_count);

	g_havok_globals.last_time_object_rigid_bodies_added_to_world = game_time_get();
}

static void havok_dispose_object_rigid_bodies()
{
	match_assert(THIS_FILE, 712, g_havok_globals.rigid_bodies_active && g_havok_globals.environment_active);
	match_assert(THIS_FILE, 713, g_havok_world!=NULL);

	c_entity_listener::get_global_entity_listener()->clear_deactivated_entity_queue();
	havok_memory_garbage_collect();
	if (g_havok_world->getMergetList().getSize() > 0)
	{
		g_havok_world->getMergetList().clear();
	}

	long const k_maximum_deletion_iterations = 3;
	long deletion_iterations = 0;

	do
	{
		match_assert(THIS_FILE, 735, deletion_iterations==0);

		if (deletion_iterations >= k_maximum_deletion_iterations)
		{
			break;
		}

		c_object_iterator<object_datum> iterator;

		iterator.begin(0, 0);
		while (iterator.next())
		{
			havok_object_delete(iterator.get_index());
		}

		deletion_iterations++;
	}
	while (g_havok_component_data != NULL && g_havok_component_data->actual_count != 0);

	match_assert(THIS_FILE, 755, g_havok_component_data==NULL || g_havok_component_data->actual_count==0);

	hkStepInfo simulation_step_info;
	real timestep = 0.01f;

	match_assert(THIS_FILE, 762, g_havok_world!=NULL);

	havok_prepare_fpu_for_update();
	simulation_step_info.m_deltaTime = timestep;
	simulation_step_info.m_invDeltaTime = 1.0f / timestep;
	g_havok_world->simulate(simulation_step_info);
	havok_restore_fpu_from_update();

	match_assert(THIS_FILE, 773, g_havok_component_data==NULL || g_havok_component_data->actual_count==0);
}

static void havok_initialize_havok_world()
{
	match_assert(THIS_FILE, 781, g_havok_world==NULL);

	try
	{
		class c_group_filter :
			public hkGroupFilter
		{
		public:
			virtual hkBool isCollisionEnabled(hkCollisionInput const &input, hkCdBody const &body_a, hkCdBody const &body_b, hkShapeCollection const &collection, hkShapeKey key) const
			{
				match_assert(THIS_FILE, 795, body_a.getRootCollidable()!=NULL);
				match_assert(THIS_FILE, 796, body_b.getRootCollidable()!=NULL);

				bool phantom_shape = false;
				hkRigidBody const *rigid_body;

				if (is_havok_environment_rigid_body((hkRigidBody const *)body_a.getRootCollidable()->getOwner()))
				{
					hkShapeCollection::AllocBuffer buffer;
					hkShape const *b_shape = key != HK_INVALID_SHAPE_KEY ? collection.getChildShape(key, buffer) : body_b.getShape();
					match_assert(THIS_FILE, 805, b_shape);

					if (b_shape->getType() == HK_SHAPE_TRANSFORM)
					{
						b_shape = static_cast<hkTransformShape const *>(b_shape)->getChildShape();
					}

					if (b_shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
					{
						b_shape = static_cast<hkConvexSweepShape const *>(b_shape)->getChildShape();
					}

					if (b_shape->getType() != HK_SHAPE_COLLISION_SURFACE && is_havok_convex_shape(b_shape) && b_shape->getUserData() && PIN(b_shape->getUserData(), 1, k_maximum_havok_user_data_index) != b_shape->getUserData())
					{
						s_physics_model_primitive const *primitive = hkShape_get_primitive(b_shape);
						phantom_shape = TEST_BIT(primitive->flags, _physics_model_primitive_does_not_collide_with_fixed_bodies_bit);
					}
				}

				if (phantom_shape && (rigid_body = hkGetRigidBody(body_a.getRootCollidable())) != NULL && rigid_body->getMotionType() == hkRigidBodyCinfo::MOTION_FIXED)
				{
					return false;
				}
				else
				{
					return hkGroupFilter::isCollisionEnabled(body_a.getRootCollidable()->getCollisionFilterInfo(), body_b.getRootCollidable()->getCollisionFilterInfo());
				}
			}
		};

		hkGroupFilter *filter = new c_group_filter();
		hkWorldCinfo world_info;

		world_info.m_gravity.setZero4();

		s_structure_physics *structure_physics = &global_structure_bsp_get()->structure_physics;
		hkVector4 broadphase_pad(64.0f, 64.0f, 64.0f, 0.0f);

		hkVector4_from_real_point3d(&world_info.m_broadPhaseWorldMin, &structure_physics->structure_bounds_min);
		hkVector4_from_real_point3d(&world_info.m_broadPhaseWorldMax, &structure_physics->structure_bounds_max);
		world_info.m_broadPhaseWorldMin.sub4(broadphase_pad);
		world_info.m_broadPhaseWorldMax.add4(broadphase_pad);
		world_info.setupSolverInfo(hkWorldCinfo::SOLVER_TYPE_8ITERS_MEDIUM);
		world_info.m_collisionTolerance = get_havok_constants()->havok_collision_tolerance;
		world_info.m_backstepAllowPenetrationDepth = get_havok_constants()->havok_back_step_penetration_depth;
		world_info.m_convexManifoldDriftTolerance *= 0.328f;
		world_info.m_convexManifoldWeldTolerance *= 0.328f;
		world_info.m_convexWelderAcosTolerance = 0.995f;

		g_havok_world = new hkWorld(world_info);
		match_assert(THIS_FILE, 864, g_havok_world);

		{
			class c_axis_sweep :
				public hk3AxisSweep
			{
			public:
				c_axis_sweep(hkVector4 const &worldMin, hkVector4 const &worldMax, int numMarkers) :
					hk3AxisSweep(worldMin, worldMax, numMarkers)
				{
				}

				hkArray<hk3AxisSweep::hkBpNode> &getNodes()
				{
					return m_nodes;
				}

				hk3AxisSweep::hkBpAxis &getAxis(long dimension)
				{
					match_assert(THIS_FILE, 884, _tmpl_IN_RANGE<long>(dimension, 0, static_cast<long>(NUMBEROF(m_axis))));
					return m_axis[dimension];
				}
			};

			c_axis_sweep *sweep = static_cast<c_axis_sweep *>(g_havok_world->getBroadPhase());
			sweep->getNodes().reserve(k_havok_maximum_broadphase_array_size);
			for (long dimension = 0; dimension < 3; dimension++)
			{
				sweep->getAxis(dimension).m_endPoints.reserve(2 * k_havok_maximum_broadphase_array_size);
			}
		}

		havok_entity_set_havok_component_index(g_havok_world->getFixedRigidBody(), NONE);

		match_assert(THIS_FILE, 901, g_broad_phase_border_listener==NULL);
		g_broad_phase_border_listener = new c_broad_phase_border_listener(g_havok_world);

		if (get_havok_constants()->havok_enable_back_stepping)
		{
			g_havok_world->setPairwiseBackstepFilter(c_entity_listener::get_global_entity_listener()->get_world_pairwise_backstep_filter());
			g_havok_world->enableBackstepping(true);
			match_assert(THIS_FILE, 909, g_havok_world->getPairwiseBackstepFilter() != NULL);
		}
		else
		{
			g_havok_world->disableBackstepping();
		}

		filter->enableCollisionsUsingBitfield(0xffffffff, 0xffffffff);
		filter->disableCollisionsBetween(_havok_group_small_crates, _havok_group_creatures);
		filter->disableCollisionsBetween(_havok_group_small_crates, _havok_group_bipeds);
		filter->disableCollisionsBetween(_havok_group_small_crates, _havok_group_vehicles);
		filter->disableCollisionsBetween(_havok_group_small_crates, _havok_group_vehicle_friction_points);
		filter->disableCollisionsBetween(_havok_group_small_crates, _havok_group_vehicles_without_environment);
		filter->disableCollisionsBetween(_havok_group_creatures, _havok_group_creatures);
		filter->disableCollisionsBetween(_havok_group_creatures, _havok_group_bipeds);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_dead_bipeds);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_ragdoll_bipeds);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_bipeds);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_creatures);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_vehicles);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_vehicle_friction_points);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_small_crates);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_crates);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_vehicles_without_environment);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_dead_bipeds);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_ragdoll_bipeds);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_bipeds);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_creatures);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_vehicles);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_vehicle_friction_points);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_small_crates);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_crates);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_super_collidable_crates);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_vehicles_without_environment);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_keyframed_machines);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_machines);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_machines_without_environment);
		filter->disableCollisionsBetween(_havok_group_vehicles_without_environment, _havok_group_environment);
		filter->disableCollisionsBetween(_havok_group_keyframed_machines, _havok_group_keyframed_machines);
		filter->disableCollisionsBetween(_havok_group_keyframed_machines, _havok_group_environment);
		filter->disableCollisionsBetween(_havok_group_machines_without_environment, _havok_group_environment);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_ragdoll_bipeds);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_dead_bipeds);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_bipeds);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_vehicles);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_vehicle_friction_points);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_crates);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_super_collidable_crates);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_small_crates);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_creatures);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_keyframed_machines);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_machines);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_machines_without_environment);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_vehicles_without_environment);
		filter->disableCollisionsBetween(_havok_group_vehicle_friction_points, _havok_group_bipeds);

		g_havok_world->setCollisionFilter(filter, false);
		match_assert(THIS_FILE, 990, filter->getReferenceCount()>1);
		filter->removeReference();

		havok_register_all_agents(g_havok_world->getCollisionDispatcher());

		if (get_havok_constants()->havok_enable_sweep_shapes)
		{
			hkClipVelocityListener *clip_velocity_listener = NULL;

			clip_velocity_listener = hkClipVelocityListener::create(g_havok_world);
			match_assert(THIS_FILE, 1001, clip_velocity_listener!= NULL);
			match_assert(THIS_FILE, 1002, clip_velocity_listener->getReferenceCount() == 1);
		}

		match_assert(THIS_FILE, 1005, g_agent_cleanup_listener==NULL);

		if (get_havok_constants()->havok_cleanup_inactive_agents)
		{
			g_agent_cleanup_listener = havok_memory_cleanup_initialize_agent_cleanup_listener();
			g_havok_world->addIslandActivationListener(g_agent_cleanup_listener);
		}
		return;
	}
	catch (std::exception const &ex)
	{
		match_vassert(THIS_FILE, 1017, false, ex.what());
		throw ex;
	}
}

static void havok_dispose_havok_world()
{
	if (g_agent_cleanup_listener)
	{
		g_havok_world->removeIslandActivationListener(g_agent_cleanup_listener);
		havok_memory_cleanup_dispose_agent_cleanup_listener(g_agent_cleanup_listener);
		g_agent_cleanup_listener = NULL;
	}

	match_assert(THIS_FILE, 1032, g_havok_world!=NULL);
	match_assert(THIS_FILE, 1033, g_havok_world->getReferenceCount()==1);
	g_havok_world->removeReference();
	g_havok_world = NULL;

	match_assert(THIS_FILE, 1037, g_broad_phase_border_listener!=NULL);
	match_assert(THIS_FILE, 1038, g_broad_phase_border_listener->getReferenceCount()==1);
	g_broad_phase_border_listener->removeReference();
	g_broad_phase_border_listener = NULL;
}

void havok_save_to_game_state(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 1049, g_havok_globals.rigid_bodies_active && g_havok_globals.environment_active);

	if (!TEST_BIT(game_state_proc_flags, _dont_rebuild_havok_bit))
	{
		havok_dispose_object_rigid_bodies();
		impacts_flush();
		g_havok_globals.rigid_bodies_active = false;
	}

	if (TEST_BIT(game_state_proc_flags, _flush_physics_environment_bit))
	{
		havok_remove_environment_rigid_bodies_from_world();
		havok_dispose_environment_rigid_bodies();
		g_havok_globals.environment_active = false;
	}

	g_havok_globals.gamestate_disconnection_level++;
}

void havok_load_from_game_state(long game_state_proc_flags)
{
	g_havok_globals.gamestate_disconnection_level--;

	if (TEST_BIT(game_state_proc_flags, _flush_physics_environment_bit))
	{
		g_havok_globals.environment_active = true;
		havok_initialize_environment_rigid_bodies();
		havok_add_environment_rigid_bodies_to_world();
	}

	if (!TEST_BIT(game_state_proc_flags, _dont_rebuild_havok_bit))
	{
		g_havok_globals.rigid_bodies_active = true;
		havok_initialize_object_rigid_bodies();
	}

	match_assert(THIS_FILE, 1100, g_havok_globals.rigid_bodies_active && g_havok_globals.environment_active);
}

void havok_object_new(long object_index)
{
	match_assert(THIS_FILE, 1108, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	havok_memory_garbage_collect();
	havok_object_new_internal(object_index);
	havok_simulation_island_cleanup_resources();
	havok_memory_garbage_collect();
}

void havok_object_new_recursive(long object_index)
{
	match_assert(THIS_FILE, 1172, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	havok_memory_garbage_collect();
	havok_object_new_recursive(object_index, object_index);
	havok_simulation_island_cleanup_resources();
	havok_memory_garbage_collect();
}

void havok_object_new_recursive(long ultimate_parent_object_index, long object_index)
{
	object_datum *object = object_get(object_index);
	long child_object_index = object->object.first_child_object_index;

	if (object->object.havok_component_index == NONE)
	{
		havok_object_new(object_index);
	}

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);
		if (child_object_index == ultimate_parent_object_index)
		{
			match_vassert(THIS_FILE, 1201, false, csnzprintf(temporary, sizeof(temporary), "object %d is in a circular loop with itself", object_describe(object_index)));
			break;
		}

		havok_object_new_recursive(ultimate_parent_object_index, child_object_index);
		child_object_index = child_object->object.next_object_index;
	}
}

void havok_object_rebuild(long object_index)
{
	havok_object_rebuild(object_index, 0);
}

void havok_object_rebuild(long object_index, long flags)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1227, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		bool was_connected_to_world = havok_component->is_connected_to_world();

		match_vassert(THIS_FILE, 1234, object->object.physics_flags.test(_object_connected_to_physics_bit) || (!object->object.physics_flags.test(_object_connected_to_physics_bit)&& !was_connected_to_world), "TEST_FLAG(object->object.physics_flags, _object_connected_to_physics_bit) || (!TEST_FLAG(object->object.physics_flags, _object_connected_to_physics_bit)&& !was_connected_to_world)");

		if (was_connected_to_world)
		{
			havok_component->disconnect_from_havok_world();
		}

		havok_component->clear_rigid_bodies();
		havok_component->m_flags = flags;
		havok_component_construct_rigid_bodies(object->object.havok_component_index);

		if (was_connected_to_world)
		{
			havok_component->connect_to_havok_world();
		}
	}
}

void havok_object_delete(long object_index)
{
	match_assert(THIS_FILE, 1257, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	object_datum *object = object_get(object_index);
	bool was_connected_to_physics = object->object.physics_flags.test(_object_connected_to_physics_bit);

	if (was_connected_to_physics)
	{
		havok_memory_garbage_collect();
	}

	havok_object_delete_internal(object_index);

	if (was_connected_to_physics)
	{
		havok_simulation_island_cleanup_resources();
		havok_memory_garbage_collect();
	}
}

static void havok_object_delete_internal(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1283, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	if (object->object.havok_component_index != NONE)
	{
		match_vassert(THIS_FILE, 1287, object->object.physics_flags.test(_object_allocated_havok_component_bit), "TEST_FLAG(object->object.physics_flags, _object_allocated_havok_component_bit)");
		havok_component_delete(object->object.havok_component_index);
		object->object.havok_component_index = NONE;
	}

	havok_notify_havok_component_deleted(object_index);
}

void havok_object_delete_recursive(long object_index)
{
	match_assert(THIS_FILE, 1331, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());
	match_assert(THIS_FILE, 1332, havok_can_modify_state());

	object_datum *object = object_get(object_index);
	bool was_connected_to_physics = object->object.physics_flags.test(_object_connected_to_physics_bit);

	if (was_connected_to_physics)
	{
		havok_memory_garbage_collect();
	}

	havok_object_delete_recursive(object_index, object_index);

	if (was_connected_to_physics)
	{
		havok_simulation_island_cleanup_resources();
		havok_memory_garbage_collect();
	}
}

void havok_object_delete_recursive(long ultimate_parent_object_index, long object_index)
{
	object_datum *object = object_get(object_index);
	long child_object_index = object->object.first_child_object_index;

	havok_object_delete_internal(object_index);

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);
		if (child_object_index == ultimate_parent_object_index)
		{
			match_vassert(THIS_FILE, 1314, false, csnzprintf(temporary, sizeof(temporary), "object %d is in a circular loop with itself", object_describe(object_index)));
			break;
		}

		havok_object_delete_recursive(ultimate_parent_object_index, child_object_index);
		child_object_index = child_object->object.next_object_index;
	}
}

static void havok_object_new_internal(long object_index)
{
	object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);

	if (TEST_MASK(FLAG(object_header->type), _object_mask_unit | _object_mask_machine | _object_mask_crate | _object_mask_creature) && !TEST_BIT(object_header->flags, _object_header_being_deleted_bit))
	{
		object_header_datum *ultimate_parent_object_header = DATUM_GET(object_header_data, object_get_ultimate_parent(object_index), object_header_datum);

		object_header->datum->object.physics_flags.set(_object_has_havok_shape_phantoms_bit, false);

		if (ultimate_parent_object_header->cluster_index != NONE)
		{
			object_datum *object = object_header->datum;

			if (g_havok_globals.rigid_bodies_active)
			{
				match_assert(THIS_FILE, 1142, object->object.havok_component_index==NONE);

				object->object.havok_component_index = havok_component_new(object_index);
				havok_component_construct_rigid_bodies(object->object.havok_component_index);

				c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
				if (object->object.physics_flags.test(_object_connected_to_physics_bit))
				{
					havok_component->connect_to_havok_world();
				}

				object_header->datum->object.physics_flags.set(_object_has_havok_shape_phantoms_bit, havok_component->has_phantom_shape_in_at_least_one_rigid_body() || havok_component->using_rigid_body_no_phantom_power_version());
			}

			havok_notify_havok_component_created(object_index);
		}
	}
}

void havok_object_activate(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1358, havok_can_modify_state());

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		if (!havok_component->was_constructed_active())
		{
			havok_object_rebuild(object_index);
		}
	}
}

void havok_object_deactivate(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1378, havok_can_modify_state());

	if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_biped))
	{
		biped_notify_deactivated(object_index);
	}

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		if (havok_component->was_constructed_active())
		{
			havok_object_rebuild(object_index);
		}
	}
}

bool havok_can_allocate_space_for_instance_of_object_definition(long object_definition_index)
{
	object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_definition_index);
	match_assert(THIS_FILE, 1402, definition);
	bool has_space = true;

	match_assert(THIS_FILE, 1405, havok_can_modify_state());

	if (TEST_MASK(FLAG(definition->object.type), _object_mask_unit | _object_mask_machine | _object_mask_crate | _object_mask_creature))
	{
		if (!g_havok_globals.rigid_bodies_active)
		{
			has_space = g_havok_game_state->havok_components_allocated < c_havok_component::k_maximum_havok_component_count;
		}
		else
		{
			match_assert(THIS_FILE, 1415, g_havok_component_data->maximum_count==c_havok_component::k_maximum_havok_component_count);
			match_assert(THIS_FILE, 1416, g_havok_game_state->havok_components_allocated==g_havok_component_data->actual_count);
			has_space = g_havok_component_data->actual_count < g_havok_component_data->maximum_count;
		}
	}

	return has_space;
}

void havok_notify_havok_component_created(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1431, havok_can_modify_state());

	if (!object->object.physics_flags.test(_object_allocated_havok_component_bit))
	{
		match_assert(THIS_FILE, 1435, g_havok_game_state!=NULL);
		object->object.physics_flags.set(_object_allocated_havok_component_bit, true);
		g_havok_game_state->havok_components_allocated++;
		match_assert(THIS_FILE, 1440, IN_RANGE(g_havok_game_state->havok_components_allocated, 1, c_havok_component::k_maximum_havok_component_count));
	}
}

void havok_notify_havok_component_deleted(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1451, havok_can_modify_state());

	if (object->object.physics_flags.test(_object_allocated_havok_component_bit))
	{
		match_assert(THIS_FILE, 1455, g_havok_game_state!=NULL);
		object->object.physics_flags.set(_object_allocated_havok_component_bit, false);
		g_havok_game_state->havok_components_allocated--;
		match_assert(THIS_FILE, 1460, IN_RANGE(g_havok_game_state->havok_components_allocated, 0, c_havok_component::k_maximum_havok_component_count-1));
	}
}

void havok_world_add_entity(hkEntity *entity, bool add_inactive)
{
	match_assert(THIS_FILE, 1470, g_havok_world!=NULL && entity!=NULL);
	match_assert(THIS_FILE, 1471, havok_can_modify_state());

	if (g_havok_globals.rigid_bodies_connected_to_world_count >= k_maximum_rigid_bodies_connected_to_world_count)
	{
		havok_make_space_for_connected_rigid_bodies(havok_entity_get_havok_component_index(entity));
	}

	g_havok_globals.rigid_bodies_connected_to_world_count++;
	g_havok_world->addEntity(entity);

	if (add_inactive)
	{
		match_assert(THIS_FILE, 1483, entity->getSimulationIsland()!=NULL);
		if (entity->getSimulationIsland()->getEntities().getSize() == 1)
		{
			entity->forceDeactivate();
		}
	}

	havok_simulation_island_cleanup_resources();
}

void havok_world_remove_entity(hkEntity *entity)
{
	match_assert(THIS_FILE, 1499, g_havok_world!=NULL && entity!=NULL);
	match_assert(THIS_FILE, 1500, havok_can_modify_state());

	g_havok_globals.rigid_bodies_connected_to_world_count--;
	g_havok_world->removeEntity(entity);
	c_havok_entity_iterator::notify_entity_activation_change();
	havok_simulation_island_cleanup_resources();
}

void havok_world_add_phantom(hkPhantom *phantom)
{
	match_assert(THIS_FILE, 1519, g_havok_world!=NULL && phantom!=NULL);
	match_assert(THIS_FILE, 1520, havok_can_modify_state());

	g_havok_world->addPhantom(phantom);
}

void havok_world_remove_phantom(hkPhantom *phantom)
{
	match_assert(THIS_FILE, 1530, g_havok_world!=NULL && phantom!=NULL);
	match_assert(THIS_FILE, 1531, havok_can_modify_state());

	g_havok_world->removePhantom(phantom);
}

void havok_world_add_constraint(hkConstraint *constraint)
{
	match_assert(THIS_FILE, 1541, g_havok_world!=NULL && constraint!=NULL);
	match_assert(THIS_FILE, 1542, havok_can_modify_state());

	g_havok_world->addConstraint(constraint);
}

void havok_world_remove_constraint(hkConstraint *constraint)
{
	match_assert(THIS_FILE, 1552, g_havok_world!=NULL && constraint!=NULL);
	match_assert(THIS_FILE, 1553, havok_can_modify_state());

	g_havok_world->removeConstraint(constraint);
}

static void havok_register_all_agents(hkCollisionDispatcher *dispatcher)
{
	dispatcher->registerAlternateShapeType(HK_SHAPE_COLLISION_SURFACE, HK_SHAPE_CONVEX);
	hkRegisterAlternateShapeTypes(dispatcher);

	hkConvexWelderAgent::registerAgent(dispatcher);
	hkBvAgent::registerAgent(dispatcher);
	hkMultiSphereAgent::registerAgent(dispatcher);

	dispatcher->setEnableChecks(false);
	hkBvTreeAgent::registerAgent(dispatcher);
	dispatcher->setEnableChecks(true);

	hkMoppAgent::registerAgent(dispatcher);

	dispatcher->setEnableChecks(false);
	hkShapeCollectionAgent::registerAgent(dispatcher);
	dispatcher->setEnableChecks(true);

	hkTransformAgent::registerAgent(dispatcher);
	hkPhantomAgent::registerAgent(dispatcher);
	hkListAgent::registerAgent(dispatcher);
	hkGskConvexConvexAgent::registerAgent(dispatcher);
	hkBoxBoxAgent::registerAgent(dispatcher);
	hkSphereSphereAgent::registerAgent(dispatcher);
	hkSphereCapsuleAgent::registerAgent(dispatcher);
	hkSphereTriangleAgent::registerAgent(dispatcher);
	hkSphereBoxAgent::registerAgent(dispatcher);
	hkCapsuleCapsuleAgent::registerAgent(dispatcher);
	hkCapsuleTriangleAgent::registerAgent(dispatcher);
	hkMultiSphereTriangleAgent::registerAgent(dispatcher);
	hkMultiRayConvexAgent::registerAgent(dispatcher);
	hkConvexConvexWelderAgent::registerAgent(dispatcher);
	hkSphereConvexWelderAgent::registerAgent(dispatcher);

	if (get_havok_constants()->havok_enable_sweep_shapes)
	{
		hkConvexSweepConvexAgent::registerAgent(dispatcher);
	}
}

static void havok_build_environment_surface_mopp()
{
	try
	{
		match_assert(THIS_FILE, 1731, c_environment_surface_shape::get_environement_surface_shape_singleton()==NULL);

		c_environment_surface_shape *environment_surface_shape = new c_environment_surface_shape();
		match_vassert(THIS_FILE, 1734, environment_surface_shape, "havok couldn't create a shape for the global collision bsp");

		c_environment_mopp_bv_tree_shape *mopp_shape = havok_build_mopp(environment_surface_shape);
		match_vassert(THIS_FILE, 1737, mopp_shape, "havok couldn't create mopp shape for global collision bsp");
		hkConvexWelderShape *welder_shape = NULL;

		mopp_shape->setUserData(k_environement_body_user_data);

		if (get_havok_constants()->havok_weld_environment)
		{
			welder_shape = new hkConvexWelderShape(mopp_shape);
			welder_shape->setUserData(k_environement_body_user_data);
		}

		hkRigidBodyCinfo body_info;
		body_info.m_shape = get_havok_constants()->havok_weld_environment ? static_cast<hkShape *>(welder_shape) : static_cast<hkShape *>(mopp_shape);
		body_info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(_havok_group_environment, 0);
		body_info.m_motionType = hkRigidBodyCinfo::MOTION_FIXED;

		hkRigidBody *rigid_body = new hkRigidBody(body_info);
		match_vassert(THIS_FILE, 1756, rigid_body, "havok couldn't create rigid body for global collision bsp");

		match_assert(THIS_FILE, 1757, g_havok_globals.environment_body==NULL);
		g_havok_globals.environment_body = rigid_body;
		havok_entity_set_havok_component_index(rigid_body, NONE);

		match_assert(THIS_FILE, 1763, mopp_shape->getReferenceCount()>1);
		match_assert(THIS_FILE, 1764, environment_surface_shape->getReferenceCount()>1);
		match_assert(THIS_FILE, 1765, !get_havok_constants()->havok_weld_environment || welder_shape->getReferenceCount()>1);

		mopp_shape->removeReference();
		environment_surface_shape->removeReference();

		if (get_havok_constants()->havok_weld_environment)
		{
			match_assert(THIS_FILE, 1772, welder_shape);
			welder_shape->removeReference();
		}

		match_assert(THIS_FILE, 1776, c_environment_surface_shape::get_environement_surface_shape_singleton()!=NULL);
		return;
	}
	catch (std::exception const &ex)
	{
		match_vassert(THIS_FILE, 1782, false, ex.what());
		throw ex;
	}
}

static c_environment_mopp_bv_tree_shape *havok_build_mopp(c_environment_surface_shape *environment_shape)
{
	match_assert(THIS_FILE, 1662, environment_shape!=NULL);
#ifdef TAG_BUILD
	if (!g_havok_globals.disable_rebuilding_environment_mopp)
	{
		hkMoppFitToleranceRequirements requirements;
		requirements.setAbsoluteFitToleranceOfTriangles(0.0625f);

		environment_shape->begin_building_mopp_code();
		environment_shape->verify_child_shapes();

		havok_prepare_fpu_for_update();

		bool allocator_was_initialized = havok_memory_allocator_is_initialized();
		bool update_memory_was_initialized = is_havok_update_memory_initialized();
		e_memory_allocator_type active_allocator = allocator_was_initialized ? havok_get_active_memory_allocator() : _memory_allocator_type_none;

		if (update_memory_was_initialized)
		{
			havok_memory_update_dispose();
		}
		allocator_was_initialized ? havok_set_active_memory_allocator(_memory_allocator_type_system) : havok_memory_temporary_initialize_system_allocator();

		hkMoppCode *mopp_code = hkMoppUtility::buildCode(environment_shape, requirements);
		environment_shape->end_building_mopp_code();

		hkTransform identity_matrix;
		hkAabb environment_aabb;

		match_vassert(THIS_FILE, 1687, mopp_code, "havok couldn't create mopp code for global collision bsp");

		s_structure_physics *structure_physics = global_structure_physics_get();
		match_assert(THIS_FILE, 1691, structure_physics->mopp_code.size==0 || mopp_code_data_get_mopp_code(&structure_physics->mopp_code, 0)->getReferenceCount()==1);

		if (!tag_data_resize(&structure_physics->mopp_code, 0) || mopp_code_data_add_mopp_code(&structure_physics->mopp_code, mopp_code) == NONE)
		{
			match_vassert(THIS_FILE, 1695, false, "couldn't write the mopp code data to the structure physics");
		}
		match_assert(THIS_FILE, 1697, structure_physics->mopp_code.size>0);
		match_assert(THIS_FILE, 1698, mopp_code_data_get_mopp_code(&structure_physics->mopp_code, 0)->getReferenceCount()==1);
		match_assert(THIS_FILE, 1701, mopp_code->getReferenceCount()==1);
		mopp_code->removeReference();
		mopp_code = NULL;

		hkTransform_from_matrix4x3(&identity_matrix, global_identity4x3);
		environment_shape->getAabb(identity_matrix, 0.0f, environment_aabb);
		real_point3d_from_hkVector4(&structure_physics->structure_bounds_min, &environment_aabb.m_min);
		real_point3d_from_hkVector4(&structure_physics->structure_bounds_max, &environment_aabb.m_max);

		allocator_was_initialized ? havok_set_active_memory_allocator(active_allocator) : havok_memory_temporary_dispose_system_allocator();
		if (update_memory_was_initialized)
		{
			havok_memory_update_initialize();
		}
		havok_restore_fpu_from_update();
	}
#endif
	match_assert(THIS_FILE, 1717, mopp_code_data_get_mopp_code(&global_structure_physics_get()->mopp_code, 0)->getReferenceCount()==1);

	c_environment_mopp_bv_tree_shape *mopp_shape = new c_environment_mopp_bv_tree_shape(environment_shape, mopp_code_data_get_mopp_code(&global_structure_physics_get()->mopp_code, 0));

	match_vassert(THIS_FILE, 1721, mopp_shape, "havok couldn't create mopp shape for global collision bsp");

	return mopp_shape;
}

void havok_update()
{
	profile_enter(g_havok_profile_section);
	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_havok);

	if (g_havok_world)
	{
		real time_step = game_tick_length();

		match_assert(THIS_FILE, 1798, havok_can_modify_state());

		if (get_havok_constants()->havok_jumping_beans)
		{
			havok_update_jumping_beans();
		}

		havok_dump_world_record_frame();
		hkBvTreeAgent::setUseAabbCaching(false);

		c_entity_listener::get_global_entity_listener()->activate_deactivated_entity_queue();
		match_assert(THIS_FILE, 1814, c_entity_listener::get_global_entity_listener()->is_deactivated_entity_queue_empty());

		if (g_havok_globals.monitor_capture_stream_utility)
		{
			hkMonitorStream::getInstance().resize(2000000);
			hkMonitorStream::getInstance().reset();
		}

		{
			hkStepInfo simulation_step_info;
			simulation_step_info.m_deltaTime = time_step;
			simulation_step_info.m_invDeltaTime = 1.0f / time_step;

			havok_memory_garbage_collect();
			havok_prepare_fpu_for_update();
			g_havok_world->simulate(simulation_step_info);
			havok_restore_fpu_from_update();
		}
		havok_simulation_island_cleanup_resources();
		havok_cleanup_large_simulation_islands();
		havok_memory_garbage_collect();
		havok_debug_update();
		DEBUG_validate_havok_components();
		verify_mopp_objects_list();

		if (g_havok_globals.monitor_capture_stream_utility)
		{
			g_havok_globals.monitor_capture_stream_utility->captureFrame();
		}

		c_entity_listener::get_global_entity_listener()->deactivate_deactivated_entity_queue();

		{
			c_havok_entity_iterator iterator(g_havok_world, c_havok_entity_iterator::_iteration_type_active_entities);
			iterator.begin();
			while (iterator.next())
			{
				havok_entity_post_update(iterator.get_entity());
			}
			iterator.end();

			while (!c_entity_listener::get_global_entity_listener()->is_deactivated_entity_queue_empty())
			{
				/* the original assigns it twice */
				hkEntity *entity = entity = c_entity_listener::get_global_entity_listener()->dequeue_deactivated_entity();
				if (!entity->isActive())
				{
					havok_entity_post_update(entity);
				}
			}

			c_entity_listener::get_global_entity_listener()->clear_deactivated_entity_queue();
		}
	}

	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_havok);
	profile_exit(g_havok_profile_section);
}

void havok_debug_render()
{
	havok_prepare_fpu_for_update();

	if (get_havok_constants()->havok_display_stats)
	{
		havok_display_stats(false);
	}

	if (get_havok_constants()->havok_render_impacts)
	{
		impacts_render_debug();
	}

	if (get_havok_constants()->havok_render_collision_damage)
	{
		havok_collision_damage_render_debug();
	}

	if (get_havok_constants()->havok_render_shape_properties)
	{
		s_observer_result const *camera = observer_get_camera(0);
		hkWorldRayCastInput ray_cast_input;
		hkWorldRayCastOutput ray_cast_output;
		real_point3d end_point;

		point_from_line3d(&camera->position, &camera->forward, 100.0f, &end_point);
		hkVector4_from_real_point3d(&ray_cast_input.m_from, &camera->position);
		hkVector4_from_real_point3d(&ray_cast_input.m_to, &end_point);
		ray_cast_input.m_enableShapeCollectionFilter = true;
		ray_cast_input.m_filterInfo = 0;

		g_physics_debug_status_lines[0].text.clear();
		g_physics_debug_status_lines[1].text.clear();

		g_havok_world->castRay(ray_cast_input, ray_cast_output);
		if (ray_cast_output.hasHit())
		{
			hkShape const *shape = ray_cast_output.m_rootCollidable->getShape();
			if (shape)
			{
				real_point3d retical = camera->position;
				hkShapeCollection::AllocBuffer buffer;
				hkShapeCollection::AllocBuffer buffer2;
				real_matrix4x3 matrix;
				bool phantom_shape;

				point_from_line3d(&retical, &camera->forward, 0.1f, &retical);
				render_debug_point(true, &retical, 0.001f, global_real_argb_blue);

				matrix4x3_from_hkTransform(&matrix, &ray_cast_output.m_rootCollidable->getTransform());

				while (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP || shape->getType() == HK_SHAPE_CONVEX_WELDER || shape->getType() == HK_SHAPE_MOPP)
				{
					if (shape->getType() == HK_SHAPE_CONVEX_WELDER)
					{
						shape = static_cast<hkConvexWelderShape const *>(shape)->m_compoundShapeToBeWelded;
					}

					if (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
					{
						shape = static_cast<hkConvexSweepShape const *>(shape)->getChildShape();
					}

					if (shape->getType() == HK_SHAPE_MOPP)
					{
						shape = static_cast<hkBvTreeShape const *>(shape)->getShapeCollection();
					}
				}

				if (shape && (is_havok_shape_collection(shape) || is_havok_convex_shape(shape)))
				{
					phantom_shape = false;

					if (shape && is_havok_shape_collection(shape) && ray_cast_output.m_shapeKey != HK_INVALID_SHAPE_KEY)
					{
						shape = static_cast<hkShapeCollection const *>(shape)->getChildShape(ray_cast_output.m_shapeKey, buffer);
					}

					if (shape)
					{
						if (!is_havok_convex_shape(shape))
						{
							hkRigidBody *rigid_body = hkGetRigidBody(ray_cast_output.m_rootCollidable);
							if (rigid_body)
							{
								hkShapeRayCastInput shape_ray_cast_input;
								hkShapeRayCastOutput shape_ray_cast_output;

								shape_ray_cast_input.m_from.setTransformedInversePos(rigid_body->getTransform(), ray_cast_input.m_from);
								shape_ray_cast_input.m_to.setTransformedInversePos(rigid_body->getTransform(), ray_cast_input.m_to);
								shape_ray_cast_input.m_filterInfo = 0;

								shape->castRay(shape_ray_cast_input, shape_ray_cast_output);
								if (shape_ray_cast_output.hasHit())
								{
									while (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP || shape->getType() == HK_SHAPE_CONVEX_WELDER || shape->getType() == HK_SHAPE_MOPP || shape->getType() == HK_SHAPE_TRANSFORM)
									{
										if (shape->getType() == HK_SHAPE_TRANSFORM)
										{
											hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);
											real_matrix4x3 transform_shape_matrix;
											matrix4x3_from_hkTransform(&transform_shape_matrix, &transform_shape->getTransform());
											matrix4x3_multiply(&matrix, &transform_shape_matrix, &matrix);
											shape = transform_shape->getChildShape();
										}

										if (shape->getType() == HK_SHAPE_CONVEX_WELDER)
										{
											shape = static_cast<hkConvexWelderShape const *>(shape)->m_compoundShapeToBeWelded;
										}

										if (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
										{
											shape = static_cast<hkConvexSweepShape const *>(shape)->getChildShape();
										}

										if (shape->getType() == HK_SHAPE_MOPP)
										{
											shape = static_cast<hkBvTreeShape const *>(shape)->getShapeCollection();
										}
									}

									if (is_havok_shape_collection(shape))
									{
										shape = static_cast<hkShapeCollection const *>(shape)->getChildShape(shape_ray_cast_output.m_shapeKey, buffer2);
									}
								}
								else
								{
									phantom_shape = true;
								}
							}
						}

						hkRigidBody const *rigid_body = hkGetRigidBody(ray_cast_output.m_rootCollidable);
						if (rigid_body)
						{
							c_global_material_type global_material_type = k_global_material_type_default;
							real friction = 0.0f;
							real restitution = 0.0f;

							render_debug_physics_shape(shape, &matrix, global_real_argb_green);

							if (shape->getType() == HK_SHAPE_TRANSFORM)
							{
								shape = static_cast<hkTransformShape const *>(shape)->getChildShape();
							}

							calculate_havok_shape_properties(shape, rigid_body, &friction, &restitution, &global_material_type);

							if (global_get_material(global_material_type))
							{
								g_physics_debug_status_lines[0].text.print("global material: %s", string_id_get_string_const(global_get_material(global_material_type)->material_name));
								g_physics_debug_status_lines[1].text.print("friction: %.3f, restitution %.3f", friction, restitution);
							}
							else
							{
								g_physics_debug_status_lines[0].text.print("no global material information loaded");
							}
						}
						else
						{
							render_debug_physics_shape(shape, &matrix, global_real_argb_white);
							g_physics_debug_status_lines[0].text.print("phantom shape, not collidable");
						}
					}
				}
			}
		}
	}

	havok_restore_fpu_from_update();
}

void havok_profile_start()
{
	if (!g_havok_globals.monitor_capture_stream_utility)
	{
		g_havok_globals.monitor_capture_stream_utility = new hkMonitorCaptureStreamUtility(10000000);
	}
	else
	{
		console_printf("havok profiling already active");
	}
}

void havok_profile_end()
{
	if (g_havok_globals.monitor_capture_stream_utility)
	{
		hkString heading("Halo2 havok performance profile:    Timers: ");
#ifdef _XBOX
		char const *filename = "d:\\havok_profile.txt";
#else
		char const *filename = "havok_profile.txt";
#endif

		heading += "useconds";
		g_havok_globals.monitor_capture_stream_utility->m_heading = heading;

		hkOstream ostr(filename);
		g_havok_globals.monitor_capture_stream_utility->writeStatistics(ostr, hkMonitorCaptureStreamUtility::REPORT_ALL);
		g_havok_globals.monitor_capture_stream_utility->reset();

		delete g_havok_globals.monitor_capture_stream_utility;
		g_havok_globals.monitor_capture_stream_utility = NULL;
	}
	else
	{
		console_printf("havok profiling not active");
	}
}

bool havok_cull_objects(e_havok_reclaim_memory_level havok_reclaim_memory_level, bool active_rigid_bodies, bool clean_active_halo_object, bool cull_predicted_objects, long havok_component_to_ignore_index)
{
	match_assert(THIS_FILE, 2200, g_havok_world!=NULL);
	match_assert(THIS_FILE, 2201, IN_RANGE(havok_reclaim_memory_level, 0, k_havok_reclaim_memory_level_count-1));

	hkArray<hkSimulationIsland *> const &simulation_islands = active_rigid_bodies ? g_havok_world->getActiveSimulationIslands() : g_havok_world->getInactiveSimulationIslands();
	long most_constraints = LONG_MIN;
	long object_with_maximum_constraints = NONE;
	bool result = false;

	if (!active_rigid_bodies)
	{
		hkSimulationIsland const *fixed_island = g_havok_world->getFixedIsland();
		for (long entity_index = 0; entity_index < fixed_island->getEntities().getSize(); entity_index++)
		{
			hkEntity *entity = fixed_island->getEntities()[entity_index];
			long entity_constraint_count = entity->getEntityConstraints().getSize();
			if (entity_constraint_count > most_constraints)
			{
				long object_index = havok_cull_objects_filter_rigid_body(havok_reclaim_memory_level, static_cast<hkRigidBody *>(entity), clean_active_halo_object, cull_predicted_objects, havok_component_to_ignore_index);
				if (object_index != NONE)
				{
					most_constraints = entity_constraint_count;
					object_with_maximum_constraints = object_index;
				}
			}
		}
	}

	for (long simulation_island_index = 0; simulation_island_index < simulation_islands.getSize(); simulation_island_index++)
	{
		hkSimulationIsland const *simulation_island = simulation_islands[simulation_island_index];
		for (long entity_index = 0; entity_index < simulation_island->getEntities().getSize(); entity_index++)
		{
			hkEntity *entity = simulation_island->getEntities()[entity_index];
			long entity_constraint_count = entity->getEntityConstraints().getSize();
			if (entity_constraint_count > most_constraints)
			{
				long object_index = havok_cull_objects_filter_rigid_body(havok_reclaim_memory_level, static_cast<hkRigidBody *>(entity), clean_active_halo_object, cull_predicted_objects, havok_component_to_ignore_index);
				if (object_index != NONE)
				{
					most_constraints = entity_constraint_count;
					object_with_maximum_constraints = object_index;
				}
			}
		}
	}

	if (object_with_maximum_constraints != NONE)
	{
		s_game_globals_havok_cleanup_resources const *cleanup_resources = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->havok_cleanup_resources, 0, s_game_globals_havok_cleanup_resources);

#ifndef TAG_BUILD
		if (simulation_query_object_is_predicted(object_with_maximum_constraints))
		{
			object_datum *object = object_get(object_with_maximum_constraints);

			object->object.physics_flags.set(_object_dynamic_simulation_disabled_bit, true);
			havok_object_rebuild(object_with_maximum_constraints);
		}
		else
#endif
		{
			object_datum *object = object_get(object_with_maximum_constraints);

			if (cleanup_resources->object_culling_cleanup_effect.index != NONE)
			{
				s_damage_owner damage_owner;
				object_get_damage_owner(object_with_maximum_constraints, &damage_owner);
				effect_new_from_point_vector(cleanup_resources->object_culling_cleanup_effect.index, &object->object.bounding_sphere_center, &object->object.forward, global_up3d, _match_normal_markers, _effect_deterministic);
			}

			if (havok_reclaim_memory_level != _havok_reclaim_memory_level_garbage)
			{
				error(_error_silent, "culling (deleting) object %s, at {%f, %f, %f} to help reclaim havok memory in a low memory situation", object_describe(object_with_maximum_constraints), object->object.relative_position.x, object->object.relative_position.y, object->object.relative_position.z);
			}

			object_disconnect_from_physics(object_with_maximum_constraints);
			havok_object_delete(object_with_maximum_constraints);
			object_delete(object_with_maximum_constraints);
		}

		result = true;
	}
	else
	{
		char const *object_culling_level = NULL;

		switch (havok_reclaim_memory_level)
		{
		case _havok_reclaim_memory_level_garbage:
			object_culling_level = "garbage";
			break;
		case _havok_reclaim_memory_level_crates:
			object_culling_level = "crates";
			break;
		case _havok_reclaim_memory_level_units:
			object_culling_level = "units";
			break;
		default:
			match_unreachable(THIS_FILE, 2312);
		}

		error(_error_silent, "HAVOK MEM CULL: could not find object to cull at level \"%s\"", object_culling_level);
	}

	return result;
}

static long havok_cull_objects_filter_rigid_body(e_havok_reclaim_memory_level havok_reclaim_memory_level, hkRigidBody *rigid_body, bool clean_active_halo_object, bool cull_predicted_objects, long havok_component_to_ignore_index)
{
	long rigid_body_havok_component_index = havok_entity_get_havok_component_index(rigid_body);
	long result_object_index = NONE;

	if (rigid_body_havok_component_index != NONE)
	{
		long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
		if (havok_component_index != havok_component_to_ignore_index)
		{
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
			long object_index = havok_component->get_object_index();

#ifdef TAG_BUILD
			if (cull_predicted_objects)
#else
			if (!simulation_query_object_is_predicted(object_index) || cull_predicted_objects)
#endif
			{
				object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);
				object_datum *object = object_header->datum;
				bool is_garbage = object->object.flags.test(_object_garbage_bit);

				if (clean_active_halo_object || TEST_BIT(object_header->flags, _object_header_active_bit))
				{
					if (is_garbage)
					{
						result_object_index = object_index;
					}
					else if (TEST_MASK(FLAG(object_header->type), _object_mask_unit))
					{
						if (havok_reclaim_memory_level >= _havok_reclaim_memory_level_units)
						{
							unit_datum *unit = (unit_datum *)object_get_and_verify_type(object_index, _object_mask_unit);
							if (unit->unit.player_index == NONE)
							{
								result_object_index = object_index;
							}
						}
					}
					else if (TEST_MASK(FLAG(object_header->type), _object_mask_crate) && havok_reclaim_memory_level >= _havok_reclaim_memory_level_crates)
					{
						result_object_index = object_index;
					}
				}
			}
		}
	}

	return result_object_index;
}

void havok_cleanup_large_simulation_islands()
{
	if (g_havok_world != NULL && !havok_garbage_collection_locked())
	{
		long const k_maximum_constraint_count_per_island = 24;

		havok_garbage_collection_lock(true);

		for (long simulation_island_index = 0; simulation_island_index < g_havok_world->getActiveSimulationIslands().getSize(); simulation_island_index++)
		{
			hkSimulationIsland *simulation_island = g_havok_world->getActiveSimulationIslands()[simulation_island_index];
			long constraint_count = simulation_island->getCollisionCandidates().getSize();

			if (constraint_count > k_maximum_constraint_count_per_island)
			{
				for (long pair_index = 0; pair_index < simulation_island->getCollisionCandidates().getSize(); pair_index++)
				{
					hkCollidablePair *collidable_pair = &simulation_island->getCollisionCandidates()[pair_index];
					hkRigidBody *rigid_body_a = hkGetRigidBody(collidable_pair->getCollidableA());
					hkRigidBody *rigid_body_b = hkGetRigidBody(collidable_pair->getCollidableB());

					match_assert(THIS_FILE, 2346, rigid_body_a!=NULL);
					match_assert(THIS_FILE, 2347, rigid_body_b!=NULL);

					if (rigid_body_a->getMotionType() == hkRigidBodyCinfo::MOTION_FIXED || rigid_body_a->getMotionType() == hkRigidBodyCinfo::MOTION_KEYFRAMED ||
						rigid_body_b->getMotionType() == hkRigidBodyCinfo::MOTION_FIXED || rigid_body_b->getMotionType() == hkRigidBodyCinfo::MOTION_KEYFRAMED)
					{
						constraint_count--;
					}
				}

				if (constraint_count > k_maximum_constraint_count_per_island)
				{
					for (long havok_reclaim_memory_level = 0; havok_reclaim_memory_level < k_havok_reclaim_memory_level_count; havok_reclaim_memory_level++)
					{
						long maximum_constraint_count_of_active_entities = LONG_MIN;
						long object_with_maximum_constraints = NONE;

						for (long entity_index = 0; entity_index < simulation_island->getEntities().getSize(); entity_index++)
						{
							hkEntity *entity = simulation_island->getEntities()[entity_index];
							long entity_constraint_count = entity->getEntityConstraints().getSize();
							if (entity_constraint_count > maximum_constraint_count_of_active_entities)
							{
								long object_index = havok_cull_objects_filter_rigid_body((e_havok_reclaim_memory_level)havok_reclaim_memory_level, static_cast<hkRigidBody *>(entity), true, false, NONE);
								if (object_index != NONE)
								{
									maximum_constraint_count_of_active_entities = entity_constraint_count;
									object_with_maximum_constraints = object_index;
								}
							}
						}

						if (object_with_maximum_constraints != NONE)
						{
							s_game_globals_havok_cleanup_resources const *cleanup_resources = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->havok_cleanup_resources, 0, s_game_globals_havok_cleanup_resources);
							object_datum *object = object_get(object_with_maximum_constraints);

							if (cleanup_resources->object_culling_cleanup_effect.index != NONE)
							{
								s_damage_owner damage_owner;
								object_get_damage_owner(object_with_maximum_constraints, &damage_owner);
								effect_new_from_point_vector(cleanup_resources->object_culling_cleanup_effect.index, &object->object.bounding_sphere_center, &object->object.forward, global_up3d, _match_normal_markers, _effect_deterministic);
							}

							error(_error_silent, "culling (deleting) object %s, at (%f, %f, %f) because we have exceeded the maxinum number of constraints (%d) in a havok island, you may want to check if geometry here is complex", object_describe(object_with_maximum_constraints), object->object.relative_position.x, object->object.relative_position.y, object->object.relative_position.z, k_maximum_constraint_count_per_island);

							object_disconnect_from_physics(object_with_maximum_constraints);
							havok_object_delete(object_with_maximum_constraints);
							object_delete(object_with_maximum_constraints);
							break;
						}
					}
				}
			}
		}

		havok_garbage_collection_lock(false);
	}
}

void havok_display_stats(bool error_output)
{
	match_assert(THIS_FILE, 2448, g_havok_world != NULL);
	match_assert(THIS_FILE, 2449, g_havok_world->getFixedIsland() != NULL);

	hkMemory &memory = hkMemory::getInstance();
	hkMemoryStatistics memory_statistics;
	long active_simulation_islands = g_havok_world->getActiveSimulationIslands().getSize();
	long inactive_simulation_islands = g_havok_world->getInactiveSimulationIslands().getSize();
	long fixed_entities = g_havok_world->getFixedIsland()->getEntities().getSize();
	long active_dynamic_entities = 0;
	long inactive_dynamic_entities = 0;

	memory.getStatSynopsis(&memory_statistics);

	c_havok_entity_iterator active_iterator(g_havok_world, c_havok_entity_iterator::_iteration_type_active_entities);
	active_iterator.begin();
	while (active_iterator.next())
	{
		active_dynamic_entities++;
	}
	active_iterator.end();

	c_havok_entity_iterator inactive_iterator(g_havok_world, c_havok_entity_iterator::_iteration_type_inactive_entities);
	inactive_iterator.begin();
	while (inactive_iterator.next())
	{
		inactive_dynamic_entities++;
	}
	inactive_iterator.end();

	terminal_clear();

	havok_display_stats_printf(error_output, global_real_argb_green, "Havok Performance Stats");
	havok_display_stats_printf(error_output, NULL, "\t simulation islands (active/inactive):   %d/%d", active_simulation_islands, inactive_simulation_islands);
	havok_display_stats_printf(error_output, NULL, "\t fixed entities:                         %d", fixed_entities);
	havok_display_stats_printf(error_output, NULL, "\t dynamic entities (active/inactive):     %d/%d", active_dynamic_entities, inactive_dynamic_entities);

	{
		s_havok_memory_usage havok_memory_usage;
		havok_compute_memory_in_use(&havok_memory_usage);

		havok_display_stats_printf(error_output, global_real_argb_green, "Havok Memory (total %.2f KB, debug %.2f KB, percent used %.3f)",
			BYTES_TO_KILOBYTES(havok_get_maximum_memory_allocated()),
			BYTES_TO_KILOBYTES(havok_memory_usage.runtime_pool_memory_usage.debug_memory_size + havok_memory_usage.overflow_pool_memory_usage.debug_memory_size + havok_memory_usage.startup_pool_memory_usage.debug_memory_size),
			100.0f * havok_memory_usage.runtime_pool_memory_usage.memory_usage_fraction);
		havok_display_stats_printf(error_output, global_real_argb_green, "Startup pool: mem(%.2f KB/%.2f KB), allocs(%d)",
			BYTES_TO_KILOBYTES(havok_memory_usage.startup_pool_memory_usage.memory_in_use),
			BYTES_TO_KILOBYTES(havok_memory_usage.startup_pool_memory_usage.memory_total),
			havok_memory_usage.startup_pool_memory_usage.allocation_count);
		havok_display_stats_printf(error_output, global_real_argb_green, "Overflow pool: mem(%.2f KB/%.2f KB), allocs(%d))",
			BYTES_TO_KILOBYTES(havok_memory_usage.overflow_pool_memory_usage.memory_in_use),
			BYTES_TO_KILOBYTES(havok_memory_usage.overflow_pool_memory_usage.memory_total),
			havok_memory_usage.overflow_pool_memory_usage.allocation_count);
		havok_display_stats_printf(error_output, global_real_argb_green, "2nd Overflow pool: mem(%.2f KB/%.2f KB), allocs(%d))",
			BYTES_TO_KILOBYTES(havok_memory_usage.second_overflow_pool_memory_usage.memory_in_use),
			BYTES_TO_KILOBYTES(havok_memory_usage.second_overflow_pool_memory_usage.memory_total),
			havok_memory_usage.second_overflow_pool_memory_usage.allocation_count);
		havok_display_stats_printf(error_output, global_real_argb_green, "Runtime Pool(%.2f KB): usage==pages(%d/%d)*size(%.2f KB)+last(%.2f KB)",
			BYTES_TO_KILOBYTES(havok_memory_usage.runtime_pool_memory_usage.runtime_memory - havok_memory_usage.runtime_pool_memory_usage.debug_memory_size),
			havok_memory_usage.runtime_pool_memory_usage.pages_in_use,
			havok_memory_usage.runtime_pool_memory_usage.total_pages,
			BYTES_TO_KILOBYTES(havok_memory_usage.runtime_pool_memory_usage.page_size),
			BYTES_TO_KILOBYTES(havok_memory_usage.runtime_pool_memory_usage.page_size - havok_memory_usage.runtime_pool_memory_usage.current_page_free_bytes));

		match_assert(THIS_FILE, 2516, _tmpl_IN_RANGE<long>(havok_memory_usage.runtime_pool_memory_usage.bucket_count, 0, static_cast<long>(NUMBEROF(havok_memory_usage.runtime_pool_memory_usage.buckets))));

		for (long bucket_index = 0; bucket_index < havok_memory_usage.runtime_pool_memory_usage.bucket_count; bucket_index++)
		{
			havok_display_stats_printf(error_output, global_real_argb_blue, "\t b%d(%d) (%d / %d (*%d))",
				bucket_index,
				havok_memory_usage.runtime_pool_memory_usage.buckets[bucket_index].bucket_size,
				havok_memory_usage.runtime_pool_memory_usage.buckets[bucket_index].elements_in_use,
				havok_memory_usage.runtime_pool_memory_usage.buckets[bucket_index].total_elements,
				havok_memory_usage.runtime_pool_memory_usage.buckets[bucket_index].expected_elements);
		}
	}

	{
		c_data_iterator<c_havok_component> iterator;
		long total_contact_point_memory = 0;
		long total_rigid_body_memory = 0;
		long total_phantom_memory = 0;
		long total_constaint_memory = 0;
		long maximum_contact_point_memory = 0;
		long maximum_rigid_body_memory = 0;
		long maximum_phantom_memory = 0;
		long maximum_constaint_memory = 0;

		iterator.begin(g_havok_component_data);
		while (iterator.next())
		{
			c_havok_component *havok_component = iterator.get_datum();
			long contact_point_memory;
			long rigid_body_memory;
			long phantom_memory;
			long constaint_memory;

			havok_component->calculate_heap_memory_usage(&contact_point_memory, &rigid_body_memory, &constaint_memory, &phantom_memory);

			total_contact_point_memory += contact_point_memory;
			total_rigid_body_memory += rigid_body_memory;
			total_phantom_memory += phantom_memory;
			total_constaint_memory += constaint_memory;
			maximum_contact_point_memory = MAX(maximum_contact_point_memory, contact_point_memory);
			maximum_rigid_body_memory = MAX(maximum_rigid_body_memory, rigid_body_memory);
			maximum_phantom_memory = MAX(maximum_phantom_memory, phantom_memory);
			maximum_constaint_memory = MAX(maximum_constaint_memory, constaint_memory);
		}

		havok_display_stats_printf(error_output, global_real_argb_green, "Havok Component Meta Information Resource Stats");
		havok_display_stats_printf(error_output, NULL, "HEAP meta contact point memory %.2f KB (max %d), meta rigid body memory %.2f KB (max %d)",
			BYTES_TO_KILOBYTES(total_contact_point_memory), maximum_contact_point_memory, BYTES_TO_KILOBYTES(total_rigid_body_memory), maximum_rigid_body_memory);
		havok_display_stats_printf(error_output, NULL, "HEAP meta phantom memory %.2f KB (max %d), meta constaint memory %.2f KB (max %d)",
			BYTES_TO_KILOBYTES(total_phantom_memory), maximum_phantom_memory, BYTES_TO_KILOBYTES(total_constaint_memory), maximum_constaint_memory);
		havok_display_stats_printf(error_output, NULL, "TOAL HEAP meta memory %.2f KB",
			BYTES_TO_KILOBYTES(total_contact_point_memory + total_rigid_body_memory + total_phantom_memory + total_constaint_memory));
	}
}

static void havok_display_stats_printf(bool error_output, real_argb_color const *color, char const *format, ...)
{
	char buffer[258];
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, 255, format, arglist);
	va_end(arglist);

	if (error_output)
	{
		error(_error_silent, "%s", buffer);
	}
	else
	{
		terminal_printf(NULL, "%s", buffer);
	}
}

static void havok_entity_post_update(hkEntity *entity)
{
	long havok_component_index = havok_entity_get_havok_component_index(entity);
	c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);

	if (havok_component->is_connected_to_world())
	{
		object_set_requires_motion(havok_component->get_object_index());
	}
}

void havok_object_set_position(long object_index, bool rotation_only, bool is_editor_update)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

		if (!havok_component->has_infinite_inertia_tensor() || !rotation_only)
		{
			bool const unmovable = havok_component->is_sentinal() || havok_component->is_keyframed();

			match_assert(THIS_FILE, 2603, havok_component->get_object_index()==object_index);

			if (!unmovable || (is_editor_update && !havok_component->is_sentinal()))
			{
				havok_component->align_rigid_bodies_to_object_tranform(object->object.havok_component_index);
			}
		}
	}
}

void havok_object_set_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool force_active)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

		if (force_active || havok_component->is_active())
		{
			e_object_type object_type = object_get_type(object_index);
			long const object_mask_object_with_dangles = _object_mask_vehicle;

			if (TEST_MASK(FLAG(object_type), object_mask_object_with_dangles))
			{
				long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();
				if (rigid_body_index != NONE && !havok_component->get_rigid_body_is_fixed(rigid_body_index) && !havok_component->get_rigid_body_is_keyframed(rigid_body_index))
				{
					if (translational_velocity != NULL)
					{
						havok_component->set_rigid_body_linear_velocity(rigid_body_index, translational_velocity);
					}

					if (angular_velocity != NULL)
					{
						havok_component->set_rigid_body_angular_velocity(rigid_body_index, angular_velocity);
					}
				}
			}
			else
			{
				for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
				{
					if (!havok_component->get_rigid_body_is_fixed(rigid_body_index) && !havok_component->get_rigid_body_is_keyframed(rigid_body_index))
					{
						if (translational_velocity != NULL)
						{
							havok_component->set_rigid_body_linear_velocity(rigid_body_index, translational_velocity);
						}

						if (angular_velocity != NULL)
						{
							havok_component->set_rigid_body_angular_velocity(rigid_body_index, angular_velocity);
						}
					}
				}
			}

			if (force_active && havok_component->is_connected_to_world())
			{
				havok_component->force_activate();
			}
		}
	}
}

bool havok_object_apply_acceleration(long object_index, long node_index, real_point3d const *location, real_vector3d const *acceleration, real_vector3d const *angular_acceleration, long *out_accelerated_object_index, real_vector3d *out_translational_velocity, real_vector3d *out_angular_velocity)
{
	object_datum *object = object_get(object_index);
	bool accelerated_object = false;

	match_assert(THIS_FILE, 2698, out_accelerated_object_index);
	match_assert(THIS_FILE, 2699, out_translational_velocity);
	match_assert(THIS_FILE, 2700, out_angular_velocity);

	if (object->object.havok_component_index != NONE)
	{
		long ultimate_parent_object_index = object_get_ultimate_parent(object_index);
		object_datum *ultimate_parent_object = object_get(ultimate_parent_object_index);
		real_vector3d new_acceleration;
		real_vector3d new_angular_acceleration;

		if (acceleration != NULL)
		{
			new_acceleration = *acceleration;
		}

		if (angular_acceleration != NULL)
		{
			new_angular_acceleration = *angular_acceleration;
		}

		if (ultimate_parent_object->object.havok_component_index != NONE)
		{
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, ultimate_parent_object->object.havok_component_index, c_havok_component);

			if (ultimate_parent_object_index != object_index)
			{
				object_definition *child_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
				match_assert(THIS_FILE, 2726, child_definition);
				object_definition *parent_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, ultimate_parent_object->definition_index);

				if (child_definition->object.acceleration_scale > 0.001f)
				{
					match_assert(THIS_FILE, 2731, parent_definition);
					real scale = parent_definition->object.acceleration_scale / child_definition->object.acceleration_scale;

					if (acceleration != NULL)
					{
						scale_vector3d(&new_acceleration, scale, &new_acceleration);
					}

					if (angular_acceleration != NULL)
					{
						scale_vector3d(&new_angular_acceleration, scale, &new_angular_acceleration);
					}
				}
			}

			if (!havok_component->is_active())
			{
				havok_component->force_activate();
			}

			long best_rigid_body_index = node_index == NONE || ultimate_parent_object_index != object_index ? NONE : havok_object_compute_rigid_body_index_of_node(ultimate_parent_object_index, node_index);
			long rigid_body_count = 0;
			long rigid_body_indexes[k_maximum_rigid_bodies_per_havok_component];

			if (best_rigid_body_index != NONE)
			{
				rigid_body_count = 1;
				rigid_body_indexes[0] = best_rigid_body_index;
			}
			else
			{
				match_assert(THIS_FILE, 2764, _tmpl_IN_RANGE<long>(havok_component->get_rigid_body_count(), 0, static_cast<long>(NUMBEROF(rigid_body_indexes))));

				for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
				{
					rigid_body_indexes[rigid_body_index] = rigid_body_index;
				}

				rigid_body_count = havok_component->get_rigid_body_count();
			}

			for (long rigid_body_array_index = 0; rigid_body_array_index < rigid_body_count; rigid_body_array_index++)
			{
				long accelerated_rigid_body_index = rigid_body_indexes[rigid_body_array_index];

				if (!havok_component->get_rigid_body_is_fixed(accelerated_rigid_body_index) && !havok_component->get_rigid_body_is_keyframed(accelerated_rigid_body_index))
				{
					if (location != NULL && acceleration != NULL && !havok_component->has_infinite_inertia_tensor())
					{
						havok_component->rigid_body_apply_acceleration_at_point(accelerated_rigid_body_index, location, &new_acceleration);
					}
					else if (acceleration != NULL)
					{
						havok_component->rigid_body_apply_acceleration(accelerated_rigid_body_index, &new_acceleration);
					}

					if (angular_acceleration != NULL && !havok_component->has_infinite_inertia_tensor())
					{
						havok_component->rigid_body_apply_angular_acceleration(accelerated_rigid_body_index, &new_angular_acceleration);
					}

					if (havok_component->get_object_postion_controlling_rigid_body_index() == accelerated_rigid_body_index)
					{
						*out_accelerated_object_index = havok_component->get_object_index();
						havok_component->get_rigid_body_linear_velocity(accelerated_rigid_body_index, out_translational_velocity);
						havok_component->get_rigid_body_angular_velocity(accelerated_rigid_body_index, out_angular_velocity);
						accelerated_object = true;
					}
				}
			}
		}
	}

	return accelerated_object;
}

void havok_component_notify_havok_object_activated(long havok_component_index)
{
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			havok_component->set_rigid_body_simulation_island_flag(rigid_body_index, _havok_simulation_island_object_activated_bit, true);
		}
	}
}

void havok_component_notify_havok_object_deactivated(long havok_component_index)
{
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			havok_component->set_rigid_body_simulation_island_flag(rigid_body_index, _havok_simulation_island_object_deactivated_bit, true);
		}
	}
}

static void havok_set_initial_simulation_island_activity()
{
	bool island_deactivated = false;

	match_assert(THIS_FILE, 2979, g_havok_world!=NULL);

	for (long simulation_island_index = 0; simulation_island_index < g_havok_world->getActiveSimulationIslands().getSize(); simulation_island_index += !island_deactivated)
	{
		hkSimulationIsland *simulation_island = g_havok_world->getActiveSimulationIslands()[simulation_island_index];
		long at_reset_object_entity_count = 0;

		island_deactivated = false;

		for (long island_entity_index = 0; island_entity_index < simulation_island->getEntities().getSize(); island_entity_index++)
		{
			hkEntity *entity = simulation_island->getEntities()[island_entity_index];
			long havok_component_index = havok_entity_get_havok_component_index(entity);
			if (havok_component_index != NONE)
			{
				c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
				object_datum *object = object_get(havok_component->get_object_index());
				if (object->object.physics_flags.test(_object_at_rest_bit))
				{
					at_reset_object_entity_count++;
				}
			}
		}

		if (at_reset_object_entity_count == simulation_island->getEntities().getSize())
		{
			g_havok_world->deactivateIsland(simulation_island);
			island_deactivated = true;
		}
	}
}

static void havok_make_space_for_connected_rigid_bodies(long havok_component_to_ignore_index)
{
	long const k_safe_rigid_bodies_connected_to_world_count = k_maximum_rigid_bodies_connected_to_world_count - 4;
	bool active_islands = false;
	long havok_reclaim_memory_level = _havok_reclaim_memory_level_garbage;
	long iterations = 0;

	if (g_havok_globals.rigid_bodies_connected_to_world_count > k_safe_rigid_bodies_connected_to_world_count)
	{
		error(_error_silent, "you have exceeded the maximum number of havok objects connected to the world %d, cleaning some up", k_safe_rigid_bodies_connected_to_world_count);

		while (g_havok_globals.rigid_bodies_connected_to_world_count > k_safe_rigid_bodies_connected_to_world_count)
		{
			if (!havok_cull_objects((e_havok_reclaim_memory_level)havok_reclaim_memory_level, active_islands, false, true, havok_component_to_ignore_index))
			{
				if (havok_reclaim_memory_level < _havok_reclaim_memory_level_units)
				{
					havok_reclaim_memory_level++;
				}
				else if (!active_islands)
				{
					active_islands = true;
					havok_reclaim_memory_level = _havok_reclaim_memory_level_garbage;
				}
				else
				{
					match_vassert(THIS_FILE, 3046, false, "we've tried all available options to lower the number of connected rigid bodies without any luck");
				}
			}

			iterations++;
			match_vassert(THIS_FILE, 3053, iterations < 200, "sanity check");
		}
	}
}

bool havok_world_shape_collides(hkShape const *shape, long havok_component_to_ignore_index, real_matrix4x3 const *transform, e_havok_group havok_group)
{
	match_assert(THIS_FILE, 3066, IN_RANGE(havok_group, 0, k_havok_group_count-1));

	unsigned int filter_info = hkGroupFilter::calcFilterInfo(havok_group, 0);

	class c_penetration_collector :
		public hkCdBodyPairCollector
	{
	public:
		c_penetration_collector(long havok_component_to_ignore_index)
		{
			m_found_collision = false;
			m_havok_component_to_ignore_index = havok_component_to_ignore_index;
		}

		bool found_collision() const
		{
			return m_found_collision;
		}

		virtual void addCdBodyPair(hkCdBody const &body_a, hkCdBody const &body_b)
		{
			hkRigidBody *rigid_body_b = hkGetRigidBody(body_b.getRootCollidable());
			if (rigid_body_b)
			{
				long havok_component_index = havok_entity_get_havok_component_index(rigid_body_b);
				bool phantom_primitive = false;

				if (body_b.getShape()->getType() != HK_SHAPE_COLLISION_SURFACE && body_b.getShape()->getUserData() && PIN(body_b.getShape()->getUserData(), 1, k_maximum_havok_user_data_index) != body_b.getShape()->getUserData())
				{
					s_physics_model_primitive const *primitive = hkShape_get_primitive(body_b.getShape());
					phantom_primitive = primitive->phantom_block_index != NONE;
				}

				if (!phantom_primitive && (m_havok_component_to_ignore_index == NONE || m_havok_component_to_ignore_index != havok_component_index))
				{
					m_earlyOut = true;
					m_found_collision = true;
				}
			}
		}

	private:
		bool m_found_collision;
		long m_havok_component_to_ignore_index;
	};

	match_assert(THIS_FILE, 3125, g_havok_world && shape && transform);

	hkSimpleShapePhantomCinfo info;
	hkSimpleShapePhantom *simple_shape_phantom;
	c_penetration_collector penetration_collector(havok_component_to_ignore_index);

	info.m_shape = shape;
	info.m_collisionFilterInfo = filter_info;
	hkTransform_from_matrix4x3(&info.m_transform, transform);

	simple_shape_phantom = new hkSimpleShapePhantom(info);

	havok_prepare_fpu_for_update();
	g_havok_world->addPhantom(simple_shape_phantom);
	simple_shape_phantom->getPenetrations(penetration_collector);
	bool found_collision = penetration_collector.found_collision();
	g_havok_world->removePhantom(simple_shape_phantom);
	havok_restore_fpu_from_update();

	match_assert(THIS_FILE, 3146, simple_shape_phantom->getReferenceCount() == 1);
	simple_shape_phantom->removeReference();

	return found_collision;
}

void havok_prepare_fpu_for_update()
{
	_control87(_MCW_EM | _PC_53, _MCW_EM);
#ifdef _XBOX
	_MM_SET_EXCEPTION_MASK(_MM_MASK_MASK);
#endif
}

void havok_restore_fpu_from_update()
{
#ifdef _XBOX
	_MM_SET_EXCEPTION_STATE(0);
#endif
	_clearfp();
	real_math_reset_precision();
}

void havok_notify_static_geometry_deleted()
{
	hkBvTreeAgent::setUseAabbCaching(false);
}

void havok_notify_mopp_object_deleted(long object_index, long mopp_object_index)
{
	if (c_environment_surface_shape::get_environement_surface_shape_singleton())
	{
		havok_activate_object_neighbors(object_index);
	}

	c_environment_surface_shape::notify_mopp_object_deleted(object_index, mopp_object_index);
}

void havok_notify_mopp_object_created(long object_index, long mopp_object_index)
{
	match_assert(THIS_FILE, 3207, c_environment_surface_shape::get_object_array_index(mopp_object_index)==NONE);
	c_environment_surface_shape::notify_mopp_object_created(object_index, mopp_object_index);
}

void havok_notify_object_changing_region_permutation(long object_index)
{
	if (object_get_type(object_index) == _object_type_scenery)
	{
		scenery_datum *scenery = scenery_get(object_index);

		if (scenery->object.scenario_datum_index != NONE && !TEST_BIT(scenery->scenery.flags, _scenery_detached_from_physics_bit))
		{
			havok_activate_object_neighbors(object_index);
		}
	}
}

void havok_notify_object_changed_region_permutation(long object_index, long old_region_count, char const *old_region_permutation_indices)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

		if (havok_component->is_physics_model_havok_component())
		{
			bool rebuild = false;
			struct object_definition *object_definition = object_definition_get(object->definition_index);
			s_model_definition *model = model_definition_get(object_definition->object.model.index);
			long region_count;
			char *region_permutation_indices;

			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

			/* an original bug: compares the count with itself instead of with old_region_count, so it never fires */
			match_assert(THIS_FILE, 3251, region_count==region_count);
			match_assert(THIS_FILE, 3252, IN_RANGE(region_count, 0, MAXIMUM_REGIONS_PER_MODEL));
			match_assert(THIS_FILE, 3253, model->runtime_regions.count==region_count);

			for (long region_index = 0; region_index < model->runtime_regions.count; region_index++)
			{
				s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);

				if (old_region_permutation_indices[region_index] == region_permutation_indices[region_index])
				{
					/* nothing changed here */
				}
				else if (old_region_permutation_indices[region_index] == NONE || region_permutation_indices[region_index] == NONE)
				{
					long permuation_index = old_region_permutation_indices[region_index] != NONE ? old_region_permutation_indices[region_index] : region_permutation_indices[region_index];
					s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permuation_index, s_model_permutation);

					if (permutation->physics_permutation_index != NONE)
					{
						rebuild = true;
						break;
					}
				}
				else
				{
					s_model_permutation *old_permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, old_region_permutation_indices[region_index], s_model_permutation);
					s_model_permutation *new_permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, region_permutation_indices[region_index], s_model_permutation);

					if (old_permutation->physics_permutation_index != new_permutation->physics_permutation_index)
					{
						rebuild = true;
						break;
					}
				}
			}

			if (rebuild)
			{
				havok_object_rebuild(object_index);
			}
		}
	}
}

bool is_havok_environment_rigid_body(hkRigidBody const *rigid_body)
{
	match_assert(THIS_FILE, 3303, g_havok_globals.environment_active==true);
	match_assert(THIS_FILE, 3304, g_havok_globals.environment_body!=NULL);

	return g_havok_globals.environment_body == rigid_body;
}

unsigned int havok_get_environment_shape_key_from_cd_body(hkCdBody const *body)
{
	match_assert(THIS_FILE, 3312, body!=NULL);

	hkShapeKey key = HK_INVALID_SHAPE_KEY;

	while (body->getParent() && body->getParent()->getShape()->getUserData() != k_environement_body_user_data)
	{
		body = body->getParent();
	}

	if (body->getParent())
	{
		match_assert(THIS_FILE, 3324, body->getParent()->getShape()->getUserData()==k_environement_body_user_data);
		key = body->getShapeKey();
	}

	return key;
}

bool havok_garbage_collection_locked()
{
	return g_havok_globals.garbage_collection_locked;
}

void havok_garbage_collection_lock(bool lock)
{
	match_assert(THIS_FILE, 3341, g_havok_globals.garbage_collection_locked!=lock);
	g_havok_globals.garbage_collection_locked = lock;
}

bool havok_rigid_bodies_are_active()
{
	match_assert(THIS_FILE, 3351, !g_havok_globals.rigid_bodies_active || g_havok_world!=NULL);
	return g_havok_globals.rigid_bodies_active;
}

#ifdef DEBUG
bool havok_can_modify_state()
{
	return is_havok_update_memory_initialized() || visibility_collection_is_available();
}
#endif

void havok_notify_environment_changed_shape_in_rectangle(real_rectangle3d const *rectangle)
{
	match_assert(THIS_FILE, 3365, g_havok_world!=NULL);
	match_assert(THIS_FILE, 3366, rectangle!=NULL);

	class c_broad_phase_collector :
		public hkBroadPhaseCastCollector
	{
	public:
		virtual hkReal addBroadPhaseHandle(hkBroadPhaseHandle const *broadphase_handle, int cast_index)
		{
			hkCollidable const *collidable = static_cast<hkCollidable const *>(static_cast<hkTypedBroadPhaseHandle const *>(broadphase_handle));
			if (g_havok_world->getCollisionFilter()->isCollisionEnabled(*collidable, *g_havok_world->getFixedRigidBody()->getCollidable()))
			{
				hkRigidBody *rigid_body = hkGetRigidBody(collidable);
				if (rigid_body)
				{
					long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
					if (havok_component_index != NONE)
					{
						object_set_at_rest((DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component))->get_object_index(), false);
					}
				}
			}

			return 1.0f;
		}
	};

	hkBroadPhase::hkCastAabbInput aabb_input;
	aabb_input.m_from.set(rectangle->x0, rectangle->y0, rectangle->z0);
	aabb_input.m_to.set(rectangle->x1, rectangle->y1, rectangle->z1);
	aabb_input.m_halfExtents.setSub4(aabb_input.m_to, aabb_input.m_from);
	aabb_input.m_halfExtents.mul4(0.5f);

	c_broad_phase_collector broad_phase_collector;
	g_havok_world->getBroadPhase()->castAabb(aabb_input, broad_phase_collector);
}

static void havok_activate_object_neighbors(long object_index)
{
	hkAabbPhantomCinfo aabb_phantom_construction_info;
	real_point3d center;
	real radius;

	object_get_bounding_sphere(object_index, &center, &radius);
	radius += 2.0f * get_havok_constants()->havok_collision_tolerance;

	aabb_phantom_construction_info.m_min.set(center.x - radius, center.y - radius, center.z - radius);
	aabb_phantom_construction_info.m_max.set(center.x + radius, center.y + radius, center.z + radius);

	hkAabbPhantom *aabb_phantom = new hkAabbPhantom(aabb_phantom_construction_info);
	match_assert(THIS_FILE, 3423, aabb_phantom);

	match_assert(THIS_FILE, 3424, g_havok_world!=NULL);
	g_havok_world->addPhantom(aabb_phantom);

	for (long collidable_index = 0; collidable_index < aabb_phantom->getOverlappingCollidables().getSize(); collidable_index++)
	{
		hkCollidable *collidable = aabb_phantom->getOverlappingCollidables()[collidable_index];
		hkRigidBody *rigid_body = hkGetRigidBody(collidable);
		if (rigid_body && !rigid_body->isFixed())
		{
			rigid_body->forceActivate();
		}
	}

	g_havok_world->removePhantom(aabb_phantom);

	match_assert(THIS_FILE, 3442, aabb_phantom->getReferenceCount()==1);
	aabb_phantom->removeReference();
	aabb_phantom = NULL;
}

static void havok_update_jumping_beans()
{
	c_havok_entity_iterator iterator(g_havok_world, c_havok_entity_iterator::_iteration_type_inactive_entities);
	hkArray<hkEntity *> entities;

	iterator.begin();
	while (iterator.next())
	{
		hkEntity *entity = iterator.get_entity();
		long havok_component_index = havok_entity_get_havok_component_index(entity);
		if (havok_component_index != NONE)
		{
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
			object_header_datum *object_header = DATUM_GET(object_header_data, havok_component->get_object_index(), object_header_datum);
			if (TEST_BIT(object_header->flags, _object_header_active_bit))
			{
				entities.pushBack(entity);
			}
		}
	}
	iterator.end();

	for (long entity_index = 0; entity_index < entities.getSize(); entity_index++)
	{
		hkEntity *entity = entities[entity_index];
		long havok_component_index = havok_entity_get_havok_component_index(entity);
		long rigid_body_index = havok_entity_get_havok_component_rigid_body_index(entity);

		if (havok_component_index != NONE && rigid_body_index != NONE)
		{
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
			real_vector3d acceleration;

			set_real_vector3d(&acceleration,
				_real_random_range(get_random_seed_address(), "jumping beans x", THIS_FILE, 3594, -0.1f, 0.1f),
				_real_random_range(get_random_seed_address(), "jumping beans y", THIS_FILE, 3595, -0.1f, 0.1f),
				_real_random_range(get_random_seed_address(), "jumping beans z", THIS_FILE, 3596, 0.0f, 0.1f));
			havok_component->rigid_body_apply_acceleration(rigid_body_index, &acceleration);
		}
	}
}

#ifdef DEBUG
static void havok_verify_tag_data_reference_counts()
{
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, BIPED_DEFINITION_TAG);
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		biped_definition *biped_definition = biped_definition_get(tag_index);

		for (long pill_index = 0; pill_index < biped_definition->biped.physics.pills.count; pill_index++)
		{
			s_physics_model_pill *pill = TAG_BLOCK_GET_ELEMENT(&biped_definition->biped.physics.pills, pill_index, s_physics_model_pill);
			match_assert(THIS_FILE, 3641, pill->pill_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}

		for (long sphere_index = 0; sphere_index < biped_definition->biped.physics.spheres.count; sphere_index++)
		{
			s_physics_model_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&biped_definition->biped.physics.spheres, sphere_index, s_physics_model_sphere);
			match_assert(THIS_FILE, 3648, sphere->sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
			match_assert(THIS_FILE, 3649, sphere->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}
	}

	tag_iterator_new(&iterator, CREATURE_DEFINITION_TAG);
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		creature_definition *creature_definition = (::creature_definition *)tag_get(CREATURE_DEFINITION_TAG, tag_index);

		for (long pill_index = 0; pill_index < creature_definition->creature.physics.pills.count; pill_index++)
		{
			s_physics_model_pill *pill = TAG_BLOCK_GET_ELEMENT(&creature_definition->creature.physics.pills, pill_index, s_physics_model_pill);
			match_assert(THIS_FILE, 3663, pill->pill_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}

		for (long sphere_index = 0; sphere_index < creature_definition->creature.physics.spheres.count; sphere_index++)
		{
			s_physics_model_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&creature_definition->creature.physics.spheres, sphere_index, s_physics_model_sphere);
			match_assert(THIS_FILE, 3670, sphere->sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
			match_assert(THIS_FILE, 3671, sphere->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}
	}

	tag_iterator_new(&iterator, PHYSICS_MODEL_DEFINITION_TAG);
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, tag_index);

		for (long list_index = 0; list_index < physics_model->lists.count; list_index++)
		{
			hkListShape *list_shape = TAG_BLOCK_GET_ELEMENT(&physics_model->lists, list_index, hkListShape);
			match_assert(THIS_FILE, 3685, list_shape->getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}

		for (long sphere_index = 0; sphere_index < physics_model->spheres.count; sphere_index++)
		{
			s_physics_model_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&physics_model->spheres, sphere_index, s_physics_model_sphere);
			match_assert(THIS_FILE, 3692, sphere->sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
			match_assert(THIS_FILE, 3693, sphere->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}

		for (long multi_sphere_index = 0; multi_sphere_index < physics_model->multi_spheres.count; multi_sphere_index++)
		{
			s_physics_model_multi_sphere *multi_sphere = TAG_BLOCK_GET_ELEMENT(&physics_model->multi_spheres, multi_sphere_index, s_physics_model_multi_sphere);
			match_assert(THIS_FILE, 3700, multi_sphere->multi_sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}

		for (long pill_index = 0; pill_index < physics_model->pills.count; pill_index++)
		{
			s_physics_model_pill *pill = TAG_BLOCK_GET_ELEMENT(&physics_model->pills, pill_index, s_physics_model_pill);
			match_assert(THIS_FILE, 3707, pill->pill_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}

		for (long triangle_index = 0; triangle_index < physics_model->triangles.count; triangle_index++)
		{
			s_physics_model_triangle *triangle = TAG_BLOCK_GET_ELEMENT(&physics_model->triangles, triangle_index, s_physics_model_triangle);
			match_assert(THIS_FILE, 3714, triangle->triangle_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}

		for (long box_index = 0; box_index < physics_model->boxes.count; box_index++)
		{
			s_physics_model_box *box = TAG_BLOCK_GET_ELEMENT(&physics_model->boxes, box_index, s_physics_model_box);
			match_assert(THIS_FILE, 3721, box->box_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
			match_assert(THIS_FILE, 3722, box->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}

		for (long polyhedron_index = 0; polyhedron_index < physics_model->polyhedra.count; polyhedron_index++)
		{
			s_physics_model_polyhedron *polyhedron = TAG_BLOCK_GET_ELEMENT(&physics_model->polyhedra, polyhedron_index, s_physics_model_polyhedron);
			match_assert(THIS_FILE, 3729, polyhedron->polyhedron_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}

		for (long mopp_shape_index = 0; mopp_shape_index < physics_model->mopps.count; mopp_shape_index++)
		{
			hkMoppBvTreeShape *mopp_shape = TAG_BLOCK_GET_ELEMENT(&physics_model->mopps, mopp_shape_index, hkMoppBvTreeShape);
			match_assert(THIS_FILE, 3736, mopp_shape->getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}

		for (long phantom_shape_index = 0; phantom_shape_index < physics_model->phantoms.count; phantom_shape_index++)
		{
			s_physics_model_phantom *phantom = TAG_BLOCK_GET_ELEMENT(&physics_model->phantoms, phantom_shape_index, s_physics_model_phantom);
			hkBvShape *bv_shape = &phantom->bv_shape;
			c_phantom_shape *phantom_shape = &phantom->phantom_shape;

			match_assert(THIS_FILE, 3745, bv_shape->getReferenceCount()==k_minimum_physics_model_shape_reference_count);
			match_assert(THIS_FILE, 3746, phantom_shape->getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		}
	}
}
#endif

void havok_reset_allocated_state()
{
	havok_dispose_all_allocated_state();
	havok_initialize_all_allocated_state();
}

void havok_dispose_all_allocated_state()
{
	havok_dispose_from_old_structure_bsp();
}

void havok_initialize_all_allocated_state()
{
	match_assert(THIS_FILE, 3772, g_havok_globals.disable_rebuilding_environment_mopp==false);

	g_havok_globals.disable_rebuilding_environment_mopp = true;
	havok_initialize_for_new_structure_bsp();
	g_havok_globals.disable_rebuilding_environment_mopp = false;
}

bool havok_collision_damage_is_disabled()
{
	bool disabled = false;

	if (g_havok_globals.last_time_object_rigid_bodies_added_to_world != NONE)
	{
		long game_time = game_time_get();
		long const k_collision_damge_disabled_after_adding_rigid_bodies_time = 3;

		disabled = IN_RANGE(g_havok_globals.last_time_object_rigid_bodies_added_to_world, game_time - k_collision_damge_disabled_after_adding_rigid_bodies_time, game_time);
	}

	return disabled;
}
