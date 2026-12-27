#pragma once

// Partial MCC declarations for the entity property array and the external
// entry points used by these Halo wrappers. Each property has a 16-byte stride.
union s_entity_property_value
{
	long asInt;
	void *asPtr;
};

struct s_entity_property
{
	long key;
	s_entity_property_value value;
};

class hkBool
{
public:
	hkBool();
	byte value;
};

struct s_removed_property
{
	s_removed_property();
	s_entity_property_value value;
};

// Only the fields accessed by the game wrappers are known here.
struct s_motion_velocity_layout
{
	// Slot 6 returns the motion type for is_keyframed and should_backstep.
	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual void unknown_slot_28() = 0;
	virtual long get_motion_type() const = 0;

	byte unknown08[0x50 - 8];
	byte linear_velocity[0x10];
	byte angular_velocity[0x10];
	byte unknown70[0x10];
	byte center_of_mass[0x10];
	byte unknown90[0x30];
	byte position[0x10];
};

static_assert(offsetof(s_motion_velocity_layout, linear_velocity) == 0x50);
static_assert(offsetof(s_motion_velocity_layout, angular_velocity) == 0x60);

class c_world_entity_listener;
class hkPhantom;
class hkConstraint;
class hkSimulationIsland;
class hkReferencedObject
{
public:
	virtual ~hkReferencedObject();
	short unknown;
	short reference_count;
};

bool halo_managed_memory_address(hkReferencedObject const *object);
class hkEntity : public hkReferencedObject
{
public:
	byte opaque[0x58 - 0x10];
	s_entity_property *properties;
	long property_count;
	byte opaque_after_count[4];
	s_motion_velocity_layout *motion;
	byte fixed;
	byte opaque_after_fixed[7];
	hkSimulationIsland *simulation_island;

	s_removed_property removeProperty(long key);
	void addProperty(long key, s_entity_property_value value);
	hkBool isActive() const;
	void forceDeactivate();
	void addCollisionListener(c_world_entity_listener *listener);
	void removeCollisionListener(c_world_entity_listener *listener);
};

class hkRigidBody : public hkEntity {};

class hkCollidable
{
public:
	byte opaque[0x2C];
	long type;
	void *unknown;
	hkRigidBody *rigid_body;
};

static_assert(offsetof(hkEntity, reference_count) == 0xA);
static_assert(offsetof(hkEntity, properties) == 0x58);
static_assert(offsetof(hkEntity, motion) == 0x68);
static_assert(offsetof(hkEntity, simulation_island) == 0x78);
static_assert(offsetof(hkCollidable, rigid_body) == 0x38);

// Inferred from the active and inactive island lists in the MCC entity iterator.
class hkSimulationIsland
{
public:
	byte opaque[0x50];
	hkEntity **entities;
	long entity_count;
};

struct hkStepInfo
{
	real m_deltaTime;
	real m_invDeltaTime;
};

class hkWorld
{
public:
	byte opaque[0x10];
	hkSimulationIsland **active_islands;
	long active_island_count;
	byte unknown[4];
	hkSimulationIsland **inactive_islands;
	long inactive_island_count;

	void simulate(hkStepInfo const &step);
	void addEntity(hkEntity *entity);
	hkBool removeEntity(hkEntity *entity);
	void addPhantom(hkPhantom *phantom);
	void removePhantom(hkPhantom *phantom);
	void addConstraint(hkConstraint *constraint);
	hkBool removeConstraint(hkConstraint *constraint);
};

long havok_entity_get_havok_component_index(hkEntity const *entity);

// The contact event supplies two body pointers at +0x10 and +0x18.
class hkShape;
class hkCdBody
{
public:
	hkShape const *shape;
	byte opaque[0x10];
	hkCdBody const *parent;
};

struct hkContactPointAddedEvent
{
	byte opaque[0x10];
	hkCdBody const *body_a;
	hkCdBody const *body_b;
};

long havok_entity_get_havok_component_rigid_body_index(hkEntity const *entity);
