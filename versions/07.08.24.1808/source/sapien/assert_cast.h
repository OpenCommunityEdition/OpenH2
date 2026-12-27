#ifndef __ASSERT_CAST_H__
#define __ASSERT_CAST_H__
#pragma once
#include "cseries/cseries.h"

template<typename T, typename U>
T assert_cast(U u)
{
	match_assert("e:\\h2v\\main\\source\\h2sapien\\assert_cast.h", 9, dynamic_cast<T>(u));

	return static_cast<T>(u);
}

#endif // __ASSERT_CAST_H__
