#ifndef __HAVOK_SDK_INERTIA_H__
#define __HAVOK_SDK_INERTIA_H__
#pragma once

/* The computer of inertia tensors of Havok, as it was in the version that the game was linked with. */

/* ---------- headers */

#include "physics/havok_math.h"

/* ---------- classes */

class hkShape;

struct hkMassProperties
{
	hkReal m_volume;
	hkReal m_mass;
	hkVector4 m_centerOfMass;
	hkMatrix3 m_inertiaTensor;

	hkMassProperties() :
		m_volume(0.0f),
		m_mass(0.0f)
	{
		m_centerOfMass.setZero4();
		m_inertiaTensor.setZero();
	}
};

class hkInertiaTensorComputer
{
public:
	static void computeShapeVolumeMassProperties(hkShape const *shape, hkReal mass, hkMassProperties &result);

	/* From the center of mass to a point that is away from it by shift. */
	static void shiftInertiaFromCom(hkVector4 &shift, hkReal mass, hkMatrix3 &inertia);
};

#endif // __HAVOK_SDK_INERTIA_H__
