#ifndef __CSERIES_WRAPPED_H__
#define __CSERIES_WRAPPED_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

/* A long made of a primary index, a secondary index and a flag. */
template<long k_secondary_index_bits, long k_has_flag>
class c_long_designator
{
public:
	enum
	{
		k_primary_index_bits = LONG_BITS - k_secondary_index_bits - k_has_flag
	};

	long get_primary_index() const
	{
		return m_designator & MASK(k_primary_index_bits);
	}

	long get_secondary_index() const
	{
		return get_secondary_index_internal();
	}

private:
	long get_secondary_index_internal() const
	{
		return (m_designator & ((unsigned long)MASK(k_secondary_index_bits) << k_primary_index_bits)) >> k_primary_index_bits;
	}

	long m_designator;
};

#endif // __CSERIES_WRAPPED_H__
