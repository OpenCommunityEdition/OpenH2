#ifndef __HAVOK_SDK_DYNAMICS_H__
#define __HAVOK_SDK_DYNAMICS_H__
#pragma once

/* The world, the rigid bodies and the visual debugger of Havok as they were in the version that the game was linked with. */

/* ---------- headers */

#include "physics/havok_base.h"
#include "physics/havok_math.h"
#include "physics/havok_sdk_shapes.h"

/* ---------- constants */

enum hkMotionType
{
	HK_MOTION_SPHERE_INERTIA = 0,
	HK_MOTION_STABILIZED_SPHERE_INERTIA,
	HK_MOTION_BOX_INERTIA,
	HK_MOTION_STABILIZED_BOX_INERTIA,
	HK_MOTION_KEYFRAMED,
	HK_MOTION_FIXED,
	HK_MOTION_MAX
};

enum hkSolverType
{
	HK_SOLVER_TYPE_2ITERS_SOFT = 0,
	HK_SOLVER_TYPE_2ITERS_MEDIUM,
	HK_SOLVER_TYPE_2ITERS_HARD,
	HK_SOLVER_TYPE_4ITERS_SOFT,
	HK_SOLVER_TYPE_4ITERS_MEDIUM,
	HK_SOLVER_TYPE_4ITERS_HARD,
	HK_SOLVER_TYPE_8ITERS_SOFT,
	HK_SOLVER_TYPE_8ITERS_MEDIUM,
	HK_SOLVER_TYPE_8ITERS_HARD
};

enum
{
	HK_VISUAL_DEBUGGER_DEFAULT_PORT = 25001
};

/* ---------- forward declarations */

class hkCollidable;
class hkCollisionDispatcher;
class hkSimulationIsland;
class hkVelocityAccumulator;
class hkWorld;
struct hkKeyboard;
struct hkStepInfo;

/* ---------- motion */

class hkMotion :
	public hkReferencedObject
{
public:
	virtual void step(hkStepInfo const &info) = 0;
	virtual void applyForces(hkStepInfo const &info, hkVector4 const &gravity) = 0;
	virtual hkVelocityAccumulator *applyForcesAndBuildAccumulator(hkStepInfo const &info, hkVector4 const &gravity, hkVelocityAccumulator *accumulator) = 0;
	virtual hkVelocityAccumulator const *applyAccumulator(hkStepInfo const &info, hkReal inverse_delta_time, hkVelocityAccumulator const *accumulator) = 0;
	virtual int getAccumulatorSize() = 0;
	virtual hkMotionType getType() = 0;

protected:
	int m_solverData;
};

