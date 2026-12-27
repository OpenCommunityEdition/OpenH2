#ifndef __XBOX_ASYNC_H__
#define __XBOX_ASYNC_H__
#pragma once

#include "cseries/async.h"

void async_wait_for_category(e_async_category category);

namespace xbox
{
	/* Poll the original one-byte flag without taking the queue lock for every block. */
	inline bool async_test_completion_flag(bool volatile const *flag)
	{
		return __atomic_load_n(flag, __ATOMIC_ACQUIRE);
	}
}

#endif
