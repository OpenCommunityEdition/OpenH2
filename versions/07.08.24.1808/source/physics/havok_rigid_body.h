#ifndef __HAVOK_RIGID_BODY_H__
#define __HAVOK_RIGID_BODY_H__
#pragma once

/* Bungie's copy of the SDK's hkRigidBody.h checks the argument of hkGetRigidBody, the SDK's own does not.
   To include in front of any other header that includes hkRigidBody.h. */

/* ---------- headers */

#define hkGetRigidBody hkGetRigidBody_sdk
#include <hkdynamics2/entity/hkRigidBody.h>
#undef hkGetRigidBody

/* ---------- constants */

#define HK_RIGID_BODY_H "e:\\h2v\\main\\external_libraries\\havok2\\sdk\\include\\hkdynamics2\\entity\\hkRigidBody.h"

/* ---------- inlines */

inline hkRigidBody *hkGetRigidBody(hkCollidable const *collidable)
{
	match_assert(HK_RIGID_BODY_H, 284, collidable);

	if (collidable->getType() == hkWorldObjectCinfo::BROAD_PHASE_ENTITY)
	{
		return reinterpret_cast<hkRigidBody *>(hkGetWorldObject(collidable));
	}
	return HK_NULL;
}

#endif // __HAVOK_RIGID_BODY_H__