class hkRigidMotion :
	public hkMotion
{
public:
	HK_FORCE_INLINE hkReal getMass() const
	{
		hkReal massInv = getMassInv();

		if (massInv == 0.0f)
		{
			return 0.0f;
		}
		else
		{
			return 1.0f / massInv;
		}
	}

	/* The w of the center of mass. */
	HK_FORCE_INLINE hkReal getMassInv() const
	{
		return m_centerOfMassInLocal(3);
	}

	virtual void setMass(hkReal mass);
	virtual void setMassInv(hkReal massInv);
	virtual void getInertiaLocal(hkMatrix3 &inertia) const = 0;
	virtual void getInertiaWorld(hkMatrix3 &inertia) const = 0;
	virtual void setInertiaLocal(hkMatrix3 const &inertia) = 0;
	virtual void setInertiaInvLocal(hkMatrix3 const &inertiaInv) = 0;
	virtual void getInertiaInvLocal(hkMatrix3 &inertiaInv) const = 0;
	virtual void getInertiaInvWorld(hkMatrix3 &inertiaInv) const = 0;
	virtual void setCenterOfMassInLocal(hkVector4 const &centerOfMass);

	HK_FORCE_INLINE hkVector4 const &getPosition() const
	{
		return m_localToWorld.getTranslation();
	}

	HK_FORCE_INLINE hkTransform const &getTransform() const
	{
		return m_localToWorld;
	}

	virtual void setPosition(hkVector4 const &position);
	virtual void setRotation(hkQuaternion const &rotation);
	virtual void setPositionAndRotation(hkVector4 const &position, hkQuaternion const &rotation);
	virtual void setTransform(hkTransform const &transform);

	HK_FORCE_INLINE hkVector4 const &getLinearVelocity() const
	{
		return m_linearVelocity;
	}

	virtual void setLinearVelocity(hkVector4 const &velocity);

	HK_FORCE_INLINE hkVector4 const &getAngularVelocity() const
	{
		return m_angularVelocity;
	}

	virtual void setAngularVelocity(hkVector4 const &velocity);
	virtual void getPointVelocity(hkVector4 const &point, hkVector4 &velocity) const;
	virtual void applyLinearImpulse(hkVector4 const &impulse);
	virtual void applyPointImpulse(hkVector4 const &impulse, hkVector4 const &point) = 0;
	virtual void applyAngularImpulse(hkVector4 const &impulse) = 0;
	/* The compiler puts overloaded functions into the virtual table in reverse. */
	virtual void applyForce(hkVector4 const &force) = 0;
	virtual void applyForce(hkVector4 const &force, hkVector4 const &point) = 0;
	virtual void applyTorque(hkVector4 const &torque) = 0;

protected:
	hkReal m_deltaAngleMultiplier;
	int unknown_10;
	hkReal m_linearDamping;
	hkReal m_angularDamping;
	hkVector4 m_centerOfMassInLocal;
	hkQuaternion m_rotation;
	hkVector4 m_linearVelocity;
	hkVector4 m_angularVelocity;
	hkVector4 m_oldCenterOfMassInWorld;
	hkVector4 m_centerOfMassInWorld;
	hkTransform m_localToWorld;
};

/* ---------- entities */

struct hkEntityConstructionInfo
{
	HK_FORCE_INLINE hkEntityConstructionInfo()
	{
		m_collisionResponse = 0;
		m_processContactCallbackDelay = 0xffff;
		m_shape = NULL;
		m_collisionFilterInfo = 0;
	}

	hkUint16 m_collisionResponse;
	hkUint16 m_processContactCallbackDelay;
	hkShape *m_shape;
	hkUint32 m_collisionFilterInfo;
};

struct hkRigidBodyConstructionInfo :
	public hkEntityConstructionInfo
{
	inline hkRigidBodyConstructionInfo()
	{
		m_mass = -1.0f;
		m_linearDamping = 0.0f;
		m_angularDamping = 0.05f;
		m_friction = 0.5f;
		m_restitution = 0.4f;
		m_motionType = HK_MOTION_MAX;
		m_position.setZero4();
		m_rotation.setIdentity();
		m_inertiaTensor.setDiagonal(-1.0f, -1.0f, -1.0f);
		m_centerOfMass.setZero4();
	}

	hkVector4 m_position;
	hkQuaternion m_rotation;
	hkMatrix3 m_inertiaTensor;
	hkVector4 m_centerOfMass;
	hkReal m_mass;
	hkReal m_linearDamping;
	hkReal m_angularDamping;
	hkReal m_friction;
	hkReal m_restitution;
	hkMotionType m_motionType;
};

class hkEntity :
	public hkReferencedObject
{
public:
	HK_DECLARE_CLASS_ALLOCATOR(HK_MEMORY_CLASS_ENTITY);

	bool isActive();
	void forceActivate();
	void forceDeactivate();

protected:
	hkEntity(hkEntityConstructionInfo const &info);
	virtual ~hkEntity();

	hkMotion *m_motion;
	bool m_fixed;
	hkSimulationIsland *m_simulationIsland;
	byte unknown_14[0x70];
};

