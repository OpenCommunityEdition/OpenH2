#ifndef HKBASE_HKREFERENCEDOBJECT_H
#define HKBASE_HKREFERENCEDOBJECT_H
#pragma once

/* ---------- headers */

#include <hkbase/types/hkBaseTypes.h>
#include <hkbase/types/hkEnum.h>
#include <hkbase/types/hkBool.h>
#include <hkbase/memory/hkMemory.h>
#include <hkbase/baseobject/hkBaseObject.h>

/* ---------- prototypes */

class hkReferencedObject;

bool __cdecl halo_managed_memory_address(hkReferencedObject const *object);

#ifdef HK_DEBUG
void HK_CALL hkRemoveReferenceError(hkReferencedObject const *object, char const *function);
void halo_verify_reference_count(hkReferencedObject const *object, long new_reference_count);
#endif

/* ---------- classes */

/* Bungie changed the reference counting in their copy of the SDK: objects that are part of a tag are never deleted.
   This header has the include guard of the SDK's and comes before any other header of hkbase. */
class hkReferencedObject :
	public hkBaseObject
{
public:
	HK_FORCE_INLINE hkReferencedObject()
	{
		m_referenceCount = 1;
	}

#ifdef HK_DEBUG
	HK_FORCE_INLINE ~hkReferencedObject()
	{
		if (halo_managed_memory_address(this))
		{
			hkRemoveReferenceError(this, "hkReferencedObject destructor on halo managed address");
		}

		if ((m_referenceCount & ~1) != 0)
		{
			hkRemoveReferenceError(this, "hkReferencedObject destructor");
		}
	}
#endif

	HK_FORCE_INLINE void addReference() const
	{
#ifdef HK_DEBUG
		halo_verify_reference_count(this, m_referenceCount + 1);

		if (m_referenceCount <= 0)
		{
			hkRemoveReferenceError(this, "addReference");
		}
#endif

		++m_referenceCount;
	}

	HK_FORCE_INLINE void removeReference() const
	{
#ifdef HK_DEBUG
		halo_verify_reference_count(this, m_referenceCount - 1);

		if (m_referenceCount <= 0)
		{
			hkRemoveReferenceError(this, "removeReference");
		}
#endif

		--m_referenceCount;

		if (m_referenceCount == 0)
		{
			if (halo_managed_memory_address(this))
			{
				m_referenceCount = 1;
			}
			else
			{
				delete this;
			}
		}
	}

	HK_FORCE_INLINE int getReferenceCount() const
	{
		return m_referenceCount;
	}
};

#endif // HKBASE_HKREFERENCEDOBJECT_H
