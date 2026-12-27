#ifndef __RUNTIME_PLATFORM_H__
#define __RUNTIME_PLATFORM_H__
#pragma once
#ifdef TAG_BUILD

/* ---------- headers */

#include "cseries/cseries.h"
#endif

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_runtime_platform_type
{
	_runtime_platform_xbox = 0,
	_runtime_platform_not_xbox,
	NUMBER_OF_RUNTIME_PLATFORMS
};

/* ---------- prototypes */

e_runtime_platform_type get_runtime_platform_type(void);
e_runtime_platform_type set_runtime_platform_type(e_runtime_platform_type new_type);
#ifdef TAG_BUILD
e_language runtime_platform_get_language(void);
e_language runtime_platform_set_language(e_language new_language);
bool runtime_platform_building_for_cache_file(void);
void runtime_platform_set_building_for_cache_file(bool building_for_cache_file);
bool runtime_platform_set_language_by_name(wchar_t const *language_name);
void runtime_platform_select_language(char const *new_language_string);
#endif

#ifdef TAG_BUILD
bool runtime_platform_building_for_cache_file(void);
void runtime_platform_set_building_for_cache_file(bool building_for_cache_file);
#endif

/* ---------- globals */

extern e_runtime_platform_type active_type;

#endif // __RUNTIME_PLATFORM_H__