class hkRigidBody :
	public hkEntity
{
public:
	hkRigidBody(hkRigidBodyConstructionInfo const &info);
	virtual ~hkRigidBody();

	HK_FORCE_INLINE hkReal getMass() const
	{
		return getRigidMotion()->getMass();
	}

	HK_FORCE_INLINE void getInertiaWorld(hkMatrix3 &inertia) const
	{
		getRigidMotion()->getInertiaWorld(inertia);
	}

	HK_FORCE_INLINE hkVector4 const &getPosition() const
	{
		return getRigidMotion()->getPosition();
	}

	HK_FORCE_INLINE void setPosition(hkVector4 const &position)
	{
		getRigidMotion()->setPosition(position);
	}

	HK_FORCE_INLINE hkTransform const &getTransform() const
	{
		return getRigidMotion()->getTransform();
	}

	HK_FORCE_INLINE void setTransform(hkTransform const &transform)
	{
		getRigidMotion()->setTransform(transform);
	}

	HK_FORCE_INLINE hkVector4 const &getLinearVelocity() const
	{
		return getRigidMotion()->getLinearVelocity();
	}

	HK_FORCE_INLINE void setLinearVelocity(hkVector4 const &velocity)
	{
		getRigidMotion()->setLinearVelocity(velocity);
	}

	HK_FORCE_INLINE hkVector4 const &getAngularVelocity() const
	{
		return getRigidMotion()->getAngularVelocity();
	}

	HK_FORCE_INLINE void setAngularVelocity(hkVector4 const &velocity)
	{
		getRigidMotion()->setAngularVelocity(velocity);
	}

	HK_FORCE_INLINE void applyLinearImpulse(hkVector4 const &impulse)
	{
		getRigidMotion()->applyLinearImpulse(impulse);
	}

	HK_FORCE_INLINE void applyAngularImpulse(hkVector4 const &impulse)
	{
		getRigidMotion()->applyAngularImpulse(impulse);
	}

	HK_FORCE_INLINE hkRigidMotion *getRigidMotion() const
	{
		return static_cast<hkRigidMotion *>(m_motion);
	}
};

/* ---------- collision filters */

class hkCollisionFilter :
	public hkReferencedObject
{
public:
	virtual bool isCollisionEnabled(hkCollidable const &a, hkCollidable const &b) const = 0;
};

class hkGroupCollisionFilter :
	public hkCollisionFilter
{
public:
	hkGroupCollisionFilter();

	void enableCollisionGroups(hkUint32 groups_a, hkUint32 groups_b);
	void disableCollisionGroups(hkUint32 groups_a, hkUint32 groups_b);
	virtual bool isCollisionEnabled(hkCollidable const &a, hkCollidable const &b) const;

protected:
	bool m_noGroupCollisionEnabled;
	hkUint32 m_disabledGroups[32];
};

class hkAgentRegisterUtil
{
public:
	static void registerAllAgents(hkCollisionDispatcher *dispatcher);
};

/* ---------- world */

struct hkWorldConstructionInfo
{
	inline hkWorldConstructionInfo()
	{
		m_collisionTolerance = 0.1f;
		m_convexManifoldWeldTolerance = 0.05f;
		m_convexManifoldDriftTolerance = 0.4f;
		m_enableDeactivation = true;
		m_broadPhaseWorldAabb.m_min.setAll(-500.0f);
		m_broadPhaseWorldAabb.m_max.setAll(500.0f);
		m_gravity.set(0.0f, -9.8f, 0.0f);
		setupSolverInfo(HK_SOLVER_TYPE_4ITERS_MEDIUM);
	}

	HK_FORCE_INLINE void setBroadPhaseWorldSize(hkReal side_length)
	{
		m_broadPhaseWorldAabb.m_min.setAll(-0.5f * side_length);
		m_broadPhaseWorldAabb.m_max.setAll(0.5f * side_length);
	}

