#ifndef __RUNTIME_PLATFORM_H__
#define __RUNTIME_PLATFORM_H__
#pragma once

/* ---------- constants */

enum runtime_platform_type
{
	_runtime_platform_xbox = 0,
	_runtime_platform_not_xbox,
	NUMBER_OF_RUNTIME_PLATFORMS
};

/* ---------- prototypes */

runtime_platform_type get_runtime_platform_type(void);
runtime_platform_type set_runtime_platform_type(runtime_platform_type new_type);

/* ---------- globals */

extern runtime_platform_type active_type;

#endif // __RUNTIME_PLATFORM_H__
