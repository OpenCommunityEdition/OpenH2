#ifndef HK_DYNAMICS2_MATERIAL_H
#define HK_DYNAMICS2_MATERIAL_H
#pragma once

/* ---------- headers */

#include "physics/havok_math.h"

#include <hkbase/baseobject/hkSerializable.h>

class hkShape;
#include <hkdynamics2/entity/hkEntityCinfo.h>

/* ---------- classes */

/* Halo 2 stores only the response type, friction and restitution between
   hkEntity's simulation island and deactivator pointers. */
class hkMaterial
{
public:
	hkEntityCinfo::ResponseType getResponseType() const
	{
		return m_responseType;
	}

	hkReal getFriction() const
	{
		return m_friction;
	}

	hkReal getRestitution() const
	{
		return m_restitution;
	}

	static hkReal HK_CALL getCombinedFriction(hkReal first, hkReal second)
	{
		return hkMath::sqrt(first * second);
	}

	static hkReal HK_CALL getCombinedRestitution(hkReal first, hkReal second)
	{
		return hkMath::sqrt(first * second);
	}

private:
	hkEnum<hkEntityCinfo::ResponseType, hkInt8> m_responseType;
	hkReal m_friction;
	hkReal m_restitution;
};

HK_COMPILE_TIME_ASSERT(sizeof(hkMaterial) == 12);

#endif