	inline void setupSolverInfo(hkSolverType solver_type)
	{
		switch (solver_type)
		{
		case HK_SOLVER_TYPE_2ITERS_SOFT:
			m_solverTau = 0.3f;
			m_solverDamp = 0.9f;
			m_solverIterations = 2;
			break;
		case HK_SOLVER_TYPE_2ITERS_MEDIUM:
			m_solverTau = 0.6f;
			m_solverDamp = 1.0f;
			m_solverIterations = 2;
			break;
		case HK_SOLVER_TYPE_2ITERS_HARD:
			m_solverTau = 0.9f;
			m_solverDamp = 1.1f;
			m_solverIterations = 2;
			break;
		case HK_SOLVER_TYPE_4ITERS_SOFT:
			m_solverTau = 0.3f;
			m_solverDamp = 0.9f;
			m_solverIterations = 4;
			break;
		case HK_SOLVER_TYPE_4ITERS_MEDIUM:
			m_solverTau = 0.6f;
			m_solverDamp = 1.0f;
			m_solverIterations = 4;
			break;
		case HK_SOLVER_TYPE_4ITERS_HARD:
			m_solverTau = 0.9f;
			m_solverDamp = 1.1f;
			m_solverIterations = 4;
			break;
		case HK_SOLVER_TYPE_8ITERS_SOFT:
			m_solverTau = 0.3f;
			m_solverDamp = 0.9f;
			m_solverIterations = 8;
			break;
		case HK_SOLVER_TYPE_8ITERS_MEDIUM:
			m_solverTau = 0.6f;
			m_solverDamp = 1.0f;
			m_solverIterations = 8;
			break;
		case HK_SOLVER_TYPE_8ITERS_HARD:
			m_solverTau = 0.9f;
			m_solverDamp = 1.1f;
			m_solverIterations = 8;
			break;
		default:
			HK_ASSERT2(HK_INCLUDE_PATH "hkdynamics2/world/hkWorldConstructionInfo.inl", 128, 0, "Unknown solver type");
		}
	}

	hkVector4 m_gravity;
	hkAabb m_broadPhaseWorldAabb;
	hkReal m_solverTau;
	hkReal m_solverDamp;
	int m_solverIterations;
	hkReal m_collisionTolerance;
	hkReal m_convexManifoldWeldTolerance;
	hkReal m_convexManifoldDriftTolerance;
	bool m_enableDeactivation;
};

class hkWorld :
	public hkReferencedObject
{
public:
	HK_DECLARE_CLASS_ALLOCATOR(HK_MEMORY_CLASS_WORLD);

	hkWorld(hkWorldConstructionInfo const &info, unsigned int memory_size = 0);

	hkEntity *addEntity(hkEntity *entity);
	bool removeEntity(hkEntity *entity);
	void stepDeltaTime(hkReal delta_time);
	void setCollisionFilter(hkCollisionFilter *filter);

	HK_FORCE_INLINE hkCollisionDispatcher *getCollisionDispatcher()
	{
		return m_collisionDispatcher;
	}

protected:
	virtual ~hkWorld();

	byte unknown_8[0xC4];
	hkCollisionDispatcher *m_collisionDispatcher;
	byte unknown_d0[0x140];
};

/* ---------- visual debugger */

class hkStepDisplayListener
{
public:
	virtual ~hkStepDisplayListener()
	{
	}

	virtual void stepDisplayCallback() = 0;
};

class hkWorldDeletionListener
{
public:
	virtual ~hkWorldDeletionListener()
	{
	}

	virtual void worldDeletedCallback(hkWorld *world) = 0;
};

class hkWorldPostSimulationListener
{
public:
	virtual ~hkWorldPostSimulationListener()
	{
	}

	virtual void postSimulationCallback(hkWorld *world, hkStepInfo const &info) = 0;
};

class hkVisualDebugger :
	protected hkStepDisplayListener,
	protected hkWorldDeletionListener,
	protected hkWorldPostSimulationListener
{
public:
	static hkVisualDebugger *create(hkWorld *world, hkKeyboard *keyboard = NULL);
	static void step();

	virtual ~hkVisualDebugger();

	void serve(int port = HK_VISUAL_DEBUGGER_DEFAULT_PORT);
	void capture(char const *file_name);

	virtual void stepDisplayCallback();
	virtual void postSimulationCallback(hkWorld *world, hkStepInfo const &info);
	virtual void worldDeletedCallback(hkWorld *world);
};

#endif // __HAVOK_SDK_DYNAMICS_H__
